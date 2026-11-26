/*
 * IFJ26 compiler, team xsestas00
 * codegen.h: IFJcode26 code generator header
 * Author: xdrtild00 (Daniel Drtil)
 */

#ifndef CODEGEN_H
#define CODEGEN_H

typedef struct node node;

void generate_code(const node *program);

#endif
