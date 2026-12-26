#define _POSIX_C_SOURCE 200809L
#include "parser.h"
#include "test.h"
#include <stdlib.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

/* ASan also exits with 1 by default, which would pass for a parse error */
const char *__asan_default_options(void) {
	return "exitcode=99";
}

static AstNode *parse(Parser *p, const char *src) {
	*p = parser_init(src);
	return parse_program(p);
}

static void test_var_decl(void) {
	Parser   p;
	AstNode *prog = parse(&p, "set x to 100 as int\n");
	CHECK(prog->type == NODE_PROGRAM);
	CHECK(prog->task_def.body_count == 1);
	AstNode *n = prog->task_def.body[0];
	CHECK(n->type == NODE_VAR_DECL);
	CHECK_STR(n->var_decl.name, "x");
	CHECK(n->var_decl.annotation == KUKU_INT);
	CHECK(n->var_decl.value->type == NODE_INT_LIT);
	CHECK(n->var_decl.value->int_val == 100);
	ast_free(prog);
	parser_free(&p);
}

static void test_print_and_input(void) {
	Parser   p;
	AstNode *prog = parse(&p, "print with \"hi\"\ninput into age as int\n");
	CHECK(prog->task_def.body_count == 2);
	CHECK(prog->task_def.body[0]->type == NODE_PRINT);
	CHECK(prog->task_def.body[0]->print.expr->type == NODE_TEXT_LIT);
	AstNode *in = prog->task_def.body[1];
	CHECK(in->type == NODE_INPUT);
	CHECK_STR(in->input.target, "age");
	CHECK(in->input.annotation == KUKU_INT);
	ast_free(prog);
	parser_free(&p);
}

static void test_if_else(void) {
	Parser   p;
	AstNode *prog = parse(&p, "if x is_greater_than 5 then\n"
	                          "  print with \"a\"\n"
	                          "otherwise\n"
	                          "  print with \"b\"\n"
	                          "  print with \"c\"\n"
	                          "end\n");
	AstNode *n = prog->task_def.body[0];
	CHECK(n->type == NODE_IF);
	CHECK(n->if_stmt.condition->type == NODE_BIN_OP);
	CHECK(n->if_stmt.then_count == 1);
	CHECK(n->if_stmt.else_count == 2);
	ast_free(prog);
	parser_free(&p);
}

static void test_loop(void) {
	Parser   p;
	AstNode *prog = parse(&p, "as_long_as x is_not 0 repeat\n"
	                          "  set x to x minus 1 as int\n"
	                          "end\n");
	AstNode *n = prog->task_def.body[0];
	CHECK(n->type == NODE_LOOP);
	CHECK(n->loop.body_count == 1);
	ast_free(prog);
	parser_free(&p);
}

static void test_task_def_and_call(void) {
	Parser   p;
	AstNode *prog =
	    parse(&p, "define Task add with a(int), b(int) returning int\n"
	              "  give_back a plus b\n"
	              "end\n"
	              "set r to run add with 1, 5 as int\n");
	CHECK(prog->task_def.body_count == 2);
	AstNode *t = prog->task_def.body[0];
	CHECK(t->type == NODE_TASK_DEF);
	CHECK_STR(t->task_def.name, "add");
	CHECK(t->task_def.param_count == 2);
	CHECK(t->task_def.return_type == KUKU_INT);
	CHECK(t->task_def.body[0]->type == NODE_GIVE_BACK);
	AstNode *call = prog->task_def.body[1]->var_decl.value;
	CHECK(call->type == NODE_TASK_CALL);
	CHECK_STR(call->task_call.name, "add");
	CHECK(call->task_call.arg_count == 2);
	ast_free(prog);
	parser_free(&p);
}

static void test_precedence(void) {
	Parser   p;
	AstNode *prog = parse(&p, "set x to 1 plus 2 times 3 as int\n");
	AstNode *e    = prog->task_def.body[0]->var_decl.value;
	/* expect 1 plus (2 times 3) */
	CHECK(e->type == NODE_BIN_OP);
	CHECK_STR(e->bin_op.op, "plus");
	CHECK(e->bin_op.right->type == NODE_BIN_OP);
	CHECK_STR(e->bin_op.right->bin_op.op, "times");
	ast_free(prog);
	parser_free(&p);
}

