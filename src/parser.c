/*
 * IFJ26 compiler, team xsestas00
 * parser.c: recursive-descent parser (LL) building the AST
 * Author: xdrtild00 (Daniel Drtil)
 */

#include <stdlib.h>
#include <string.h>

#include "ast.h"
#include "error.h"
#include "expr.h"
#include "parser.h"

static Token peek(const parser *p) {
    if (p->pos >= p->ntoks) {
        return p->tokens[p->ntoks - 1];
    }
    return p->tokens[p->pos];
}

static Token peek_next(const parser *p) {
    if (p->pos + 1 >= p->ntoks) {
        return p->tokens[p->ntoks - 1];
    }
    return p->tokens[p->pos + 1];
}

static Token advance(parser *p) {
    Token tok = peek(p);
    if (p->pos < p->ntoks - 1) {
        p->pos++;
    }
    return tok;
}

static int check(const parser *p, TokenType type) {
    return peek(p).type == type;
}

static int match(parser *p, TokenType type) {
    if (check(p, type)) {
        advance(p);
        return 1;
    }
    return 0;
}

_Noreturn static void syntax_error(Token tok) {
    error_exit(ERR_SYNTAX, tok.pos.line, tok.pos.column);
}

static Token expect(parser *p, TokenType type) {
    Token tok = peek(p);
    if (tok.type != type) {
        syntax_error(tok);
    }
    return advance(p);
}

static void skip_eol(parser *p) {
    while (match(p, TOK_EOL)) {
    }
}

static int is_type_token(TokenType type) {
    return type == TOK_KW_INT || type == TOK_KW_DOUBLE || type == TOK_KW_STRING ||
           type == TOK_KW_UNIT;
}

static TokenType parse_type(parser *p) {
    Token tok = peek(p);
    if (!is_type_token(tok.type)) {
        syntax_error(tok);
    }
    advance(p);
    return tok.type;
}


static node *parse_block(parser *p);
static node *parse_if(parser *p);
static node *parse_while(parser *p);
static node *parse_simple_stmt(parser *p);
static node *parse_call(parser *p);
static node *parse_expr_or_call(parser *p);

static void parse_prolog(parser *p) {
    skip_eol(p);
    expect(p, TOK_KW_IMPORT);

    Token id = expect(p, TOK_IDENTIFIER);
    if (!id.str_val || strcmp(id.str_val, "ifj26") != 0) {
        syntax_error(id);
    }

    expect(p, TOK_DOT);
    expect(p, TOK_MUL);

    if (!check(p, TOK_EOF)) {
        expect(p, TOK_EOL);
    }
}

static param *parse_params(parser *p, int *out_count) {
    int cap = 0;
    int count = 0;
    param *params = NULL;

    if (!check(p, TOK_RPAREN)) {
        for (;;) {
            Token name_tok = expect(p, TOK_IDENTIFIER);
            expect(p, TOK_COLON);
            TokenType type = parse_type(p);

            if (count >= cap) {
                cap = cap == 0 ? 4 : cap * 2;
                param *tmp = realloc(params, (size_t)cap * sizeof(param));
                if (!tmp) {
                    error_exit(ERR_INTERNAL, name_tok.pos.line, name_tok.pos.column);
                }
                params = tmp;
            }

            size_t len = strlen(name_tok.str_val) + 1;
            params[count].name = malloc(len);
            if (!params[count].name) {
                error_exit(ERR_INTERNAL, name_tok.pos.line, name_tok.pos.column);
            }
            memcpy(params[count].name, name_tok.str_val, len);
            params[count].type = type;
            count++;

            if (!match(p, TOK_COMMA)) {
                break;
            }
            if (check(p, TOK_RPAREN)) {
                break;
            }
        }
    }

    *out_count = count;
    return params;
}

