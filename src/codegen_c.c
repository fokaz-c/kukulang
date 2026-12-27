#include "codegen.h"
#include "builtins.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>

/*
 * Every non-trivial expression is flattened into temporaries, one per
 * statement, so evaluation order is left to right instead of whatever the
 * C compiler picks.
 *
 * Kuku names get a prefix so they never collide with C names:
 * k_ variable, f_ field, t_ task, s_ struct. Temporaries are tmpN.
 * Built-in tasks call the runtime function named in builtins.c.
 *
 * Text is reference counted (see runtime.h). The rules:
 *  - a text temporary, variable and struct field each own one reference;
 *  - storing a temporary moves its reference; what was there is released;
 *  - operators, print and built-ins borrow, and the temporary is released
 *    right after;
 *  - a user task takes over its arguments' references and releases them
 *    like any other variable; give_back hands one to the caller;
 *  - variables are released where their block ends and before give_back.
 */

/* a live variable that owns text: itself, or the fields of its struct */
typedef struct {
	const char    *name;
	const AstNode *def; /* NULL for a text variable */
} Owned;

typedef struct {
	FILE          *out;
	const AstNode *program;
	int            depth;
	int            temps;
	Owned         *owned; /* stack: a block pops back to where it began */
	int            owned_count;
	int            owned_cap;
} Gen;

static const char *PRELUDE =
    "#include \"runtime.h\"\n"
    "#include <limits.h>\n"
    "#include <stdio.h>\n"
    "#include <stdlib.h>\n"
    "\n"
    "/* int overflow wraps: C11 leaves this conversion to the compiler */\n"
    "_Static_assert((long long)ULLONG_MAX == -1, \"int must wrap\");\n"
    "#ifdef __GNUC__\n"
    "#define KUKU_UNUSED __attribute__((unused))\n"
    "#else\n"
    "#define KUKU_UNUSED\n"
    "#endif\n"
    "KUKU_UNUSED static inline long long kuku_add(long long a, long long b)\n"
    "{\n"
    "\treturn (long long)((unsigned long long)a + (unsigned long long)b);\n"
    "}\n"
    "KUKU_UNUSED static inline long long kuku_sub(long long a, long long b)\n"
    "{\n"
    "\treturn (long long)((unsigned long long)a - (unsigned long long)b);\n"
    "}\n"
    "KUKU_UNUSED static inline long long kuku_mul(long long a, long long b)\n"
    "{\n"
    "\treturn (long long)((unsigned long long)a * (unsigned long long)b);\n"
    "}\n"
    "KUKU_UNUSED static inline long long kuku_div(long long a, long long b)\n"
    "{\n"
    "\tif (b == 0) {\n"
    "\t\tfflush(stdout);\n"
    "\t\tfprintf(stderr, \"kuku runtime error: division by zero\\n\");\n"
    "\t\texit(1);\n"
    "\t}\n"
    "\tif (b == -1)\n"
    "\t\treturn kuku_sub(0, a);\n"
    "\treturn a / b;\n"
    "}\n"
    "KUKU_UNUSED static inline long long kuku_mod(long long a, long long b)\n"
    "{\n"
    "\tif (b == 0) {\n"
    "\t\tfflush(stdout);\n"
    "\t\tfprintf(stderr, \"kuku runtime error: modulo by zero\\n\");\n"
    "\t\texit(1);\n"
    "\t}\n"
    "\tif (b == -1)\n"
    "\t\treturn 0;\n"
    "\treturn a % b;\n"
    "}\n"
    "\n"
    "/* a new struct's text fields */\n"
    "KUKU_UNUSED KUKU_LITERAL(kuku_empty, \"\");\n";

static int  value(Gen *g, const AstNode *n);
static void stmt(Gen *g, const AstNode *n);

static const char *c_type(KukuType_t t) {
	switch (t) {
	case KUKU_INT:
		return "long long";
	case KUKU_FLOAT:
		return "double";
	case KUKU_TEXT:
		return "const char *";
	case KUKU_BOOL:
		return "bool";
	case KUKU_CHAR:
		return "unsigned char";
	default:
		return "void";
	}
}

