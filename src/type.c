/*
 * IFJ26 compiler, team xsestas00
 * type.c: pomocne operacie nad typmi jazyka IFJ26
 * Authors: xmickoh00 (Henrich Micko)
 */

#include "type.h"

// name of the type as it is written in the source, for error messages
const char *type_name(Type type) {
    switch (type) {
    case TYPE_INT:
        return "Int";
    case TYPE_DOUBLE:
        return "Double";
    case TYPE_STRING:
        return "String";
    case TYPE_UNIT:
        return "Unit";
    case TYPE_BOOLEAN:
        return "Boolean";
    case TYPE_ANY:
        return "Any";
    case TYPE_UNKNOWN:
        return "unknown";
    }
    return "unknown";
}

// converts a type keyword token to a Type, any other token is TYPE_UNKNOWN
Type type_from_token(TokenType token) {
    switch (token) {
    case TOK_KW_INT:
        return TYPE_INT;
    case TOK_KW_DOUBLE:
        return TYPE_DOUBLE;
    case TOK_KW_STRING:
        return TYPE_STRING;
    case TOK_KW_UNIT:
        return TYPE_UNIT;
    default:
        return TYPE_UNKNOWN; // TOK_EOF means the type was omitted
    }
}

// true if a value of type from can be used where type to is expected
bool type_assignable(Type from, Type to) {
    if (from == TYPE_UNKNOWN || to == TYPE_UNKNOWN)
        return false;

    // a built in parameter of type Any takes a value of any type
    if (to == TYPE_ANY)
        return true;

    if (from == to)
        return true;

    return from == TYPE_INT && to == TYPE_DOUBLE; // the only implicit conversion in IFJ26
}
