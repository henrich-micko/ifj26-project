/*
 * IFJ26 compiler, team xsestas00
 * lexer.h: definicia struktury a funkcii
 * Author: xlastit00 (Tomáš Laštík)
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
} Lexer;

void lexer_init(Lexer *lex, FILE *input);
Token lexer_next(Lexer *lex);
void lexer_destroy(Lexer *lex);

#endif // LEXER_H
