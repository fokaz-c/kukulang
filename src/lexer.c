#include "lexer.h"
#include <ctype.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static void make_token(Token *t, Token_t type, char *val, uint64_t line) {
	t->type = type;
	t->val  = val;
	t->line = line;
}

Lexer lexer_init(const char *src) {
	Lexer l;
	l.source = src;
	l.line   = 1;
	l.pos    = 0;
	return l;
}

void token_free(Token *t) {
	free(t->val);
	t->val = NULL;
}

static char *read_word(Lexer *l) {
	uint64_t start = l->pos;
	while (isalnum((unsigned char)l->source[l->pos]) ||
	       l->source[l->pos] == '_')
		l->pos++;
	uint64_t len = l->pos - start;
	char    *buf = malloc(len + 1);
	memcpy(buf, l->source + start, len);
	buf[len] = '\0';
	return buf;
}

static Token_t match_keyword(const char *w) {
	if (strcmp(w, "set") == 0)
		return TOK_SET;
	if (strcmp(w, "to") == 0)
		return TOK_TO;
	if (strcmp(w, "as") == 0)
		return TOK_AS;
	if (strcmp(w, "print") == 0)
		return TOK_PRINT;
	if (strcmp(w, "input") == 0)
		return TOK_INPUT;
	if (strcmp(w, "with") == 0)
		return TOK_WITH;
	if (strcmp(w, "into") == 0)
		return TOK_INTO;
	if (strcmp(w, "define") == 0)
		return TOK_DEFINE;
	if (strcmp(w, "new") == 0)
		return TOK_NEW;
	if (strcmp(w, "Task") == 0)
		return TOK_TASK;
	if (strcmp(w, "returning") == 0)
		return TOK_RETURNING;
	if (strcmp(w, "nothing") == 0)
		return TOK_NOTHING;
	if (strcmp(w, "run") == 0)
		return TOK_RUN;
	if (strcmp(w, "give_back") == 0)
		return TOK_GIVE_BACK;
	if (strcmp(w, "if") == 0)
		return TOK_IF;
	if (strcmp(w, "then") == 0)
		return TOK_THEN;
	if (strcmp(w, "otherwise") == 0)
		return TOK_OTHERWISE;
	if (strcmp(w, "end") == 0)
		return TOK_END;
	if (strcmp(w, "as_long_as") == 0)
		return TOK_AS_LONG_AS;
	if (strcmp(w, "repeat") == 0)
		return TOK_REPEAT;
	if (strcmp(w, "plus") == 0)
		return TOK_PLUS;
	if (strcmp(w, "minus") == 0)
		return TOK_MINUS;
	if (strcmp(w, "times") == 0)
		return TOK_TIMES;
	if (strcmp(w, "divided_by") == 0)
		return TOK_DIVIDED_BY;
	if (strcmp(w, "modulo") == 0)
		return TOK_MODULO;
	if (strcmp(w, "is_not") == 0)
		return TOK_IS_NOT;
	if (strcmp(w, "is_greater_than") == 0)
		return TOK_IS_GREATER_THAN;
	if (strcmp(w, "is_less_than") == 0)
		return TOK_IS_LESS_THAN;
	if (strcmp(w, "is") == 0)
		return TOK_IS;
	if (strcmp(w, "and") == 0)
		return TOK_AND;
	if (strcmp(w, "or") == 0)
		return TOK_OR;
	if (strcmp(w, "not") == 0)
		return TOK_NOT;
	if (strcmp(w, "int") == 0)
		return TOK_TYPE_INT;
	if (strcmp(w, "float") == 0)
		return TOK_TYPE_FLOAT;
	if (strcmp(w, "text") == 0)
		return TOK_TYPE_TEXT;
	if (strcmp(w, "bool") == 0)
		return TOK_TYPE_BOOL;
	if (strcmp(w, "char") == 0)
		return TOK_TYPE_CHAR;
	if (strcmp(w, "true") == 0)
		return TOK_BOOL_LIT;
	if (strcmp(w, "false") == 0)
		return TOK_BOOL_LIT;
	return TOK_IDENT;
}

/* TOK_UNKNOWN remembers the character it choked on for error messages */
static void make_unknown(Token *t, char c, uint64_t line) {
	char *buf = malloc(2);
	buf[0]    = c;
	buf[1]    = '\0';
	make_token(t, TOK_UNKNOWN, buf, line);
}

