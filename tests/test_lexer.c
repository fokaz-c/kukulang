#include "lexer.h"
#include "test.h"
#include <stdlib.h>

/* assert the token stream for src matches types[], then EOF */
static void expect_tokens(const char *src, const Token_t *types, int n) {
	Lexer l = lexer_init(src);
	for (int i = 0; i < n; i++) {
		Token t = lexer_next(&l);
		CHECK(t.type == types[i]);
		token_free(&t);
	}
	Token eof = lexer_next(&l);
	CHECK(eof.type == TOK_EOF);
	token_free(&eof);
}

static void test_var_decl(void) {
	Token_t e[] = {TOK_SET, TOK_IDENT, TOK_TO, TOK_INT_LIT, TOK_AS,
	               TOK_TYPE_INT};
	expect_tokens("set x to 100 as int", e, 6);
}

static void test_literals(void) {
	Lexer l = lexer_init("42 3.14 \"hi\" true false");
	Token t = lexer_next(&l);
	CHECK(t.type == TOK_INT_LIT);
	CHECK_STR(t.val, "42");
	token_free(&t);
	t = lexer_next(&l);
	CHECK(t.type == TOK_FLOAT_LIT);
	CHECK_STR(t.val, "3.14");
	token_free(&t);
	t = lexer_next(&l);
	CHECK(t.type == TOK_TEXT_LIT);
	CHECK_STR(t.val, "hi");
	token_free(&t);
	t = lexer_next(&l);
	CHECK(t.type == TOK_BOOL_LIT);
	token_free(&t);
	t = lexer_next(&l);
	CHECK(t.type == TOK_BOOL_LIT);
	token_free(&t);
}

static void test_operators(void) {
	Token_t e[] = {TOK_PLUS,
	               TOK_MINUS,
	               TOK_TIMES,
	               TOK_DIVIDED_BY,
	               TOK_IS,
	               TOK_IS_NOT,
	               TOK_IS_GREATER_THAN,
	               TOK_IS_LESS_THAN,
	               TOK_AND,
	               TOK_OR,
	               TOK_NOT};
	expect_tokens("plus minus times divided_by is is_not is_greater_than "
	              "is_less_than and or not",
	              e, 11);
}

static void test_keywords(void) {
	Token_t e[] = {TOK_IF,        TOK_THEN,    TOK_OTHERWISE, TOK_END,
	               TOK_AS_LONG_AS, TOK_REPEAT, TOK_DEFINE,    TOK_TASK,
	               TOK_RETURNING, TOK_RUN,     TOK_GIVE_BACK, TOK_PRINT,
	               TOK_INPUT,     TOK_INTO,    TOK_WITH};
	expect_tokens("if then otherwise end as_long_as repeat define Task "
	              "returning run give_back print input into with",
	              e, 15);
}

static void test_ident_not_keyword(void) {
	Lexer l = lexer_init("setx iffy");
	Token t = lexer_next(&l);
	CHECK(t.type == TOK_IDENT);
	CHECK_STR(t.val, "setx");
	token_free(&t);
	t = lexer_next(&l);
	CHECK(t.type == TOK_IDENT);
	token_free(&t);
}

static void test_line_numbers(void) {
	Lexer l = lexer_init("set\n\nx");
	Token a = lexer_next(&l);
	Token b = lexer_next(&l);
	CHECK(a.line == 1);
	CHECK(b.line == 3);
	token_free(&a);
	token_free(&b);
}

static void test_empty(void) {
	expect_tokens("", NULL, 0);
}

static void test_char_s_and_possessive(void) {
	Lexer l = lexer_init("'s' user's name 'a' ''' x's 's'");
	Token_t e[] = {TOK_CHAR_LIT, TOK_IDENT,        TOK_APOSTROPHE_S,
	               TOK_IDENT,    TOK_CHAR_LIT,     TOK_CHAR_LIT,
	               TOK_IDENT,    TOK_APOSTROPHE_S, TOK_CHAR_LIT};
	const char *vals[] = {"s",  "user", NULL, "name", "a",
	                      "\'", "x",    NULL, "s"};
	for (int i = 0; i < 9; i++) {
		Token t = lexer_next(&l);
		CHECK(t.type == e[i]);
		if (vals[i])
			CHECK_STR(t.val, vals[i]);
		token_free(&t);
	}
}

