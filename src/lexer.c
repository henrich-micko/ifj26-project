/*
 * IFJ26 compiler, team xsestas00
 * lexer.c: implementacia lexeru pomocou deterministickeho konecneho automatu 
 * Authors: xlastit00 (Tomáš Laštík), xmickoh00 (Henrich Mičko)
 */

#include "lexer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// states
typedef enum {
    ST_START,
    ST_IDENT,
    ST_INT,
    ST_INT_DOT,
    ST_DOT,
    ST_FRAC,
    ST_EXP_START,
    ST_EXP_SIGN,
    ST_EXP,
    ST_STR_OPEN,
    ST_STR_QQ,
    ST_STR,
    ST_STR_ESC,
    ST_ML,
    ST_ML_Q1,
    ST_ML_Q2,
    ST_LT,
    ST_GT,
    ST_ASSIGN,
    ST_EXCL,
    ST_SLASH,
    ST_LINE_COMMENT,
    ST_BLOCK,
    ST_BLOCK_SLASH,
    ST_BLOCK_STAR,
    ST_INDENT,
    ST_IND_SLASH,
    ST_IND_LINE,
    ST_PAREN_NL,
    ST_PAREN_SLASH
} State;

static void out_of_memory(void) {
    fprintf(stderr, "internal error: out of memory\n");
    exit(99);
}

void lexer_init(Lexer *lex, FILE *input) {
    lex->input = input;
    lex->line = 1;
    lex->column = 1;
    lex->last_line_end_column = 1;
    lex->lexeme = NULL;
    lex->lexeme_len = 0;
    lex->lexeme_cap = 0;
    lex->after_eol = 1;
    lex->paren_depth = 0;
    lex->indent_cap = 16;
    lex->indent_stack = malloc(lex->indent_cap * sizeof(int));
    if (lex->indent_stack == NULL) {
        out_of_memory();
    }
    lex->indent_stack[0] = 0;
    lex->indent_top = 0;
    lex->pending_dedents = 0;
    lex->at_eof = 0;
    lex->pending_div = 0;
    lex->pending_div_line = 0;
    lex->pending_div_column = 0;
    lex->pending_dot = 0;
    lex->pending_dot_line = 0;
    lex->pending_dot_column = 0;
    lex->logical_line_indent = 0;
    lex->eol_from_block_comment = 0;
}

void lexer_destroy(Lexer *lex) {
    free(lex->lexeme);
    lex->lexeme = NULL;
    free(lex->indent_stack);
    lex->indent_stack = NULL;
}

// read one character and update line and column
static int next_char(Lexer *lex) {
    int c = fgetc(lex->input);
    if (c == '\n') {
        lex->line++;
        lex->last_line_end_column = lex->column;
        lex->column = 1;
    } else if (c != EOF) {
        lex->column++;
    }
    return c;
}

// return character back to stdin, used for lookahead
static void unread_char(Lexer *lex, int c) {
    if (c == EOF) {
        return;
    }
    ungetc(c, lex->input);
    if (c == '\n') {
        lex->line--;
        lex->column = lex->last_line_end_column;
    } else {
        lex->column--;
    }
}

