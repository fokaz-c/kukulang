#include "sema.h"
#include "builtins.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* type of an expression that already produced an error; silences follow-ups */
#define T_ERROR (-1)

typedef struct {
	const char *name; /* borrowed from the AST */
	KukuType_t  type;
	const char *struct_name; /* set if KUKU_STRUCT */
} Var;

typedef struct {
	AstNode *program;
	AstNode *task; /* enclosing task, NULL at top level */
	Var     *vars; /* stack: a block pops back to its starting count */
	int      count;
	int      cap;
	int      errors;
} Sema;

static int  check_expr(Sema *s, AstNode *n);
static void check_stmt(Sema *s, AstNode *n);

static void error(Sema *s, int line, const char *fmt, ...) {
	va_list ap;
	fprintf(stderr, "line %d: ", line);
	va_start(ap, fmt);
	vfprintf(stderr, fmt, ap);
	va_end(ap);
	fputc('\n', stderr);
	s->errors++;
}

static const char *type_name(int t) {
	switch (t) {
	case KUKU_INT:
		return "int";
	case KUKU_FLOAT:
		return "float";
	case KUKU_TEXT:
		return "text";
	case KUKU_BOOL:
		return "bool";
	case KUKU_CHAR:
		return "char";
	case KUKU_STRUCT:
		return "struct";
	case KUKU_NOTHING:
		return "nothing";
	default:
		return "unknown";
	}
}

static Var *find_var(Sema *s, const char *name) {
	for (int i = s->count - 1; i >= 0; i--)
		if (strcmp(s->vars[i].name, name) == 0)
			return &s->vars[i];
	return NULL;
}

static void add_var(Sema *s, const char *name, KukuType_t type,
                    const char *struct_name) {
	if (s->count == s->cap) {
		s->cap  = s->cap ? s->cap * 2 : 16;
		Var *v  = realloc(s->vars, s->cap * sizeof(Var));
		if (!v) {
			perror("kukuc");
			exit(1);
		}
		s->vars = v;
	}
	s->vars[s->count++] = (Var){name, type, struct_name};
}

/* structs and tasks are top level only, and visible before their definition */
static AstNode *find_def(Sema *s, NodeType_t kind, const char *name) {
	for (int i = 0; i < s->program->task_def.body_count; i++) {
		AstNode *n = s->program->task_def.body[i];
		if (n->type != kind)
			continue;
		const char *other = kind == NODE_STRUCT_DEF
		                            ? n->struct_def.name
		                            : n->task_def.name;
		if (strcmp(other, name) == 0)
			return n;
	}
	return NULL;
}

/* returns the field type, or T_ERROR */
static int field_type(Sema *s, int line, const char *object,
                      const char *field) {
	Var *v = find_var(s, object);
	if (!v) {
		error(s, line, "unknown variable '%s'", object);
		return T_ERROR;
	}
	if (v->type != KUKU_STRUCT) {
		error(s, line, "'%s' is not a struct", object);
		return T_ERROR;
	}
	AstNode *def = find_def(s, NODE_STRUCT_DEF, v->struct_name);
	if (!def)
		return T_ERROR; /* reported where the variable was declared */
	for (int i = 0; i < def->struct_def.field_count; i++)
		if (strcmp(def->struct_def.field_names[i], field) == 0)
			return def->struct_def.field_types[i];
	error(s, line, "struct '%s' has no field '%s'", v->struct_name, field);
	return T_ERROR;
}

/* a built-in takes one argument, of one of the types its rows list */
static int check_builtin_call(Sema *s, AstNode *n, const Builtin *builtin) {
	const char *name  = n->task_call.name;
	int         count = n->task_call.arg_count;

	if (count != 1)
		error(s, n->line, "task '%s' takes 1 argument(s), got %d", name,
		      count);

	for (int i = 0; i < count; i++) {
		int got = check_expr(s, n->task_call.args[i]);
		if (i > 0 || got == T_ERROR ||
		    builtin_for(name, (KukuType_t)got))
			continue;

		/* spell the accepted types as "a, b or c" */
		KukuType_t types[8];
		int        ntypes = builtin_params(name, types, 8);
		char       want[64];
		int        len = 0;
		for (int t = 0; t < ntypes; t++)
			len += snprintf(want + len, sizeof(want) - len, "%s%s",
			                t == 0            ? ""
			                : t == ntypes - 1 ? " or "
			                                  : ", ",
			                type_name(types[t]));
		error(s, n->line, "argument 1 of '%s': expected %s, got %s",
		      name, want, type_name(got));
	}
	n->ktype = builtin->result;
	return builtin->result;
}

