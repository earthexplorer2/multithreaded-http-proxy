#ifndef THREAD_POOL_H
#define THREAD_POOL_H

#include <pthread.h>

// Structure to represent the thread pool
typedef struct {
    pthread_t* threads;
    int thread_count;
} thread_pool_t;

// Function to create and initialize the thread pool
thread_pool_t* create_thread_pool(int thread_count);

// Function to destroy the thread pool and free resources
void destroy_thread_pool(thread_pool_t* pool);

#endif // THREAD_POOL_H