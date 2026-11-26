/*
 * IFJ26 compiler, team xsestas00
 * codegen.c: stack-based IFJcode26 code generator
 * Author: xdrtild00 (Daniel Drtil)
 */

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ast.h"
#include "codegen.h"
#include "error.h"
#include "symtable.h"
#include "type.h"

typedef struct local_var {
    char *emitted;
    struct local_var *next;
} local_var;

typedef struct {
    symtable *sym;
    int label_counter;
    Type cur_ret_type;
    local_var *locals;
    char *body_buf;
    size_t body_len;
    size_t body_cap;
    int buffering;
} codegen_ctx;

static int next_label(codegen_ctx *ctx) {
    return ctx->label_counter++;
}

static void body_append(codegen_ctx *ctx, const char *s) {
    size_t n = strlen(s);
    if (ctx->body_len + n + 1 > ctx->body_cap) {
        size_t cap = ctx->body_cap == 0 ? 4096 : ctx->body_cap;
        while (cap < ctx->body_len + n + 1) {
            cap *= 2;
        }
        char *p = realloc(ctx->body_buf, cap);
        if (!p) {
            error_exit(ERR_INTERNAL, 0, 0);
        }
        ctx->body_buf = p;
        ctx->body_cap = cap;
    }
    memcpy(ctx->body_buf + ctx->body_len, s, n + 1);
    ctx->body_len += n;
}

static void emit(codegen_ctx *ctx, const char *fmt, ...) {
    char line[65536];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    if (n < 0 || (size_t)n >= sizeof(line)) {
        error_exit(ERR_INTERNAL, 0, 0);
    }
    if (ctx->buffering) {
        body_append(ctx, line);
        body_append(ctx, "\n");
    } else {
        fputs(line, stdout);
        putchar('\n');
    }
}

static void emit_push_string(codegen_ctx *ctx, const char *s) {
    char line[65536];
    int n = snprintf(line, sizeof(line), "PUSHS string@");
    if (n < 0 || (size_t)n >= sizeof(line)) {
        error_exit(ERR_INTERNAL, 0, 0);
    }
    size_t used = (size_t)n;
    for (const unsigned char *p = (const unsigned char *)s; *p != '\0'; p++) {
        char piece[8];
        int k;
        if (*p <= 32 || *p == 35 || *p == 92) {
            k = snprintf(piece, sizeof(piece), "\\%03d", (int)*p);
        } else {
            piece[0] = (char)*p;
            piece[1] = '\0';
            k = 1;
        }
        if (used + (size_t)k + 1 > sizeof(line)) {
            error_exit(ERR_INTERNAL, 0, 0);
        }
        memcpy(line + used, piece, (size_t)k + 1);
        used += (size_t)k;
    }
    emit(ctx, "%s", line);
}

static void record_local(codegen_ctx *ctx, const char *name, int id) {
    char buf[128];
    int n = snprintf(buf, sizeof(buf), "%s$%d", name, id);
    if (n < 0 || (size_t)n >= sizeof(buf)) {
        error_exit(ERR_INTERNAL, 0, 0);
    }
    local_var *lv = malloc(sizeof(*lv));
    if (!lv) {
        error_exit(ERR_INTERNAL, 0, 0);
    }
    lv->emitted = malloc((size_t)n + 1);
    if (!lv->emitted) {
        error_exit(ERR_INTERNAL, 0, 0);
    }
    memcpy(lv->emitted, buf, (size_t)n + 1);
    lv->next = ctx->locals;
    ctx->locals = lv;
}

static void free_locals(codegen_ctx *ctx) {
    local_var *lv = ctx->locals;
    while (lv) {
        local_var *next = lv->next;
        free(lv->emitted);
        free(lv);
        lv = next;
    }
    ctx->locals = NULL;
}