static void test_unary_not(void) {
	Parser   p;
	AstNode *prog = parse(&p, "set b to not true as bool\n");
	AstNode *e    = prog->task_def.body[0]->var_decl.value;
	CHECK(e->type == NODE_UNARY_OP);
	ast_free(prog);
	parser_free(&p);
}

static void test_struct_def(void) {
	Parser   p;
	AstNode *prog =
	    parse(&p, "define Human with name(text), age(int)\n");
	CHECK(prog->task_def.body_count == 1);
	AstNode *n = prog->task_def.body[0];
	CHECK(n->type == NODE_STRUCT_DEF);
	CHECK_STR(n->struct_def.name, "Human");
	CHECK(n->struct_def.field_count == 2);
	CHECK_STR(n->struct_def.field_names[0], "name");
	CHECK(n->struct_def.field_types[0] == KUKU_TEXT);
	CHECK_STR(n->struct_def.field_names[1], "age");
	CHECK(n->struct_def.field_types[1] == KUKU_INT);
	ast_free(prog);
	parser_free(&p);
}

static void test_field_assign_and_access(void) {
	Parser   p;
	AstNode *prog = parse(&p, "set user's name to \"bo\" as text\n"
	                          "print with user's name\n");
	CHECK(prog->task_def.body_count == 2);
	AstNode *a = prog->task_def.body[0];
	CHECK(a->type == NODE_ASSIGN);
	CHECK_STR(a->field.object, "user");
	CHECK_STR(a->field.field, "name");
	CHECK(a->field.value->type == NODE_TEXT_LIT);
	AstNode *f = prog->task_def.body[1]->print.expr;
	CHECK(f->type == NODE_FIELD_ACCESS);
	CHECK_STR(f->field.object, "user");
	CHECK_STR(f->field.field, "name");
	CHECK(f->field.value == NULL);
	ast_free(prog);
	parser_free(&p);
}

/* optional parts left out, and arrays that grow past their first size */
static void test_free_edge_cases(void) {
	Parser   p;
	AstNode *prog = parse(
	    &p, "define Big with a(int), b(int), c(int), d(int), e(int), "
	        "f(int), g(int), h(int), i(char)\n"
	        "define Task noop returning nothing\n"
	        "  give_back\n"
	        "end\n"
	        "if true then otherwise end\n"
	        "if false then print with 'c' end\n"
	        "run noop\n"
	        "run f with 1, 2, 3, 4, 5, 6, 7, 8, 1.5\n");
	CHECK(prog->task_def.body_count == 6);
	CHECK(prog->task_def.body[0]->struct_def.field_count == 9);
	CHECK(prog->task_def.body[1]->task_def.body[0]->give_back.expr ==
	      NULL);
	CHECK(prog->task_def.body[3]->if_stmt.else_body == NULL);
	CHECK(prog->task_def.body[5]->task_call.arg_count == 9);
	ast_free(prog);
	parser_free(&p);
	ast_free(NULL);
}

/* exit status of a child that parses src, or -1 if it did not exit */
static void test_associativity_and_levels(void) {
	Parser   p;
	AstNode *prog = parse(&p, "set a to 10 minus 2 minus 3 as int\n"
	                          "set b to 2 times 3 plus 1 as int\n"
	                          "set c to not x and y as bool\n"
	                          "set d to not x is 5 as bool\n");
	AstNode **s = prog->task_def.body;

	AstNode *a = s[0]->var_decl.value; /* (10 - 2) - 3 */
	CHECK_STR(a->bin_op.left->bin_op.op, "minus");
	CHECK(a->bin_op.right->int_val == 3);
	AstNode *b = s[1]->var_decl.value; /* (2 * 3) + 1 */
	CHECK_STR(b->bin_op.op, "plus");
	CHECK_STR(b->bin_op.left->bin_op.op, "times");
	AstNode *c = s[2]->var_decl.value; /* (not x) and y */
	CHECK_STR(c->bin_op.op, "and");
	CHECK(c->bin_op.left->type == NODE_UNARY_OP);
	AstNode *d = s[3]->var_decl.value; /* not (x is 5) */
	CHECK(d->type == NODE_UNARY_OP);
	CHECK_STR(d->bin_op.right->bin_op.op, "is");
	ast_free(prog);
	parser_free(&p);
}