/* suffix of the runtime's kuku_print_* and kuku_input_* */
static const char *rt_name(KukuType_t t) {
	switch (t) {
	case KUKU_INT:
		return "int";
	case KUKU_FLOAT:
		return "float";
	case KUKU_TEXT:
		return "text";
	case KUKU_BOOL:
		return "bool";
	default:
		return "char";
	}
}

static void indent(Gen *g) {
	for (int i = 0; i < g->depth; i++)
		fputc('\t', g->out);
}

static void text_literal(Gen *g, const char *s) {
	fputc('"', g->out);
	for (; *s; s++) {
		unsigned char c = (unsigned char)*s;
		/* '?' is escaped to keep trigraphs out */
		if (c == '"' || c == '\\' || c == '?')
			fprintf(g->out, "\\%c", c);
		else if (c < 32 || c > 126)
			fprintf(g->out, "\\%03o", c);
		else
			fputc(c, g->out);
	}
	fputc('"', g->out);
}

static const AstNode *find_struct(Gen *g, const char *name) {
	for (int i = 0; i < g->program->task_def.body_count; i++) {
		const AstNode *n = g->program->task_def.body[i];
		if (n->type == NODE_STRUCT_DEF &&
		    strcmp(n->struct_def.name, name) == 0)
			return n;
	}
	return NULL; /* sema rules this out */
}

/* a fresh struct: text fields are "", everything else is zero */
static void new_struct(Gen *g, const char *name) {
	const AstNode *def = find_struct(g, name);
	fprintf(g->out, "(s_%s){", name);
	for (int i = 0; def && i < def->struct_def.field_count; i++)
		fprintf(g->out, "%s.f_%s = %s", i ? ", " : "",
		        def->struct_def.field_names[i],
		        def->struct_def.field_types[i] == KUKU_TEXT
		                ? "kuku_empty.s"
		                : "0");
	fputc('}', g->out);
}

/* start "<type> tmpN = " and return N */
static int new_temp(Gen *g, KukuType_t t) {
	int id = ++g->temps;
	indent(g);
	fprintf(g->out, "%s%stmp%d = ", c_type(t),
	        t == KUKU_TEXT ? "" : " ", id);
	return id;
}

static void release_temp(Gen *g, int id) {
	indent(g);
	fprintf(g->out, "kuku_text_release(tmp%d);\n", id);
}

/* remember a variable just declared that has to be released */
static void own(Gen *g, const char *name, const AstNode *def) {
	if (g->owned_count == g->owned_cap) {
		g->owned_cap = g->owned_cap ? g->owned_cap * 2 : 16;
		g->owned     = realloc(g->owned,
		                       g->owned_cap * sizeof(*g->owned));
		if (!g->owned) {
			perror("kukuc");
			exit(1);
		}
	}
	g->owned[g->owned_count++] = (Owned){name, def};
}

/* release the text fields of the struct variable name */
static void release_fields(Gen *g, const char *name, const AstNode *def) {
	for (int i = 0; i < def->struct_def.field_count; i++) {
		if (def->struct_def.field_types[i] != KUKU_TEXT)
			continue;
		indent(g);
		fprintf(g->out, "kuku_text_release(k_%s.f_%s);\n", name,
		        def->struct_def.field_names[i]);
	}
}

/* release the variables declared since mark; they stay on the stack */
static void release_owned(Gen *g, int mark) {
	for (int i = g->owned_count - 1; i >= mark; i--) {
		const Owned *o = &g->owned[i];
		if (o->def) {
			release_fields(g, o->name, o->def);
		} else {
			indent(g);
			fprintf(g->out, "kuku_text_release(k_%s);\n", o->name);
		}
	}
}

static int has_text_field(const AstNode *def) {
	for (int i = 0; i < def->struct_def.field_count; i++)
		if (def->struct_def.field_types[i] == KUKU_TEXT)
			return 1;
	return 0;
}