static node *parse_func(parser *p) {
    int is_main = 0;
    if (match(p, TOK_AT)) {
        Token main_tok = expect(p, TOK_IDENTIFIER);
        if (!main_tok.str_val || strcmp(main_tok.str_val, "main") != 0) {
            syntax_error(main_tok);
        }
        is_main = 1;
        skip_eol(p);
    }

    Token def_tok = expect(p, TOK_KW_DEF);
    Token name_tok = expect(p, TOK_IDENTIFIER);
    expect(p, TOK_LPAREN);

    int param_count = 0;
    param *params = parse_params(p, &param_count);
    expect(p, TOK_RPAREN);

    TokenType ret_type = TOK_EOF;
    if (match(p, TOK_COLON)) {
        ret_type = parse_type(p);
    }

    expect(p, TOK_ASSIGN);

    node *body = NULL;
    if (match(p, TOK_EOL)) {
        expect(p, TOK_INDENT);
        body = parse_block(p);
        expect(p, TOK_DEDENT);
    } else {
        body = parse_expr_or_call(p);
        if (!check(p, TOK_EOF)) {
            expect(p, TOK_EOL);
        }
    }

    return node_new_func(name_tok.str_val, params, param_count, ret_type, body, is_main,
                         def_tok.pos.line, def_tok.pos.column);
}

static node *parse_block(parser *p) {
    Token start = peek(p);
    int cap = 4;
    int count = 0;
    node **stmts = malloc((size_t)cap * sizeof(node *));
    if (!stmts) {
        error_exit(ERR_INTERNAL, start.pos.line, start.pos.column);
    }

    while (!check(p, TOK_DEDENT) && !check(p, TOK_EOF)) {
        if (check(p, TOK_KW_IF)) {
            node *s = parse_if(p);
            if (count >= cap) {
                cap *= 2;
                node **tmp = realloc(stmts, (size_t)cap * sizeof(node *));
                if (!tmp) {
                    error_exit(ERR_INTERNAL, start.pos.line, start.pos.column);
                }
                stmts = tmp;
            }
            stmts[count++] = s;
        } else if (check(p, TOK_KW_WHILE)) {
            node *s = parse_while(p);
            if (count >= cap) {
                cap *= 2;
                node **tmp = realloc(stmts, (size_t)cap * sizeof(node *));
                if (!tmp) {
                    error_exit(ERR_INTERNAL, start.pos.line, start.pos.column);
                }
                stmts = tmp;
            }
            stmts[count++] = s;
        } else {
            do {
                node *s = parse_simple_stmt(p);
                if (count >= cap) {
                    cap *= 2;
                    node **tmp = realloc(stmts, (size_t)cap * sizeof(node *));
                    if (!tmp) {
                        error_exit(ERR_INTERNAL, start.pos.line, start.pos.column);
                    }
                    stmts = tmp;
                }
                stmts[count++] = s;
            } while (match(p, TOK_SEMICOLON));

            if (!check(p, TOK_DEDENT) && !check(p, TOK_EOF)) {
                expect(p, TOK_EOL);
            }
        }
        skip_eol(p);
    }

    if (count == 0) {
        syntax_error(start);
    }

    return node_new_block(stmts, count, start.pos.line, start.pos.column);
}

static node *parse_if(parser *p) {
    Token if_tok = expect(p, TOK_KW_IF);
    node *cond = parse_expression(p);
    expect(p, TOK_KW_THEN);
    expect(p, TOK_EOL);
    expect(p, TOK_INDENT);
    node *then_branch = parse_block(p);
    expect(p, TOK_DEDENT);

    skip_eol(p);
    expect(p, TOK_KW_ELSE);
    expect(p, TOK_EOL);
    expect(p, TOK_INDENT);
    node *else_branch = parse_block(p);
    expect(p, TOK_DEDENT);

    return node_new_if(cond, then_branch, else_branch, if_tok.pos.line, if_tok.pos.column);
}

static node *parse_while(parser *p) {
    Token while_tok = expect(p, TOK_KW_WHILE);
    node *cond = parse_expression(p);
    expect(p, TOK_KW_DO);
    expect(p, TOK_EOL);
    expect(p, TOK_INDENT);
    node *body = parse_block(p);
    expect(p, TOK_DEDENT);

    return node_new_while(cond, body, while_tok.pos.line, while_tok.pos.column);
}

