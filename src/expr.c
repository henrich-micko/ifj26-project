/*
 * IFJ26 compiler, team xsestas00
 * expr.c: Implementation of the expression parser
 * Authors: xsestas00 (Šimon Šesták), xmickoh00 (Henrich Mičko)
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ast.h"
#include "error.h"
#include "expr.h"
#include "parser.h"
#include "token.h"

typedef enum {
    PREC_UNARY_PLUS,
    PREC_UNARY_MINUS,
    PREC_MUL,
    PREC_DIV,
    PREC_ADD,
    PREC_SUB,
    PREC_LT,
    PREC_LE,
    PREC_GT,
    PREC_GE,
    PREC_EQ,
    PREC_NE,
    PREC_LPAREN,
    PREC_RPAREN,
    PREC_END,
    PREC_COUNT
} prec_symbol_t;

static const char prec_table[PREC_COUNT][PREC_COUNT] = {
    {'<', '<', '>', '>', '>', '>', '>', '>', '>', '>', '>', '>', '<', '>', '>'}, // u+
    {'<', '<', '>', '>', '>', '>', '>', '>', '>', '>', '>', '>', '<', '>', '>'}, // u-
    {'<', '<', '>', '>', '>', '>', '>', '>', '>', '>', '>', '>', '<', '>', '>'}, // *
    {'<', '<', '>', '>', '>', '>', '>', '>', '>', '>', '>', '>', '<', '>', '>'}, // /
    {'<', '<', '<', '<', '>', '>', '>', '>', '>', '>', '>', '>', '<', '>', '>'}, // +
    {'<', '<', '<', '<', '>', '>', '>', '>', '>', '>', '>', '>', '<', '>', '>'}, // -
    {'<', '<', '<', '<', '<', '<', 'E', 'E', 'E', 'E', '>', '>', '<', '>', '>'}, // <
    {'<', '<', '<', '<', '<', '<', 'E', 'E', 'E', 'E', '>', '>', '<', '>', '>'}, // <=
    {'<', '<', '<', '<', '<', '<', 'E', 'E', 'E', 'E', '>', '>', '<', '>', '>'}, // >
    {'<', '<', '<', '<', '<', '<', 'E', 'E', 'E', 'E', '>', '>', '<', '>', '>'}, // >=
    {'<', '<', '<', '<', '<', '<', '<', '<', '<', '<', 'E', 'E', '<', '>', '>'}, // ==
    {'<', '<', '<', '<', '<', '<', '<', '<', '<', '<', 'E', 'E', '<', '>', '>'}, // !=
    {'<', '<', '<', '<', '<', '<', '<', '<', '<', '<', '<', '<', '<', '=', 'E'}, // (
    {'>', '>', '>', '>', '>', '>', '>', '>', '>', '>', '>', '>', 'E', '>', '>'}, // )
    {'<', '<', '<', '<', '<', '<', '<', '<', '<', '<', '<', '<', '<', 'E', '='}, // $
};

_Static_assert(PREC_COUNT == 15, "the table is 15 by 15; reorder the enum and rebuild it");

// Maps each precedence symbol to a string of characters, and is indexed by the prec_symbol_t enum, so that it's human readable.
// It exists solely for debugging and is called by the trace() function.
static const char *name_of(prec_symbol_t prec_symbol) {
    switch (prec_symbol) {
    case PREC_UNARY_PLUS:
        return "u+";
    case PREC_UNARY_MINUS:
        return "u-";
    case PREC_MUL:
        return "*";
    case PREC_DIV:
        return "/";
    case PREC_ADD:
        return "+";
    case PREC_SUB:
        return "-";
    case PREC_LT:
        return "<";
    case PREC_LE:
        return "<=";
    case PREC_GT:
        return ">";
    case PREC_GE:
        return ">=";
    case PREC_EQ:
        return "==";
    case PREC_NE:
        return "!=";
    case PREC_LPAREN:
        return "(";
    case PREC_RPAREN:
        return ")";
    case PREC_END:
        return "$";
    case PREC_COUNT:
        // The first "?" handles a case where a real member of the enum is not an operator - the PREC_COUNT,
        // which exists only to define the size of the precedence table.
        return "?";
    }
    // The question mark after the cases is a guard against a value
    // which is not a member of the enum at all.
    return "?";
}

// In human readable format returns a precedence action, based on the precedence table.
// It exists because the trace would otherwise print the raw cell characters,
// which might collide with the operators being parsed (<,>).
// Its input is a cell of the prec_table.
// 23 cells hold 'E': pairs of precedence symbols with no action in the table. The default returns "error".
static const char *action_name(char action) {
    switch (action) {
    case '<':
        return "shift";
    case '>':
        return "reduce";
    case '=':
        return "match";
    default:
        return "error";
    }
}

// Debugging trace, prints one line per decision
// Each line consists of a symbol at the top of stack, an incoming symbol
// and an action decision (in human readable format).
// The void casts exist because when the EXPR_TRACE is NOT defined, the compiler complains
// about unused parameters (top, incoming, action).
// Its output goes to stdout
static void trace(const char *top, const char *incoming, const char *action) {
#ifdef EXPR_TRACE
    printf("%-3s %-4s %s\n", top, incoming, action);
#else
    (void)top;
    (void)incoming;
    (void)action;
#endif
}

// Operator stack, one entry is the same index into all four arrays.
// The arrays are stored on the heap, while count and cap are stored in this struct.
// To keep the four arrays the same size, we have a function operator_stack_grow
// that expands ALL of them to keep them in sync.
// count is how many entries there are, cap is how many can fit (starts at 16, then doubles).
struct operator_stack {
    prec_symbol_t *prec_symbol;
    TokenType *token_type;
    int *line;
    int *col;
    int count;
    int cap;
};

// Stack of expression nodes used during parsing.
struct value_stack {
    node **items;
    int count;
    int cap;
};

// Allocates 16 empty slots for all four arrays of the operator_stack and leaves the stack empty
// Sets cap to 16 and count to 0
// If malloc fails, the process exits with code 99 (no token involved, internal failure)
static void operator_stack_init(struct operator_stack *s) {
    s->cap = 16;
    s->count = 0;
    s->prec_symbol = malloc(s->cap * sizeof *s->prec_symbol);
    s->token_type = malloc(s->cap * sizeof *s->token_type);
    s->line = malloc(s->cap * sizeof *s->line);
    s->col = malloc(s->cap * sizeof *s->col);
    if (!s->prec_symbol || !s->token_type || !s->line || !s->col)
        error_exit(99, 0, 0);
}

// Frees the four arrays we previously allocated on heap, to prevent leaking memory
// It also 'wipes' the operator stack's pointers, by setting them to NULL instead of
// pointing to the freed memory in heap afterwards.
static void operator_stack_free(struct operator_stack *s) {
    free(s->prec_symbol);
    free(s->token_type);
    free(s->line);
    free(s->col);
    s->prec_symbol = NULL;
    s->token_type = NULL;
    s->line = NULL;
    s->col = NULL;
    s->count = 0;
    s->cap = 0;
}

// Doubles the operator stack's capacity with each call.
// It resizes all four arrays with realloc and stores new pointers only if all four succeed.
// If any of the reallocs fails, the process exits with error code 99 (no token involved - internal failure)
static void operator_stack_grow(struct operator_stack *s) {
    int newcap = s->cap * 2;
    prec_symbol_t *prec_symbol = realloc(s->prec_symbol, newcap * sizeof *s->prec_symbol);
    TokenType *token_type = realloc(s->token_type, newcap * sizeof *s->token_type);
    int *line = realloc(s->line, newcap * sizeof *s->line);
    int *col = realloc(s->col, newcap * sizeof *s->col);
    if (!prec_symbol || !token_type || !line || !col)
        error_exit(99, 0, 0);
    s->prec_symbol = prec_symbol;
    s->token_type = token_type;
    s->line = line;
    s->col = col;
    s->cap = newcap;
}

// Value stack, it holds one array of node pointers.
// It allocates 16 slots onto the heap.
// If malloc fails, the process exits with error code 99.
// The node pointers are borrowed, and expr.c is not the owner of those
static void value_stack_init(struct value_stack *s) {
    s->cap = 16;
    s->count = 0;
    s->items = malloc(s->cap * sizeof *s->items);
    if (!s->items)
        error_exit(99, 0, 0);
}

// Frees the storage used by the value stack.
static void value_stack_free(struct value_stack *s) {
    free(s->items);
}

// Pushes a node pointer onto the value stack.
// Unlike with the operator stack, it handles growing here as well, so there is no separate grow function.
// When count reaches cap, we double the capacity using realloc and store the new pointer if it succeeds.
// If realloc fails, the process exits with code 99 (no token involved, internal failure).
// The node itself is NOT copied, we only store the pointer to it.
static void value_stack_push(struct value_stack *s, node *n) {
    if (s->count == s->cap) {
        int newcap = s->cap * 2;
        node **items = realloc(s->items, newcap * sizeof *s->items);
        if (!items)
            error_exit(99, 0, 0);
        s->items = items;
        s->cap = newcap;
    }
    s->items[s->count++] = n;
}

// Pushes one entry onto the operator stack and grows it first if it is full.
// since [count - 1] is the index of the last entry, [count] will be the new entry's index. After we push onto the stack, we increment count so it represents the actual count after adding.
static void push_operator(struct operator_stack *s, prec_symbol_t p, TokenType t, int line, int col) {
    if (s->count == s->cap)
        operator_stack_grow(s);
    s->prec_symbol[s->count] = p;
    s->token_type[s->count] = t;
    s->line[s->count] = line;
    s->col[s->count] = col;
    s->count++;
}

// Returns the precedence symbol at the top of the operator stack.
// Only the symbol itself is returned- the token type and position stay on the stack, nothing is removed or popped.
// Since count is always one larger than the last entry, so the index of the last entry is [count - 1]
static prec_symbol_t top_operator(struct operator_stack *s) {
    return s->prec_symbol[s->count - 1];
}

// Pops the top value in the stack, and returns its node pointer.
// Count is exactly one more than the last valid index, so the last value will always be at the index of count - 1, so we decrement it first and return the pointer to that value.
// No bounds check because reduce checks vals->count first, before the call and exits with code 2 if there are too few.
static node *pop_value(struct value_stack *s) {
    return s->items[--s->count];
}

// Simply tells us whether the current operator is a unary plus or minus.
// It exists because the reduce function needs to know if to pop 1 value or two from the stack. (`-5` only needs one, while `3 - 2` needs two).
static int is_unary(prec_symbol_t op) {
    return op == PREC_UNARY_PLUS || op == PREC_UNARY_MINUS;
}

// Creates an operand node for the token the current p->pos.
// INT, DOUBLE, STRING and IDENTIFIER are the only operands, and everything else (operators and brackets) eventually reach the switch default, and return NULL.
// The function does NOT consume the token and p->pos is given and advanced by the caller, and "()" is built by a lookahead in the loop.
static node *operand_node_from_token(parser *p, int line, int col) {
    Token *t = &p->tokens[p->pos];
    switch (t->type) {
    case TOK_INT_LIT:
        return node_new_int(t->int_val, line, col);
    case TOK_DOUBLE_LIT:
        return node_new_double(t->double_val, line, col);
    case TOK_STRING_LIT:
        return node_new_string(t->str_val, line, col);
    case TOK_IDENTIFIER:
        return node_new_ident(t->str_val, line, col);
    default:
        return NULL;
    }
}

// Converts a token type to its precedence symbol.
// Writes the result to out and returns 1 if the token is supported,
// or returns 0 and out is not written.
static int prec_symbol_of_token(TokenType t, prec_symbol_t *out) {
    switch (t) {
    case TOK_PLUS:
        *out = PREC_ADD;
        return 1;
    case TOK_MINUS:
        *out = PREC_SUB;
        return 1;
    case TOK_MUL:
        *out = PREC_MUL;
        return 1;
    case TOK_DIV:
        *out = PREC_DIV;
        return 1;
    case TOK_LT:
        *out = PREC_LT;
        return 1;
    case TOK_LE:
        *out = PREC_LE;
        return 1;
    case TOK_GT:
        *out = PREC_GT;
        return 1;
    case TOK_GE:
        *out = PREC_GE;
        return 1;
    case TOK_EQ:
        *out = PREC_EQ;
        return 1;
    case TOK_NEQ:
        *out = PREC_NE;
        return 1;
    case TOK_LPAREN:
        *out = PREC_LPAREN;
        return 1;
    case TOK_RPAREN:
        *out = PREC_RPAREN;
        return 1;
    case TOK_EOF:
        *out = PREC_END;
        return 1;
    default:
        return 0;
    }
}

// Gives the current position to the parser, so it knows where it is in the source file.
// When the index is pointing at a real token, we write it's own line and column.
// If it's NOT pointing at a token at all, but tokens exist, then it must be at or past the end of the buffer (the counter, which is always offset by one), so we return the position of the last token (which is exactly one step back from the counter).
// If there are NO tokens at all, we write 1 and 1, so that it's pointing at the start of the file.
static void current_token_pos(parser *p, int *line, int *col) {
    if (p->pos < p->ntoks) {
        *line = p->tokens[p->pos].pos.line;
        *col = p->tokens[p->pos].pos.column;
    } else if (p->ntoks > 0) {
        *line = p->tokens[p->ntoks - 1].pos.line;
        *col = p->tokens[p->ntoks - 1].pos.column;
    } else {
        *line = 1;
        *col = 1;
    }
}

// Reduces the top operator of the operator stack, using values from the value stack.
// Thress cases- ")" drops its own matching pair and builds nothing. Unary pops  one value
// and binary pops two.
// For binary we pop b (the right operand) first and then a, because the top of the value stack
// is the right operand. Otherwise `8/2/2` would build as 2/(2/8).
// tt, line and col come from the operator entry, so the node for `2+3` sits where the + is.
// Too few values is code 2 (bad input) and an empty operator stack is code 99.
static void reduce(struct operator_stack *ops, struct value_stack *vals) {
    if (ops->count < 1)
        error_exit(99, 0, 0);
    ops->count--;
    prec_symbol_t op = ops->prec_symbol[ops->count];
    TokenType tt = ops->token_type[ops->count];
    int line = ops->line[ops->count];
    int col = ops->col[ops->count];

    if (op == PREC_RPAREN) {
        if (ops->count < 1 || ops->prec_symbol[ops->count - 1] != PREC_LPAREN)
            error_exit(99, line, col);
        ops->count--;
        return;
    }

    if (is_unary(op)) {
        if (vals->count < 1)
            error_exit(2, line, col);
        node *a = pop_value(vals);
        value_stack_push(vals, node_new_unary(tt, a, line, col));
        return;
    }

    if (vals->count < 2)
        error_exit(2, line, col);
    node *b = pop_value(vals);
    node *a = pop_value(vals);
    value_stack_push(vals, node_new_binary(tt, a, b, line, col));
}

// Frees the storage of both stacks and returns the result.
// It exists so we do not repeat the two frees on both return paths of parse_expression.
// The result comes in as a parameter- the call site passes vals.items[0], so the pointer
// is read BEFORE the arrays are freed and not after.
// The nodes are NOT freed here, only the two stack arrays.
// Only the success paths reach it, the error paths end inside error_exit
static node *free_stacks_and_return(struct operator_stack *ops, struct value_stack *vals, node *result) {
    operator_stack_free(ops);
    value_stack_free(vals);
    return result;
}

// Parses an expression and returns its root node.
// Operands are pushed onto vals, operators onto ops.
// The precedence table decides when we reduce an operator and build a node.
// expect_operand is also used to distinguish unary + and - from binary ones.
node *parse_expression(parser *p) {
    struct operator_stack ops;
    struct value_stack vals;
    int expect_operand = 1;

    operator_stack_init(&ops);
    value_stack_init(&vals);
    push_operator(&ops, PREC_END, TOK_EOF, 0, 0);

    for (;;) {
        int line, col;
        current_token_pos(p, &line, &col);

        prec_symbol_t top = top_operator(&ops);
        TokenType ttype = (p->pos < p->ntoks) ? p->tokens[p->pos].type : TOK_EOF;

        // A postfix ".member" wraps the value on top of vals into a built in call.
        // toString, length and toInt desugar into toStr, strLength and toInt.
        // floor has no built in behind it, so it gets the internal name "$floor".
        // expect_operand stays 0, so x.floor.toInt chains with no extra code.
        if (!expect_operand && ttype == TOK_DOT) {
            if (p->pos + 1 >= p->ntoks || p->tokens[p->pos + 1].type != TOK_IDENTIFIER)
                error_exit(2, line, col);
            if (vals.count < 1)
                error_exit(2, line, col);

            const char *member = p->tokens[p->pos + 1].str_val;
            const char *fn;
            if (strcmp(member, "toString") == 0)
                fn = "toStr";
            else if (strcmp(member, "length") == 0)
                fn = "strLength";
            else if (strcmp(member, "toInt") == 0)
                fn = "toInt";
            else if (strcmp(member, "floor") == 0)
                fn = "$floor"; // "$" is not an identifier character, so no user name can collide
            else
                error_exit(3, line, col);

            node **args = malloc(sizeof(node *));
            if (!args)
                error_exit(99, line, col);
            args[0] = pop_value(&vals);
            value_stack_push(&vals, node_new_call(fn, args, 1, line, col));

            p->pos += 2; // consume both the dot and the name
            continue;
        }

        if (expect_operand && ttype == TOK_IDENTIFIER && p->pos + 1 < p->ntoks &&
            p->tokens[p->pos + 1].type == TOK_LPAREN) {
            value_stack_push(&vals, parse_call(p));
            expect_operand = 0;
            continue;
        }

        node *operand = (p->pos < p->ntoks) ? operand_node_from_token(p, line, col) : NULL;
        if (operand) {
            if (!expect_operand)
                error_exit(2, line, col);
            value_stack_push(&vals, operand);
            p->pos++;
            expect_operand = 0;
            continue;
        }

        // Unit literal: "()" is a single operand of type unit.
        // Only when we're expecting an operand, so "f()" stays an error.
        if (expect_operand && ttype == TOK_LPAREN && p->pos + 1 < p->ntoks &&
            p->tokens[p->pos + 1].type == TOK_RPAREN) {
            value_stack_push(&vals, node_new_unit(line, col));
            p->pos += 2; // consume both ( and )
            expect_operand = 0;
            continue;
        }

        prec_symbol_t incoming;
        if (!prec_symbol_of_token(ttype, &incoming)) {
            prec_symbol_t t;
            while ((t = top_operator(&ops)) != PREC_END && t != PREC_LPAREN)
                reduce(&ops, &vals);
            if (top_operator(&ops) == PREC_LPAREN)
                error_exit(2, line, col);
            if (vals.count != 1)
                error_exit(2, line, col);
            return free_stacks_and_return(&ops, &vals, vals.items[0]);
        }

        if (top == PREC_END && (incoming == PREC_RPAREN || incoming == PREC_END)) {
            if (vals.count != 1)
                error_exit(2, line, col);
            return free_stacks_and_return(&ops, &vals, vals.items[0]);
        }

        if (expect_operand && (incoming == PREC_ADD || incoming == PREC_SUB))
            incoming = (incoming == PREC_ADD) ? PREC_UNARY_PLUS : PREC_UNARY_MINUS;

        if (expect_operand) {
            if (incoming != PREC_LPAREN && incoming != PREC_UNARY_PLUS && incoming != PREC_UNARY_MINUS)
                error_exit(2, line, col);
        } else if (incoming == PREC_LPAREN) {
            error_exit(2, line, col);
        }

        char action = prec_table[top][incoming];
        trace(name_of(top), name_of(incoming), action_name(action));

        if (action == '<') {
            push_operator(&ops, incoming, ttype, line, col);
            p->pos++;
            expect_operand = 1;
        } else if (action == '=') {
            push_operator(&ops, incoming, ttype, line, col);
            p->pos++;
            expect_operand = 0;
        } else if (action == '>') {
            reduce(&ops, &vals);
            expect_operand = 0;
        } else {
            error_exit(2, line, col);
        }
    }
}
