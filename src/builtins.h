#ifndef BUILTINS_H
#define BUILTINS_H

#include "ast.h"

/*
 * Tasks the language provides. sema checks calls against this table and
 * the backend takes the C function from it. A name with several parameter
 * types has one row for each.
 */
typedef struct {
	const char *name;
	KukuType_t  param;
	KukuType_t  result;
	const char *c_name; /* in runtime.c */
} Builtin;

/* first row called name, or NULL: tells whether the name is reserved */
const Builtin *builtin_named(const char *name);

/* the row for name taking param, or NULL */
const Builtin *builtin_for(const char *name, KukuType_t param);

/* fill out with the types name accepts and return how many, at most max */
int builtin_params(const char *name, KukuType_t *out, int max);

#endif
