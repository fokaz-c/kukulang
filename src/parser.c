#define _POSIX_C_SOURCE 200809L
#include "parser.h"
#include "lexer.h"
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* forward declarations */
static void       advance(Parser *p);
static void       expect(Parser *p, Token_t type);
static AstNode   *parse_statement(Parser *p);
static AstNode   *parse_expr(Parser *p);
static AstNode   *parse_binary(Parser *p, int min_prec);
static AstNode   *parse_primary(Parser *p);
static char      *expect_name(Parser *p);
static AstNode   *parse_var_decl(Parser *p);
static AstNode   *parse_print(Parser *p);
static AstNode   *parse_input(Parser *p);
static AstNode   *parse_if(Parser *p);
static AstNode   *parse_loop(Parser *p);
static AstNode   *parse_define(Parser *p);
static AstNode   *parse_task_call(Parser *p);
static AstNode   *parse_argument(Parser *p);
static AstNode   *parse_give_back(Parser *p);
static KukuType_t parse_type(Parser *p);
static AstNode  **parse_body(Parser *p, int *count);

static const char *op_str(Token_t t) {
	switch (t) {
	case TOK_PLUS:
		return "plus";
	case TOK_MINUS:
		return "minus";
	case TOK_TIMES:
		return "times";
	case TOK_DIVIDED_BY:
		return "divided_by";
	case TOK_MODULO:
		return "modulo";
	case TOK_IS:
		return "is";
	case TOK_IS_NOT:
		return "is_not";
	case TOK_IS_GREATER_THAN:
		return "is_greater_than";
	case TOK_IS_LESS_THAN:
		return "is_less_than";
	case TOK_AND:
		return "and";
	case TOK_OR:
		return "or";
	default:
		return "unknown";
	}
}

/* how a token is spelled in the source, for error messages */
static const char *token_spelling(Token_t t) {
	switch (t) {
	case TOK_SET:
		return "set";
	case TOK_TO:
		return "to";
	case TOK_AS:
		return "as";
	case TOK_TYPE_INT:
		return "int";
	case TOK_TYPE_FLOAT:
		return "float";
	case TOK_TYPE_TEXT:
		return "text";
	case TOK_TYPE_BOOL:
		return "bool";
	case TOK_TYPE_CHAR:
		return "char";
	case TOK_PRINT:
		return "print";
	case TOK_INPUT:
		return "input";
	case TOK_WITH:
		return "with";
	case TOK_INTO:
		return "into";
	case TOK_DEFINE:
		return "define";
	case TOK_NEW:
		return "new";
	case TOK_TASK:
		return "Task";
	case TOK_RETURNING:
		return "returning";
	case TOK_NOTHING:
		return "nothing";
	case TOK_RUN:
		return "run";
	case TOK_GIVE_BACK:
		return "give_back";
	case TOK_IF:
		return "if";
	case TOK_THEN:
		return "then";
	case TOK_OTHERWISE:
		return "otherwise";
	case TOK_END:
		return "end";
	case TOK_AS_LONG_AS:
		return "as_long_as";
	case TOK_REPEAT:
		return "repeat";
	case TOK_NOT:
		return "not";
	case TOK_NEG:
		return "-";
	case TOK_COMMA:
		return ",";
	case TOK_LPAREN:
		return "(";
	case TOK_RPAREN:
		return ")";
	case TOK_APOSTROPHE_S:
		return "'s";
	default:
		return op_str(t);
	}
}

