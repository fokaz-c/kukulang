#ifndef AST_H
#define AST_H

/* value types */
typedef enum {
	KUKU_INT,
	KUKU_FLOAT,
	KUKU_TEXT,
	KUKU_BOOL,
	KUKU_CHAR,
	KUKU_STRUCT,
	KUKU_NOTHING
} KukuType_t;

/* node types */
typedef enum {
	NODE_PROGRAM,
	NODE_VAR_DECL,     /* set x to ... as type     */
	NODE_PRINT,        /* print with expr           */
	NODE_INPUT,        /* input into x as type      */
	NODE_IF,           /* if ... then ... otherwise */
	NODE_LOOP,         /* as_long_as ... repeat     */
	NODE_STRUCT_DEF,   /* define Human with ...     */
	NODE_TASK_DEF,     /* define Task foo ...       */
	NODE_TASK_CALL,    /* run foo with ...          */
	NODE_GIVE_BACK,    /* give_back expr            */
	NODE_FIELD_ACCESS, /* user's name               */
	NODE_ASSIGN,       /* set user's name to ...    */
	NODE_BIN_OP,       /* a plus b                  */
	NODE_UNARY_OP,     /* not x, -x                 */
	NODE_IDENT,        /* variable reference        */
	NODE_INT_LIT,
	NODE_FLOAT_LIT,
	NODE_TEXT_LIT,
	NODE_CHAR_LIT,
	NODE_BOOL_LIT,
	NODE_NEW           /* new Human                 */
} NodeType_t;

typedef struct AstNode AstNode;

struct AstNode {
	NodeType_t type;
	KukuType_t ktype;
	int        line;
	int        declares; /* sema: this set/input creates the variable */

	union {
		/* NODE_INT_LIT */
		long long int_val;

		/* NODE_FLOAT_LIT */
		double float_val;

		/* NODE_TEXT_LIT, NODE_IDENT, NODE_NEW (struct name) */
		char *str_val;

		/* NODE_CHAR_LIT */
		char char_val;

		/* NODE_BOOL_LIT */
		int bool_val;

		/*
		 * NODE_BIN_OP, NODE_UNARY_OP
		 * unary ops ("not", "neg") keep their operand in right
		 */
		struct {
			char    *op;
			AstNode *left;
			AstNode *right;
		} bin_op;

		/* NODE_VAR_DECL */
		struct {
			char      *name;
			KukuType_t annotation;
			AstNode   *value;
			char      *struct_name; /* set if KUKU_STRUCT */
		} var_decl;

		/* NODE_PRINT */
		struct {
			AstNode *expr;
		} print;

		/* NODE_INPUT */
		struct {
			char      *target;
			KukuType_t annotation;
		} input;

		/* NODE_IF */
		struct {
			AstNode  *condition;
			AstNode **then_body;
			int       then_count;
			AstNode **else_body;
			int       else_count;
		} if_stmt;

		/* NODE_LOOP */
		struct {
			AstNode  *condition;
			AstNode **body;
			int       body_count;
		} loop;

		/* NODE_STRUCT_DEF */
		struct {
			char       *name;
			char      **field_names;
			KukuType_t *field_types;
			int         field_count;
		} struct_def;

		/* NODE_TASK_DEF */
		struct {
			char       *name;
			char      **param_names;
			KukuType_t *param_types;
			int         param_count;
			KukuType_t  return_type;
			AstNode   **body;
			int         body_count;
		} task_def;

		/* NODE_TASK_CALL */
		struct {
			char     *name;
			AstNode **args;
			int       arg_count;
		} task_call;

		/* NODE_GIVE_BACK */
		struct {
			AstNode *expr;
		} give_back;

		/* NODE_FIELD_ACCESS, NODE_ASSIGN */
		struct {
			char    *object;
			char    *field;
			AstNode *value; /* NULL for field access, set for assign
			                 */
			KukuType_t annotation; /* NODE_ASSIGN only */
		} field;
	};
};

#endif
