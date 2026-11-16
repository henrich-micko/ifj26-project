/*
 * IFJ26 compiler, team xsestas00
 * hashtable.h: rozhranie tabulky s rozptylenymi polozkami (variant TRP-izp)
 * Authors: xmickoh00 (Henrich Micko)
 */

#ifndef HASHTABLE_H
#define HASHTABLE_H

#include <stdbool.h>
#include <stddef.h>

typedef struct hashtable hashtable;

// init hashtable, free_value is called on values when freeing, NULL means the caller owns them
hashtable *hashtable_init(void (*free_value)(void *));

// free hashtable, its keys and its values, NULL is allowed
void hashtable_free(hashtable *table);

// insert key and value, key is copied, returns false if the key is already in the table
bool hashtable_insert(hashtable *table, const char *key, void *value);

// find value of the key, NULL if the key is not in the table
void *hashtable_find(const hashtable *table, const char *key);

// number of items in the table
size_t hashtable_count(const hashtable *table);

#endif
