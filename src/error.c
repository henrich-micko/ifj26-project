/*
 * IFJ26 compiler, team xsestas00
 * error.c: implementacia funkcie error_exit, vypis chyby na stderr a ukoncenie
 * Authors: xmickoh00 (Henrich Mičko), xsestas00 (Šimon Šesták)
 */

#include <stdio.h>
#include <stdlib.h>

#include "error.h"

// Returns a message for a given error code
static const char *get_error_message(const ErrorCode code) {
    switch (code) {
    case ERR_LEXICAL:
        return "lexical error";
    case ERR_SYNTAX:
        return "syntax error";
    case ERR_UNDEFINED:
        return "undefined function, variable or type (or missing @main)";
    case ERR_REDEFINITION:
        return "illegal redefinition of function, variable or type";
    case ERR_PARAMS:
        return "wrong argument count/type (or disallowed @main parameters)";
    case ERR_TYPE:
        return "type compatibility or inference error";
    case ERR_IMMUTABLE:
        return "write to immutable variable or function parameter";
    case ERR_SEMANTIC:
        return "semantic error";
    case ERR_INTERNAL:
        return "internal compiler error";
    default:
        return "unknown error";
    }
}

_Noreturn void error_exit(const ErrorCode code, const int line, const int col) {
    if (line > 0) {
        fprintf(stderr, "error: %s at line %d, column %d (code %d)\n", get_error_message(code), line, col, code);
    } else {
        fprintf(stderr, "error: %s (code %d)\n", get_error_message(code), code);
    }

    exit(code);
}
