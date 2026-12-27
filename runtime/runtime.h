#ifndef KUKU_RUNTIME_H
#define KUKU_RUNTIME_H

#include <stdbool.h>
#include <stddef.h>

/*
 * Support functions for the C that kukuc generates.
 *
 * Type mapping: int -> long long, float -> double, text -> const char *,
 * bool -> bool, char -> unsigned char.
 */

/* print with <expr>: writes the value and a newline to stdout. */
void kuku_print_int(long long v);
void kuku_print_float(double v); /* "%.15g", so 3.0 prints as 3 */
void kuku_print_text(const char *s);
void kuku_print_bool(bool v); /* true / false */
void kuku_print_char(unsigned char c);

/*
 * input into <name> as <type>: each call consumes one line of stdin.
 * EOF, a read error or invalid input prints a message to stderr and
 * calls exit(1).
 *
 * int, float and bool allow surrounding whitespace. bool is "true" or
 * "false". char is exactly one byte. text is the line without its
 * newline, a new text owned by the caller.
 */
long long     kuku_input_int(void);
double        kuku_input_float(void);
char         *kuku_input_text(void);
bool          kuku_input_bool(void);
unsigned char kuku_input_char(void);

/*
 * Text is immutable and reference counted. A count of type size_t sits just
 * before the first character of every text value the generated code holds.
 *
 * New text, from input, joining or to_text, is heap allocated by one
 * function in runtime.c, kuku_text_alloc(), with one reference, which the
 * caller owns. Text literals and empty struct fields are static, declared
 * with KUKU_LITERAL; their count is 0, so they are never counted or freed.
 *
 * Functions that take text only read it; they release nothing.
 */
#define KUKU_LITERAL(name, str)                                                \
	static const struct {                                                  \
		size_t refs;                                                   \
		char   s[sizeof(str)];                                         \
	} name = {0, str}

/*
 * Add or drop a reference. s must come from KUKU_LITERAL or from a function
 * here that returns new text, never from a plain C string. retain returns s;
 * the last release frees it.
 */
const char *kuku_text_retain(const char *s);
void        kuku_text_release(const char *s);

/* "plus" on two text values: a new text holding a then b. */
char *kuku_text_concat(const char *a, const char *b);

/*
 * The built-in tasks to_int, to_float and to_text. Text is parsed as
 * input parses it. Text that does not parse, or a float that does not fit
 * in an int, prints a message to stderr and calls exit(1). float to int
 * truncates toward zero.
 */
long long kuku_float_to_int(double v);
long long kuku_text_to_int(const char *s);
double    kuku_int_to_float(long long v);
double    kuku_text_to_float(const char *s);
char     *kuku_int_to_text(long long v);
char     *kuku_float_to_text(double v); /* as print writes it */
char     *kuku_bool_to_text(bool v);
char     *kuku_char_to_text(unsigned char c);

/* "is" on two text values; the generated code negates it for "is_not". */
bool kuku_text_eq(const char *a, const char *b);

#endif
