/*
 * IFJ26 compiler, team xsestas00
 * codegen.h: interface of the IFJcode26 generator
 * Authors: none (see the AI declaration in codegen.c)
 */

#ifndef CODEGEN_H
#define CODEGEN_H

#include <stdio.h>

#include "ast.h"

// Generates IFJcode26 for the whole program and writes it to out.
// The AST is only read, never modified. On an internal inconsistency it calls
// error_exit(ERR_INTERNAL, ...); a program without exactly one @main is
// reported as ERR_UNDEFINED / ERR_REDEFINITION.
void codegen_program(node *program, FILE *out);

#endif