/* report "expected <what>, got <current token>" and exit */
static _Noreturn void syntax_error(Parser *p, const char *what) {
	const Token *t = &p->current;
	fprintf(stderr, "line %lu: expected %s, got ", t->line, what);
	switch (t->type) {
	case TOK_EOF:
		fprintf(stderr, "end of file\n");
		break;
	case TOK_IDENT:
		fprintf(stderr, "name '%s'\n", t->val);
		break;
	case TOK_INT_LIT:
	case TOK_FLOAT_LIT:
		fprintf(stderr, "number '%s'\n", t->val);
		break;
	case TOK_BOOL_LIT:
		fprintf(stderr, "'%s'\n", t->val);
		break;
	case TOK_TEXT_LIT:
		fprintf(stderr, "a text literal\n");
		break;
	case TOK_CHAR_LIT:
		fprintf(stderr, "a char literal\n");
		break;
	case TOK_UNKNOWN:
		if (t->val[0] == '"')
			fprintf(stderr, "an unterminated text literal\n");
		else if (t->val[0] == '\'')
			fprintf(stderr, "a malformed char literal\n");
		else if (isprint((unsigned char)t->val[0]))
			fprintf(stderr, "unrecognized character '%c'\n",
			        t->val[0]);
		else
			fprintf(stderr, "unrecognized byte 0x%02x\n",
			        (unsigned char)t->val[0]);
		break;
	default:
		fprintf(stderr, "'%s'\n", token_spelling(t->type));
		break;
	}
	exit(1);
}

Parser parser_init(const char *src) {
	Parser p;
	p.lex     = lexer_init(src);
	p.current = lexer_next(&p.lex);
	p.peek    = lexer_next(&p.lex);
	return p;
}

void parser_free(Parser *p) {
	token_free(&p->current);
	token_free(&p->peek);
}

static void advance(Parser *p) {
	token_free(&p->current);
	p->current = p->peek;
	p->peek    = lexer_next(&p->lex);
}

static void expect(Parser *p, Token_t type) {
	if (p->current.type != type) {
		char what[32];
		snprintf(what, sizeof(what), "'%s'", token_spelling(type));
		syntax_error(p, what);
	}
	advance(p);
}

/* consume an identifier and return a copy of it; anything else is an error */
static char *expect_name(Parser *p) {
	if (p->current.type != TOK_IDENT) {
		syntax_error(p, "a name");
	}
	char *name = strdup(p->current.val);
	advance(p);
	return name;
}

/* higher binds tighter; 0 means not a binary operator */
static int precedence(Token_t t) {
	switch (t) {
	case TOK_OR:
		return 1;
	case TOK_AND:
		return 2;
	/* 3 is `not` */
	case TOK_IS:
	case TOK_IS_NOT:
	case TOK_IS_GREATER_THAN:
	case TOK_IS_LESS_THAN:
		return 4;
	case TOK_PLUS:
	case TOK_MINUS:
		return 5;
	case TOK_TIMES:
	case TOK_DIVIDED_BY:
	case TOK_MODULO:
		return 6;
	default:
		return 0;
	}
}

static AstNode *ast_new(NodeType_t type, int line) {
	AstNode *n = calloc(1, sizeof(AstNode));
	n->type    = type;
	n->line    = line;
	return n;
}

static void free_nodes(AstNode **nodes, int count) {
	for (int i = 0; i < count; i++)
		ast_free(nodes[i]);
	free(nodes);
}

static void free_names(char **names, int count) {
	for (int i = 0; i < count; i++)
		free(names[i]);
	free(names);
}

