#include "parser.h"
#include "sema.h"
#include "test.h"

static int errors_in(const char *src) {
	Parser   p    = parser_init(src);
	AstNode *prog = parse_program(&p);
	int      n    = sema_check(prog);
	ast_free(prog);
	parser_free(&p);
	return n;
}

#define HUMAN "define Human with name(text), age(int)\n"
#define USER HUMAN "set u to new Human as Human\n"
#define ADD                                                  \
	"define Task add with a(int), b(int) returning int\n" \
	"  give_back a plus b\n"                             \
	"end\n"
#define HI "define Task hi returning nothing print with 1 end\n"

static void test_valid(void) {
	const char *ok[] = {
	    "set x to 1 as int\nset x to x plus 1 as int\n",
	    "set x to 1.5 times 2.0 as float\n",
	    "set b to 'a' is_less_than 'b' and not false as bool\n",
	    "set b to \"a\" is_not \"b\" as bool\n",
	    ADD "set r to run add with 1, 2 as int\n",
	    "set r to run add with 1, 2 as int\n" ADD, /* use before define */
	    HI "run hi\n",
	    ADD "run add with 1, 2\n",
	    USER "set u's age to 3 as int\nprint with u's name\n",
	    "input into n as int\nprint with n plus 1\n",
	    "define Task f with n(int) returning int\n"
	    "  if n is 0 then give_back 1 otherwise give_back n end\n"
	    "end\n",
	    /* the same name in two sibling blocks may differ in type */
	    "if true then set y to 1 as int end\n"
	    "if true then set y to \"s\" as text end\n",
	    "set r to 7 modulo 3 as int\n",
	    "set x to 7 as int\nset r to x modulo -x as int\n",
	    "set x to -5 as int\nset y to - -x as int\n",
	    "set x to -1.5 as float\nset y to -x times x as float\n",
	    ADD "set r to -run add with 1, 2 as int\n",
	    USER "set r to -u's age modulo 2 as int\n",
	    "set b to not (-1 is_less_than 0) as bool\n",
	    "set x to (1 plus 2) times 3 as int\n",
	    "define Task f with n(int) returning int\n"
	    "  if n is 0 then give_back 1\n"
	    "  otherwise if n is 1 then give_back 2\n"
	    "  otherwise give_back 3 end\n"
	    "end\n",
	    "set x to \"a\" plus \"b\" plus \"c\" as text\n",
	    "set x to run to_int with 1.5 as int\n",
	    "set x to run to_int with \"1\" as int\n",
	    "set x to run to_float with 1 as float\n",
	    "set x to run to_float with \"1\" as float\n",
	    "set x to run to_text with 1 as text\n",
	    "set x to run to_text with 1.5 as text\n",
	    "set x to run to_text with true as text\n",
	    "set x to run to_text with 'c' as text\n",
	    "set x to \"n=\" plus run to_text with 1 as text\n",
	    "run to_int with \"1\"\n",
	    /* only task names are reserved */
	    "set to_int to 1 as int\n",
	};
	for (size_t i = 0; i < sizeof(ok) / sizeof(ok[0]); i++) {
		int n = errors_in(ok[i]);
		CHECK(n == 0);
		if (n)
			fprintf(stderr, "  in valid[%zu]\n", i);
	}
}