static node *parse_term(parser *p) {
    Token tok = peek(p);
    switch (tok.type) {
    case TOK_IDENTIFIER:
        advance(p);
        return node_new_ident(tok.str_val, tok.pos.line, tok.pos.column);
    case TOK_INT_LIT:
        advance(p);
        return node_new_int(tok.int_val, tok.pos.line, tok.pos.column);
    case TOK_DOUBLE_LIT:
        advance(p);
        return node_new_double(tok.double_val, tok.pos.line, tok.pos.column);
    case TOK_STRING_LIT:
        advance(p);
        return node_new_string(tok.str_val, tok.pos.line, tok.pos.column);
    case TOK_LPAREN:
        advance(p);
        expect(p, TOK_RPAREN);
        return node_new_unit(tok.pos.line, tok.pos.column);
    default:
        syntax_error(tok);
    }
}

static node *parse_call(parser *p) {
    Token name_tok = expect(p, TOK_IDENTIFIER);
    expect(p, TOK_LPAREN);

    int cap = 0;
    int argc = 0;
    node **args = NULL;

    if (!check(p, TOK_RPAREN)) {
        for (;;) {
            node *arg = parse_term(p);
            if (argc >= cap) {
                cap = cap == 0 ? 4 : cap * 2;
                node **tmp = realloc(args, (size_t)cap * sizeof(node *));
                if (!tmp) {
                    error_exit(ERR_INTERNAL, arg->line, arg->col);
                }
                args = tmp;
            }
            args[argc++] = arg;

            if (!match(p, TOK_COMMA)) {
                break;
            }
            if (check(p, TOK_RPAREN)) {
                break;
            }
        }
    }

    expect(p, TOK_RPAREN);
    return node_new_call(name_tok.str_val, args, argc, name_tok.pos.line, name_tok.pos.column);
}

static node *parse_simple_stmt(parser *p) {
    Token tok = peek(p);

    if (tok.type == TOK_KW_VAL || tok.type == TOK_KW_VAR) {
        advance(p);
        int is_mutable = (tok.type == TOK_KW_VAR);
        Token name_tok = expect(p, TOK_IDENTIFIER);

        TokenType type = TOK_EOF;
        if (match(p, TOK_COLON)) {
            type = parse_type(p);
        }

        expect(p, TOK_ASSIGN);
        node *init = parse_expr_or_call(p);
        return node_new_val(name_tok.str_val, is_mutable, type, init, tok.pos.line, tok.pos.column);
    }

    if (match(p, TOK_KW_RETURN)) {
        node *val = NULL;
        if (!check(p, TOK_EOL) && !check(p, TOK_SEMICOLON) && !check(p, TOK_DEDENT) &&
            !check(p, TOK_EOF)) {
            val = parse_expr_or_call(p);
        }
        return node_new_return(val, tok.pos.line, tok.pos.column);
    }

    if (tok.type == TOK_IDENTIFIER) {
        Token next = peek_next(p);
        if (next.type == TOK_ASSIGN) {
            advance(p);
            expect(p, TOK_ASSIGN);
            node *val = parse_expr_or_call(p);
            return node_new_assign(tok.str_val, val, tok.pos.line, tok.pos.column);
        }
        if (next.type == TOK_LPAREN) {
            return parse_call(p);
        }
    }

    return parse_expression(p);
}

static node *parse_expr_or_call(parser *p) {
    if (check(p, TOK_IDENTIFIER) && peek_next(p).type == TOK_LPAREN) {
        return parse_call(p);
    }
    return parse_expression(p);
}


node *parse_program(parser *p) {
    Token start = peek(p);
    parse_prolog(p);
    skip_eol(p);

    int cap = 4;
    int count = 0;
    node **funcs = malloc((size_t)cap * sizeof(node *));
    if (!funcs) {
        error_exit(ERR_INTERNAL, start.pos.line, start.pos.column);
    }

    while (!check(p, TOK_EOF)) {
        node *fn = parse_func(p);
        if (count >= cap) {
            cap *= 2;
            node **tmp = realloc(funcs, (size_t)cap * sizeof(node *));
            if (!tmp) {
                error_exit(ERR_INTERNAL, fn->line, fn->col);
            }
            funcs = tmp;
        }
        funcs[count++] = fn;
        skip_eol(p);
    }

    expect(p, TOK_EOF);
    return node_new_program(funcs, count, start.pos.line, start.pos.column);
}
