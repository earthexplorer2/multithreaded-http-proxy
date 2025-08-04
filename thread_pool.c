#include "thread_pool.h"
#include "task_queue.h"
#include <stdlib.h>
#include <stdio.h>

extern volatile sig_atomic_t keep_running;
void* worker_thread(void* arg);
void* process_client_request(void* socketNew);

void* worker_thread(void* arg) {
    while (keep_running) {
        task_t* task = dequeue_task();
        if (task != NULL) {
            process_client_request(&task->client_socket);
            free(task);
        }
    }
    return NULL;
}

thread_pool_t* create_thread_pool(int thread_count) {
    thread_pool_t* pool = (thread_pool_t*)malloc(sizeof(thread_pool_t));
    pool->threads = (pthread_t*)malloc(sizeof(pthread_t) * thread_count);
    pool->thread_count = thread_count;

    for (int i = 0; i < thread_count; i++) {
        if (pthread_create(&pool->threads[i], NULL, worker_thread, NULL) != 0) {
            perror("Failed to create thread");
            exit(1);
        }
    }
    return pool;
}

void destroy_thread_pool(thread_pool_t* pool) {
    for (int i = 0; i < pool->thread_count; i++) {
        pthread_join(pool->threads[i], NULL);
    }
    free(pool->threads);
    free(pool);
}