void ast_free(AstNode *n) {
	if (!n)
		return;

	switch (n->type) {
	case NODE_PROGRAM: /* children live in task_def.body */
		free_nodes(n->task_def.body, n->task_def.body_count);
		break;
	case NODE_VAR_DECL:
		free(n->var_decl.name);
		free(n->var_decl.struct_name);
		ast_free(n->var_decl.value);
		break;
	case NODE_PRINT:
		ast_free(n->print.expr);
		break;
	case NODE_INPUT:
		free(n->input.target);
		break;
	case NODE_IF:
		ast_free(n->if_stmt.condition);
		free_nodes(n->if_stmt.then_body, n->if_stmt.then_count);
		free_nodes(n->if_stmt.else_body, n->if_stmt.else_count);
		break;
	case NODE_LOOP:
		ast_free(n->loop.condition);
		free_nodes(n->loop.body, n->loop.body_count);
		break;
	case NODE_STRUCT_DEF:
		free(n->struct_def.name);
		free_names(n->struct_def.field_names,
		           n->struct_def.field_count);
		free(n->struct_def.field_types);
		break;
	case NODE_TASK_DEF:
		free(n->task_def.name);
		free_names(n->task_def.param_names, n->task_def.param_count);
		free(n->task_def.param_types);
		free_nodes(n->task_def.body, n->task_def.body_count);
		break;
	case NODE_TASK_CALL:
		free(n->task_call.name);
		free_nodes(n->task_call.args, n->task_call.arg_count);
		break;
	case NODE_GIVE_BACK:
		ast_free(n->give_back.expr);
		break;
	case NODE_FIELD_ACCESS:
	case NODE_ASSIGN:
		free(n->field.object);
		free(n->field.field);
		ast_free(n->field.value);
		break;
	case NODE_BIN_OP:
	case NODE_UNARY_OP:
		free(n->bin_op.op);
		ast_free(n->bin_op.left);
		ast_free(n->bin_op.right);
		break;
	case NODE_IDENT:
	case NODE_TEXT_LIT:
	case NODE_NEW:
		free(n->str_val);
		break;
	case NODE_INT_LIT:
	case NODE_FLOAT_LIT:
	case NODE_CHAR_LIT:
	case NODE_BOOL_LIT:
		break;
	}
	free(n);
}

/*
 * parse_type — consume the current type keyword and return KukuType_t
 */
static KukuType_t parse_type(Parser *p) {
	KukuType_t t;
	switch (p->current.type) {
	case TOK_TYPE_INT:
		t = KUKU_INT;
		break;
	case TOK_TYPE_FLOAT:
		t = KUKU_FLOAT;
		break;
	case TOK_TYPE_TEXT:
		t = KUKU_TEXT;
		break;
	case TOK_TYPE_BOOL:
		t = KUKU_BOOL;
		break;
	case TOK_TYPE_CHAR:
		t = KUKU_CHAR;
		break;
	default:
		syntax_error(p, "a type");
	}
	advance(p);
	return t;
}

/*
 * parse_primary — literal, ident, field access, task call, new, not,
 *                 negation, parenthesized expression
 */
static AstNode *parse_primary(Parser *p) {
	AstNode *left = NULL;
	int      line = (int)p->current.line;

	switch (p->current.type) {
	case TOK_INT_LIT: {
		left          = ast_new(NODE_INT_LIT, line);
		errno         = 0;
		left->int_val = strtoll(p->current.val, NULL, 10);
		if (errno == ERANGE) {
			fprintf(stderr,
			        "line %lu: integer literal '%s' is out of "
			        "range\n",
			        p->current.line, p->current.val);
			exit(1);
		}
		advance(p);
		break;
	}
	case TOK_FLOAT_LIT: {
		left            = ast_new(NODE_FLOAT_LIT, line);
		left->float_val = strtod(p->current.val, NULL);
		if (!isfinite(left->float_val)) {
			fprintf(stderr,
			        "line %lu: float literal is out of range\n",
			        p->current.line);
			exit(1);
		}
		advance(p);
		break;
	}
	case TOK_TEXT_LIT: {
		left          = ast_new(NODE_TEXT_LIT, line);
		left->str_val = strdup(p->current.val);
		advance(p);
		break;
	}
	case TOK_CHAR_LIT: {
		left           = ast_new(NODE_CHAR_LIT, line);
		left->char_val = p->current.val[0];
		advance(p);
		break;
	}
	case TOK_BOOL_LIT: {
		left           = ast_new(NODE_BOOL_LIT, line);
		left->bool_val = strcmp(p->current.val, "true") == 0 ? 1 : 0;
		advance(p);
		break;
	}
	case TOK_RUN: {
		advance(p); /* consume run */
		left = parse_task_call(p);
		break;
	}
	case TOK_NOT: {
		advance(p);
		AstNode *node      = ast_new(NODE_UNARY_OP, line);
		node->bin_op.op    = strdup("not");
		node->bin_op.left  = NULL;
		node->bin_op.right = parse_binary(p, 4);
		return node;
	}
	case TOK_NEG: {
		advance(p);
		/* this magnitude only fits in an int once it is negative */
		if (p->current.type == TOK_INT_LIT &&
		    strcmp(p->current.val, "9223372036854775808") == 0) {
			left          = ast_new(NODE_INT_LIT, line);
			left->int_val = LLONG_MIN;
			advance(p);
			return left;
		}
		/* `not` would swallow operators that - binds tighter than */
		if (p->current.type == TOK_NOT)
			syntax_error(p, "a value after '-'");
		AstNode *node      = ast_new(NODE_UNARY_OP, line);
		node->bin_op.op    = strdup("neg");
		node->bin_op.left  = NULL;
		node->bin_op.right = parse_primary(p);
		return node;
	}
	case TOK_LPAREN: {
		advance(p);
		left = parse_expr(p);
		expect(p, TOK_RPAREN);
		break;
	}
	case TOK_NEW: {
		advance(p); /* consume new */
		left          = ast_new(NODE_NEW, line);
		left->str_val = expect_name(p);
		break;
	}
	case TOK_IDENT: {
		/* field access: ident 's field */
		if (p->peek.type == TOK_APOSTROPHE_S) {
			left               = ast_new(NODE_FIELD_ACCESS, line);
			left->field.object = expect_name(p);
			advance(p); /* consume 's */
			left->field.field = expect_name(p);
			left->field.value = NULL;
		} else {
			left          = ast_new(NODE_IDENT, line);
			left->str_val = strdup(p->current.val);
			advance(p);
		}
		break;
	}
	default:
		syntax_error(p, "an expression");
	}

	return left;
}