static Type infer_type(codegen_ctx *ctx, const node *n) {
    if (!n) {
        return TYPE_UNKNOWN;
    }
    switch (n->kind) {
    case NODE_INT:
        return TYPE_INT;
    case NODE_DOUBLE:
        return TYPE_DOUBLE;
    case NODE_STRING:
        return TYPE_STRING;
    case NODE_UNIT:
        return TYPE_UNIT;
    case NODE_IDENT: {
        Symbol *s = symtable_find_var(ctx->sym, n->u.ident.name);
        return s ? s->type : TYPE_UNKNOWN;
    }
    case NODE_UNARY:
        return infer_type(ctx, n->u.unary.operand);
    case NODE_BINARY: {
        TokenType op = n->u.binary.op;
        if (op == TOK_LT || op == TOK_LE || op == TOK_GT || op == TOK_GE || op == TOK_EQ || op == TOK_NEQ) {
            return TYPE_BOOLEAN;
        }
        Type lt = infer_type(ctx, n->u.binary.left);
        Type rt = infer_type(ctx, n->u.binary.right);
        if (lt == TYPE_STRING || rt == TYPE_STRING) {
            return TYPE_STRING;
        }
        if (lt == TYPE_DOUBLE || rt == TYPE_DOUBLE) {
            return TYPE_DOUBLE;
        }
        return TYPE_INT;
    }
    case NODE_CALL: {
        const char *name = n->u.call.name;
        if (strcmp(name, "print") == 0)
            return TYPE_UNIT;
        if (strcmp(name, "readLine") == 0 || strcmp(name, "toStr") == 0 || strcmp(name, "subStr") == 0 ||
            strcmp(name, "chr") == 0)
            return TYPE_STRING;
        if (strcmp(name, "readInt") == 0 || strcmp(name, "toInt") == 0 || strcmp(name, "strLength") == 0 ||
            strcmp(name, "ord") == 0)
            return TYPE_INT;
        if (strcmp(name, "readDouble") == 0)
            return TYPE_DOUBLE;
        FuncSymbol *fn = symtable_find_func(ctx->sym, name);
        return fn ? fn->ret_type : TYPE_UNKNOWN;
    }
    default:
        return TYPE_UNKNOWN;
    }
}

static Type gen_expr(codegen_ctx *ctx, const node *expr);
static void gen_stmt(codegen_ctx *ctx, const node *stmt);
static void gen_block(codegen_ctx *ctx, const node *block, int new_scope);

static int is_numeric(Type t) {
    return t == TYPE_INT || t == TYPE_DOUBLE;
}

static void check_builtin_argc(const node *call, int expected) {
    if (call->u.call.argc != expected) {
        error_exit(ERR_PARAMS, call->line, call->col);
    }
}