/* returns the task's return type, or T_ERROR if there is no such task */
static int check_call(Sema *s, AstNode *n) {
	const Builtin *builtin = builtin_named(n->task_call.name);
	if (builtin)
		return check_builtin_call(s, n, builtin);

	AstNode *def = find_def(s, NODE_TASK_DEF, n->task_call.name);
	if (!def)
		error(s, n->line, "unknown task '%s'", n->task_call.name);
	else if (def->task_def.param_count != n->task_call.arg_count)
		error(s, n->line, "task '%s' takes %d argument(s), got %d",
		      n->task_call.name, def->task_def.param_count,
		      n->task_call.arg_count);

	for (int i = 0; i < n->task_call.arg_count; i++) {
		int got = check_expr(s, n->task_call.args[i]);
		if (!def || i >= def->task_def.param_count || got == T_ERROR)
			continue;
		if (got != (int)def->task_def.param_types[i])
			error(s, n->line,
			      "argument %d of '%s': expected %s, got %s", i + 1,
			      n->task_call.name,
			      type_name(def->task_def.param_types[i]),
			      type_name(got));
	}
	if (!def)
		return T_ERROR;
	n->ktype = def->task_def.return_type;
	return def->task_def.return_type;
}

static int check_binary(Sema *s, AstNode *n) {
	const char *op = n->bin_op.op;
	int         l  = check_expr(s, n->bin_op.left);
	int         r  = check_expr(s, n->bin_op.right);
	int         result;
	int         ok;

	if (l == T_ERROR || r == T_ERROR)
		return T_ERROR;

	if (!strcmp(op, "plus") && l == KUKU_TEXT) {
		ok     = r == KUKU_TEXT;
		result = KUKU_TEXT;
	} else if (!strcmp(op, "plus") || !strcmp(op, "minus") ||
	    !strcmp(op, "times") || !strcmp(op, "divided_by")) {
		ok     = l == r && (l == KUKU_INT || l == KUKU_FLOAT);
		result = l;
	} else if (!strcmp(op, "modulo")) {
		ok     = l == r && l == KUKU_INT;
		result = KUKU_INT;
	} else if (!strcmp(op, "and") || !strcmp(op, "or")) {
		ok     = l == r && l == KUKU_BOOL;
		result = KUKU_BOOL;
	} else if (!strcmp(op, "is") || !strcmp(op, "is_not")) {
		ok     = l == r && l != KUKU_STRUCT && l != KUKU_NOTHING;
		result = KUKU_BOOL;
	} else { /* is_greater_than, is_less_than */
		ok = l == r && (l == KUKU_INT || l == KUKU_FLOAT ||
		                l == KUKU_CHAR);
		result = KUKU_BOOL;
	}

	if (!ok) {
		error(s, n->line, "cannot apply '%s' to %s and %s", op,
		      type_name(l), type_name(r));
		return T_ERROR;
	}
	return result;
}

/* `not` takes a bool; `neg` takes an int or a float */
static int check_unary(Sema *s, AstNode *n) {
	int t = check_expr(s, n->bin_op.right);

	if (t == T_ERROR)
		return T_ERROR;
	if (!strcmp(n->bin_op.op, "neg")) {
		if (t == KUKU_INT || t == KUKU_FLOAT)
			return t;
		error(s, n->line, "negation needs an int or float, got %s",
		      type_name(t));
	} else {
		if (t == KUKU_BOOL)
			return t;
		error(s, n->line, "'not' needs a bool, got %s", type_name(t));
	}
	return T_ERROR;
}