static void test_modulo_and_negation(void) {
	Token_t e[] = {TOK_IDENT, TOK_MODULO,  TOK_NEG,   TOK_INT_LIT,
	               TOK_NEG,   TOK_LPAREN,  TOK_IDENT, TOK_RPAREN,
	               TOK_IDENT, TOK_MINUS,   TOK_NEG,   TOK_NEG,
	               TOK_IDENT};
	expect_tokens("a modulo -1 -(b) c minus - -d -- - e", e, 13);
}

static void test_lines_inside_literals(void) {
	Lexer l = lexer_init("\"a\nb\" x");
	Token a = lexer_next(&l);
	Token b = lexer_next(&l);
	CHECK(a.line == 1);
	CHECK(b.line == 2);
	token_free(&a);
	token_free(&b);
}

static void test_cr_line_endings(void) {
	Lexer l = lexer_init("a\rb\r\nc -- note\rd");
	for (uint64_t line = 1; line <= 4; line++) {
		Token t = lexer_next(&l);
		CHECK(t.type == TOK_IDENT);
		CHECK(t.line == line);
		token_free(&t);
	}
}

/* enough consecutive comments to overflow the stack if skipping recurses */
static void test_many_comments(void) {
	size_t n   = 2000000;
	char  *src = malloc(n * 3 + 1);
	for (size_t i = 0; i < n; i++)
		memcpy(src + i * 3, "--\n", 3);
	src[n * 3] = '\0';
	Lexer l = lexer_init(src);
	Token t = lexer_next(&l);
	CHECK(t.type == TOK_EOF);
	CHECK(t.line == n + 1);
	token_free(&t);
	free(src);
}

static void test_cr_inside_literals(void) {
	Lexer l = lexer_init("\"a\rb\r\nc\" '\r' x");
	Token a = lexer_next(&l);
	Token b = lexer_next(&l);
	Token c = lexer_next(&l);
	CHECK(b.line == 3);
	CHECK(c.line == 4);
	token_free(&a);
	token_free(&b);
	token_free(&c);
}

/* the first token of src has this type and value, on this line */
static void expect_first(const char *src, Token_t type, const char *val,
                         uint64_t line) {
	Lexer l = lexer_init(src);
	Token t = lexer_next(&l);
	CHECK(t.type == type);
	CHECK_STR(t.val, val);
	CHECK(t.line == line);
	token_free(&t);
}

static void test_escapes(void) {
	expect_first("\"a\\nb\\tc\"", TOK_TEXT_LIT, "a\nb\tc", 1);
	expect_first("\"\\\\ \\\" \\'\"", TOK_TEXT_LIT, "\\ \" '", 1);
	expect_first("\"\\\\n\"", TOK_TEXT_LIT, "\\n", 1);
	expect_first("'\\n'", TOK_CHAR_LIT, "\n", 1);
	expect_first("'\\t'", TOK_CHAR_LIT, "\t", 1);
	expect_first("'\\\\'", TOK_CHAR_LIT, "\\", 1);
	expect_first("'\\\"'", TOK_CHAR_LIT, "\"", 1);
	expect_first("'\\''", TOK_CHAR_LIT, "'", 1);

	/* TOK_UNKNOWN holds the bad escape, on the line it is written */
	expect_first("\"a\\qb\"", TOK_UNKNOWN, "\\q", 1);
	expect_first("\"a\nb\\x\"", TOK_UNKNOWN, "\\x", 2);
	expect_first("'\\0'", TOK_UNKNOWN, "\\0", 1);

	expect_first("\"abc\\\"", TOK_UNKNOWN, "\"", 1); /* unterminated */
	expect_first("\"abc\\", TOK_UNKNOWN, "\"", 1);
	expect_first("'\\'", TOK_UNKNOWN, "'", 1);
	expect_first("'\\n", TOK_UNKNOWN, "'", 1);
}

int main(void) {
	test_escapes();
	test_cr_inside_literals();
	test_cr_line_endings();
	test_many_comments();
	test_char_s_and_possessive();
	test_modulo_and_negation();
	test_lines_inside_literals();
	test_var_decl();
	test_literals();
	test_operators();
	test_keywords();
	test_ident_not_keyword();
	test_line_numbers();
	test_empty();
	TEST_DONE();
}
