#ifndef KUKU_RUNTIME_H
#define KUKU_RUNTIME_H

#include <stdbool.h>

/*
 * Type mapping and the LLVM declarations codegen must emit:
 *
 *   int   -> long long      -> i64
 *   float -> double         -> double
 *   text  -> const char *   -> ptr   (NUL-terminated)
 *   bool  -> bool           -> i1 zeroext
 *   char  -> unsigned char  -> i8 zeroext
 *
 * The zeroext attributes are part of the ABI: do not omit them.
 *
 *   declare void @kuku_print_int(i64)
 *   declare void @kuku_print_float(double)
 *   declare void @kuku_print_text(ptr)
 *   declare void @kuku_print_bool(i1 zeroext)
 *   declare void @kuku_print_char(i8 zeroext)
 *
 *   declare i64 @kuku_input_int()
 *   declare double @kuku_input_float()
 *   declare ptr @kuku_input_text()
 *   declare zeroext i1 @kuku_input_bool()
 *   declare zeroext i8 @kuku_input_char()
 *
 *   declare zeroext i1 @kuku_text_eq(ptr, ptr)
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
 * newline; it is heap allocated and lives until the program exits.
 */
long long     kuku_input_int(void);
double        kuku_input_float(void);
char         *kuku_input_text(void);
bool          kuku_input_bool(void);
unsigned char kuku_input_char(void);

/* "is" on two text values; codegen negates it for "is_not". */
bool kuku_text_eq(const char *a, const char *b);

#endif