static Type gen_builtin_call(codegen_ctx *ctx, const node *call) {
    const char *name = call->u.call.name;

    if (strcmp(name, "print") == 0) {
        check_builtin_argc(call, 1);
        Type t = gen_expr(ctx, call->u.call.args[0]);
        if (t == TYPE_BOOLEAN || t == TYPE_UNKNOWN) {
            error_exit(ERR_PARAMS, call->u.call.args[0]->line, call->u.call.args[0]->col);
        }
        emit(ctx, "POPS GF@%%op1");
        if (t == TYPE_UNIT) {
            emit(ctx, "WRITE string@()");
        } else {
            emit(ctx, "WRITE GF@%%op1");
        }
        emit(ctx, "PUSHS nil@nil");
        return TYPE_UNIT;
    }

    if (strcmp(name, "readLine") == 0) {
        check_builtin_argc(call, 0);
        int id = next_label(ctx);
        emit(ctx, "READ GF@%%op1 string");
        emit(ctx, "TYPE GF@%%tmp GF@%%op1");
        emit(ctx, "JUMPIFNEQ $rl_ok_%d GF@%%tmp string@nil", id);
        emit(ctx, "MOVE GF@%%op1 string@");
        emit(ctx, "LABEL $rl_ok_%d", id);
        emit(ctx, "PUSHS GF@%%op1");
        return TYPE_STRING;
    }

    if (strcmp(name, "readInt") == 0) {
        check_builtin_argc(call, 0);
        int id = next_label(ctx);
        emit(ctx, "READ GF@%%op1 int");
        emit(ctx, "TYPE GF@%%tmp GF@%%op1");
        emit(ctx, "JUMPIFNEQ $ri_ok_%d GF@%%tmp string@nil", id);
        emit(ctx, "MOVE GF@%%op1 int@0");
        emit(ctx, "LABEL $ri_ok_%d", id);
        emit(ctx, "PUSHS GF@%%op1");
        return TYPE_INT;
    }

    if (strcmp(name, "readDouble") == 0) {
        check_builtin_argc(call, 0);
        int id = next_label(ctx);
        emit(ctx, "READ GF@%%op1 float");
        emit(ctx, "TYPE GF@%%tmp GF@%%op1");
        emit(ctx, "JUMPIFNEQ $rd_ok_%d GF@%%tmp string@nil", id);
        emit(ctx, "MOVE GF@%%op1 float@0x0p+0");
        emit(ctx, "LABEL $rd_ok_%d", id);
        emit(ctx, "PUSHS GF@%%op1");
        return TYPE_DOUBLE;
    }

    if (strcmp(name, "toStr") == 0) {
        check_builtin_argc(call, 1);
        Type t = gen_expr(ctx, call->u.call.args[0]);
        if (t == TYPE_BOOLEAN || t == TYPE_UNKNOWN) {
            error_exit(ERR_PARAMS, call->u.call.args[0]->line, call->u.call.args[0]->col);
        }
        emit(ctx, "POPS GF@%%op1");
        if (t == TYPE_INT) {
            emit(ctx, "INT2STR GF@%%op1 GF@%%op1");
        } else if (t == TYPE_DOUBLE) {
            emit(ctx, "FLOAT2STR GF@%%op1 GF@%%op1");
        } else if (t == TYPE_UNIT) {
            emit(ctx, "MOVE GF@%%op1 string@()");
        }
        emit(ctx, "PUSHS GF@%%op1");
        return TYPE_STRING;
    }

    if (strcmp(name, "toInt") == 0) {
        check_builtin_argc(call, 1);
        Type t = gen_expr(ctx, call->u.call.args[0]);
        if (!type_assignable(t, TYPE_DOUBLE)) {
            error_exit(ERR_PARAMS, call->u.call.args[0]->line, call->u.call.args[0]->col);
        }
        if (t == TYPE_INT) {
            emit(ctx, "INT2FLOATS");
        }
        emit(ctx, "FLOAT2INTS");
        return TYPE_INT;
    }

    if (strcmp(name, "strLength") == 0) {
        check_builtin_argc(call, 1);
        Type t = gen_expr(ctx, call->u.call.args[0]);
        if (t != TYPE_STRING) {
            error_exit(ERR_PARAMS, call->u.call.args[0]->line, call->u.call.args[0]->col);
        }
        emit(ctx, "POPS GF@%%op1");
        emit(ctx, "STRLEN GF@%%op1 GF@%%op1");
        emit(ctx, "PUSHS GF@%%op1");
        return TYPE_INT;
    }

    if (strcmp(name, "ord") == 0) {
        check_builtin_argc(call, 2);
        int id = next_label(ctx);
        Type t0 = gen_expr(ctx, call->u.call.args[0]);
        Type t1 = gen_expr(ctx, call->u.call.args[1]);
        if (t0 != TYPE_STRING) {
            error_exit(ERR_PARAMS, call->u.call.args[0]->line, call->u.call.args[0]->col);
        }
        if (t1 != TYPE_INT) {
            error_exit(ERR_PARAMS, call->u.call.args[1]->line, call->u.call.args[1]->col);
        }
        emit(ctx, "POPS GF@%%op2");
        emit(ctx, "POPS GF@%%op1");
        emit(ctx, "JUMPIFEQ $ord_oob_%d GF@%%op1 string@", id);
        emit(ctx, "LT GF@%%cond GF@%%op2 int@0");
        emit(ctx, "JUMPIFEQ $ord_oob_%d GF@%%cond bool@true", id);
        emit(ctx, "STRLEN GF@%%tmp GF@%%op1");
        emit(ctx, "LT GF@%%cond GF@%%op2 GF@%%tmp");
        emit(ctx, "JUMPIFNEQ $ord_oob_%d GF@%%cond bool@true", id);
        emit(ctx, "STRI2INT GF@%%tmp GF@%%op1 GF@%%op2");
        emit(ctx, "PUSHS GF@%%tmp");
        emit(ctx, "JUMP $ord_end_%d", id);
        emit(ctx, "LABEL $ord_oob_%d", id);
        emit(ctx, "PUSHS int@-1");
        emit(ctx, "LABEL $ord_end_%d", id);
        return TYPE_INT;
    }

    if (strcmp(name, "chr") == 0) {
        check_builtin_argc(call, 1);
        Type t = gen_expr(ctx, call->u.call.args[0]);
        if (t != TYPE_INT) {
            error_exit(ERR_PARAMS, call->u.call.args[0]->line, call->u.call.args[0]->col);
        }
        emit(ctx, "INT2CHARS");
        return TYPE_STRING;
    }

    if (strcmp(name, "subStr") == 0) {
        check_builtin_argc(call, 3);
        int id = next_label(ctx);
        Type t0 = gen_expr(ctx, call->u.call.args[0]);
        Type t1 = gen_expr(ctx, call->u.call.args[1]);
        Type t2 = gen_expr(ctx, call->u.call.args[2]);
        if (t0 != TYPE_STRING) {
            error_exit(ERR_PARAMS, call->u.call.args[0]->line, call->u.call.args[0]->col);
        }
        if (t1 != TYPE_INT) {
            error_exit(ERR_PARAMS, call->u.call.args[1]->line, call->u.call.args[1]->col);
        }
        if (t2 != TYPE_INT) {
            error_exit(ERR_PARAMS, call->u.call.args[2]->line, call->u.call.args[2]->col);
        }
        emit(ctx, "POPS GF@%%tmp");
        emit(ctx, "POPS GF@%%op2");
        emit(ctx, "POPS GF@%%op1");

        emit(ctx, "LT GF@%%cond GF@%%op2 int@0");
        emit(ctx, "JUMPIFEQ $sub_err_%d GF@%%cond bool@true", id);
        emit(ctx, "LT GF@%%cond GF@%%tmp int@0");
        emit(ctx, "JUMPIFEQ $sub_err_%d GF@%%cond bool@true", id);
        emit(ctx, "GT GF@%%cond GF@%%op2 GF@%%tmp");
        emit(ctx, "JUMPIFEQ $sub_err_%d GF@%%cond bool@true", id);
        emit(ctx, "STRLEN GF@%%retval GF@%%op1");
        emit(ctx, "LT GF@%%cond GF@%%op2 GF@%%retval");
        emit(ctx, "JUMPIFNEQ $sub_err_%d GF@%%cond bool@true", id);
        emit(ctx, "GT GF@%%cond GF@%%tmp GF@%%retval");
        emit(ctx, "JUMPIFEQ $sub_err_%d GF@%%cond bool@true", id);

        emit(ctx, "MOVE GF@%%retval string@");
        emit(ctx, "LABEL $sub_loop_%d", id);
        emit(ctx, "LT GF@%%cond GF@%%op2 GF@%%tmp");
        emit(ctx, "JUMPIFNEQ $sub_done_%d GF@%%cond bool@true", id);
        emit(ctx, "GETCHAR GF@%%cond GF@%%op1 GF@%%op2");
        emit(ctx, "CONCAT GF@%%retval GF@%%retval GF@%%cond");
        emit(ctx, "ADD GF@%%op2 GF@%%op2 int@1");
        emit(ctx, "JUMP $sub_loop_%d", id);

        emit(ctx, "LABEL $sub_err_%d", id);
        emit(ctx, "EXIT int@40");
        emit(ctx, "LABEL $sub_done_%d", id);
        emit(ctx, "PUSHS GF@%%retval");
        return TYPE_STRING;
    }

    return TYPE_UNKNOWN;
}