/* parse_binary — left-associative operators of at least min_prec */
static AstNode *parse_binary(Parser *p, int min_prec) {
	AstNode *left = parse_primary(p);
	int      prec;

	while ((prec = precedence(p->current.type)) >= min_prec) {
		AstNode *node     = ast_new(NODE_BIN_OP, left->line);
		node->bin_op.op   = strdup(op_str(p->current.type));
		node->bin_op.left = left;
		advance(p);
		node->bin_op.right = parse_binary(p, prec + 1);
		left               = node;
	}
	return left;
}

static AstNode *parse_expr(Parser *p) {
	return parse_binary(p, 1);
}

/*
 * parse_var_decl — set x to expr as type
 *                  set x's field to expr as type
 */
static AstNode *parse_var_decl(Parser *p) {
	int line = (int)p->current.line;
	advance(p); /* consume set */

	/* field assign: set ident 's field to expr as type */
	if (p->peek.type == TOK_APOSTROPHE_S) {
		AstNode *node      = ast_new(NODE_ASSIGN, line);
		node->field.object = expect_name(p);
		advance(p); /* consume 's */
		node->field.field = expect_name(p);
		expect(p, TOK_TO);
		node->field.value = parse_expr(p);
		expect(p, TOK_AS);
		node->field.annotation = parse_type(p);
		return node;
	}

	AstNode *node       = ast_new(NODE_VAR_DECL, line);
	node->var_decl.name = expect_name(p);
	expect(p, TOK_TO);
	node->var_decl.value = parse_expr(p);
	expect(p, TOK_AS);
	if (node->var_decl.value->type == NODE_NEW) {
		node->var_decl.annotation  = KUKU_STRUCT;
		node->var_decl.struct_name = expect_name(p);
	} else {
		node->var_decl.annotation = parse_type(p);
	}
	return node;
}

/* parse_print — print with expr */
static AstNode *parse_print(Parser *p) {
	int line = (int)p->current.line;
	advance(p); /* consume print */
	expect(p, TOK_WITH);
	AstNode *node    = ast_new(NODE_PRINT, line);
	node->print.expr = parse_expr(p);
	return node;
}

/* parse_input — input into ident as type */
static AstNode *parse_input(Parser *p) {
	int line = (int)p->current.line;
	advance(p); /* consume input */
	expect(p, TOK_INTO);
	AstNode *node      = ast_new(NODE_INPUT, line);
	node->input.target = expect_name(p);
	expect(p, TOK_AS);
	node->input.annotation = parse_type(p);
	return node;
}

/*
 * parse_body — parse statements until end/otherwise/eof
 * caller passes a pointer to int to receive the count
 */
