#ifndef CODEGEN_H
#define CODEGEN_H

#include "ast.h"
#include <stdio.h>

/*
 * Write program as C11 source to out. The program must have passed
 * sema_check(). The result includes runtime.h and links with runtime.c.
 * Returns 0, or -1 if writing failed.
 *
 * An LLVM IR backend would sit next to this as codegen_llvm().
 */
int codegen_c(const AstNode *program, FILE *out);

#endif
