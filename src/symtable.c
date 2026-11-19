/*
 * IFJ26 compiler, team xsestas00
 * symtable.c: implementacia tabulky symbolov nad hashtable
 * Authors: xmickoh00 (Henrich Micko)
 */

#include <stdlib.h>
#include <string.h>

#include "error.h"
#include "hashtable.h"
#include "symtable.h"

typedef struct scope {
    hashtable *symbols;
    struct scope *parent;
} scope;

struct symtable {
    scope *curr_scope; // NULL when no block is open
    int scope_count;   // how many scopes are open

    hashtable *funcs;
    int main_func_count;
    FuncSymbol *main_func; // the first one of them

    int next_id; // feeds Symbol.id
};

static void free_symbol(void *item) {
    free(item);
}

static void free_func(void *item) {
    FuncSymbol *func = item;
    free(func->params);
    free(func);
}

symtable *symtable_init(void) {
    symtable *table = malloc(sizeof(symtable));
    if (table == NULL)
        error_exit(ERR_INTERNAL, 0, 0);

    table->curr_scope = NULL;
    table->scope_count = 0;
    table->main_func_count = 0;
    table->main_func = NULL;
    table->next_id = 0;
    table->funcs = hashtable_init(free_func);

    return table;
}

void symtable_free(symtable *table) {
    if (table == NULL)
        return;

    while (table->curr_scope != NULL)
        symtable_pop_scope(table);

    hashtable_free(table->funcs);
    free(table);
}

// create new scope on top of the stack
void symtable_push_scope(symtable *table) {
    scope *opened = malloc(sizeof(scope));
    if (opened == NULL)
        error_exit(ERR_INTERNAL, 0, 0);

    opened->symbols = hashtable_init(free_symbol);
    opened->parent = table->curr_scope;

    table->curr_scope = opened;
    table->scope_count++;
}

// remove the top scope from the stack
void symtable_pop_scope(symtable *table) {
    if (table->curr_scope == NULL)
        error_exit(ERR_INTERNAL, 0, 0); // closing a block that was never opened

    scope *closed = table->curr_scope;
    table->curr_scope = closed->parent;
    table->scope_count--;

    hashtable_free(closed->symbols);
    free(closed);
}

int symtable_count(const symtable *table) {
    return table->scope_count;
}

// adds a variable to the current scope
Symbol *symtable_add_var(symtable *table, const char *name, Type type, bool is_mutable, SymbolKind kind) {
    if (table->curr_scope == NULL)
        error_exit(ERR_INTERNAL, 0, 0); // no block is open

    Symbol *symbol = malloc(sizeof(Symbol));
    if (symbol == NULL)
        error_exit(ERR_INTERNAL, 0, 0);

    symbol->name = name;
    symbol->kind = kind;
    symbol->type = type;
    symbol->is_mutable = is_mutable;
    symbol->id = table->next_id;

    if (!hashtable_insert(table->curr_scope->symbols, name, symbol)) {
        free(symbol);
        return NULL;
    }

    table->next_id++;
    return symbol;
}

// find a variable across all scopes, it starts with current and moves up
// shadowing works because it starts with the current scope
Symbol *symtable_find_var(const symtable *table, const char *name) {
    for (scope *current = table->curr_scope; current != NULL; current = current->parent) {
        Symbol *symbol = hashtable_find(current->symbols, name);
        if (symbol != NULL)
            return symbol;
    }
    return NULL;
}

Symbol *symtable_find_in_curr_scope(const symtable *table, const char *name) {
    if (table->curr_scope == NULL)
        return NULL;
    return hashtable_find(table->curr_scope->symbols, name);
}

FuncSymbol *symtable_add_func(symtable *table, const char *name, Param *params, int param_count, Type ret_type,
                              bool ret_explicit, bool is_main, node *decl) {
    FuncSymbol *func = malloc(sizeof(FuncSymbol));
    if (func == NULL)
        error_exit(ERR_INTERNAL, 0, 0);

    func->name = name;
    func->params = params;
    func->param_count = param_count;
    func->ret_type = ret_type;
    func->ret_explicit = ret_explicit;
    func->is_main = is_main;
    func->decl = decl;

    // insert into table and check
    if (!hashtable_insert(table->funcs, name, func)) {
        free(params);
        free(func);
        return NULL;
    }

    if (is_main) {
        if (table->main_func_count == 0)
            table->main_func = func;
        table->main_func_count++;
    }

    return func;
}

FuncSymbol *symtable_find_func(const symtable *table, const char *name) {
    return hashtable_find(table->funcs, name);
}

int symtable_main_count(const symtable *table) {
    return table->main_func_count;
}

FuncSymbol *symtable_get_main(const symtable *table) {
    return table->main_func;
}

const char *symtable_duplicate_param(const FuncSymbol *func) {
    for (int i = 0; i < func->param_count; i++)
        for (int j = 0; j < i; j++)
            if (strcmp(func->params[i].name, func->params[j].name) == 0)
                return func->params[i].name;
    return NULL;
}
