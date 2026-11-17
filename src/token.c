/*
 * IFJ26 compiler, team xsestas00
 * token.c: implementacia tokenov
 * Author: xlastit00 (Tomáš Laštík)
 */

#include "token.h"
#include <stdlib.h>
#include <string.h>

TokenType token_keyword_lookup(const char *s) {
    static const struct {
        const char *name;
        TokenType type;
    } keywords[] = {{"def", TOK_KW_DEF},       {"do", TOK_KW_DO},         {"else", TOK_KW_ELSE},
                    {"if", TOK_KW_IF},         {"import", TOK_KW_IMPORT}, {"return", TOK_KW_RETURN},
                    {"then", TOK_KW_THEN},     {"val", TOK_KW_VAL},       {"var", TOK_KW_VAR},
                    {"while", TOK_KW_WHILE},   {"Double", TOK_KW_DOUBLE}, {"Int", TOK_KW_INT},
                    {"String", TOK_KW_STRING}, {"Unit", TOK_KW_UNIT}};

    for (size_t i = 0; i < sizeof keywords / sizeof keywords[0]; i++) {
        if (strcmp(s, keywords[i].name) == 0) {
            return keywords[i].type;
        }
    }
    return TOK_IDENTIFIER;
}

const char *token_type_name(TokenType type) {
    switch (type) {
    case TOK_EOF:
        return "TOK_EOF";
    case TOK_ERROR:
        return "TOK_ERROR";
    case TOK_EOL:
        return "TOK_EOL";
    case TOK_INDENT:
        return "TOK_INDENT";
    case TOK_DEDENT:
        return "TOK_DEDENT";
    case TOK_IDENTIFIER:
        return "TOK_IDENTIFIER";
    case TOK_INT_LIT:
        return "TOK_INT_LIT";
    case TOK_DOUBLE_LIT:
        return "TOK_DOUBLE_LIT";
    case TOK_STRING_LIT:
        return "TOK_STRING_LIT";
    case TOK_KW_DEF:
        return "TOK_KW_DEF";
    case TOK_KW_DO:
        return "TOK_KW_DO";
    case TOK_KW_ELSE:
        return "TOK_KW_ELSE";
    case TOK_KW_IF:
        return "TOK_KW_IF";
    case TOK_KW_IMPORT:
        return "TOK_KW_IMPORT";
    case TOK_KW_RETURN:
        return "TOK_KW_RETURN";
    case TOK_KW_THEN:
        return "TOK_KW_THEN";
    case TOK_KW_VAL:
        return "TOK_KW_VAL";
    case TOK_KW_VAR:
        return "TOK_KW_VAR";
    case TOK_KW_WHILE:
        return "TOK_KW_WHILE";
    case TOK_KW_DOUBLE:
        return "TOK_KW_DOUBLE";
    case TOK_KW_INT:
        return "TOK_KW_INT";
    case TOK_KW_STRING:
        return "TOK_KW_STRING";
    case TOK_KW_UNIT:
        return "TOK_KW_UNIT";
    case TOK_ASSIGN:
        return "TOK_ASSIGN";
    case TOK_PLUS:
        return "TOK_PLUS";
    case TOK_MINUS:
        return "TOK_MINUS";
    case TOK_MUL:
        return "TOK_MUL";
    case TOK_DIV:
        return "TOK_DIV";
    case TOK_LT:
        return "TOK_LT";
    case TOK_LE:
        return "TOK_LE";
    case TOK_GT:
        return "TOK_GT";
    case TOK_GE:
        return "TOK_GE";
    case TOK_EQ:
        return "TOK_EQ";
    case TOK_NEQ:
        return "TOK_NEQ";
    case TOK_LPAREN:
        return "TOK_LPAREN";
    case TOK_RPAREN:
        return "TOK_RPAREN";
    case TOK_COMMA:
        return "TOK_COMMA";
    case TOK_COLON:
        return "TOK_COLON";
    case TOK_SEMICOLON:
        return "TOK_SEMICOLON";
    case TOK_DOT:
        return "TOK_DOT";
    case TOK_AT:
        return "TOK_AT";
    case TOK_UNDERSCORE:
        return "TOK_UNDERSCORE";
    }
    return "UNKNOWN";
}

void token_free(Token *tok) {
    free(tok->str_val);
    tok->str_val = NULL;
}
