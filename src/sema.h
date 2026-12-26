#ifndef SEMA_H
#define SEMA_H

#include "ast.h"

/* Walk the AST, check types and scoping.
 * Writes the resolved ktype into every expression node.
 * Returns the number of errors found (0 = success). */
int sema_check(AstNode *program);

#endif
