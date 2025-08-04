#include "hash_table.h"
#include <stdlib.h>
#include <string.h>

// Hash function (djb2)
static unsigned long hash(char* str) {
    unsigned long hash = 5381;
    int c;
    while ((c = *str++))
        hash = ((hash << 5) + hash) + c; /* hash * 33 + c */
    return hash;
}

hash_table_t* create_hash_table(int size) {
    hash_table_t* ht = malloc(sizeof(hash_table_t));
    ht->size = size;
    ht->table = calloc(size, sizeof(hash_node_t*));
    return ht;
}

void hash_table_insert(hash_table_t* ht, char* key, cache_element* value) {
    unsigned long index = hash(key) % ht->size;
    hash_node_t* new_node;
    
    new_node = malloc(sizeof(hash_node_t));
    new_node->key = strdup(key);
    new_node->value = value;
    new_node->next = ht->table[index];
    ht->table[index] = new_node;
}

cache_element* hash_table_lookup(hash_table_t* ht, char* key) {
    unsigned long index = hash(key) % ht->size;
    hash_node_t* node;

    node = ht->table[index];
    while (node) {
        if (strcmp(node->key, key) == 0) {
            return node->value;
        }
        node = node->next;
    }
    return NULL;
}

void hash_table_delete(hash_table_t* ht, char* key) {
    unsigned long index = hash(key) % ht->size;
    hash_node_t* node;
    hash_node_t* prev = NULL;

    node = ht->table[index];
    while (node) {
        if (strcmp(node->key, key) == 0) {
            if (prev) {
                prev->next = node->next;
            } else {
                ht->table[index] = node->next;
            }
            free(node->key);
            free(node);
            return;
        }
        prev = node;
        node = node->next;
    }
}

void destroy_hash_table(hash_table_t* ht) {
    int i;
    for (i = 0; i < ht->size; i++) {
        hash_node_t* node = ht->table[i];
        hash_node_t* temp;
        while (node) {
            temp = node;
            node = node->next;
            free(temp->key);
            free(temp);
        }
    }
    free(ht->table);
    free(ht);
}