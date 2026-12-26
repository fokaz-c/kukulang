#ifndef LEXER_H
#define LEXER_H

#include <stdint.h>

typedef enum {
	/* literals */
	TOK_INT_LIT,
	TOK_FLOAT_LIT,
	TOK_TEXT_LIT,
	TOK_CHAR_LIT,
	TOK_BOOL_LIT,

	/* identifier */
	TOK_IDENT,

	/* variable declaration */
	TOK_SET,
	TOK_TO,
	TOK_AS,

	/* types */
	TOK_TYPE_INT,
	TOK_TYPE_FLOAT,
	TOK_TYPE_TEXT,
	TOK_TYPE_BOOL,
	TOK_TYPE_CHAR,

	/* i/o */
	TOK_PRINT,
	TOK_INPUT,
	TOK_WITH,
	TOK_INTO,

	/* structs */
	TOK_DEFINE,
	TOK_NEW,

	/* tasks */
	TOK_TASK,
	TOK_RETURNING,
	TOK_NOTHING,
	TOK_RUN,
	TOK_GIVE_BACK,

	/* control flow */
	TOK_IF,
	TOK_THEN,
	TOK_OTHERWISE,
	TOK_END,
	TOK_AS_LONG_AS,
	TOK_REPEAT,

	/* arithmetic */
	TOK_PLUS,
	TOK_MINUS,
	TOK_TIMES,
	TOK_DIVIDED_BY,
	TOK_MODULO,
	TOK_NEG, /* a single - (prefix negation) */

	/* comparison */
	TOK_IS,
	TOK_IS_NOT,
	TOK_IS_GREATER_THAN,
	TOK_IS_LESS_THAN,

	/* logical */
	TOK_AND,
	TOK_OR,
	TOK_NOT,

	/* punctuation */
	TOK_COMMA,
	TOK_LPAREN,
	TOK_RPAREN,
	TOK_APOSTROPHE_S, /* 's */

	TOK_EOF,
	TOK_UNKNOWN
} Token_t;

/*
 * @val is heap-allocated, free with token_free()
 *      (for TOK_UNKNOWN it holds the offending character)
 * @line is 1-indexed
 */
typedef struct {
	Token_t  type;
	char    *val;
	uint64_t line;
} Token;

/*
 * @source is not owned by the lexer
 * @pos and @line are advanced by lexer_next()
 */
typedef struct {
	const char *source;
	uint64_t    pos;
	uint64_t    line;
} Lexer;

Lexer lexer_init(const char *src);
Token lexer_next(Lexer *l);
void  token_free(Token *t);

#endif
