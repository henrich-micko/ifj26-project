/*
 * IFJ26 compiler, team xsestas00
 * hashtable.c: implementacia tabulky s rozptylenymi polozkami (variant TRP-izp)
 * Authors: xmickoh00 (Henrich Micko)
 */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "error.h"
#include "hashtable.h"

// Init size of hashtable, size should be 2**2, resizing: size*2
#define HASHTABLE_INIT_SIZE 16

// maximal capacity of table that can be used before resizing
#define HASHTABLE_MAX_SIZE_PERCENTAGE 0.7

typedef struct {
    char *key; // owned copy of the key, NULL marks a free slot
    void *value;
} hashtable_item;

struct hashtable {
    hashtable_item *items;
    size_t curr_size; // max size of .items
    size_t count;
    void (*free_value)(void *);
};

// hashing of key based on DJB: hash = hash * 33 + c.
static uint32_t hash_key(const char *key) {
    uint32_t hash = 5381;
    for (size_t i = 0; key[i] != '\0'; i++)
        hash = hash * 33 + (unsigned char)key[i];
    return hash;
}

// find index in hashtable for hash key
static size_t find_free_index(const hashtable *table, const char *key) {
    size_t index = (size_t)hash_key(key) & (table->curr_size - 1);

    while (table->items[index].key != NULL) {
        if (strcmp(table->items[index].key, key) == 0)
            break;
        index = (index + 1) & (table->curr_size - 1);
    }
    return index;
}

static void resize(hashtable *table, size_t new_size) {
    hashtable_item *old_items = table->items;
    size_t old_size = table->curr_size;

    hashtable_item *new_items = calloc(new_size, sizeof(hashtable_item));
    if (new_items == NULL)
        error_exit(ERR_INTERNAL, 0, 0);

    table->items = new_items;
    table->curr_size = new_size;

    for (size_t i = 0; i < old_size; i++) {
        if (old_items[i].key == NULL)
            continue;
        size_t index = find_free_index(table, old_items[i].key);
        table->items[index] = old_items[i];
    }

    free(old_items);
}

hashtable *hashtable_init(void (*free_value)(void *)) {
    hashtable *table = malloc(sizeof(hashtable));
    if (table == NULL)
        error_exit(ERR_INTERNAL, 0, 0);

    table->curr_size = HASHTABLE_INIT_SIZE;
    table->count = 0;
    table->free_value = free_value;

    table->items = calloc(table->curr_size, sizeof(hashtable_item));
    if (table->items == NULL)
        error_exit(ERR_INTERNAL, 0, 0);

    return table;
}

void hashtable_free(hashtable *table) {
    if (table == NULL)
        return;

    for (size_t i = 0; i < table->curr_size; i++) {
        if (table->items[i].key == NULL)
            continue;
        free(table->items[i].key);
        if (table->free_value != NULL)
            table->free_value(table->items[i].value);
    }

    free(table->items);
    free(table);
}

bool hashtable_insert(hashtable *table, const char *key, void *value) {
    size_t index = find_free_index(table, key);

    // check if the index is free
    if (table->items[index].key != NULL)
        return false;

    if ((double)(table->count + 1) > (double)table->curr_size * HASHTABLE_MAX_SIZE_PERCENTAGE) {
        resize(table, table->curr_size * 2);
        index = find_free_index(table, key); // resize moved the items, so the index has to be found again
    }

    size_t key_len = strlen(key) + 1;
    char *key_copy = malloc(key_len);
    if (key_copy == NULL)
        error_exit(ERR_INTERNAL, 0, 0);
    memcpy(key_copy, key, key_len);

    table->items[index].key = key_copy;
    table->items[index].value = value;
    table->count++;
    return true;
}

void *hashtable_find(const hashtable *table, const char *key) {
    size_t index = find_free_index(table, key);
    if (table->items[index].key == NULL)
        return NULL;
    return table->items[index].value;
}

size_t hashtable_count(const hashtable *table) {
    return table->count;
}