/*
 * evaluate the arguments, then emit "t_name(tmpA, tmpB);" after prefix,
 * or the runtime function if the task is a built-in
 */
static int call(Gen *g, const AstNode *n, int want_value) {
	int  count = n->task_call.arg_count;
	int  id    = 0;
	int *args  = count ? malloc(count * sizeof(int)) : NULL;
	if (count && !args) {
		perror("kukuc");
		exit(1);
	}
	for (int i = 0; i < count; i++)
		args[i] = value(g, n->task_call.args[i]);

	/* text nobody uses still has to be released */
	int discard = !want_value && n->ktype == KUKU_TEXT;
	if (want_value || discard)
		id = new_temp(g, n->ktype);
	else
		indent(g);
	const Builtin *builtin =
	        count == 1 ? builtin_for(n->task_call.name,
	                                 n->task_call.args[0]->ktype)
	                   : NULL;
	if (builtin)
		fprintf(g->out, "%s(", builtin->c_name);
	else
		fprintf(g->out, "t_%s(", n->task_call.name);
	for (int i = 0; i < count; i++)
		fprintf(g->out, "%stmp%d", i ? ", " : "", args[i]);
	fputs(");\n", g->out);
	/* a built-in borrows its argument; a user task keeps it */
	if (builtin && n->task_call.args[0]->ktype == KUKU_TEXT)
		release_temp(g, args[0]);
	if (discard)
		release_temp(g, id);
	free(args);
	return id;
}

/* and/or evaluate the right side only when it can change the result */
static int logical(Gen *g, const AstNode *n) {
	int left = value(g, n->bin_op.left);
	int id   = new_temp(g, KUKU_BOOL);
	fprintf(g->out, "tmp%d;\n", left);
	indent(g);
	fprintf(g->out, "if (%stmp%d) {\n",
	        strcmp(n->bin_op.op, "or") == 0 ? "!" : "", id);
	g->depth++;
	int right = value(g, n->bin_op.right);
	indent(g);
	fprintf(g->out, "tmp%d = tmp%d;\n", id, right);
	g->depth--;
	indent(g);
	fputs("}\n", g->out);
	return id;
}

static int binary(Gen *g, const AstNode *n) {
	const char *op = n->bin_op.op;
	if (!strcmp(op, "and") || !strcmp(op, "or"))
		return logical(g, n);

	KukuType_t operand = n->bin_op.left->ktype;
	int        l       = value(g, n->bin_op.left);
	int        r       = value(g, n->bin_op.right);
	int        id      = new_temp(g, n->ktype);

	const char *infix = NULL;
	const char *func  = NULL;
	if (!strcmp(op, "plus")) {
		infix = "+";
		func  = "kuku_add";
	} else if (!strcmp(op, "minus")) {
		infix = "-";
		func  = "kuku_sub";
	} else if (!strcmp(op, "times")) {
		infix = "*";
		func  = "kuku_mul";
	} else if (!strcmp(op, "divided_by")) {
		infix = "/";
		func  = "kuku_div";
	} else if (!strcmp(op, "modulo")) {
		func = "kuku_mod"; /* int only */
	} else if (!strcmp(op, "is")) {
		infix = "==";
	} else if (!strcmp(op, "is_not")) {
		infix = "!=";
	} else if (!strcmp(op, "is_greater_than")) {
		infix = ">";
	} else {
		infix = "<";
	}

	if (operand == KUKU_TEXT && !strcmp(op, "plus"))
		fprintf(g->out, "kuku_text_concat(tmp%d, tmp%d);\n", l, r);
	else if (operand == KUKU_TEXT)
		fprintf(g->out, "%skuku_text_eq(tmp%d, tmp%d);\n",
		        !strcmp(op, "is_not") ? "!" : "", l, r);
	else if (func && operand == KUKU_INT)
		fprintf(g->out, "%s(tmp%d, tmp%d);\n", func, l, r);
	else
		fprintf(g->out, "tmp%d %s tmp%d;\n", l, infix, r);
	if (operand == KUKU_TEXT) {
		release_temp(g, l);
		release_temp(g, r);
	}
	return id;
}

