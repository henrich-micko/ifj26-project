#include <stdio.h>
#include <stdlib.h>

#include "expr.h"

// using a temporary body for now - will be replaced by the precedence analysis (token.h, ast.h and parser.h don't exist yet). It exits with 99 instead of calling error_exit (we don't yet have error.h)
node *parse_expression(parser *p) {
    (void)p;
    fprintf(stderr, "expr: not implemented yet\n");
    exit(99);
}