static void test_new_struct(void) {
	Parser   p;
	AstNode *prog = parse(&p, "set u to new Human as Human\n");
	AstNode *n    = prog->task_def.body[0];
	CHECK(n->var_decl.annotation == KUKU_STRUCT);
	CHECK_STR(n->var_decl.struct_name, "Human");
	CHECK(n->var_decl.value->type == NODE_NEW);
	CHECK_STR(n->var_decl.value->str_val, "Human");
	ast_free(prog);
	parser_free(&p);
}

static int parse_status(const char *src) {
	fflush(NULL);
	pid_t pid = fork();
	if (pid < 0)
		return -1;
	if (pid == 0) {
		Parser p;
		if (!freopen("/dev/null", "w", stderr))
			_exit(2);
		AstNode *prog = parse(&p, src);
		ast_free(prog);
		parser_free(&p);
		_exit(0);
	}
	int status;
	if (waitpid(pid, &status, 0) != pid || !WIFEXITED(status))
		return -1;
	return WEXITSTATUS(status);
}

static void test_bad_syntax(void) {
	/* the harness itself must report success for good input */
	CHECK(parse_status("print with 1\n") == 0);

	/* missing keywords and punctuation */
	CHECK(parse_status("set x 100 as int\n") == 1);
	CHECK(parse_status("set x to 100 int\n") == 1);
	CHECK(parse_status("set user's name \"bo\" as text\n") == 1);
	CHECK(parse_status("print \"hi\"\n") == 1);
	CHECK(parse_status("input age as int\n") == 1);
	CHECK(parse_status("if true print with 1 end\n") == 1);
	CHECK(parse_status("if true then print with 1\n") == 1);
	CHECK(parse_status("as_long_as true print with 1 end\n") == 1);
	CHECK(parse_status("as_long_as true repeat print with 1\n") == 1);
	CHECK(parse_status("define Human name(text)\n") == 1);
	CHECK(parse_status("define Human with name text\n") == 1);
	CHECK(parse_status("define Human with name(text\n") == 1);
	CHECK(parse_status("define add returning int end\n") == 1);
	CHECK(parse_status("define Task f give_back 1 end\n") == 1);
	CHECK(parse_status("define Task f returning int give_back 1\n") ==
	      1);

	/* bad types, expressions and statements */
	CHECK(parse_status("set x to 1 as number\n") == 1);
	CHECK(parse_status("set x to as int\n") == 1);
	CHECK(parse_status("print with 1 plus\n") == 1);
	CHECK(parse_status("end\n") == 1);
	CHECK(parse_status("100\n") == 1);
}

static void test_bad_names_and_literals(void) {
	const char *bad[] = {
	    "set to to 1 as int\n",
	    "set 5 to 1 as int\n",
	    "input into 5 as int\n",
	    "define Human with text(text)\n",
	    "define Task 1 returning nothing end\n",
	    "define Task f with to(int) returning nothing end\n",
	    "run to\n",
	    "set x to new 5 as Human\n",
	    "print with \"abc",
	    "print with 'a",
	    "print with '",
	};
	for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++)
		CHECK(parse_status(bad[i]) == 1);
}

static void test_bare_give_back(void) {
	Parser   p;
	AstNode *prog = parse(&p, "define Task f returning nothing\n"
	                          "  if true then\n"
	                          "    give_back\n"
	                          "  otherwise\n"
	                          "    give_back -- nothing\n"
	                          "    print with 1\n"
	                          "  end\n"
	                          "  if true then give_back otherwise end\n"
	                          "  give_back\n"
	                          "  run f\n"
	                          "  give_back -1\n"
	                          "end\n"
	                          "give_back");
	AstNode **b = prog->task_def.body[0]->task_def.body;
	CHECK(prog->task_def.body[0]->task_def.body_count == 5);
	CHECK(b[0]->if_stmt.then_body[0]->give_back.expr == NULL);
	CHECK(b[0]->if_stmt.else_count == 2);
	CHECK(b[0]->if_stmt.else_body[0]->give_back.expr == NULL);
	CHECK(b[1]->if_stmt.then_body[0]->give_back.expr == NULL);
	CHECK(b[2]->give_back.expr == NULL);
	CHECK(b[4]->give_back.expr->type == NODE_UNARY_OP);
	CHECK(prog->task_def.body[1]->give_back.expr == NULL);
	ast_free(prog);
	parser_free(&p);
}