/* each program has exactly one mistake */
static void test_invalid(void) {
	const char *bad[] = {
	    "set s to \"hello\" as int\n",
	    "set x to 1 plus 1.0 as int\n",
	    "set x to \"a\" plus 1 as text\n",
	    "set x to 'a' plus \"b\" as text\n",
	    "set x to 'a' plus 'b' as char\n",
	    "set x to \"a\" minus \"b\" as text\n",
	    "set x to \"a\" times \"b\" as text\n",
	    "set x to run to_int with 1 as int\n",
	    "set x to run to_int with true as int\n",
	    "set x to run to_float with 1.0 as float\n",
	    "set x to run to_float with 'a' as float\n",
	    "set x to run to_text with \"a\" as text\n",
	    USER "set x to run to_text with u as text\n",
	    "set x to run to_text as text\n",
	    "set x to run to_text with 1, 2 as text\n",
	    "set x to run to_text with nope as text\n",
	    "set x to run to_text with 1 as int\n",
	    "run to_int with 'a'\n",
	    "define Task to_int returning nothing end\n",
	    "define Task to_float returning nothing end\n",
	    "define Task to_text with a(int) returning text give_back \"\" end\n",
	    "set b to 1 is \"1\" as bool\n",
	    "set b to \"a\" is_less_than \"b\" as bool\n",
	    "set b to not 1 as bool\n",
	    "set b to 1 and true as bool\n",
	    "print with nope\n",
	    "set x to 1 as int\nset x to \"s\" as text\n",
	    "if 1 then print with 1 end\n",
	    "as_long_as \"x\" repeat print with 1 end\n",
	    "if true then set y to 1 as int end\nprint with y\n",
	    "set g to 1 as int\n"
	    "define Task f returning nothing print with g end\n",
	    "give_back 1\n",
	    "run nope\n",
	    ADD "run add with 1\n",
	    ADD "run add with 1, \"2\"\n",
	    ADD ADD,
	    HI "set x to run hi as int\n",
	    "define Task f returning int print with 1 end\n",
	    "define Task f returning int\n"
	    "  if true then give_back 1 end\n"
	    "end\n",
	    "define Task f returning int give_back \"s\" end\n",
	    "define Task f returning nothing give_back 1 end\n",
	    "define Task f with a(int), a(int) returning nothing end\n",
	    "if true then " HI "end\n",
	    "set u to new Nobody as Nobody\n",
	    HUMAN "define Dog with age(int)\nset u to new Human as Dog\n",
	    HUMAN HUMAN,
	    USER "print with u\n",
	    USER "set b to u is u as bool\n",
	    USER "print with u's height\n",
	    USER "set u's age to \"x\" as int\n",
	    USER "set u's age to 3 as text\n",
	    "set n to 1 as int\nprint with n's age\n",
	    "set n to 1 as int\ninput into n as text\n",
	    "set x to 1.0 modulo 2.0 as float\n",
	    "set x to 1 modulo 2.0 as int\n",
	    "set x to 'a' modulo 'b' as char\n",
	    "set x to 7 modulo 2 as float\n",
	    "set x to -true as bool\n",
	    "set x to -\"s\" as text\n",
	    "set x to -'a' as char\n",
	    "set x to -1.5 as int\n",
	    "set x to -nope as int\n",
	    USER "set x to -u as int\n",
	    "set b to not -1 as bool\n",
	    /* without a final otherwise, a path falls off the end */
	    "define Task f with n(int) returning int\n"
	    "  if n is 0 then give_back 1\n"
	    "  otherwise if n is 1 then give_back 2 end\n"
	    "end\n",
	    "if false then print with 1\n"
	    "otherwise if 1 then print with 2 end\n",
	    "if false then print with 1\n"
	    "otherwise if true then set y to 1 as int\n"
	    "otherwise print with y end\n",
	};
	for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
		int n = errors_in(bad[i]);
		CHECK(n == 1);
		if (n != 1)
			fprintf(stderr, "  in bad[%zu]: %d errors\n", i, n);
	}
}

static void test_ktype_written(void) {
	Parser   p    = parser_init("set b to 1 plus 2 is 3 as bool\n");
	AstNode *prog = parse_program(&p);
	CHECK(sema_check(prog) == 0);
	AstNode *e = prog->task_def.body[0]->var_decl.value;
	CHECK(e->ktype == KUKU_BOOL);
	CHECK(e->bin_op.left->ktype == KUKU_INT);
	ast_free(prog);
	parser_free(&p);
}

int main(void) {
	test_valid();
	test_invalid();
	test_ktype_written();
	TEST_DONE();
}
