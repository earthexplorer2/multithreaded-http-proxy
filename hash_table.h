#ifndef HASH_TABLE_H
#define HASH_TABLE_H

#include "cache.h" // For cache_element

// Hash table entry
typedef struct hash_node {
    char* key;
    cache_element* value;
    struct hash_node* next;
} hash_node_t;

// Hash table
typedef struct {
    int size;
    hash_node_t** table;
} hash_table_t;

// Function prototypes
hash_table_t* create_hash_table(int size);
void hash_table_insert(hash_table_t* ht, char* key, cache_element* value);
cache_element* hash_table_lookup(hash_table_t* ht, char* key);
void hash_table_delete(hash_table_t* ht, char* key);
void destroy_hash_table(hash_table_t* ht);

#endif // HASH_TABLE_H