/* returns the expression's type and records it in n->ktype */
static int check_expr(Sema *s, AstNode *n) {
	int t = T_ERROR;

	switch (n->type) {
	case NODE_INT_LIT:
		t = KUKU_INT;
		break;
	case NODE_FLOAT_LIT:
		t = KUKU_FLOAT;
		break;
	case NODE_TEXT_LIT:
		t = KUKU_TEXT;
		break;
	case NODE_CHAR_LIT:
		t = KUKU_CHAR;
		break;
	case NODE_BOOL_LIT:
		t = KUKU_BOOL;
		break;
	case NODE_IDENT: {
		Var *v = find_var(s, n->str_val);
		if (v)
			t = v->type;
		else
			error(s, n->line, "unknown variable '%s'", n->str_val);
		break;
	}
	case NODE_NEW:
		if (find_def(s, NODE_STRUCT_DEF, n->str_val))
			t = KUKU_STRUCT;
		else
			error(s, n->line, "unknown struct '%s'", n->str_val);
		break;
	case NODE_FIELD_ACCESS:
		t = field_type(s, n->line, n->field.object, n->field.field);
		break;
	case NODE_TASK_CALL:
		t = check_call(s, n);
		if (t == KUKU_NOTHING) {
			error(s, n->line, "task '%s' returns nothing",
			      n->task_call.name);
			t = T_ERROR;
		}
		break;
	case NODE_UNARY_OP:
		t = check_unary(s, n);
		break;
	case NODE_BIN_OP:
		t = check_binary(s, n);
		break;
	default:
		error(s, n->line, "not an expression");
		break;
	}

	n->ktype = t == T_ERROR ? KUKU_NOTHING : (KukuType_t)t;
	return t;
}

static void check_condition(Sema *s, AstNode *cond) {
	int t = check_expr(s, cond);
	if (t != T_ERROR && t != KUKU_BOOL)
		error(s, cond->line, "condition must be bool, got %s",
		      type_name(t));
}

/* variables declared inside a block are not visible after it */
static void check_block(Sema *s, AstNode **body, int count) {
	int mark = s->count;
	for (int i = 0; i < count; i++)
		check_stmt(s, body[i]);
	s->count = mark;
}

/* `set` declares a new variable, or assigns to a visible one of the same type */
static void check_set(Sema *s, AstNode *n) {
	const char *name = n->var_decl.name;
	const char *sn   = n->var_decl.struct_name;
	KukuType_t  want = n->var_decl.annotation;
	int         got  = check_expr(s, n->var_decl.value);

	if (want == KUKU_STRUCT) {
		if (got != T_ERROR &&
		    strcmp(n->var_decl.value->str_val, sn) != 0)
			error(s, n->line, "expected %s, got %s", sn,
			      n->var_decl.value->str_val);
	} else if (got != T_ERROR && got != (int)want) {
		error(s, n->line, "expected %s, got %s", type_name(want),
		      type_name(got));
	}

	Var *v = find_var(s, name);
	if (!v) {
		/* declared even after an error, to avoid follow-on messages */
		add_var(s, name, want, sn);
		n->declares = 1;
	} else if (v->type != want ||
	           (want == KUKU_STRUCT && strcmp(v->struct_name, sn) != 0)) {
		error(s, n->line, "'%s' is already %s", name,
		      v->type == KUKU_STRUCT ? v->struct_name
		                             : type_name(v->type));
	}
}

static void check_give_back(Sema *s, AstNode *n) {
	AstNode *value = n->give_back.expr;
	int      got   = value ? check_expr(s, value) : KUKU_NOTHING;

	if (!s->task) {
		error(s, n->line, "give_back outside of a task");
		return;
	}
	KukuType_t want = s->task->task_def.return_type;
	if (got != T_ERROR && got != (int)want)
		error(s, n->line, "task '%s' returns %s, got %s",
		      s->task->task_def.name, type_name(want), type_name(got));
}

/* does every path through this block end in give_back? */
static int always_returns(AstNode **body, int count) {
	for (int i = 0; i < count; i++) {
		AstNode *n = body[i];
		if (n->type == NODE_GIVE_BACK)
			return 1;
		if (n->type == NODE_IF &&
		    always_returns(n->if_stmt.then_body,
		                   n->if_stmt.then_count) &&
		    always_returns(n->if_stmt.else_body,
		                   n->if_stmt.else_count))
			return 1;
	}
	return 0;
}

