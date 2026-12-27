#define _POSIX_C_SOURCE 200809L
#include "codegen.h"
#include "parser.h"
#include "sema.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static const char *type_name(KukuType_t t) {
	switch (t) {
	case KUKU_INT:
		return "int";
	case KUKU_FLOAT:
		return "float";
	case KUKU_TEXT:
		return "text";
	case KUKU_BOOL:
		return "bool";
	case KUKU_CHAR:
		return "char";
	case KUKU_STRUCT:
		return "struct";
	case KUKU_NOTHING:
		return "nothing";
	default:
		return "unknown";
	}
}

/* printf("%s", NULL) is undefined, so never pass a missing name through */
static const char *str(const char *s) {
	return s ? s : "(null)";
}

static void indent(int depth) {
	for (int i = 0; i < depth; i++)
		printf("  ");
}

static void print_ast(const AstNode *n, int depth);

static void print_list(AstNode *const *list, int count, int depth) {
	for (int i = 0; i < count; i++)
		print_ast(list[i], depth);
}

static void print_ast(const AstNode *n, int depth) {
	if (!n)
		return;
	indent(depth);

	switch (n->type) {
	case NODE_PROGRAM:
		printf("PROGRAM\n");
		/* the parser stores the program body in task_def */
		print_list(n->task_def.body, n->task_def.body_count, depth + 1);
		break;
	case NODE_NEW:
		printf("NEW %s\n", str(n->str_val));
		break;
	case NODE_VAR_DECL:
		printf("VAR_DECL name=%s type=%s\n", str(n->var_decl.name),
		       n->var_decl.struct_name
		           ? n->var_decl.struct_name
		           : type_name(n->var_decl.annotation));
		print_ast(n->var_decl.value, depth + 1);
		break;
	case NODE_PRINT:
		printf("PRINT\n");
		print_ast(n->print.expr, depth + 1);
		break;
	case NODE_INPUT:
		printf("INPUT target=%s type=%s\n", str(n->input.target),
		       type_name(n->input.annotation));
		break;
	case NODE_IF:
		printf("IF\n");
		indent(depth + 1);
		printf("condition:\n");
		print_ast(n->if_stmt.condition, depth + 2);
		indent(depth + 1);
		printf("then:\n");
		print_list(n->if_stmt.then_body, n->if_stmt.then_count,
		           depth + 2);
		if (n->if_stmt.else_count > 0) {
			indent(depth + 1);
			printf("otherwise:\n");
			print_list(n->if_stmt.else_body, n->if_stmt.else_count,
			           depth + 2);
		}
		break;
	case NODE_LOOP:
		printf("LOOP\n");
		indent(depth + 1);
		printf("condition:\n");
		print_ast(n->loop.condition, depth + 2);
		indent(depth + 1);
		printf("body:\n");
		print_list(n->loop.body, n->loop.body_count, depth + 2);
		break;
	case NODE_STRUCT_DEF:
		printf("STRUCT_DEF name=%s fields=%d\n",
		       str(n->struct_def.name), n->struct_def.field_count);
		for (int i = 0; i < n->struct_def.field_count; i++) {
			indent(depth + 1);
			printf("FIELD name=%s type=%s\n",
			       str(n->struct_def.field_names[i]),
			       type_name(n->struct_def.field_types[i]));
		}
		break;
	case NODE_TASK_DEF:
		printf("TASK_DEF name=%s returns=%s\n", str(n->task_def.name),
		       type_name(n->task_def.return_type));
		for (int i = 0; i < n->task_def.param_count; i++) {
			indent(depth + 1);
			printf("PARAM name=%s type=%s\n",
			       str(n->task_def.param_names[i]),
			       type_name(n->task_def.param_types[i]));
		}
		print_list(n->task_def.body, n->task_def.body_count, depth + 1);
		break;
	case NODE_TASK_CALL:
		printf("TASK_CALL name=%s args=%d\n", str(n->task_call.name),
		       n->task_call.arg_count);
		print_list(n->task_call.args, n->task_call.arg_count,
		           depth + 1);
		break;
	case NODE_GIVE_BACK:
		printf("GIVE_BACK\n");
		print_ast(n->give_back.expr, depth + 1);
		break;
	case NODE_FIELD_ACCESS:
		printf("FIELD_ACCESS %s's %s\n", str(n->field.object),
		       str(n->field.field));
		break;
	case NODE_ASSIGN:
		printf("ASSIGN %s's %s\n", str(n->field.object),
		       str(n->field.field));
		print_ast(n->field.value, depth + 1);
		break;
	case NODE_BIN_OP:
		printf("BIN_OP op=%s\n", str(n->bin_op.op));
		print_ast(n->bin_op.left, depth + 1);
		print_ast(n->bin_op.right, depth + 1);
		break;
	case NODE_UNARY_OP:
		printf("UNARY_OP op=%s\n", str(n->bin_op.op));
		print_ast(n->bin_op.right, depth + 1);
		break;
	case NODE_IDENT:
		printf("IDENT %s\n", str(n->str_val));
		break;
	case NODE_INT_LIT:
		printf("INT %lld\n", n->int_val);
		break;
	case NODE_FLOAT_LIT:
		printf("FLOAT %f\n", n->float_val);
		break;
	case NODE_TEXT_LIT:
		printf("TEXT \"%s\"\n", str(n->str_val));
		break;
	case NODE_CHAR_LIT:
		printf("CHAR '%c'\n", n->char_val);
		break;
	case NODE_BOOL_LIT:
		printf("BOOL %s\n", n->bool_val ? "true" : "false");
		break;
	default:
		printf("UNKNOWN NODE %d\n", (int)n->type);
		break;
	}
}