static AstNode **parse_body(Parser *p, int *count) {
	int cap        = 8;
	*count         = 0;
	AstNode **body = malloc(cap * sizeof(AstNode *));

	while (p->current.type != TOK_END && p->current.type != TOK_OTHERWISE &&
	       p->current.type != TOK_EOF) {
		if (*count >= cap) {
			cap *= 2;
			body = realloc(body, cap * sizeof(AstNode *));
		}
		body[(*count)++] = parse_statement(p);
	}
	return body;
}

/*
 * parse_if — if expr then body [otherwise body] end
 *
 * `otherwise if` on one line chains: the nested if is the whole else body
 * and its `end` closes the chain.
 */
static AstNode *parse_if(Parser *p) {
	int line = (int)p->current.line;
	advance(p); /* consume if */
	AstNode *node           = ast_new(NODE_IF, line);
	node->if_stmt.condition = parse_expr(p);
	expect(p, TOK_THEN);
	node->if_stmt.then_body = parse_body(p, &node->if_stmt.then_count);
	if (p->current.type == TOK_OTHERWISE) {
		uint64_t otherwise_line = p->current.line;
		advance(p);
		if (p->current.type == TOK_IF &&
		    p->current.line == otherwise_line) {
			node->if_stmt.else_body  = malloc(sizeof(AstNode *));
			node->if_stmt.else_count = 1;
			node->if_stmt.else_body[0] = parse_if(p);
			return node;
		}
		node->if_stmt.else_body =
		        parse_body(p, &node->if_stmt.else_count);
	}
	expect(p, TOK_END);
	return node;
}

/* parse_loop — as_long_as expr repeat body end */
static AstNode *parse_loop(Parser *p) {
	int line = (int)p->current.line;
	advance(p); /* consume as_long_as */
	AstNode *node        = ast_new(NODE_LOOP, line);
	node->loop.condition = parse_expr(p);
	expect(p, TOK_REPEAT);
	node->loop.body = parse_body(p, &node->loop.body_count);
	expect(p, TOK_END);
	return node;
}

/*
 * parse_define — define Task name [with params] returning type body end
 *              — define StructName with field(type), ...
 */
static AstNode *parse_define(Parser *p) {
	int line = (int)p->current.line;
	advance(p); /* consume define */

	/* struct definition */
	if (p->current.type == TOK_IDENT) {
		AstNode *node         = ast_new(NODE_STRUCT_DEF, line);
		node->struct_def.name = expect_name(p);
		expect(p, TOK_WITH);

		int cap                      = 8;
		node->struct_def.field_count = 0;
		node->struct_def.field_names = malloc(cap * sizeof(char *));
		node->struct_def.field_types = malloc(cap * sizeof(KukuType_t));

		do {
			if (node->struct_def.field_count >= cap) {
				cap *= 2;
				node->struct_def.field_names =
				        realloc(node->struct_def.field_names,
				                cap * sizeof(char *));
				node->struct_def.field_types =
				        realloc(node->struct_def.field_types,
				                cap * sizeof(KukuType_t));
			}
			int i = node->struct_def.field_count++;
			node->struct_def.field_names[i] = expect_name(p);
			expect(p, TOK_LPAREN);
			node->struct_def.field_types[i] = parse_type(p);
			expect(p, TOK_RPAREN);
		} while (p->current.type == TOK_COMMA && (advance(p), 1));

		return node;
	}

	/* task definition */
	expect(p, TOK_TASK);
	AstNode *node       = ast_new(NODE_TASK_DEF, line);
	node->task_def.name = expect_name(p);

	int cap                    = 8;
	node->task_def.param_count = 0;
	node->task_def.param_names = malloc(cap * sizeof(char *));
	node->task_def.param_types = malloc(cap * sizeof(KukuType_t));

	if (p->current.type == TOK_WITH) {
		advance(p); /* consume with */
		do {
			if (node->task_def.param_count >= cap) {
				cap *= 2;
				node->task_def.param_names =
				        realloc(node->task_def.param_names,
				                cap * sizeof(char *));
				node->task_def.param_types =
				        realloc(node->task_def.param_types,
				                cap * sizeof(KukuType_t));
			}
			int i = node->task_def.param_count++;
			node->task_def.param_names[i] = expect_name(p);
			expect(p, TOK_LPAREN);
			node->task_def.param_types[i] = parse_type(p);
			expect(p, TOK_RPAREN);
		} while (p->current.type == TOK_COMMA && (advance(p), 1));
	}

	expect(p, TOK_RETURNING);
	if (p->current.type == TOK_NOTHING) {
		node->task_def.return_type = KUKU_NOTHING;
		advance(p);
	} else {
		node->task_def.return_type = parse_type(p);
	}

	node->task_def.body = parse_body(p, &node->task_def.body_count);
	expect(p, TOK_END);
	return node;
}

