/*
 * IFJ26 compiler, team xsestas00
 * type.h: reprezentacia typov jazyka IFJ26
 * Authors: xmickoh00 (Henrich Micko)
 */

#ifndef TYPE_H
#define TYPE_H

#include <stdbool.h>

#include "token.h"

typedef enum { TYPE_UNKNOWN = 0, TYPE_INT, TYPE_DOUBLE, TYPE_STRING, TYPE_UNIT, TYPE_BOOLEAN, TYPE_ANY } Type;

// name of the type as it is written in the source, for error messages
const char *type_name(Type type);

// converts a type keyword token to a Type, any other token is TYPE_UNKNOWN
Type type_from_token(TokenType token);

// true if a value of type from can be used where type to is expected
bool type_assignable(Type from, Type to);

#endif
