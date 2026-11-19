/*
 * IFJ26 compiler, team xsestas00
 * symtable.h: tabulka symbolov, rozsahy platnosti a zaznamy o premennych a funkciach
 * Authors: xmickoh00 (Henrich Micko)
 */

#ifndef SYMTABLE_H
#define SYMTABLE_H

#include <stdbool.h>

#include "type.h"

typedef struct node node; // from ast.h, used only as a pointer here

typedef enum {
    SYM_VAR,  // defined by val or var
    SYM_PARAM // function parameter
} SymbolKind;

// a variable or a parameter
typedef struct {
    const char *name; // borrowed from the AST
    SymbolKind kind;
    Type type;
    bool is_mutable;
    int id;
} Symbol;

typedef struct {
    const char *name; // borrowed from the AST
    Type type;
} Param;

typedef struct {
    const char *name; // borrowed from the AST
    Param *params;
    int param_count;
    Type ret_type;
    bool ret_explicit;
    bool is_main;
    node *decl;
} FuncSymbol;

typedef struct symtable symtable;

symtable *symtable_init(void);

// frees the table
void symtable_free(symtable *table);

// opens a scope, call it for a function body, each branch of an if and a while body
void symtable_push_scope(symtable *table);

// closes the innermost scope and frees the symbols defined in it
void symtable_pop_scope(symtable *table);

// how many scopes are open right now
int symtable_count(const symtable *table);

// defines a name in the curr scope, name is borrowed and has to outlive the table
// returns NULL if the name is already defined in that same scope, which is error 4
Symbol *symtable_add_var(symtable *table, const char *name, Type type, bool is_mutable, SymbolKind kind);

// find a variable across all scopes, it starts with current and moves up, NULL means error 3
Symbol *symtable_find_var(const symtable *table, const char *name);

// looks the name up in the curr scope only
Symbol *symtable_find_in_curr_scope(const symtable *table, const char *name);

// registers a function header
// returns NULL if a function of that name is registered, which is error 4
FuncSymbol *symtable_add_func(symtable *table, const char *name, Param *params, int param_count, Type ret_type,
                              bool ret_explicit, bool is_main, node *decl);

// find and return function by the name, NULL means error 3
FuncSymbol *symtable_find_func(const symtable *table, const char *name);

// how many functions carry @main, 0 is error 3 and more than 1 is error 4
int symtable_main_count(const symtable *table);

// returns the first function annotated @main, NULL if there is none
FuncSymbol *symtable_get_main(const symtable *table);

// returns the first parameter that repeats: error 4, or NULL if all different
const char *symtable_duplicate_param(const FuncSymbol *func);

#endif
