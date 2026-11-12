/*
 * IFJ26 compiler, team xsestas00
 * error.h: deklaracia funkcie error_exit a navratovych kodov
 * Authors: xmickoh00 (Henrich Mičko), xsestas00 (Šimon Šesták)
 */

#ifndef ERROR_H
#define ERROR_H

typedef enum {
    ERR_LEXICAL = 1,      // bad lexeme, comment or indentation structure
    ERR_SYNTAX = 2,       // bad syntax, missing prolog, disallowed construct
    ERR_UNDEFINED = 3,    // undefined function/variable/type, missing @main
    ERR_REDEFINITION = 4, // disallowed redefinition of function/variable/type
    ERR_PARAMS = 5,       // wrong argument count/type, disallowed @main parameters
    ERR_TYPE = 6,         // type compatibility or inference error
    ERR_IMMUTABLE = 7,    // write to val or to a function's formal parameter
    ERR_SEMANTIC = 10,    // other semantic errors (bad return, non-exhaustive match, zero-step range)
    ERR_INTERNAL = 99     // internal compiler error, unaffected by input program
} ErrorCode;

// Prints an error to stderr and exits the translator with an exit code.
_Noreturn void error_exit(ErrorCode code, int line, int col);

#endif
