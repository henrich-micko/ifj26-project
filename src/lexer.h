/*
 * IFJ26 compiler, team xsestas00
 * lexer.h: definicia struktury a funkcii
 * Authors: xlastit00 (Tomáš Laštík), xmickoh00 (Henrich Mičko)
 */

#ifndef LEXER_H
#define LEXER_H

#include "token.h"
#include <stdio.h>

typedef struct Lexer {
    FILE *input;
    int line;
    int column;
    int last_line_end_column;
    char *lexeme;
    size_t lexeme_len;
    size_t lexeme_cap;
    int after_eol;
    int paren_depth;
    int *indent_stack;
    size_t indent_top;
    size_t indent_cap;
    size_t pending_dedents;
    int at_eof;
    int pending_div;
    int pending_div_line;
    int pending_div_column;
    int pending_dot;
    int pending_dot_line;
    int pending_dot_column;
    int logical_line_indent;
    int eol_from_block_comment;
} Lexer;

void lexer_init(Lexer *lex, FILE *input);
Token lexer_next(Lexer *lex);
void lexer_destroy(Lexer *lex);

#endif // LEXER_H