static void test_parentheses(void) {
	Parser   p;
	AstNode *prog =
	    parse(&p, "set x to (a plus b) times c as int\n"
	              "run pair with (run say with 2), 4\n"
	              "set y to ((1)) as int\n");
	AstNode *e = prog->task_def.body[0]->var_decl.value;
	CHECK_STR(e->bin_op.op, "times");
	CHECK_STR(e->bin_op.left->bin_op.op, "plus");
	AstNode *call = prog->task_def.body[1];
	CHECK(call->task_call.arg_count == 2);
	CHECK(call->task_call.args[0]->type == NODE_TASK_CALL);
	CHECK(call->task_call.args[0]->task_call.arg_count == 1);
	CHECK(prog->task_def.body[2]->var_decl.value->type == NODE_INT_LIT);
	ast_free(prog);
	parser_free(&p);

	CHECK(parse_status("print with (1 plus 2\n") == 1);
	CHECK(parse_status("print with 1 plus 2)\n") == 1);
	CHECK(parse_status("print with ()\n") == 1);
	CHECK(parse_status("print with ((1)\n") == 1);
}

static void test_modulo(void) {
	Parser   p;
	AstNode *prog =
	    parse(&p, "set x to 1 plus 7 modulo 3 times 2 as int\n");
	AstNode *e = prog->task_def.body[0]->var_decl.value;
	CHECK_STR(e->bin_op.op, "plus"); /* 1 plus ((7 modulo 3) times 2) */
	CHECK_STR(e->bin_op.right->bin_op.op, "times");
	CHECK_STR(e->bin_op.right->bin_op.left->bin_op.op, "modulo");
	ast_free(prog);
	parser_free(&p);
}

static void test_negation(void) {
	Parser   p;
	AstNode *prog = parse(&p, "set a to -x times 2 as int\n"
	                          "set b to -(a plus b) as int\n"
	                          "set c to a minus -1 as int\n"
	                          "set d to - -1 as int\n");
	AstNode **s = prog->task_def.body;
	AstNode  *a = s[0]->var_decl.value;
	CHECK_STR(a->bin_op.op, "times");
	CHECK_STR(a->bin_op.left->bin_op.op, "neg");
	CHECK(a->bin_op.left->bin_op.left == NULL);
	CHECK(a->bin_op.left->bin_op.right->type == NODE_IDENT);
	AstNode *b = s[1]->var_decl.value;
	CHECK(b->type == NODE_UNARY_OP);
	CHECK_STR(b->bin_op.right->bin_op.op, "plus");
	AstNode *c = s[2]->var_decl.value;
	CHECK_STR(c->bin_op.op, "minus");
	CHECK_STR(c->bin_op.right->bin_op.op, "neg");
	CHECK(s[3]->var_decl.value->bin_op.right->type == NODE_UNARY_OP);
	ast_free(prog);
	parser_free(&p);

	CHECK(parse_status("print with -\n") == 1);
	CHECK(parse_status("print with -not true\n") == 1);
	CHECK(parse_status("print with 1 - 2\n") == 1);
}

static void test_otherwise_if(void) {
	Parser   p;
	AstNode *prog = parse(&p, "if a then print with 1\n"
	                          "otherwise if b then print with 2\n"
	                          "otherwise if c then print with 3\n"
	                          "otherwise print with 4\n"
	                          "end\n"
	                          "if a then\n"
	                          "otherwise\n"
	                          "  if b then end\n"
	                          "  print with 5\n"
	                          "end\n");
	CHECK(prog->task_def.body_count == 2);
	AstNode *n = prog->task_def.body[0];
	CHECK(n->if_stmt.else_count == 1);
	AstNode *m = n->if_stmt.else_body[0];
	CHECK(m->type == NODE_IF && m->line == 2);
	CHECK(m->if_stmt.else_count == 1);
	CHECK(m->if_stmt.else_body[0]->type == NODE_IF);
	CHECK(m->if_stmt.else_body[0]->if_stmt.else_count == 1);
	CHECK(prog->task_def.body[1]->if_stmt.else_count == 2);
	ast_free(prog);
	parser_free(&p);

	/* a chain has exactly one end; a later-line if needs its own */
	CHECK(parse_status("if a then otherwise if b then end end\n") == 1);
	CHECK(parse_status("if a then otherwise\nif b then end\n") == 1);
	CHECK(parse_status("if a then otherwise if b then\n") == 1);
}