static void check_stmt(Sema *s, AstNode *n) {
	switch (n->type) {
	case NODE_VAR_DECL:
		check_set(s, n);
		break;
	case NODE_ASSIGN: {
		int want = field_type(s, n->line, n->field.object,
		                      n->field.field);
		int got  = check_expr(s, n->field.value);
		if (want == T_ERROR)
			break;
		if ((int)n->field.annotation != want)
			error(s, n->line, "field '%s' is %s, not %s",
			      n->field.field, type_name(want),
			      type_name(n->field.annotation));
		else if (got != T_ERROR && got != want)
			error(s, n->line, "expected %s, got %s",
			      type_name(want), type_name(got));
		break;
	}
	case NODE_PRINT: {
		int t = check_expr(s, n->print.expr);
		if (t == KUKU_STRUCT)
			error(s, n->line, "cannot print a struct");
		break;
	}
	case NODE_INPUT: {
		Var *v = find_var(s, n->input.target);
		if (!v) {
			add_var(s, n->input.target, n->input.annotation, NULL);
			n->declares = 1;
		} else if (v->type != n->input.annotation) {
			error(s, n->line, "'%s' is %s, not %s",
			      n->input.target, type_name(v->type),
			      type_name(n->input.annotation));
		}
		break;
	}
	case NODE_IF:
		check_condition(s, n->if_stmt.condition);
		check_block(s, n->if_stmt.then_body, n->if_stmt.then_count);
		check_block(s, n->if_stmt.else_body, n->if_stmt.else_count);
		break;
	case NODE_LOOP:
		check_condition(s, n->loop.condition);
		check_block(s, n->loop.body, n->loop.body_count);
		break;
	case NODE_TASK_CALL:
		check_call(s, n);
		break;
	case NODE_GIVE_BACK:
		check_give_back(s, n);
		break;
	case NODE_STRUCT_DEF:
	case NODE_TASK_DEF:
		/* top-level ones are handled by sema_check */
		error(s, n->line, "define is only allowed at the top level");
		break;
	default:
		error(s, n->line, "not a statement");
		break;
	}
}

static void check_unique(Sema *s, int line, char **names, int count) {
	for (int i = 1; i < count; i++)
		for (int j = 0; j < i; j++)
			if (strcmp(names[i], names[j]) == 0)
				error(s, line, "duplicate name '%s'", names[i]);
}

/* a task sees only its parameters and its own variables */
static void check_task(Sema *s, AstNode *n) {
	int outer = s->count;
	Var *saved = NULL;

	/* hide top-level variables while inside the task */
	if (outer) {
		saved = malloc(outer * sizeof(Var));
		if (!saved) {
			perror("kukuc");
			exit(1);
		}
		memcpy(saved, s->vars, outer * sizeof(Var));
	}
	s->count = 0;
	s->task  = n;

	check_unique(s, n->line, n->task_def.param_names,
	             n->task_def.param_count);
	for (int i = 0; i < n->task_def.param_count; i++)
		add_var(s, n->task_def.param_names[i],
		        n->task_def.param_types[i], NULL);
	for (int i = 0; i < n->task_def.body_count; i++)
		check_stmt(s, n->task_def.body[i]);

	if (n->task_def.return_type != KUKU_NOTHING &&
	    !always_returns(n->task_def.body, n->task_def.body_count))
		error(s, n->line, "task '%s' can end without give_back",
		      n->task_def.name);

	if (outer)
		memcpy(s->vars, saved, outer * sizeof(Var));
	free(saved);
	s->count = outer;
	s->task  = NULL;
}

int sema_check(AstNode *program) {
	Sema s    = {0};
	s.program = program;

	for (int i = 0; i < program->task_def.body_count; i++) {
		AstNode *n = program->task_def.body[i];
		if (n->type == NODE_STRUCT_DEF) {
			if (find_def(&s, NODE_STRUCT_DEF, n->struct_def.name) !=
			    n)
				error(&s, n->line, "struct '%s' defined twice",
				      n->struct_def.name);
			check_unique(&s, n->line, n->struct_def.field_names,
			             n->struct_def.field_count);
		} else if (n->type == NODE_TASK_DEF) {
			if (builtin_named(n->task_def.name))
				error(&s, n->line,
				      "'%s' is a built-in task and cannot be "
				      "redefined",
				      n->task_def.name);
			else if (find_def(&s, NODE_TASK_DEF,
			                  n->task_def.name) != n)
				error(&s, n->line, "task '%s' defined twice",
				      n->task_def.name);
			check_task(&s, n);
		} else {
			check_stmt(&s, n);
		}
	}

	free(s.vars);
	return s.errors;
}
