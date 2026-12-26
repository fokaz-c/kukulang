#ifndef PARSER_H
#define PARSER_H

#include "ast.h"
#include "lexer.h"

typedef struct {
	Lexer lex;
	Token current;
	Token peek;
} Parser;

Parser parser_init(const char *src);
void   parser_free(Parser *p);

AstNode *parse_program(Parser *p);

/* free a node and everything it owns; NULL is allowed */
void ast_free(AstNode *n);

#endif