static int unary(Gen *g, const AstNode *n) {
	int operand = value(g, n->bin_op.right);
	int id      = new_temp(g, n->ktype);

	if (strcmp(n->bin_op.op, "neg") != 0)
		fprintf(g->out, "!tmp%d;\n", operand);
	else if (n->ktype == KUKU_INT)
		fprintf(g->out, "kuku_sub(0, tmp%d);\n", operand);
	else
		fprintf(g->out, "-tmp%d;\n", operand);
	return id;
}

/* emit whatever computes n and return the temporary holding the result */
static int value(Gen *g, const AstNode *n) {
	int id;

	switch (n->type) {
	case NODE_BIN_OP:
		return binary(g, n);
	case NODE_TASK_CALL:
		return call(g, n, 1);
	case NODE_UNARY_OP:
		return unary(g, n);
	default:
		break;
	}

	/* the text's static object is named after the temporary it fills */
	if (n->type == NODE_TEXT_LIT) {
		indent(g);
		fprintf(g->out, "KUKU_LITERAL(lit%d, ", g->temps + 1);
		text_literal(g, n->str_val);
		fputs(");\n", g->out);
	}

	id = new_temp(g, n->ktype);
	switch (n->type) {
	case NODE_INT_LIT:
		/* C has no literal for the minimum value */
		if (n->int_val == LLONG_MIN)
			fprintf(g->out, "-%lldLL - 1", LLONG_MAX);
		else
			fprintf(g->out, "%lldLL", n->int_val);
		break;
	case NODE_FLOAT_LIT:
		fprintf(g->out, "%.17e", n->float_val);
		break;
	case NODE_TEXT_LIT:
		fprintf(g->out, "lit%d.s", id);
		break;
	case NODE_CHAR_LIT:
		fprintf(g->out, "%u", (unsigned char)n->char_val);
		break;
	case NODE_BOOL_LIT:
		fputs(n->bool_val ? "true" : "false", g->out);
		break;
	case NODE_IDENT:
		if (n->ktype == KUKU_TEXT)
			fprintf(g->out, "kuku_text_retain(k_%s)", n->str_val);
		else
			fprintf(g->out, "k_%s", n->str_val);
		break;
	case NODE_FIELD_ACCESS:
		if (n->ktype == KUKU_TEXT)
			fprintf(g->out, "kuku_text_retain(k_%s.f_%s)",
			        n->field.object, n->field.field);
		else
			fprintf(g->out, "k_%s.f_%s", n->field.object,
			        n->field.field);
		break;
	default:
		break; /* sema rules out the rest */
	}
	fputs(";\n", g->out);
	return id;
}

static void block(Gen *g, AstNode **body, int count) {
	int mark = g->owned_count;

	g->depth++;
	for (int i = 0; i < count; i++)
		stmt(g, body[i]);
	/* give_back has already released everything */
	if (!count || body[count - 1]->type != NODE_GIVE_BACK)
		release_owned(g, mark);
	g->owned_count = mark;
	g->depth--;
}

static void var_decl(Gen *g, const AstNode *n) {
	const AstNode *v    = n->var_decl.value;
	int            tmp  = v->type == NODE_NEW ? 0 : value(g, v);
	const char    *name = n->var_decl.name;
	const AstNode *def  = n->var_decl.annotation == KUKU_STRUCT
	                              ? find_struct(g, n->var_decl.struct_name)
	                              : NULL;

	/* the new value is already held, so "set a to a" is safe */
	if (!n->declares) {
		if (def) {
			release_fields(g, name, def);
		} else if (n->var_decl.annotation == KUKU_TEXT) {
			indent(g);
			fprintf(g->out, "kuku_text_release(k_%s);\n", name);
		}
	}

	indent(g);
	if (n->declares) {
		if (n->var_decl.annotation == KUKU_STRUCT)
			fprintf(g->out, "s_%s ", n->var_decl.struct_name);
		else
			fprintf(g->out, "%s%s", c_type(n->var_decl.annotation),
			        n->var_decl.annotation == KUKU_TEXT ? "" : " ");
	}
	fprintf(g->out, "k_%s = ", name);
	if (v->type == NODE_NEW)
		new_struct(g, v->str_val);
	else
		fprintf(g->out, "tmp%d", tmp);
	fputs(";\n", g->out);

	if (n->declares && (n->var_decl.annotation == KUKU_TEXT ||
	                    (def && has_text_field(def))))
		own(g, name, def);
}

