/*
 * IFJ26 compiler, team xsestas00
 * ast.c: AST constructors and node_free
 * Author: xdrtild00 (Daniel Drtil)
 */

#include <stdlib.h>
#include <string.h>

#include "ast.h"
#include "error.h"

static node *alloc_node(node_kind kind, int line, int col) {
    node *n = calloc(1, sizeof(node));
    if (!n)
        error_exit(ERR_INTERNAL, line, col);
    n->kind = kind;
    n->line = line;
    n->col = col;
    return n;
}

static char *copy_str(const char *s, int line, int col) {
    size_t len = strlen(s) + 1;
    char *p = malloc(len);
    if (!p)
        error_exit(ERR_INTERNAL, line, col);
    memcpy(p, s, len);
    return p;
}

node *node_new_int(int64_t value, int line, int col) {
    node *n = alloc_node(NODE_INT, line, col);
    n->u.int_lit.value = value;
    return n;
}

node *node_new_double(double value, int line, int col) {
    node *n = alloc_node(NODE_DOUBLE, line, col);
    n->u.double_lit.value = value;
    return n;
}

node *node_new_string(const char *value, int line, int col) {
    node *n = alloc_node(NODE_STRING, line, col);
    n->u.string_lit.value = copy_str(value, line, col);
    return n;
}

node *node_new_ident(const char *name, int line, int col) {
    node *n = alloc_node(NODE_IDENT, line, col);
    n->u.ident.name = copy_str(name, line, col);
    return n;
}

node *node_new_binary(TokenType op, node *left, node *right, int line, int col) {
    node *n = alloc_node(NODE_BINARY, line, col);
    n->u.binary.op = op;
    n->u.binary.left = left;
    n->u.binary.right = right;
    return n;
}

node *node_new_unary(TokenType op, node *operand, int line, int col) {
    node *n = alloc_node(NODE_UNARY, line, col);
    n->u.unary.op = op;
    n->u.unary.operand = operand;
    return n;
}

node *node_new_call(const char *name, node **args, int argc, int line, int col) {
    node *n = alloc_node(NODE_CALL, line, col);
    n->u.call.name = copy_str(name, line, col);
    n->u.call.args = args;
    n->u.call.argc = argc;
    return n;
}

node *node_new_block(node **stmts, int count, int line, int col) {
    node *n = alloc_node(NODE_BLOCK, line, col);
    n->u.block.stmts = stmts;
    n->u.block.count = count;
    return n;
}

node *node_new_val(const char *name, int is_mutable, TokenType type, node *init, int line, int col) {
    node *n = alloc_node(NODE_VAL, line, col);
    n->u.val.name = copy_str(name, line, col);
    n->u.val.is_mutable = is_mutable;
    n->u.val.type = type;
    n->u.val.init = init;
    return n;
}

node *node_new_assign(const char *name, node *value, int line, int col) {
    node *n = alloc_node(NODE_ASSIGN, line, col);
    n->u.assign.name = copy_str(name, line, col);
    n->u.assign.value = value;
    return n;
}

node *node_new_if(node *cond, node *then_branch, node *else_branch, int line, int col) {
    node *n = alloc_node(NODE_IF, line, col);
    n->u.if_stmt.cond = cond;
    n->u.if_stmt.then_branch = then_branch;
    n->u.if_stmt.else_branch = else_branch;
    return n;
}

node *node_new_while(node *cond, node *body, int line, int col) {
    node *n = alloc_node(NODE_WHILE, line, col);
    n->u.while_stmt.cond = cond;
    n->u.while_stmt.body = body;
    return n;
}

node *node_new_return(node *value, int line, int col) {
    node *n = alloc_node(NODE_RETURN, line, col);
    n->u.ret.value = value;
    return n;
}

node *node_new_unit(int line, int col) {
    return alloc_node(NODE_UNIT, line, col);
}

node *node_new_func(const char *name, param *params, int param_count, TokenType ret_type, node *body, int is_main,
                    int line, int col) {
    node *n = alloc_node(NODE_FUNC, line, col);
    n->u.func.name = copy_str(name, line, col);
    n->u.func.params = params;
    n->u.func.param_count = param_count;
    n->u.func.ret_type = ret_type;
    n->u.func.body = body;
    n->u.func.is_main = is_main;
    return n;
}

node *node_new_program(node **funcs, int count, int line, int col) {
    node *n = alloc_node(NODE_PROGRAM, line, col);
    n->u.program.funcs = funcs;
    n->u.program.count = count;
    return n;
}

void node_free(node *n) {
    if (!n)
        return;
    switch (n->kind) {
    case NODE_INT:
    case NODE_DOUBLE:
    case NODE_UNIT:
        break;
    case NODE_FUNC:
        for (int i = 0; i < n->u.func.param_count; i++)
            free(n->u.func.params[i].name);
        free(n->u.func.params);
        free(n->u.func.name);
        node_free(n->u.func.body);
        break;
    case NODE_PROGRAM:
        for (int i = 0; i < n->u.program.count; i++)
            node_free(n->u.program.funcs[i]);
        free(n->u.program.funcs);
        break;
    case NODE_STRING:
        free(n->u.string_lit.value);
        break;
    case NODE_IDENT:
        free(n->u.ident.name);
        break;
    case NODE_BINARY:
        node_free(n->u.binary.left);
        node_free(n->u.binary.right);
        break;
    case NODE_UNARY:
        node_free(n->u.unary.operand);
        break;
    case NODE_CALL:
        for (int i = 0; i < n->u.call.argc; i++)
            node_free(n->u.call.args[i]);
        free(n->u.call.args);
        free(n->u.call.name);
        break;
    case NODE_BLOCK:
        for (int i = 0; i < n->u.block.count; i++)
            node_free(n->u.block.stmts[i]);
        free(n->u.block.stmts);
        break;
    case NODE_VAL:
        free(n->u.val.name);
        node_free(n->u.val.init);
        break;
    case NODE_ASSIGN:
        free(n->u.assign.name);
        node_free(n->u.assign.value);
        break;
    case NODE_IF:
        node_free(n->u.if_stmt.cond);
        node_free(n->u.if_stmt.then_branch);
        node_free(n->u.if_stmt.else_branch);
        break;
    case NODE_WHILE:
        node_free(n->u.while_stmt.cond);
        node_free(n->u.while_stmt.body);
        break;
    case NODE_RETURN:
        node_free(n->u.ret.value);
        break;
    }
    free(n);
}