static int is_builtin(const char *name) {
    return strcmp(name, "print") == 0 || strcmp(name, "readLine") == 0 || strcmp(name, "readInt") == 0 ||
           strcmp(name, "readDouble") == 0 || strcmp(name, "toStr") == 0 || strcmp(name, "toInt") == 0 ||
           strcmp(name, "strLength") == 0 || strcmp(name, "subStr") == 0 || strcmp(name, "ord") == 0 ||
           strcmp(name, "chr") == 0;
}

static Type gen_call_expr(codegen_ctx *ctx, const node *call) {
    if (is_builtin(call->u.call.name)) {
        return gen_builtin_call(ctx, call);
    }

    FuncSymbol *fn = symtable_find_func(ctx->sym, call->u.call.name);
    if (!fn) {
        error_exit(ERR_UNDEFINED, call->line, call->col);
    }
    if (call->u.call.argc != fn->param_count) {
        error_exit(ERR_PARAMS, call->line, call->col);
    }
    for (int i = 0; i < call->u.call.argc; i++) {
        Type at = gen_expr(ctx, call->u.call.args[i]);
        if (!type_assignable(at, fn->params[i].type)) {
            error_exit(ERR_PARAMS, call->u.call.args[i]->line, call->u.call.args[i]->col);
        }
        if (at == TYPE_INT && fn->params[i].type == TYPE_DOUBLE) {
            emit(ctx, "INT2FLOATS");
        }
    }
    emit(ctx, "CALL $fn_%s", call->u.call.name);
    emit(ctx, "PUSHS GF@%%retval");
    return fn->ret_type;
}