static int chains(const AstNode *n) {
	return n->if_stmt.else_count == 1 &&
	       n->if_stmt.else_body[0]->type == NODE_IF;
}

/*
 * An "otherwise if" chain is written as sibling blocks that jump to one
 * label, so a long chain does not nest the C ever deeper.
 */
static void if_chain(Gen *g, const AstNode *n) {
	int label = ++g->temps;

	for (;;) {
		indent(g);
		fputs("{\n", g->out);
		g->depth++;
		int cond = value(g, n->if_stmt.condition);
		indent(g);
		fprintf(g->out, "if (tmp%d) {\n", cond);
		block(g, n->if_stmt.then_body, n->if_stmt.then_count);
		indent(g);
		fprintf(g->out, "\tgoto done%d;\n", label);
		indent(g);
		fputs("}\n", g->out);
		g->depth--;
		indent(g);
		fputs("}\n", g->out);
		if (!chains(n))
			break;
		n = n->if_stmt.else_body[0];
	}
	if (n->if_stmt.else_count) {
		indent(g);
		fputs("{\n", g->out);
		block(g, n->if_stmt.else_body, n->if_stmt.else_count);
		indent(g);
		fputs("}\n", g->out);
	}
	indent(g);
	fprintf(g->out, "done%d:;\n", label);
}

static void stmt(Gen *g, const AstNode *n) {
	switch (n->type) {
	case NODE_VAR_DECL:
		var_decl(g, n);
		break;
	case NODE_ASSIGN: {
		int v = value(g, n->field.value);
		if (n->field.value->ktype == KUKU_TEXT) {
			indent(g);
			fprintf(g->out, "kuku_text_release(k_%s.f_%s);\n",
			        n->field.object, n->field.field);
		}
		indent(g);
		fprintf(g->out, "k_%s.f_%s = tmp%d;\n", n->field.object,
		        n->field.field, v);
		break;
	}
	case NODE_PRINT: {
		int v = value(g, n->print.expr);
		indent(g);
		fprintf(g->out, "kuku_print_%s(tmp%d);\n",
		        rt_name(n->print.expr->ktype), v);
		if (n->print.expr->ktype == KUKU_TEXT)
			release_temp(g, v);
		break;
	}
	case NODE_INPUT: {
		KukuType_t t = n->input.annotation;
		if (t == KUKU_TEXT && !n->declares) {
			indent(g);
			fprintf(g->out, "kuku_text_release(k_%s);\n",
			        n->input.target);
		}
		indent(g);
		if (n->declares)
			fprintf(g->out, "%s%s", c_type(t),
			        t == KUKU_TEXT ? "" : " ");
		fprintf(g->out, "k_%s = kuku_input_%s();\n", n->input.target,
		        rt_name(t));
		if (t == KUKU_TEXT && n->declares)
			own(g, n->input.target, NULL);
		break;
	}
	case NODE_IF: {
		if (chains(n)) {
			if_chain(g, n);
			break;
		}
		int cond = value(g, n->if_stmt.condition);
		indent(g);
		fprintf(g->out, "if (tmp%d) {\n", cond);
		block(g, n->if_stmt.then_body, n->if_stmt.then_count);
		if (n->if_stmt.else_count) {
			indent(g);
			fputs("} else {\n", g->out);
			block(g, n->if_stmt.else_body, n->if_stmt.else_count);
		}
		indent(g);
		fputs("}\n", g->out);
		break;
	}
	case NODE_LOOP: {
		/* the condition's temporaries are recomputed each time round */
		indent(g);
		fputs("for (;;) {\n", g->out);
		g->depth++;
		int cond = value(g, n->loop.condition);
		indent(g);
		fprintf(g->out, "if (!tmp%d)\n", cond);
		indent(g);
		fputs("\tbreak;\n", g->out);
		g->depth--;
		block(g, n->loop.body, n->loop.body_count);
		indent(g);
		fputs("}\n", g->out);
		break;
	}
	case NODE_TASK_CALL:
		call(g, n, 0);
		break;
	case NODE_GIVE_BACK:
		if (n->give_back.expr) {
			/* v holds its own reference, so releasing is safe */
			int v = value(g, n->give_back.expr);
			release_owned(g, 0);
			indent(g);
			fprintf(g->out, "return tmp%d;\n", v);
		} else {
			release_owned(g, 0);
			indent(g);
			fputs("return;\n", g->out);
		}
		break;
	default:
		break; /* definitions are emitted by codegen_c */
	}
}

