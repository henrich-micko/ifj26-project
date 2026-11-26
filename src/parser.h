/*
 * IFJ26 compiler, team xsestas00
 * parser.h: recursive-descent parser interface
 * Author: xdrtild00 (Daniel Drtil)
 */

#ifndef PARSER_H
#define PARSER_H

#include "token.h"

typedef struct node node;
typedef struct parser parser;

struct parser {
    Token *tokens; // token array
    int ntoks;     // number of tokens
    int pos;       // index of the current token
};

node *parse_program(parser *p);
node *parse_call(parser *p);

#endif