static Type gen_expr(codegen_ctx *ctx, const node *expr) {
    switch (expr->kind) {
    case NODE_INT:
        emit(ctx, "PUSHS int@%lld", (long long)expr->u.int_lit.value);
        return TYPE_INT;

    case NODE_DOUBLE:
        emit(ctx, "PUSHS float@%a", expr->u.double_lit.value);
        return TYPE_DOUBLE;

    case NODE_STRING:
        emit_push_string(ctx, expr->u.string_lit.value);
        return TYPE_STRING;

    case NODE_UNIT:
        emit(ctx, "PUSHS nil@nil");
        return TYPE_UNIT;

    case NODE_IDENT: {
        Symbol *s = symtable_find_var(ctx->sym, expr->u.ident.name);
        if (!s) {
            error_exit(ERR_UNDEFINED, expr->line, expr->col);
        }
        emit(ctx, "PUSHS LF@%s$%d", s->name, s->id);
        return s->type;
    }

    case NODE_CALL:
        return gen_call_expr(ctx, expr);

    case NODE_UNARY: {
        Type t = gen_expr(ctx, expr->u.unary.operand);
        if (!is_numeric(t)) {
            error_exit(ERR_TYPE, expr->line, expr->col);
        }
        if (expr->u.unary.op == TOK_MINUS) {
            emit(ctx, "POPS GF@%%op1");
            if (t == TYPE_DOUBLE) {
                emit(ctx, "SUB GF@%%op1 float@0x0p+0 GF@%%op1");
            } else {
                emit(ctx, "SUB GF@%%op1 int@0 GF@%%op1");
            }
            emit(ctx, "PUSHS GF@%%op1");
        }
        return t;
    }

    case NODE_BINARY: {
        TokenType op = expr->u.binary.op;
        Type lt = gen_expr(ctx, expr->u.binary.left);
        Type rt = infer_type(ctx, expr->u.binary.right);

        if (lt == TYPE_INT && rt == TYPE_DOUBLE) {
            emit(ctx, "INT2FLOATS");
        }
        Type actual_rt = gen_expr(ctx, expr->u.binary.right);

        if (lt == TYPE_BOOLEAN || actual_rt == TYPE_BOOLEAN || lt == TYPE_UNKNOWN || actual_rt == TYPE_UNKNOWN) {
            error_exit(ERR_TYPE, expr->line, expr->col);
        }

        if (op == TOK_PLUS && lt == TYPE_STRING && actual_rt == TYPE_STRING) {
            emit(ctx, "POPS GF@%%op2");
            emit(ctx, "POPS GF@%%op1");
            emit(ctx, "CONCAT GF@%%op1 GF@%%op1 GF@%%op2");
            emit(ctx, "PUSHS GF@%%op1");
            return TYPE_STRING;
        }

        if (op == TOK_PLUS || op == TOK_MINUS || op == TOK_MUL || op == TOK_DIV) {
            if (!is_numeric(lt) || !is_numeric(actual_rt)) {
                error_exit(ERR_TYPE, expr->line, expr->col);
            }
        } else if (op == TOK_LT || op == TOK_LE || op == TOK_GT || op == TOK_GE) {
            if (!((lt == TYPE_STRING && actual_rt == TYPE_STRING) || (is_numeric(lt) && is_numeric(actual_rt)))) {
                error_exit(ERR_TYPE, expr->line, expr->col);
            }
        } else if (op == TOK_EQ || op == TOK_NEQ) {
            if (!((lt == TYPE_STRING && actual_rt == TYPE_STRING) || (lt == TYPE_UNIT && actual_rt == TYPE_UNIT) ||
                  (is_numeric(lt) && is_numeric(actual_rt)))) {
                error_exit(ERR_TYPE, expr->line, expr->col);
            }
        }

        if (lt == TYPE_DOUBLE && actual_rt == TYPE_INT) {
            emit(ctx, "INT2FLOATS");
        }

        Type res_type = (lt == TYPE_DOUBLE || actual_rt == TYPE_DOUBLE) ? TYPE_DOUBLE : lt;

        switch (op) {
        case TOK_PLUS:
            emit(ctx, "ADDS");
            return res_type;
        case TOK_MINUS:
            emit(ctx, "SUBS");
            return res_type;
        case TOK_MUL:
            emit(ctx, "MULS");
            return res_type;
        case TOK_DIV:
            emit(ctx, res_type == TYPE_DOUBLE ? "DIVS" : "IDIVS");
            return res_type;
        case TOK_LT:
            emit(ctx, "LTS");
            return TYPE_BOOLEAN;
        case TOK_GT:
            emit(ctx, "GTS");
            return TYPE_BOOLEAN;
        case TOK_EQ:
            emit(ctx, "EQS");
            return TYPE_BOOLEAN;
        case TOK_NEQ:
            emit(ctx, "EQS");
            emit(ctx, "NOTS");
            return TYPE_BOOLEAN;
        case TOK_LE:
            emit(ctx, "GTS");
            emit(ctx, "NOTS");
            return TYPE_BOOLEAN;
        case TOK_GE:
            emit(ctx, "LTS");
            emit(ctx, "NOTS");
            return TYPE_BOOLEAN;
        default:
            error_exit(ERR_INTERNAL, expr->line, expr->col);
        }
    }

    default:
        error_exit(ERR_INTERNAL, expr->line, expr->col);
    }
}