/* one value; `not` applies to one value too */
static AstNode *parse_argument(Parser *p) {
	if (p->current.type != TOK_NOT)
		return parse_primary(p);

	AstNode *node   = ast_new(NODE_UNARY_OP, (int)p->current.line);
	node->bin_op.op = strdup("not");
	advance(p);
	node->bin_op.right = parse_argument(p);
	return node;
}

/* parse_task_call — called after run is consumed, name [with args] */
static AstNode *parse_task_call(Parser *p) {
	int      line        = (int)p->current.line;
	AstNode *node        = ast_new(NODE_TASK_CALL, line);
	node->task_call.name = expect_name(p);

	int cap                   = 8;
	node->task_call.arg_count = 0;
	node->task_call.args      = malloc(cap * sizeof(AstNode *));

	if (p->current.type == TOK_WITH) {
		advance(p); /* consume with */
		do {
			if (node->task_call.arg_count >= cap) {
				cap *= 2;
				node->task_call.args =
				        realloc(node->task_call.args,
				                cap * sizeof(AstNode *));
			}
			node->task_call.args[node->task_call.arg_count++] =
			        parse_argument(p);
		} while (p->current.type == TOK_COMMA && (advance(p), 1));

		/* reject rather than guess what the operator applies to */
		if (precedence(p->current.type)) {
			fprintf(stderr,
			        "line %lu: put parentheses around the argument "
			        "or around the call\n",
			        p->current.line);
			exit(1);
		}
	}
	return node;
}

/* parse_give_back — give_back [expr], expr must start on the same line */
static AstNode *parse_give_back(Parser *p) {
	uint64_t line = p->current.line;
	advance(p); /* consume give_back */
	AstNode *node = ast_new(NODE_GIVE_BACK, (int)line);
	if (p->current.line == line && p->current.type != TOK_END &&
	    p->current.type != TOK_OTHERWISE && p->current.type != TOK_EOF)
		node->give_back.expr = parse_expr(p);
	return node;
}

static AstNode *parse_statement(Parser *p) {
	switch (p->current.type) {
	case TOK_SET:
		return parse_var_decl(p);
	case TOK_PRINT:
		return parse_print(p);
	case TOK_INPUT:
		return parse_input(p);
	case TOK_IF:
		return parse_if(p);
	case TOK_AS_LONG_AS:
		return parse_loop(p);
	case TOK_DEFINE:
		return parse_define(p);
	case TOK_RUN:
		advance(p);
		return parse_task_call(p);
	case TOK_GIVE_BACK:
		return parse_give_back(p);
	default:
		syntax_error(p, "a statement");
	}
}

AstNode *parse_program(Parser *p) {
	AstNode  *node  = ast_new(NODE_PROGRAM, 0);
	int       cap   = 16;
	int       count = 0;
	AstNode **stmts = malloc(cap * sizeof(AstNode *));

	while (p->current.type != TOK_EOF) {
		if (count >= cap) {
			cap *= 2;
			stmts = realloc(stmts, cap * sizeof(AstNode *));
		}
		stmts[count++] = parse_statement(p);
	}

	/* store program body in task_def union — reuse body/body_count fields
	 */
	node->task_def.body       = stmts;
	node->task_def.body_count = count;
	return node;
}
