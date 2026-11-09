#ifndef EXPR_H
#define EXPR_H

typedef struct node node;
typedef struct parser parser;

node *parse_expression(parser *p);

#endif