static void gen_val(codegen_ctx *ctx, const node *stmt) {
    Type init_t = gen_expr(ctx, stmt->u.val.init);
    if (init_t == TYPE_BOOLEAN || init_t == TYPE_UNKNOWN) {
        error_exit(ERR_TYPE, stmt->line, stmt->col);
    }
    Type decl_t = (stmt->u.val.type != TOK_EOF) ? type_from_token(stmt->u.val.type) : init_t;
    if (stmt->u.val.type != TOK_EOF && !type_assignable(init_t, decl_t)) {
        error_exit(ERR_TYPE, stmt->line, stmt->col);
    }
    if (init_t == TYPE_INT && decl_t == TYPE_DOUBLE) {
        emit(ctx, "INT2FLOATS");
    }

    Symbol *s = symtable_add_var(ctx->sym, stmt->u.val.name, decl_t, stmt->u.val.is_mutable != 0, SYM_VAR);
    if (!s) {
        error_exit(ERR_REDEFINITION, stmt->line, stmt->col);
    }
    record_local(ctx, s->name, s->id);
    emit(ctx, "POPS LF@%s$%d", s->name, s->id);
}

static void gen_assign(codegen_ctx *ctx, const node *stmt) {
    Symbol *s = symtable_find_var(ctx->sym, stmt->u.assign.name);
    if (!s) {
        error_exit(ERR_UNDEFINED, stmt->line, stmt->col);
    }
    if (!s->is_mutable) {
        error_exit(ERR_IMMUTABLE, stmt->line, stmt->col);
    }
    Type vt = gen_expr(ctx, stmt->u.assign.value);
    if (!type_assignable(vt, s->type)) {
        error_exit(ERR_TYPE, stmt->line, stmt->col);
    }
    if (vt == TYPE_INT && s->type == TYPE_DOUBLE) {
        emit(ctx, "INT2FLOATS");
    }
    emit(ctx, "POPS LF@%s$%d", s->name, s->id);
}

static void gen_if(codegen_ctx *ctx, const node *stmt) {
    int id = next_label(ctx);

    Type cond_t = gen_expr(ctx, stmt->u.if_stmt.cond);
    if (cond_t != TYPE_BOOLEAN) {
        error_exit(ERR_TYPE, stmt->u.if_stmt.cond->line, stmt->u.if_stmt.cond->col);
    }
    emit(ctx, "POPS GF@%%cond");
    emit(ctx, "JUMPIFNEQ $if_else_%d GF@%%cond bool@true", id);

    gen_stmt(ctx, stmt->u.if_stmt.then_branch);
    emit(ctx, "JUMP $if_end_%d", id);

    emit(ctx, "LABEL $if_else_%d", id);
    if (stmt->u.if_stmt.else_branch) {
        gen_stmt(ctx, stmt->u.if_stmt.else_branch);
    }

    emit(ctx, "LABEL $if_end_%d", id);
}

static void gen_while(codegen_ctx *ctx, const node *stmt) {
    int id = next_label(ctx);

    emit(ctx, "LABEL $while_start_%d", id);
    Type cond_t = gen_expr(ctx, stmt->u.while_stmt.cond);
    if (cond_t != TYPE_BOOLEAN) {
        error_exit(ERR_TYPE, stmt->u.while_stmt.cond->line, stmt->u.while_stmt.cond->col);
    }
    emit(ctx, "POPS GF@%%cond");
    emit(ctx, "JUMPIFNEQ $while_end_%d GF@%%cond bool@true", id);

    gen_stmt(ctx, stmt->u.while_stmt.body);
    emit(ctx, "JUMP $while_start_%d", id);

    emit(ctx, "LABEL $while_end_%d", id);
}

static void gen_return(codegen_ctx *ctx, const node *stmt, Type fn_ret_type) {
    if (fn_ret_type == TYPE_UNKNOWN) {
        error_exit(ERR_TYPE, stmt->line, stmt->col);
    }
    if (stmt->u.ret.value) {
        Type rt = gen_expr(ctx, stmt->u.ret.value);
        if (fn_ret_type != TYPE_UNIT && !type_assignable(rt, fn_ret_type)) {
            error_exit(ERR_TYPE, stmt->line, stmt->col);
        }
        if (rt == TYPE_INT && fn_ret_type == TYPE_DOUBLE) {
            emit(ctx, "INT2FLOATS");
        }
        emit(ctx, "POPS GF@%%retval");
        if (fn_ret_type == TYPE_UNIT) {
            emit(ctx, "MOVE GF@%%retval nil@nil");
        }
    } else {
        if (fn_ret_type != TYPE_UNIT) {
            error_exit(ERR_SEMANTIC, stmt->line, stmt->col);
        }
        emit(ctx, "MOVE GF@%%retval nil@nil");
    }
    emit(ctx, "POPFRAME");
    emit(ctx, "RETURN");
}

