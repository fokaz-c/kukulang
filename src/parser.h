#ifndef PARSER_H
#define PARSER_H

#include "ast.h"
#include "lexer.h"

typedef struct {
	Lexer lex;
	Token current;
	Token peek;

	/* error recovery */
	int      errors;       /* syntax errors reported so far */
	int      panic;        /* quiet until the next safe place */
	int      eof_reported; /* say no more about running out of input */
	Token_t  prev_type;    /* the last token consumed */
	uint64_t prev_line;
	int      depth;       /* recursion, see MAX_NESTING */
	int      block_depth; /* bodies being parsed */
	int      then_depth;  /* of those, how many may end in otherwise */
} Parser;

Parser parser_init(const char *src);
void   parser_free(Parser *p);

/*
 * Reports every syntax error on stderr. Returns NULL if there was any, and
 * p->errors says how many.
 */
AstNode *parse_program(Parser *p);

/* free a node and everything it owns; NULL is allowed */
void ast_free(AstNode *n);

#endif
