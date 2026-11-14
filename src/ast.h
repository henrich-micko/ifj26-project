/*
 * IFJ26 compiler, team xsestas00
 * ast.h: abstract syntax tree
 * Author: xdrtild00 (Daniel Drtil)
 */

#ifndef AST_H
#define AST_H

#include <stdint.h>

#include "token.h"

typedef enum {
    NODE_INT,
    NODE_DOUBLE,
    NODE_STRING,
    NODE_IDENT,
    NODE_BINARY,
    NODE_UNARY,
    NODE_CALL,
    NODE_BLOCK,
    NODE_VAL,
    NODE_ASSIGN,
    NODE_IF,
    NODE_WHILE,
    NODE_RETURN,
    NODE_UNIT,
    NODE_FUNC,
    NODE_PROGRAM
} node_kind;

typedef struct node node;

// Formal parameter of a function: `name: type`
typedef struct {
    char *name; // owned
    TokenType type;
} param;

struct node {
    node_kind kind; // selects the valid member of union u
    int line;       // position in source (starting from 1)
    int col;
    union {
        struct {
            int64_t value;
        } int_lit; // NODE_INT
        struct {
            double value;
        } double_lit; // NODE_DOUBLE
        struct {
            char *value;
        } string_lit; // NODE_STRING
        struct {
            char *name;
        } ident; // NODE_IDENT
        struct {
            node *left, *right;
            TokenType op;
        } binary; // NODE_BINARY
        struct {
            node *operand;
            TokenType op;
        } unary; // NODE_UNARY
        struct {
            char *name;
            node **args;
            int argc;
        } call; // NODE_CALL
        struct {
            node **stmts;
            int count;
        } block; // NODE_BLOCK
        struct {
            char *name;
            int is_mutable;
            TokenType type;
            node *init;
        } val; // NODE_VAL (type TOK_EOF = not given)
        struct {
            char *name;
            node *value;
        } assign; // NODE_ASSIGN
        struct {
            node *cond, *then_branch, *else_branch;
        } if_stmt; // else_branch NULL if no else
        struct {
            node *cond, *body;
        } while_stmt; // NODE_WHILE
        struct {
            node *value;
        } ret; // NODE_RETURN (value NULL = bare return)
        struct {
            char *name;
            param *params;
            int param_count;
            TokenType ret_type;
            node *body;
            int is_main;
        } func; // NODE_FUNC (ret_type TOK_EOF = not given; body is a node, NODE_BLOCK or single expression)
        struct {
            node **funcs;
            int count;
        } program; // NODE_PROGRAM (NODE_FUNC items)
    } u;
};

// Constructors. All return a new node (exit with ERR_INTERNAL on malloc failure).
node *node_new_int(int64_t value, int line, int col);
node *node_new_double(double value, int line, int col);
node *node_new_string(const char *value, int line, int col);
node *node_new_ident(const char *name, int line, int col);
node *node_new_binary(TokenType op, node *left, node *right, int line, int col);
node *node_new_unary(TokenType op, node *operand, int line, int col);
node *node_new_call(const char *name, node **args, int argc, int line, int col);
node *node_new_block(node **stmts, int count, int line, int col);
node *node_new_val(const char *name, int is_mutable, TokenType type, node *init, int line, int col);
node *node_new_assign(const char *name, node *value, int line, int col);
node *node_new_if(node *cond, node *then_branch, node *else_branch, int line, int col);
node *node_new_while(node *cond, node *body, int line, int col);
node *node_new_return(node *value, int line, int col);

node *node_new_unit(int line, int col);
// params array (malloc-ed) and its names are owned by the node.
node *node_new_func(const char *name, param *params, int param_count, TokenType ret_type, node *body, int is_main,
                    int line, int col);
node *node_new_program(node **funcs, int count, int line, int col);

// Recursively frees the node, its children and its strings. NULL is allowed.
void node_free(node *n);

#endif
