#define _POSIX_C_SOURCE 200809L

#include <limits.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

#include "runtime.h"
#include "test.h"

static char in_path[]  = "/tmp/kuku_in_XXXXXX";
static char out_path[] = "/tmp/kuku_out_XXXXXX";

/* Make stdin read the len bytes at data. */
static void feed_bytes(const char *data, size_t len) {
	FILE *f = fopen(in_path, "wb");
	if (!f || fwrite(data, 1, len, f) != len || fclose(f) != 0 ||
	    !freopen(in_path, "rb", stdin)) {
		perror("feed");
		exit(2);
	}
}

static void feed(const char *data) { feed_bytes(data, strlen(data)); }

static int capture_begin(int fd) {
	fflush(NULL);
	int saved = dup(fd);
	if (saved < 0 || !freopen(out_path, "w", fd == 1 ? stdout : stderr)) {
		perror("capture");
		exit(2);
	}
	return saved;
}

static const char *slurp(void) {
	static char buf[512];
	FILE       *f = fopen(out_path, "rb");
	if (!f)
		return "";
	buf[fread(buf, 1, sizeof buf - 1, f)] = '\0';
	fclose(f);
	return buf;
}

static const char *capture_end(int fd, int saved) {
	fflush(NULL);
	dup2(saved, fd);
	close(saved);
	return slurp();
}

#define CHECK_PRINTS(call, expected)                                           \
	do {                                                                   \
		int saved_ = capture_begin(1);                                 \
		call;                                                          \
		CHECK_STR(capture_end(1, saved_), expected);                   \
	} while (0)

static void read_int(void) { kuku_input_int(); }
static void read_float(void) { kuku_input_float(); }
static void read_bool(void) { kuku_input_bool(); }
static void read_char(void) { kuku_input_char(); }
static void read_text(void) { kuku_text_release(kuku_input_text()); }

/* Run read() in a child and check it exits 1 with msg on stderr. */
static int dies(void (*read)(void), const char *input, size_t len,
                const char *msg) {
	feed_bytes(input, len);
	fflush(NULL);
	pid_t pid = fork();
	if (pid == 0) {
		if (!freopen(out_path, "w", stderr))
			_exit(2);
		read();
		_exit(0);
	}
	int status;
	if (pid < 0 || waitpid(pid, &status, 0) != pid)
		return 0;
	return WIFEXITED(status) && WEXITSTATUS(status) == 1 &&
	       strstr(slurp(), msg) != NULL;
}

#define CHECK_DIES(read, input, msg)                                           \
	CHECK(dies(read, input, sizeof(input) - 1, msg))

/* check new text, then release it */
#define CHECK_TEXT(call, expected)                                             \
	do {                                                                   \
		const char *text_ = call;                                      \
		CHECK_STR(text_, expected);                                    \
		kuku_text_release(text_);                                      \
	} while (0)

static void test_print(void) {
	CHECK_PRINTS(kuku_print_int(0), "0\n");
	CHECK_PRINTS(kuku_print_int(LLONG_MIN), "-9223372036854775808\n");
	CHECK_PRINTS(kuku_print_float(3.14), "3.14\n");
	CHECK_PRINTS(kuku_print_float(3.0), "3\n");
	CHECK_PRINTS(kuku_print_float(-0.5), "-0.5\n");
	CHECK_PRINTS(kuku_print_text("Hello, World!"), "Hello, World!\n");
	CHECK_PRINTS(kuku_print_text("100% %s"), "100% %s\n");
	CHECK_PRINTS(kuku_print_text(""), "\n");
	CHECK_PRINTS(kuku_print_bool(true), "true\n");
	CHECK_PRINTS(kuku_print_bool(false), "false\n");
	CHECK_PRINTS(kuku_print_char('A'), "A\n");
}

static void test_input(void) {
	feed("42\n  -7 \r\n9223372036854775807");
	CHECK(kuku_input_int() == 42);
	CHECK(kuku_input_int() == -7);
	CHECK(kuku_input_int() == LLONG_MAX);

	feed("3.5\n -2 \n1e3\n");
	CHECK(kuku_input_float() == 3.5);
	CHECK(kuku_input_float() == -2.0);
	CHECK(kuku_input_float() == 1000.0);

	feed("true\n false \r\n");
	CHECK(kuku_input_bool() == true);
	CHECK(kuku_input_bool() == false);

	feed("x\n \r\n");
	CHECK(kuku_input_char() == 'x');
	CHECK(kuku_input_char() == ' ');

	feed("  two words \r\n\nlast");
	const char *expected[] = {"  two words ", "", "last"};
	for (int i = 0; i < 3; i++) {
		char *s = kuku_input_text();
		CHECK_STR(s, expected[i]);
		kuku_text_release(s);
	}
}

static void test_long_line(void) {
	size_t n    = 100000;
	char  *line = malloc(n + 1);
	if (!line)
		exit(2);
	memset(line, 'a', n);
	line[n] = '\0';
	feed(line);
	char *s = kuku_input_text();
	CHECK_STR(s, line);
	kuku_text_release(s);
	free(line);
}