/*
 * read_file — read a whole file into a NUL-terminated heap buffer
 * returns NULL after printing the reason
 */
static char *read_file(const char *path) {
	FILE *f = fopen(path, "rb");
	if (!f) {
		fprintf(stderr, "kukuc: cannot open '%s': %s\n", path,
		        strerror(errno));
		return NULL;
	}

	size_t cap = 4096;
	size_t len = 0;
	char  *buf = malloc(cap);

	while (buf) {
		len += fread(buf + len, 1, cap - len - 1, f);
		if (len < cap - 1)
			break;
		cap *= 2;
		char *grown = realloc(buf, cap);
		if (!grown)
			free(buf);
		buf = grown;
	}

	if (!buf) {
		fprintf(stderr, "kukuc: out of memory reading '%s'\n", path);
	} else if (ferror(f)) {
		fprintf(stderr, "kukuc: cannot read '%s': %s\n", path,
		        strerror(errno));
		free(buf);
		buf = NULL;
	} else if (memchr(buf, '\0', len)) {
		/* the lexer would silently stop at the first NUL byte */
		fprintf(stderr, "kukuc: '%s' is not a text file\n", path);
		free(buf);
		buf = NULL;
	} else {
		buf[len] = '\0';
	}

	fclose(f);
	return buf;
}

/* true if both paths name one existing file, whatever their spelling */
static int same_file(const char *a, const char *b) {
	struct stat x, y;
	return stat(a, &x) == 0 && stat(b, &y) == 0 && x.st_dev == y.st_dev &&
	       x.st_ino == y.st_ino;
}

static int usage(void) {
	fprintf(stderr, "usage: kukuc <input.kuku> [-o <out.c>] [--ast]\n");
	return 2;
}

/* write the generated C to path, or to stdout if path is NULL */
static int write_c(const AstNode *ast, const char *path) {
	FILE *out = path ? fopen(path, "w") : stdout;
	if (!out) {
		fprintf(stderr, "kukuc: cannot write '%s': %s\n", path,
		        strerror(errno));
		return 1;
	}
	int failed = codegen_c(ast, out);
	if (path ? fclose(out) : fflush(out))
		failed = 1;
	if (failed)
		fprintf(stderr, "kukuc: error while writing output\n");
	return failed ? 1 : 0;
}

int main(int argc, char **argv) {
	const char *input    = NULL;
	const char *output   = NULL;
	int         dump_ast = 0;

	for (int i = 1; i < argc; i++) {
		if (strcmp(argv[i], "--ast") == 0) {
			dump_ast = 1;
		} else if (strcmp(argv[i], "-o") == 0) {
			if (output || i + 1 >= argc || argv[i + 1][0] == '-')
				return usage();
			output = argv[++i];
		} else if (argv[i][0] == '-' || input) {
			return usage();
		} else {
			input = argv[i];
		}
	}
	if (!input)
		return usage();
	if (output && same_file(input, output)) {
		fprintf(stderr, "kukuc: output would overwrite the input\n");
		return 2;
	}

	char *src = read_file(input);
	if (!src)
		return 1;

	Parser   p   = parser_init(src);
	AstNode *ast = parse_program(&p);
	if (!ast) { /* the errors are already printed */
		parser_free(&p);
		free(src);
		return 1;
	}

	if (dump_ast)
		print_ast(ast, 0);

	int status = 0;
	fflush(stdout);
	if (sema_check(ast))
		status = 1;
	else if (!dump_ast || output)
		status = write_c(ast, output);

	ast_free(ast);
	parser_free(&p);
	free(src);
	return status;
}