static void gen_stmt(codegen_ctx *ctx, const node *stmt) {
    if (!stmt) {
        return;
    }

    switch (stmt->kind) {
    case NODE_BLOCK:
        gen_block(ctx, stmt, 1);
        break;
    case NODE_VAL:
        gen_val(ctx, stmt);
        break;
    case NODE_ASSIGN:
        gen_assign(ctx, stmt);
        break;
    case NODE_IF:
        gen_if(ctx, stmt);
        break;
    case NODE_WHILE:
        gen_while(ctx, stmt);
        break;
    case NODE_RETURN:
        gen_return(ctx, stmt, ctx->cur_ret_type);
        break;
    default:
        gen_expr(ctx, stmt);
        emit(ctx, "POPS GF@%%tmp");
        break;
    }
}

static void gen_block(codegen_ctx *ctx, const node *block, int new_scope) {
    if (new_scope) {
        symtable_push_scope(ctx->sym);
    }
    for (int i = 0; i < block->u.block.count; i++) {
        gen_stmt(ctx, block->u.block.stmts[i]);
    }
    if (new_scope) {
        symtable_pop_scope(ctx->sym);
    }
}

static int always_returns(const node *n) {
    if (!n) {
        return 0;
    }
    if (n->kind == NODE_RETURN) {
        return 1;
    }
    if (n->kind == NODE_IF) {
        return always_returns(n->u.if_stmt.then_branch) && always_returns(n->u.if_stmt.else_branch);
    }
    if (n->kind == NODE_BLOCK && n->u.block.count > 0) {
        return always_returns(n->u.block.stmts[n->u.block.count - 1]);
    }
    return 0;
}

static void gen_func(codegen_ctx *ctx, const node *func) {
    symtable_push_scope(ctx->sym);
    ctx->locals = NULL;
    ctx->body_len = 0;
    if (ctx->body_buf) {
        ctx->body_buf[0] = '\0';
    }

    Symbol *param_syms[64];
    if (func->u.func.param_count > 64) {
        error_exit(ERR_INTERNAL, func->line, func->col);
    }
    for (int i = 0; i < func->u.func.param_count; i++) {
        Type pt = type_from_token(func->u.func.params[i].type);
        Symbol *ps = symtable_add_var(ctx->sym, func->u.func.params[i].name, pt, false, SYM_PARAM);
        if (!ps) {
            error_exit(ERR_REDEFINITION, func->line, func->col);
        }
        record_local(ctx, ps->name, ps->id);
        param_syms[i] = ps;
    }

    ctx->buffering = 1;

    for (int i = func->u.func.param_count - 1; i >= 0; i--) {
        emit(ctx, "POPS LF@%s$%d", param_syms[i]->name, param_syms[i]->id);
    }

    Type ret_type = (func->u.func.ret_type != TOK_EOF) ? type_from_token(func->u.func.ret_type) : TYPE_UNKNOWN;
    ctx->cur_ret_type = ret_type;

    Type inferred_ret = ret_type;
    const node *body = func->u.func.body;
    if (body->kind == NODE_BLOCK) {
        int count = body->u.block.count;
        for (int i = 0; i < count - 1; i++) {
            gen_stmt(ctx, body->u.block.stmts[i]);
        }
        if (count > 0) {
            const node *last = body->u.block.stmts[count - 1];
            if (last->kind == NODE_RETURN) {
                gen_return(ctx, last, ret_type);
            } else if (last->kind == NODE_VAL || last->kind == NODE_ASSIGN || last->kind == NODE_WHILE ||
                       last->kind == NODE_IF || last->kind == NODE_BLOCK) {
                gen_stmt(ctx, last);
                if (always_returns(last)) {
                    if (ret_type == TYPE_UNKNOWN) {
                        error_exit(ERR_TYPE, last->line, last->col);
                    }
                } else if (ret_type == TYPE_UNKNOWN) {
                    inferred_ret = TYPE_UNIT;
                } else if (ret_type != TYPE_UNIT) {
                    error_exit(ERR_TYPE, last->line, last->col);
                }
                emit(ctx, "MOVE GF@%%retval nil@nil");
            } else {
                Type lt = gen_expr(ctx, last);
                if (ret_type == TYPE_UNKNOWN) {
                    inferred_ret = lt;
                } else if (ret_type != TYPE_UNIT && !type_assignable(lt, ret_type)) {
                    error_exit(ERR_TYPE, last->line, last->col);
                }
                if (lt == TYPE_INT && ret_type == TYPE_DOUBLE) {
                    emit(ctx, "INT2FLOATS");
                }
                emit(ctx, "POPS GF@%%retval");
                if (ret_type == TYPE_UNIT) {
                    emit(ctx, "MOVE GF@%%retval nil@nil");
                }
            }
        }
    } else {
        Type bt = gen_expr(ctx, body);
        if (ret_type == TYPE_UNKNOWN) {
            inferred_ret = bt;
        } else if (ret_type != TYPE_UNIT && !type_assignable(bt, ret_type)) {
            error_exit(ERR_TYPE, body->line, body->col);
        }
        if (bt == TYPE_INT && ret_type == TYPE_DOUBLE) {
            emit(ctx, "INT2FLOATS");
        }
        emit(ctx, "POPS GF@%%retval");
        if (ret_type == TYPE_UNIT) {
            emit(ctx, "MOVE GF@%%retval nil@nil");
        }
    }

    if (ret_type == TYPE_UNKNOWN) {
        FuncSymbol *fs = symtable_find_func(ctx->sym, func->u.func.name);
        if (fs) {
            fs->ret_type = inferred_ret;
        }
    }

    emit(ctx, "POPFRAME");
    emit(ctx, "RETURN");
    ctx->buffering = 0;

    emit(ctx, "");
    emit(ctx, "LABEL $fn_%s", func->u.func.name);
    emit(ctx, "CREATEFRAME");
    emit(ctx, "PUSHFRAME");
    for (local_var *lv = ctx->locals; lv != NULL; lv = lv->next) {
        emit(ctx, "DEFVAR LF@%s", lv->emitted);
    }
    if (ctx->body_buf) {
        fputs(ctx->body_buf, stdout);
    }

    free_locals(ctx);
    symtable_pop_scope(ctx->sym);
}