static void test_errors(void) {
	CHECK_DIES(read_int, "", "unexpected end of input");
	CHECK_DIES(read_float, "", "unexpected end of input");
	CHECK_DIES(read_bool, "", "unexpected end of input");
	CHECK_DIES(read_char, "", "unexpected end of input");
	CHECK_DIES(read_text, "", "unexpected end of input");

	CHECK_DIES(read_int, "\n", "invalid int");
	CHECK_DIES(read_int, "abc\n", "invalid int input: \"abc\"");
	CHECK_DIES(read_int, "12x\n", "invalid int");
	CHECK_DIES(read_int, "1.5\n", "invalid int");
	CHECK_DIES(read_int, "9223372036854775808\n", "invalid int");
	CHECK_DIES(read_float, "\n", "invalid float");
	CHECK_DIES(read_float, "1.5x\n", "invalid float");
	CHECK_DIES(read_float, "nan\n", "invalid float");
	CHECK_DIES(read_float, "1e999\n", "invalid float");
	CHECK_DIES(read_bool, "yes\n", "invalid bool");
	CHECK_DIES(read_bool, "truex\n", "invalid bool");
	CHECK_DIES(read_bool, "\n", "invalid bool");
	CHECK_DIES(read_char, "\n", "invalid char");
	CHECK_DIES(read_char, "ab\n", "invalid char");
	CHECK_DIES(read_text, "a\0b\n", "NUL byte");
}

static void test_text_eq(void) {
	CHECK(kuku_text_eq("abc", "abc"));
	CHECK(kuku_text_eq("", ""));
	CHECK(!kuku_text_eq("abc", "abd"));
	CHECK(!kuku_text_eq("abc", "ab"));
}

static void test_concat(void) {
	CHECK_TEXT(kuku_text_concat("ab", "cd"), "abcd");
	CHECK_TEXT(kuku_text_concat("", "cd"), "cd");
	CHECK_TEXT(kuku_text_concat("ab", ""), "ab");
	CHECK_TEXT(kuku_text_concat("", ""), "");
}

static void test_conversions(void) {
	CHECK(kuku_float_to_int(3.9) == 3);
	CHECK(kuku_float_to_int(-3.9) == -3);
	CHECK(kuku_float_to_int(-9223372036854775808.0) == LLONG_MIN);
	CHECK(kuku_text_to_int(" -42 ") == -42);
	CHECK(kuku_text_to_int("9223372036854775807") == LLONG_MAX);
	CHECK(kuku_int_to_float(-3) == -3.0);
	CHECK(kuku_text_to_float(" 2.5 ") == 2.5);
	CHECK_TEXT(kuku_int_to_text(LLONG_MIN), "-9223372036854775808");
	CHECK_TEXT(kuku_float_to_text(3.0), "3");
	CHECK_TEXT(kuku_float_to_text(-0.5), "-0.5");
	CHECK_TEXT(kuku_bool_to_text(true), "true");
	CHECK_TEXT(kuku_bool_to_text(false), "false");
	CHECK_TEXT(kuku_char_to_text('A'), "A");
}

static void test_refcount(void) {
	/* a literal is never counted or freed */
	KUKU_LITERAL(lit, "static");
	CHECK(kuku_text_retain(lit.s) == lit.s);
	kuku_text_release(lit.s);
	kuku_text_release(lit.s);
	CHECK_STR(lit.s, "static");

	/* new text lives until its last reference is released */
	const char *s     = kuku_text_concat(lit.s, "!");
	const char *alias = kuku_text_retain(s);
	CHECK(alias == s);
	kuku_text_release(s);
	CHECK_STR(alias, "static!");
	kuku_text_release(alias);
}

/* these take their value from stdin so dies() can drive them */
static void convert_int(void) { kuku_text_to_int(kuku_input_text()); }
static void convert_float(void) { kuku_text_to_float(kuku_input_text()); }
static void narrow_float(void) {
	kuku_float_to_int(strtod(kuku_input_text(), NULL));
}

static void test_conversion_errors(void) {
	CHECK_DIES(convert_int, "abc\n",
	           "kuku runtime error: invalid int text: \"abc\"");
	CHECK_DIES(convert_int, "\n", "invalid int text");
	CHECK_DIES(convert_int, "1.5\n", "invalid int text");
	CHECK_DIES(convert_int, "9223372036854775808\n", "invalid int text");
	CHECK_DIES(convert_float, "1.5x\n",
	           "kuku runtime error: invalid float text: \"1.5x\"");
	CHECK_DIES(convert_float, "inf\n", "invalid float text");
	CHECK_DIES(convert_float, "1e999\n", "invalid float text");
	CHECK_DIES(narrow_float, "9223372036854775808\n",
	           "kuku runtime error: float to int out of range");
	CHECK_DIES(narrow_float, "-1e19\n", "float to int out of range");
	CHECK_DIES(narrow_float, "inf\n", "float to int out of range");
	CHECK_DIES(narrow_float, "nan\n", "float to int out of range");
}

int main(void) {
	int in_fd  = mkstemp(in_path);
	int out_fd = mkstemp(out_path);
	if (in_fd < 0 || out_fd < 0) {
		perror("mkstemp");
		return 2;
	}
	close(in_fd);
	close(out_fd);

	test_print();
	test_input();
	test_long_line();
	test_errors();
	test_text_eq();
	test_concat();
	test_conversions();
	test_conversion_errors();
	test_refcount();

	remove(in_path);
	remove(out_path);
	TEST_DONE();
}