/* check the exit status and the text of a syntax error */
static void expect_error(const char *src, const char *message) {
	char  got[256] = "";
	FILE *f        = tmpfile();
	fflush(NULL);
	pid_t pid = fork();
	if (pid == 0) {
		Parser p;
		if (dup2(fileno(f), STDERR_FILENO) < 0)
			_exit(2);
		parse(&p, src);
		_exit(0);
	}
	int status = 0;
	CHECK(waitpid(pid, &status, 0) == pid);
	CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 1);
	rewind(f);
	if (!fgets(got, sizeof(got), f))
		got[0] = '\0';
	got[strcspn(got, "\n")] = '\0';
	CHECK(strcmp(got, message) == 0);
	fclose(f);
}

static void test_error_messages(void) {
	expect_error("if true end", "line 1: expected 'then', got 'end'");
	expect_error("set x 5 as int",
	             "line 1: expected 'to', got number '5'");
	expect_error("set to to 1 as int", "line 1: expected a name, got 'to'");
	expect_error("set x to 1 as number",
	             "line 1: expected a type, got name 'number'");
	expect_error("print with )",
	             "line 1: expected an expression, got ')'");
	expect_error("\nend", "line 2: expected a statement, got 'end'");
	expect_error("print with (1",
	             "line 1: expected ')', got end of file");
	expect_error("print with \"abc",
	             "line 1: expected an expression, got an unterminated "
	             "text literal");
	expect_error("@", "line 1: expected a statement, got unrecognized "
	                  "character '@'");
	expect_error("modulo", "line 1: expected a statement, got 'modulo'");
}

static void test_integer_limits(void) {
	Parser   p;
	AstNode *prog = parse(&p, "print with 9223372036854775807\n"
	                          "print with -9223372036854775808\n");
	AstNode *max  = prog->task_def.body[0]->print.expr;
	AstNode *min  = prog->task_def.body[1]->print.expr;
	CHECK(max->int_val == 9223372036854775807LL);
	CHECK(min->type == NODE_INT_LIT);
	CHECK(min->int_val == -9223372036854775807LL - 1);
	ast_free(prog);
	parser_free(&p);

	CHECK(parse_status("print with 9223372036854775808\n") == 1);
	CHECK(parse_status("print with -9223372036854775809\n") == 1);
	CHECK(parse_status("print with 99999999999999999999\n") == 1);
}

/* a task argument is a single value; anything longer needs parentheses */
static void test_call_arguments(void) {
	Parser   p;
	AstNode *prog = parse(&p, "set r to (run f with (n minus 1)) plus 2 as int\n"
	                          "run g with -n, not b, u's age, run h\n");
	AstNode *e    = prog->task_def.body[0]->var_decl.value;
	CHECK(e->type == NODE_BIN_OP);
	CHECK(e->bin_op.left->type == NODE_TASK_CALL);
	CHECK(e->bin_op.left->task_call.args[0]->type == NODE_BIN_OP);
	CHECK(prog->task_def.body[1]->task_call.arg_count == 4);
	ast_free(prog);
	parser_free(&p);

	CHECK(parse_status("run f with n minus 1\n") == 1);
	CHECK(parse_status("set r to run f with n plus 2 as int\n") == 1);
	CHECK(parse_status("if run f with x is true then print with 1 end\n") == 1);
	CHECK(parse_status("run f with a, b times 2\n") == 1);
	CHECK(parse_status("run f with not a and b\n") == 1);
}

static void test_float_range(void) {
	char src[512] = "print with 1";
	memset(src + strlen(src), '0', 400);
	strcat(src, ".0\n");
	CHECK(parse_status(src) == 1);
}

int main(void) {
	test_bare_give_back();
	test_parentheses();
	test_modulo();
	test_negation();
	test_otherwise_if();
	test_error_messages();
	test_var_decl();
	test_print_and_input();
	test_if_else();
	test_loop();
	test_task_def_and_call();
	test_precedence();
	test_unary_not();
	test_struct_def();
	test_call_arguments();
	test_float_range();
	test_integer_limits();
	test_associativity_and_levels();
	test_new_struct();
	test_bad_names_and_literals();
	test_field_assign_and_access();
	test_free_edge_cases();
	test_bad_syntax();
	TEST_DONE();
}
