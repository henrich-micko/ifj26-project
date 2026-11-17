/*
 * IFJ26 compiler, team xsestas00
 * token.h: definicia funkcii a typov tokenov
 * Author: xlastit00 (Tomáš Laštík)
 */

#ifndef TOKEN_H
#define TOKEN_H

#include <stdint.h> // int64_t for integer literals

// Token types
typedef enum {
    TOK_EOF = 0, // end of file
    TOK_ERROR,   // lexical error
    TOK_EOL,     // end of line
    TOK_INDENT,  // indentation increased
    TOK_DEDENT,  // indentation decreased

    TOK_IDENTIFIER, // identifier (of variable, function...)
    TOK_INT_LIT,    // integer literal
    TOK_DOUBLE_LIT, // double literal
    TOK_STRING_LIT, // string literal

    TOK_KW_DEF,    // keyword def
    TOK_KW_DO,     // keyword do
    TOK_KW_ELSE,   // keyword else
    TOK_KW_IF,     // keyword if
    TOK_KW_IMPORT, // keyword import
    TOK_KW_RETURN, // keyword return
    TOK_KW_THEN,   // keyword then
    TOK_KW_VAL,    // keyword val (immutable variable)
    TOK_KW_VAR,    // keyword var (mutable variable)
    TOK_KW_WHILE,  // keyword while

    TOK_KW_DOUBLE, // type Double
    TOK_KW_INT,    // type Int
    TOK_KW_STRING, // type String
    TOK_KW_UNIT,   // type Unit

    TOK_ASSIGN, // =

    TOK_PLUS,  // +
    TOK_MINUS, // -
    TOK_MUL,   // *
    TOK_DIV,   // /

    TOK_LT,  // <
    TOK_LE,  // <=
    TOK_GT,  // >
    TOK_GE,  // >=
    TOK_EQ,  // ==
    TOK_NEQ, // !=

    TOK_LPAREN,    // (
    TOK_RPAREN,    // )
    TOK_COMMA,     // ,
    TOK_COLON,     // :
    TOK_SEMICOLON, // ;
    TOK_DOT,       // .
    TOK_AT,        // @
    TOK_UNDERSCORE // _
} TokenType;

// Position in source
typedef struct {
    int line;   // line starting from 1
    int column; // column starting from 1
} SourcePos;

// Token
typedef struct {
    TokenType type;    // type of the token
    SourcePos pos;     // position where the token starts in source
    int64_t int_val;   // value for TOK_INT_LIT
    double double_val; // value for TOK_DOUBLE_LIT
    char *str_val; // text for TOK_IDENTIFIER and TOK_STRING_LIT, malloc by lexer, freed by token_free(); otherwise NULL
} Token;

// Return keyword token type or TOK_IDENTIFIER if s is not keyword
TokenType token_keyword_lookup(const char *s);

// Return name of token type as string for debugging, error messages
const char *token_type_name(TokenType type);

// Frees str_val of token call once for every token from lexer
void token_free(Token *tok);

#endif
