#include "runtime.h"

#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(sizeof(long long) == 8, "Kuku int must match LLVM i64");

static void die(const char *msg) {
	fflush(stdout);
	fprintf(stderr, "kuku runtime error: %s\n", msg);
	exit(1);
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

static void invalid(char *line, const char *type) {
	fflush(stdout);
	fprintf(stderr, "kuku runtime error: invalid %s input: \"%s\"\n", type,
	        line);
	free(line);
	exit(1);
}

static int only_space(const char *s) {
	while (isspace((unsigned char)*s))
		s++;
	return *s == '\0';
}

void kuku_print_int(long long v) { printf("%lld\n", v); }

void kuku_print_float(double v) { printf("%.15g\n", v); }

void kuku_print_text(const char *s) { puts(s); }

void kuku_print_bool(bool v) { puts(v ? "true" : "false"); }

void kuku_print_char(unsigned char c) { printf("%c\n", c); }

long long kuku_input_int(void) {
	char *line = read_line();
	char *end;

	errno       = 0;
	long long v = strtoll(line, &end, 10);
	if (end == line || !only_space(end) || errno == ERANGE)
		invalid(line, "int");
	free(line);
	return v;
}

double kuku_input_float(void) {
	char *line = read_line();
	char *end;

	double v = strtod(line, &end);
	/* isfinite rejects "inf", "nan" and overflow */
	if (end == line || !only_space(end) || !isfinite(v))
		invalid(line, "float");
	free(line);
	return v;
}

char *kuku_input_text(void) { return read_line(); }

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
		invalid(line, "bool");
	free(line);
	return false;
}

unsigned char kuku_input_char(void) {
	char *line = read_line();

	if (strlen(line) != 1)
		invalid(line, "char");
	unsigned char c = (unsigned char)line[0];
	free(line);
	return c;
}

bool kuku_text_eq(const char *a, const char *b) { return strcmp(a, b) == 0; }
