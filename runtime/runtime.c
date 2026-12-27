#include "runtime.h"

#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(sizeof(long long) == 8, "Kuku int is 64 bits");

static void die(const char *msg) {
	fflush(stdout);
	fprintf(stderr, "kuku runtime error: %s\n", msg);
	exit(1);
}

/*
 * Every new text value is allocated here: the reference count, set to 1,
 * then room for len bytes and the NUL, which is already in place. Returns
 * the bytes; kuku_text_release() frees the block.
 */
static char *kuku_text_alloc(size_t len) {
	size_t *block = len < SIZE_MAX - sizeof(size_t)
	                        ? malloc(sizeof(size_t) + len + 1)
	                        : NULL;
	if (!block)
		die("out of memory");
	*block  = 1;
	char *s = (char *)(block + 1);
	s[len]  = '\0';
	return s;
}

/* the count in front of s; a static text's is 0 and is never written */
static size_t *text_refs(const char *s) {
	return (size_t *)(s - sizeof(size_t));
}

const char *kuku_text_retain(const char *s) {
	size_t *refs = text_refs(s);
	if (*refs)
		++*refs;
	return s;
}

void kuku_text_release(const char *s) {
	size_t *refs = text_refs(s);
	if (*refs && --*refs == 0)
		free(refs);
}

static char *text_copy(const char *s) {
	size_t len = strlen(s);
	char  *out = kuku_text_alloc(len);
	memcpy(out, s, len);
	return out;
}

/* Read one line of any length, without the newline. Caller frees. */
static char *read_line(void) {
	size_t len = 0;
	size_t cap = 64;
	char  *buf = malloc(cap);
	int    c;

	if (!buf)
		die("out of memory");

	fflush(stdout);
	while ((c = getchar()) != EOF && c != '\n') {
		if (c == '\0') {
			free(buf);
			die("input contains a NUL byte");
		}
		if (len + 1 == cap) {
			char *grown = realloc(buf, cap *= 2);
			if (!grown) {
				free(buf);
				die("out of memory");
			}
			buf = grown;
		}
		buf[len++] = (char)c;
	}

	if (ferror(stdin) || (c == EOF && len == 0)) {
		free(buf);
		die(ferror(stdin) ? "could not read input"
		                  : "unexpected end of input");
	}

	/* accept CRLF line endings */
	if (len > 0 && buf[len - 1] == '\r')
		len--;
	buf[len] = '\0';
	return buf;
}

/* what names the type and where it came from, such as "int input" */
static _Noreturn void invalid(const char *what, const char *got) {
	fflush(stdout);
	fprintf(stderr, "kuku runtime error: invalid %s: \"%s\"\n", what, got);
	exit(1);
}

static int only_space(const char *s) {
	while (isspace((unsigned char)*s))
		s++;
	return *s == '\0';
}

static long long parse_int(const char *s, const char *what) {
	char *end;

	errno       = 0;
	long long v = strtoll(s, &end, 10);
	if (end == s || !only_space(end) || errno == ERANGE)
		invalid(what, s);
	return v;
}

static double parse_float(const char *s, const char *what) {
	char *end;

	double v = strtod(s, &end);
	/* isfinite rejects "inf", "nan" and overflow */
	if (end == s || !only_space(end) || !isfinite(v))
		invalid(what, s);
	return v;
}

void kuku_print_int(long long v) { printf("%lld\n", v); }

void kuku_print_float(double v) { printf("%.15g\n", v); }

void kuku_print_text(const char *s) { puts(s); }

void kuku_print_bool(bool v) { puts(v ? "true" : "false"); }

void kuku_print_char(unsigned char c) { printf("%c\n", c); }

long long kuku_input_int(void) {
	char     *line = read_line();
	long long v    = parse_int(line, "int input");
	free(line);
	return v;
}

double kuku_input_float(void) {
	char  *line = read_line();
	double v    = parse_float(line, "float input");
	free(line);
	return v;
}

char *kuku_input_text(void) {
	char *line = read_line();
	char *s    = text_copy(line);
	free(line);
	return s;
}

bool kuku_input_bool(void) {
	char *line = read_line();
	char *word = line;

	while (isspace((unsigned char)*word))
		word++;

	bool v = strncmp(word, "true", 4) == 0;
	if (v && only_space(word + 4)) {
		free(line);
		return true;
	}
	if (strncmp(word, "false", 5) != 0 || !only_space(word + 5))
		invalid("bool input", line);
	free(line);
	return false;
}

unsigned char kuku_input_char(void) {
	char *line = read_line();

	if (strlen(line) != 1)
		invalid("char input", line);
	unsigned char c = (unsigned char)line[0];
	free(line);
	return c;
}

bool kuku_text_eq(const char *a, const char *b) { return strcmp(a, b) == 0; }

char *kuku_text_concat(const char *a, const char *b) {
	size_t la = strlen(a);
	size_t lb = strlen(b);
	if (lb > SIZE_MAX - la)
		die("out of memory");
	char *s = kuku_text_alloc(la + lb);
	memcpy(s, a, la);
	memcpy(s + la, b, lb);
	return s;
}

long long kuku_float_to_int(double v) {
	/* -2^63 <= v < 2^63, both exact as doubles; false for nan */
	if (!(v >= -9223372036854775808.0 && v < 9223372036854775808.0))
		die("float to int out of range");
	return (long long)v;
}

long long kuku_text_to_int(const char *s) { return parse_int(s, "int text"); }

double kuku_int_to_float(long long v) { return (double)v; }

double kuku_text_to_float(const char *s) {
	return parse_float(s, "float text");
}

char *kuku_int_to_text(long long v) {
	char buf[32];
	snprintf(buf, sizeof(buf), "%lld", v);
	return text_copy(buf);
}

char *kuku_float_to_text(double v) {
	char buf[32];
	snprintf(buf, sizeof(buf), "%.15g", v);
	return text_copy(buf);
}

char *kuku_bool_to_text(bool v) { return text_copy(v ? "true" : "false"); }

char *kuku_char_to_text(unsigned char c) {
	char buf[2] = {(char)c, '\0'};
	return text_copy(buf);
}
