#define _POSIX_C_SOURCE 200809L
#include "parser.h"
#include "lexer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* forward declarations */
static void       advance(Parser *p);
static void       expect(Parser *p, Token_t type);
static AstNode   *parse_statement(Parser *p);
static AstNode   *parse_expr(Parser *p);
static AstNode   *parse_var_decl(Parser *p);
static AstNode   *parse_print(Parser *p);
static AstNode   *parse_input(Parser *p);
static AstNode   *parse_if(Parser *p);
static AstNode   *parse_loop(Parser *p);
static AstNode   *parse_define(Parser *p);
static AstNode   *parse_task_call(Parser *p);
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
		fprintf(stderr, "line %lu: expected token %d got %d\n",
		        p->current.line, type, p->current.type);
		exit(1);
	}
	advance(p);
}



static AstNode *ast_new(NodeType_t type, int line) {
	AstNode *n = calloc(1, sizeof(AstNode));
	n->type    = type;
	n->line    = line;
	return n;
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
		fprintf(stderr, "line %lu: expected type\n", p->current.line);
		exit(1);
	}
	advance(p);
	return t;
}



/*
 * parse_expr — literal, ident, field access, task call, binary op
 */
static AstNode *parse_expr(Parser *p) {
	AstNode *left = NULL;
	int      line = (int)p->current.line;

	switch (p->current.type) {
	case TOK_INT_LIT: {
		left          = ast_new(NODE_INT_LIT, line);
		left->int_val = strtoll(p->current.val, NULL, 10);
		advance(p);
		break;
	}
	case TOK_FLOAT_LIT: {
		left            = ast_new(NODE_FLOAT_LIT, line);
		left->float_val = strtod(p->current.val, NULL);
		;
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
		node->bin_op.right = parse_expr(p);
		return node;
	}
	case TOK_IDENT: {
		/* field access: ident 's field */
		if (p->peek.type == TOK_APOSTROPHE_S) {
			left               = ast_new(NODE_FIELD_ACCESS, line);
			left->field.object = strdup(p->current.val);
			advance(p); /* consume ident */
			advance(p); /* consume 's   */
			left->field.field = strdup(p->current.val);
			left->field.value = NULL;
			advance(p); /* consume field name */
		} else {
			left          = ast_new(NODE_IDENT, line);
			left->str_val = strdup(p->current.val);
			advance(p);
		}
		break;
	}
	default:
		fprintf(stderr, "line %lu: unexpected token in expression\n",
		        p->current.line);
		exit(1);
	}

	/* binary operator */
	switch (p->current.type) {
	case TOK_PLUS:
	case TOK_MINUS:
	case TOK_TIMES:
	case TOK_DIVIDED_BY:
	case TOK_IS:
	case TOK_IS_NOT:
	case TOK_IS_GREATER_THAN:
	case TOK_IS_LESS_THAN:
	case TOK_AND:
	case TOK_OR: {
		AstNode *node     = ast_new(NODE_BIN_OP, line);
		node->bin_op.op   = strdup(op_str(p->current.type));
		node->bin_op.left = left;
		advance(p);
		node->bin_op.right = parse_expr(p);
		return node;
	}
	default:
		break;
	}

	return left;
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
		node->field.object = strdup(p->current.val);
		advance(p); /* consume ident */
		advance(p); /* consume 's   */
		node->field.field = strdup(p->current.val);
		advance(p); /* consume field */
		expect(p, TOK_TO);
		node->field.value = parse_expr(p);
		expect(p, TOK_AS);
		parse_type(p); /* consume annotation */
		return node;
	}

	AstNode *node       = ast_new(NODE_VAR_DECL, line);
	node->var_decl.name = strdup(p->current.val);
	advance(p); /* consume ident */
	expect(p, TOK_TO);
	node->var_decl.value = parse_expr(p);
	expect(p, TOK_AS);
	node->var_decl.annotation = parse_type(p);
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
	node->input.target = strdup(p->current.val);
	advance(p); /* consume ident */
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



/* parse_if — if expr then body [otherwise body] end */
static AstNode *parse_if(Parser *p) {
	int line = (int)p->current.line;
	advance(p); /* consume if */
	AstNode *node           = ast_new(NODE_IF, line);
	node->if_stmt.condition = parse_expr(p);
	expect(p, TOK_THEN);
	node->if_stmt.then_body = parse_body(p, &node->if_stmt.then_count);
	if (p->current.type == TOK_OTHERWISE) {
		advance(p);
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
		node->struct_def.name = strdup(p->current.val);
		advance(p);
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
			node->struct_def.field_names[i] =
			        strdup(p->current.val);
			advance(p); /* consume field name */
			expect(p, TOK_LPAREN);
			node->struct_def.field_types[i] = parse_type(p);
			expect(p, TOK_RPAREN);
		} while (p->current.type == TOK_COMMA && (advance(p), 1));

		return node;
	}

	/* task definition */
	expect(p, TOK_TASK);
	AstNode *node       = ast_new(NODE_TASK_DEF, line);
	node->task_def.name = strdup(p->current.val);
	advance(p); /* consume task name */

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
			node->task_def.param_names[i] = strdup(p->current.val);
			advance(p); /* consume param name */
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



/* parse_task_call — called after run is consumed, name [with args] */
static AstNode *parse_task_call(Parser *p) {
	int      line        = (int)p->current.line;
	AstNode *node        = ast_new(NODE_TASK_CALL, line);
	node->task_call.name = strdup(p->current.val);
	advance(p); /* consume task name */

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
			        parse_expr(p);
		} while (p->current.type == TOK_COMMA && (advance(p), 1));
	}
	return node;
}



/* parse_give_back — give_back [expr] */
static AstNode *parse_give_back(Parser *p) {
	int line = (int)p->current.line;
	advance(p); /* consume give_back */
	AstNode *node = ast_new(NODE_GIVE_BACK, line);
	if (p->current.type != TOK_END && p->current.type != TOK_EOF)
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
		fprintf(stderr, "line %lu: unexpected token %d\n",
		        p->current.line, p->current.type);
		exit(1);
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