static void signature(Gen *g, const AstNode *n) {
	KukuType_t ret = n->task_def.return_type;
	fprintf(g->out, "static %s%st_%s(", c_type(ret),
	        ret == KUKU_TEXT ? "" : " ", n->task_def.name);
	for (int i = 0; i < n->task_def.param_count; i++) {
		KukuType_t t = n->task_def.param_types[i];
		fprintf(g->out, "%s%s%sk_%s", i ? ", " : "", c_type(t),
		        t == KUKU_TEXT ? "" : " ", n->task_def.param_names[i]);
	}
	if (!n->task_def.param_count)
		fputs("void", g->out);
	fputc(')', g->out);
}

int codegen_c(const AstNode *program, FILE *out) {
	Gen       g     = {.out = out, .program = program};
	AstNode **top   = program->task_def.body;
	int       count = program->task_def.body_count;

	fputs(PRELUDE, out);

	for (int i = 0; i < count; i++) {
		const AstNode *n = top[i];
		if (n->type != NODE_STRUCT_DEF)
			continue;
		fputs("\ntypedef struct {\n", out);
		for (int f = 0; f < n->struct_def.field_count; f++) {
			KukuType_t t = n->struct_def.field_types[f];
			fprintf(out, "\t%s%sf_%s;\n", c_type(t),
			        t == KUKU_TEXT ? "" : " ",
			        n->struct_def.field_names[f]);
		}
		fprintf(out, "} s_%s;\n", n->struct_def.name);
	}

	/* prototypes first: tasks may be used before they are defined */
	fputc('\n', out);
	for (int i = 0; i < count; i++) {
		if (top[i]->type != NODE_TASK_DEF)
			continue;
		signature(&g, top[i]);
		fputs(";\n", out);
	}

	for (int i = 0; i < count; i++) {
		if (top[i]->type != NODE_TASK_DEF)
			continue;
		fputc('\n', out);
		signature(&g, top[i]);
		fputs("\n{\n", out);
		const AstNode *task = top[i];
		/* text parameters are the task's to release */
		for (int p = 0; p < task->task_def.param_count; p++)
			if (task->task_def.param_types[p] == KUKU_TEXT)
				own(&g, task->task_def.param_names[p], NULL);
		block(&g, task->task_def.body, task->task_def.body_count);
		/* a task that returns nothing may run off its end */
		int last = task->task_def.body_count - 1;
		if (last < 0 ||
		    task->task_def.body[last]->type != NODE_GIVE_BACK) {
			g.depth = 1;
			release_owned(&g, 0);
			g.depth = 0;
		}
		g.owned_count = 0;
		fputs("}\n", out);
	}

	fputs("\nint main(void)\n{\n", out);
	g.depth = 1;
	for (int i = 0; i < count; i++)
		stmt(&g, top[i]);
	release_owned(&g, 0);
	fputs("\treturn 0;\n}\n", out);
	free(g.owned);

	return ferror(out) ? -1 : 0;
}