/* LF, or a CR that is not the first half of a CRLF */
static int ends_line(const char *s) {
	return *s == '\n' || (*s == '\r' && s[1] != '\n');
}

/* skip whitespace and comments; a line ends at LF, CRLF or a lone CR */
static void skip_blank(Lexer *l) {
	for (;;) {
		char c = l->source[l->pos];
		if (c == ' ' || c == '\t') {
			l->pos++;
		} else if (ends_line(l->source + l->pos)) {
			l->line++;
			l->pos++;
		} else if (c == '\r') {
			l->pos++; /* the LF of a CRLF counts the line */
		} else if (c == '-' && l->source[l->pos + 1] == '-') {
			while (l->source[l->pos] != '\n' &&
			       l->source[l->pos] != '\r' &&
			       l->source[l->pos] != '\0')
				l->pos++;
		} else {
			return;
		}
	}
}

Token lexer_next(Lexer *l) {
	Token t;

	skip_blank(l);

	if (l->source[l->pos] == '\0') {
		make_token(&t, TOK_EOF, NULL, l->line);
		return t;
	}

	switch (l->source[l->pos]) {
	case '(':
		l->pos++;
		make_token(&t, TOK_LPAREN, NULL, l->line);
		return t;
	case ')':
		l->pos++;
		make_token(&t, TOK_RPAREN, NULL, l->line);
		return t;
	case ',':
		l->pos++;
		make_token(&t, TOK_COMMA, NULL, l->line);
		return t;
	case '-': /* "--" was already taken as a comment */
		l->pos++;
		make_token(&t, TOK_NEG, NULL, l->line);
		return t;
	}

	/* 's — possessive field access, unless it is the char literal 's' */
	if (l->source[l->pos] == '\'' && l->source[l->pos + 1] == 's' &&
	    l->source[l->pos + 2] != '\'') {
		l->pos += 2;
		make_token(&t, TOK_APOSTROPHE_S, NULL, l->line);
		return t;
	}

	/* text literal */
	if (l->source[l->pos] == '"') {
		l->pos++;
		uint64_t start = l->pos;
		uint64_t line  = l->line;
		while (l->source[l->pos] != '"' && l->source[l->pos] != '\0') {
			if (ends_line(l->source + l->pos))
				l->line++;
			l->pos++;
		}
		uint64_t len = l->pos - start;
		char    *buf = malloc(len + 1);
		memcpy(buf, l->source + start, len);
		buf[len] = '\0';
		if (l->source[l->pos] != '"') { /* unterminated */
			free(buf);
			make_unknown(&t, '"', line);
			return t;
		}
		l->pos++; /* skip closing " */
		make_token(&t, TOK_TEXT_LIT, buf, line);
		return t;
	}

	/* char literal */
	if (l->source[l->pos] == '\'') {
		l->pos++;
		if (l->source[l->pos] == '\0' || l->source[l->pos + 1] != '\'') {
			make_unknown(&t, '\'', l->line);
			return t;
		}
		uint64_t line = l->line;
		if (ends_line(l->source + l->pos))
			l->line++;
		char *buf = malloc(2);
		buf[0]    = l->source[l->pos++];
		buf[1]    = '\0';
		l->pos++; /* skip closing ' */
		make_token(&t, TOK_CHAR_LIT, buf, line);
		return t;
	}

	/* number literals */
	if (isdigit((unsigned char)l->source[l->pos])) {
		uint64_t start = l->pos;
		while (isdigit((unsigned char)l->source[l->pos]))
			l->pos++;
		int is_float = (l->source[l->pos] == '.');
		if (is_float) {
			l->pos++;
			while (isdigit((unsigned char)l->source[l->pos]))
				l->pos++;
		}
		uint64_t len = l->pos - start;
		char    *buf = malloc(len + 1);
		memcpy(buf, l->source + start, len);
		buf[len] = '\0';
		make_token(&t, is_float ? TOK_FLOAT_LIT : TOK_INT_LIT, buf,
		           l->line);
		return t;
	}

	/* keywords and identifiers */
	if (isalpha((unsigned char)l->source[l->pos]) ||
	    l->source[l->pos] == '_') {
		char   *word = read_word(l);
		Token_t type = match_keyword(word);
		if (type == TOK_IDENT || type == TOK_BOOL_LIT)
			make_token(&t, type, word, l->line);
		else {
			free(word);
			make_token(&t, type, NULL, l->line);
		}
		return t;
	}

	/* unrecognized character */
	make_unknown(&t, l->source[l->pos++], l->line);
	return t;
}
