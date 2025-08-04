#include "cache.h"
#include "config.h"
#include "hash_table.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <pthread.h>


cache_element* head = NULL;
cache_element* tail = NULL;
int cache_size = 0;
hash_table_t* cache_hash = NULL;
pthread_mutex_t cache_lock = PTHREAD_MUTEX_INITIALIZER;

void initialize_cache() {
    head = NULL;
    tail = NULL;
    cache_size = 0;
    cache_hash = create_hash_table(1000);
}



// Move element to front of the list
void move_to_front(cache_element* element) {
    if (element == head) return; // Already at front

    if (element->prev) element->prev->next = element->next;
    if (element->next) element->next->prev = element->prev;

    if (element == tail && element->prev) {
        tail = element->prev;
    }

    element->next = head;
    element->prev = NULL;
    if (head) head->prev = element;
    head = element;
    if (tail == NULL) tail = head;
}

cache_element* find(char* url) {
    pthread_mutex_lock(&cache_lock);
    cache_element* site = hash_table_lookup(cache_hash, url);
    if (site != NULL) {
        move_to_front(site);
    }
    pthread_mutex_unlock(&cache_lock);
    return site;
}

void remove_cache_element() {
    if (tail == NULL) return; // Cache is empty

    cache_element* to_remove = tail;
    cache_size -= (to_remove->len + sizeof(cache_element) + strlen(to_remove->url) + 1);

    // Remove from hash table
    hash_table_delete(cache_hash, to_remove->url);

    tail = tail->prev;
    if (tail) {
        tail->next = NULL;
    } else {
        head = NULL; // Cache is now empty
    }

    free(to_remove->data);
    free(to_remove->url);
    free(to_remove);
}

int add_cache_element(char* data, int size, char* url) {
    int element_size = size + strlen(url) + 1 + sizeof(cache_element);
    if (element_size > MAX_ELEMENT_SIZE) return 0;

    pthread_mutex_lock(&cache_lock);

    while (cache_size + element_size > MAX_SIZE) {
        remove_cache_element();
    }

    cache_element* new_element = (cache_element*)malloc(sizeof(cache_element));
    new_element->data = (char*)malloc(size);
    memcpy(new_element->data, data, size);
    new_element->len = size;
    new_element->url = strdup(url);
    new_element->lru_time_track = time(NULL);
    new_element->prev = NULL;
    new_element->next = head;

    if (head) {
        head->prev = new_element;
    }
    head = new_element;
    if (tail == NULL) {
        tail = new_element;
    }

    cache_size += element_size;
    hash_table_insert(cache_hash, new_element->url, new_element);

    pthread_mutex_unlock(&cache_lock);

    return 1;
}

void destroy_cache() {
    pthread_mutex_lock(&cache_lock);
    destroy_hash_table(cache_hash);
    pthread_mutex_unlock(&cache_lock);
    pthread_mutex_destroy(&cache_lock);
}