void generate_code(const node *program) {
    if (!program || program->kind != NODE_PROGRAM) {
        error_exit(ERR_INTERNAL, 0, 0);
    }

    codegen_ctx ctx = {
        .sym = symtable_init(),
        .label_counter = 0,
        .locals = NULL,
        .body_buf = NULL,
        .body_len = 0,
        .body_cap = 0,
        .buffering = 0,
    };

    const char *main_name = NULL;
    for (int i = 0; i < program->u.program.count; i++) {
        node *fn = program->u.program.funcs[i];
        Param *params = NULL;
        if (fn->u.func.param_count > 0) {
            params = malloc((size_t)fn->u.func.param_count * sizeof(Param));
            if (!params) {
                error_exit(ERR_INTERNAL, fn->line, fn->col);
            }
            for (int p = 0; p < fn->u.func.param_count; p++) {
                params[p].name = fn->u.func.params[p].name;
                params[p].type = type_from_token(fn->u.func.params[p].type);
            }
        }
        bool ret_exp = (fn->u.func.ret_type != TOK_EOF);
        Type ret_t = ret_exp ? type_from_token(fn->u.func.ret_type) : TYPE_UNKNOWN;
        if (!symtable_add_func(ctx.sym, fn->u.func.name, params, fn->u.func.param_count, ret_t, ret_exp,
                               fn->u.func.is_main != 0, fn)) {
            error_exit(ERR_REDEFINITION, fn->line, fn->col);
        }
        if (fn->u.func.is_main) {
            if (main_name) {
                error_exit(ERR_REDEFINITION, fn->line, fn->col);
            }
            if (fn->u.func.param_count > 0) {
                error_exit(ERR_PARAMS, fn->line, fn->col);
            }
            if (ret_exp && ret_t != TYPE_UNIT) {
                error_exit(ERR_TYPE, fn->line, fn->col);
            }
            main_name = fn->u.func.name;
        }
    }

    if (!main_name) {
        error_exit(ERR_UNDEFINED, 0, 0);
    }

    emit(&ctx, ".IFJcode26");
    emit(&ctx, "DEFVAR GF@%%retval");
    emit(&ctx, "DEFVAR GF@%%cond");
    emit(&ctx, "DEFVAR GF@%%op1");
    emit(&ctx, "DEFVAR GF@%%op2");
    emit(&ctx, "DEFVAR GF@%%tmp");

    emit(&ctx, "CALL $fn_%s", main_name);
    emit(&ctx, "EXIT int@0");

    for (int i = 0; i < program->u.program.count; i++) {
        gen_func(&ctx, program->u.program.funcs[i]);
    }

    free(ctx.body_buf);
    symtable_free(ctx.sym);
}