static int is_letter(int c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

static int is_digit(int c) {
    return c >= '0' && c <= '9';
}

// create token with position and type
static Token make_token(TokenType type, int line, int column) {
    Token t = {0};
    t.type = type;
    t.pos.line = line;
    t.pos.column = column;
    return t;
}

static Token make_eof_or_dedent(Lexer *lex, int line, int column) {
    lex->at_eof = 1;
    if (lex->indent_top > 0) {
        lex->pending_dedents = lex->indent_top - 1;
        lex->indent_top = 0;
        return make_token(TOK_DEDENT, line, column);
    }
    return make_token(TOK_EOF, line, column);
}

static int compare_indent(Lexer *lex, int spaces, Token *out) {
    int top = lex->indent_stack[lex->indent_top];

    if (spaces == top) {
        return 0;
    }
    if (spaces > top) {
        if (lex->indent_top + 1 >= lex->indent_cap) {
            int *p = realloc(lex->indent_stack, lex->indent_cap * 2 * sizeof(int));
            if (p == NULL) {
                out_of_memory();
            }
            lex->indent_stack = p;
            lex->indent_cap *= 2;
        }
        lex->indent_stack[++lex->indent_top] = spaces;
        *out = make_token(TOK_INDENT, lex->line, lex->column);
        return 1;
    }

    size_t n = 0;
    while (lex->indent_top > 0 && lex->indent_stack[lex->indent_top] > spaces) {
        lex->indent_top--;
        n++;
    }
    if (lex->indent_stack[lex->indent_top] != spaces) {
        *out = make_token(TOK_ERROR, lex->line, lex->column);
        return 1;
    }
    lex->pending_dedents = n - 1;
    *out = make_token(TOK_DEDENT, lex->line, lex->column);
    return 1;
}

static void lexeme_reset(Lexer *lex) {
    lex->lexeme_len = 0;
    if (lex->lexeme != NULL) {
        lex->lexeme[0] = '\0';
    }
}

static void lexeme_add(Lexer *lex, char c) {
    if (lex->lexeme_len + 2 > lex->lexeme_cap) {
        size_t new_cap = lex->lexeme_cap == 0 ? 16 : lex->lexeme_cap * 2;
        char *p = realloc(lex->lexeme, new_cap);
        if (p == NULL) {
            out_of_memory();
        }
        lex->lexeme = p;
        lex->lexeme_cap = new_cap;
    }
    lex->lexeme[lex->lexeme_len++] = c;
    lex->lexeme[lex->lexeme_len] = '\0';
}

// skip '_' and return next character, used inside numbers, caller check for digit
static int skip_underscores(Lexer *lex) {
    int c;
    do {
        c = next_char(lex);
    } while (c == '_');
    return c;
}

// final of every double
// optional suffix 'd' or 'D' other characters are returned to input
static Token finish_double(Lexer *lex, int c, int line, int column) {
    if (c != 'd' && c != 'D') {
        unread_char(lex, c);
    }
    Token t = make_token(TOK_DOUBLE_LIT, line, column);
    t.double_val = strtod(lex->lexeme, NULL); // lexeme can be "3.14e-1" but no '_'
    return t;
}

// final of every string, token get it own copy of lexeme
static Token make_string_token(Lexer *lex, int line, int column) {
    Token t = make_token(TOK_STRING_LIT, line, column);
    t.str_val = malloc(lex->lexeme_len + 1);
    if (t.str_val == NULL) {
        out_of_memory();
    }
    if (lex->lexeme_len > 0) {
        memcpy(t.str_val, lex->lexeme, lex->lexeme_len);
    }
    t.str_val[lex->lexeme_len] = '\0'; // work with empty string
    return t;
}

// finite state machine, return token
static Token read_token(Lexer *lex) {
    State state = lex->after_eol ? ST_INDENT : ST_START;
    int line = 0;
    int column = 0;
    int comment_depth = 0;
    int comment_has_newline = 0;
    State after_block = ST_START;
    int spaces = 0;
    int tab_seen = 0;
    int still_counting_spaces = 1;
    int must_blank = lex->eol_from_block_comment;
    lex->eol_from_block_comment = 0;
    Token tok;

    lexeme_reset(lex);

    for (;;) {
        int c = next_char(lex);

        switch (state) {
        case ST_START:
            // whitespace, back to start
            if (c == ' ' || c == '\t' || c == '\r') {
                break;
            }

            // position of start of lexeme
            line = lex->line;
            column = (c == EOF) ? lex->column : lex->column - 1;

            if (c == '\n') {
                if (lex->paren_depth > 0) {
                    spaces = 0;
                    tab_seen = 0;
                    state = ST_PAREN_NL;
                    break;
                }
                if (lex->after_eol) {
                    break;
                }
                return make_token(TOK_EOL, lex->line - 1, lex->last_line_end_column);
            }

            if (c == EOF) {
                if (!lex->after_eol && lex->paren_depth == 0 && !lex->at_eof) {
                    return make_token(TOK_EOL, line, column);
                }
                return make_eof_or_dedent(lex, line, column);
            }

            if (is_letter(c) || c == '_') {
                lexeme_add(lex, (char)c);
                state = ST_IDENT;
                break;
            }

            if (is_digit(c)) {
                lexeme_add(lex, (char)c);
                state = ST_INT;
                break;
            }

            // final states directly by one character
            switch (c) {
            case '(':
                lex->paren_depth++;
                return make_token(TOK_LPAREN, line, column);
            case ')':
                if (lex->paren_depth > 0) {
                    lex->paren_depth--;
                }
                return make_token(TOK_RPAREN, line, column);

            case ',':
                return make_token(TOK_COMMA, line, column);
            case ':':
                return make_token(TOK_COLON, line, column);
            case ';':
                return make_token(TOK_SEMICOLON, line, column);
            case '@':
                return make_token(TOK_AT, line, column);
            case '+':
                return make_token(TOK_PLUS, line, column);
            case '-':
                return make_token(TOK_MINUS, line, column);
            case '*':
                return make_token(TOK_MUL, line, column);

            // these need lookahead
            case '"':
                state = ST_STR_OPEN;
                break;
            case '.':
                state = ST_DOT;
                break;
            case '/':
                state = ST_SLASH;
                break;
            case '<':
                state = ST_LT;
                break;
            case '>':
                state = ST_GT;
                break;
            case '=':
                state = ST_ASSIGN;
                break;
            case '!':
                state = ST_EXCL;
                break;

            default:
                return make_token(TOK_ERROR, line, column);
            }
            break;

        case ST_IDENT:
            if (is_letter(c) || is_digit(c) || c == '_') {
                lexeme_add(lex, (char)c);
                break;
            }
            unread_char(lex, c); // character not part of lexeme
            if (strcmp(lex->lexeme, "_") == 0) {
                return make_token(TOK_UNDERSCORE, line, column);
            }
            {
                TokenType kw = token_keyword_lookup(lex->lexeme);
                if (kw != TOK_IDENTIFIER) {
                    return make_token(kw, line, column);
                }
            }
            {
                Token t = make_token(TOK_IDENTIFIER, line, column);
                t.str_val = malloc(lex->lexeme_len + 1);
                if (t.str_val == NULL) {
                    out_of_memory();
                }
                strcpy(t.str_val, lex->lexeme);
                return t;
            }

        case ST_INT:
            if (c == '_') {
                c = skip_underscores(lex);
                if (!is_digit(c)) { // "1_" or "1_x" is not valid
                    return make_token(TOK_ERROR, line, column);
                }
            }
            if (is_digit(c)) {
                lexeme_add(lex, (char)c);
                break;
            }
            if (c == '.') {
                lex->pending_dot_line = lex->line;
                lex->pending_dot_column = lex->column - 1;
                state = ST_INT_DOT;
                break;
            }
            if (c == 'e' || c == 'E') {
                lexeme_add(lex, 'e');
                state = ST_EXP_START;
                break;
            }
            unread_char(lex, c);
            // cannot start with 0 ("01") except for "0"
            if (lex->lexeme_len > 1 && lex->lexeme[0] == '0') {
                return make_token(TOK_ERROR, line, column);
            }
            {
                Token t = make_token(TOK_INT_LIT, line, column);
                t.int_val = strtoll(lex->lexeme, NULL, 10);
                return t;
            }

        case ST_INT_DOT:
            // a digit after the . makes it a double
            if (is_digit(c)) {
                lexeme_add(lex, '.');
                lexeme_add(lex, (char)c);
                state = ST_FRAC;
                break;
            }
            // anything else ends the integer and the . becomes its own token,
            // so a member access like 5.toString lexes the way Scala reads it
            unread_char(lex, c);
            lex->pending_dot = 1;
            if (lex->lexeme_len > 1 && lex->lexeme[0] == '0') {
                return make_token(TOK_ERROR, line, column);
            }
            {
                Token t = make_token(TOK_INT_LIT, line, column);
                t.int_val = strtoll(lex->lexeme, NULL, 10);
                return t;
            }

        case ST_DOT:
            // . digit is double, . alone is TOK_DOT
            if (is_digit(c)) {
                lexeme_add(lex, '.');
                lexeme_add(lex, (char)c);
                state = ST_FRAC;
                break;
            }
            unread_char(lex, c);
            return make_token(TOK_DOT, line, column);

        case ST_FRAC:
            if (c == '_') {
                c = skip_underscores(lex);
                if (!is_digit(c)) {
                    return make_token(TOK_ERROR, line, column);
                }
            }
            if (is_digit(c)) {
                lexeme_add(lex, (char)c);
                break;
            }
            if (c == 'e' || c == 'E') {
                lexeme_add(lex, 'e');
                state = ST_EXP_START;
                break;
            }
            return finish_double(lex, c, line, column);

        case ST_EXP_START:
            if (c == '+' || c == '-') {
                lexeme_add(lex, (char)c);
                state = ST_EXP_SIGN;
                break;
            }
            if (is_digit(c)) {
                lexeme_add(lex, (char)c);
                state = ST_EXP;
                break;
            }
            return make_token(TOK_ERROR, line, column);

        case ST_EXP_SIGN:
            if (is_digit(c)) {
                lexeme_add(lex, (char)c);
                state = ST_EXP;
                break;
            }
            return make_token(TOK_ERROR, line, column);

        case ST_EXP:
            if (c == '_') {
                c = skip_underscores(lex);
                if (!is_digit(c)) {
                    return make_token(TOK_ERROR, line, column);
                }
            }
            if (is_digit(c)) {
                lexeme_add(lex, (char)c);
                break;
            }
            return finish_double(lex, c, line, column);

        case ST_STR_OPEN:
            if (c == '"') {
                state = ST_STR_QQ;
                break;
            }
            unread_char(lex, c);
            state = ST_STR;
            break;

        case ST_STR_QQ:
            if (c == '"') { // """ is multi line string
                state = ST_ML;
                break;
            }
            unread_char(lex, c); // "" is empty string
            return make_string_token(lex, line, column);

        case ST_STR:
            if (c == EOF || c == '\n') { // unterminated
                return make_token(TOK_ERROR, line, column);
            }
            if (c == '"') { // closing
                return make_string_token(lex, line, column);
            }
            if (c == '\\') {
                state = ST_STR_ESC;
                break;
            }
            lexeme_add(lex, (char)c);
            break;

        case ST_STR_ESC:
            switch (c) {
            case '\\':
                lexeme_add(lex, '\\');
                break;
            case '"':
                lexeme_add(lex, '"');
                break;
            case 'n':
                lexeme_add(lex, '\n');
                break;
            case 'r':
                lexeme_add(lex, '\r');
                break;
            case 't':
                lexeme_add(lex, '\t');
                break;
            default:
                return make_token(TOK_ERROR, line, column);
            }
            state = ST_STR;
            break;

        case ST_ML:
            if (c == EOF) { // unterminated
                return make_token(TOK_ERROR, line, column);
            }
            if (c == '"') {
                state = ST_ML_Q1;
                break;
            }
            lexeme_add(lex, (char)c);
            break;

        case ST_ML_Q1:
            if (c == '"') {
                state = ST_ML_Q2;
                break;
            }
            lexeme_add(lex, '"');
            unread_char(lex, c);
            state = ST_ML;
            break;

        case ST_ML_Q2:
            if (c == '"') { // closing
                return make_string_token(lex, line, column);
            }
            lexeme_add(lex, '"');
            lexeme_add(lex, '"');
            unread_char(lex, c);
            state = ST_ML;
            break;

        case ST_LT:
            if (c == '=') {
                return make_token(TOK_LE, line, column);
            }
            unread_char(lex, c);
            return make_token(TOK_LT, line, column);

        case ST_GT:
            if (c == '=') {
                return make_token(TOK_GE, line, column);
            }
            unread_char(lex, c);
            return make_token(TOK_GT, line, column);

        case ST_ASSIGN:
            if (c == '=') {
                return make_token(TOK_EQ, line, column);
            }
            unread_char(lex, c);
            return make_token(TOK_ASSIGN, line, column);

        case ST_EXCL:
            if (c == '=') {
                return make_token(TOK_NEQ, line, column);
            }
            unread_char(lex, c);
            return make_token(TOK_ERROR, line, column);

        case ST_SLASH:
            if (c == '/') {
                state = ST_LINE_COMMENT;
                break;
            }
            if (c == '*') { // start block comment
                comment_depth = 1;
                comment_has_newline = 0;
                after_block = ST_START;
                state = ST_BLOCK;
                break;
            }
            unread_char(lex, c);
            return make_token(TOK_DIV, line, column);

        case ST_LINE_COMMENT:
            if (c == '\n' || c == EOF) {
                unread_char(lex, c); // end comment
                state = ST_START;
            }
            break;

        case ST_BLOCK:
            if (c == EOF) {
                return make_token(TOK_ERROR, line, column);
            }
            if (c == '\n') {
                comment_has_newline = 1;
            } else if (c == '/') {
                state = ST_BLOCK_SLASH;
            } else if (c == '*') {
                state = ST_BLOCK_STAR;
            }
            break;

        case ST_BLOCK_SLASH:
            if (c == '*') { // nested comment
                comment_depth++;
                state = ST_BLOCK;
                break;
            }
            unread_char(lex, c);
            state = ST_BLOCK;
            break;

        case ST_BLOCK_STAR:
            if (c == '/') { // end of nested? comment
                comment_depth--;
                if (comment_depth > 0) {
                    state = ST_BLOCK;
                    break;
                }

                if (comment_has_newline && !lex->after_eol && lex->paren_depth == 0) {
                    lex->eol_from_block_comment = 1;
                    return make_token(TOK_EOL, line, column);
                }

                if (comment_has_newline) {
                    must_blank = 1;
                }
                state = after_block;
                break;
            }
            unread_char(lex, c);
            state = ST_BLOCK;
            break;

        case ST_INDENT:
            if (c == ' ') {
                if (still_counting_spaces) {
                    spaces++;
                }
                break;
            }
            if (c == '\t') {
                tab_seen = 1;
                break;
            }
            if (c == '\r') {
                break;
            }
            if (c == '\n') {
                spaces = 0;
                tab_seen = 0;
                still_counting_spaces = 1;
                must_blank = 0;
                break;
            }
            if (c == EOF) {
                return make_eof_or_dedent(lex, lex->line, lex->column);
            }
            if (c == '/') {
                state = ST_IND_SLASH;
                break;
            }
            if (tab_seen || must_blank) {
                return make_token(TOK_ERROR, lex->line, lex->column - 1);
            }
            unread_char(lex, c);
            lex->logical_line_indent = spaces;
            if (compare_indent(lex, spaces, &tok)) {
                return tok;
            }
            state = ST_START;
            break;

        case ST_IND_SLASH:
            if (c == '/') {
                state = ST_IND_LINE;
                break;
            }
            if (c == '*') {
                line = lex->line;
                column = lex->column - 2;
                comment_depth = 1;
                comment_has_newline = 0;
                still_counting_spaces = 0;
                after_block = ST_INDENT;
                state = ST_BLOCK;
                break;
            }
            {
                int dl = lex->line;
                int dc = lex->column - 1;
                if (tab_seen || must_blank) {
                    return make_token(TOK_ERROR, dl, dc);
                }
                unread_char(lex, c);
                lex->logical_line_indent = spaces;
                if (compare_indent(lex, spaces, &tok)) {
                    lex->pending_div = 1;
                    lex->pending_div_line = dl;
                    lex->pending_div_column = dc;
                    return tok;
                }
                return make_token(TOK_DIV, dl, dc);
            }

        case ST_IND_LINE:
            if (c == EOF) {
                return make_eof_or_dedent(lex, lex->line, lex->column);
            }
            if (c == '\n') {
                spaces = 0;
                tab_seen = 0;
                still_counting_spaces = 1;
                must_blank = 0;
                state = ST_INDENT;
            }
            break;

        case ST_PAREN_NL:
            if (c == ' ') {
                spaces++;
                break;
            }
            if (c == '\t') {
                tab_seen = 1;
                break;
            }
            if (c == '\r') {
                break;
            }
            if (c == '\n') {
                spaces = 0;
                tab_seen = 0;
                break;
            }
            if (c == EOF) {
                return make_eof_or_dedent(lex, lex->line, lex->column);
            }
            line = lex->line;
            column = lex->column - 1;
            if (c == '/') {
                state = ST_PAREN_SLASH;
                break;
            }
            if (tab_seen) {
                return make_token(TOK_ERROR, line, column);
            }

            if (c != ')' && spaces <= lex->logical_line_indent) {
                return make_token(TOK_ERROR, line, column);
            }
            unread_char(lex, c);
            state = ST_START;
            break;

        case ST_PAREN_SLASH:
            if (c == '/') {
                state = ST_LINE_COMMENT;
                break;
            }
            if (c == '*') {
                comment_depth = 1;
                comment_has_newline = 0;
                after_block = ST_START;
                state = ST_BLOCK;
                break;
            }
            if (tab_seen || spaces <= lex->logical_line_indent) {
                return make_token(TOK_ERROR, line, column);
            }
            unread_char(lex, c);
            return make_token(TOK_DIV, line, column);
        }
    }
}

Token lexer_next(Lexer *lex) {
    if (lex->pending_dedents > 0) {
        lex->pending_dedents--;
        return make_token(TOK_DEDENT, lex->line, lex->column);
    }
    if (lex->pending_div) {
        lex->pending_div = 0;
        return make_token(TOK_DIV, lex->pending_div_line, lex->pending_div_column);
    }
    if (lex->pending_dot) {
        lex->pending_dot = 0;
        return make_token(TOK_DOT, lex->pending_dot_line, lex->pending_dot_column);
    }
    Token t = read_token(lex);
    lex->after_eol = (t.type == TOK_EOL);
    return t;
}
