/*
 * IFJ26 compiler, team xsestas00
 * main.c: entry point, reads IFJ26 from stdin and writes IFJcode26 to stdout
 * Authors: xsestas00 (Šimon Šesták)
 */

#include <stdio.h>
#include <stdlib.h>

#include "ast.h"
#include "codegen.h"
#include "error.h"
#include "lexer.h"
#include "parser.h"
#include "token.h"

int main(void) {
    // The lexer reads the input itself, so it gets stdin directly.
    Lexer lex;
    lexer_init(&lex, stdin);

    // Collect the tokens the parser needs. The array always ends up holding at
    // least the EOF token, because peek falls back to the last element.
    size_t cap = 64;
    size_t ntoks = 0;
    Token *tokens = malloc(cap * sizeof *tokens);
    if (tokens == NULL) {
        error_exit(ERR_INTERNAL, 0, 0);
    }

    for (;;) {
        Token t = lexer_next(&lex);
        if (t.type == TOK_ERROR) {
            error_exit(ERR_LEXICAL, t.pos.line, t.pos.column);
        }
        if (ntoks == cap) {
            cap *= 2;
            Token *bigger = realloc(tokens, cap * sizeof *tokens);
            if (bigger == NULL) {
                error_exit(ERR_INTERNAL, 0, 0);
            }
            tokens = bigger;
        }
        // The struct copy moves ownership of str_val into the array.
        tokens[ntoks++] = t;
        if (t.type == TOK_EOF) {
            break;
        }
    }

    parser p = {tokens, (int)ntoks, 0};
    node *program = parse_program(&p);

    codegen_program(program, stdout);
    fflush(stdout);

    for (int i = 0; i < (int)ntoks; i++) {
        token_free(&tokens[i]);
    }
    free(tokens);
    node_free(program);
    lexer_destroy(&lex);
    return 0;
}
