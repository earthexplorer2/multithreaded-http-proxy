#include <stdio.h>
#include <stdlib.h>
#include "task_queue.h"

// Global variables for the task queue
task_t* task_queue_head = NULL;
task_t* task_queue_tail = NULL;
pthread_mutex_t task_queue_lock;
pthread_cond_t task_queue_cond;

void initialize_task_queue() {
    pthread_mutex_init(&task_queue_lock, NULL);
    pthread_cond_init(&task_queue_cond, NULL);
}

void destroy_task_queue() {
    pthread_mutex_destroy(&task_queue_lock);
    pthread_cond_destroy(&task_queue_cond);
}

// Function to add a new task to the task queue
void enqueue_task(int client_socket) {
    task_t* new_task = (task_t*)malloc(sizeof(task_t));
    if (new_task == NULL) {
        perror("Failed to allocate memory for new task");
        return;
    }
    new_task->client_socket = client_socket;
    new_task->next = NULL;

    pthread_mutex_lock(&task_queue_lock);
    if (task_queue_tail == NULL) {
        task_queue_head = new_task;
        task_queue_tail = new_task;
    } else {
        task_queue_tail->next = new_task;
        task_queue_tail = new_task;
    }
    pthread_cond_signal(&task_queue_cond);
    pthread_mutex_unlock(&task_queue_lock);
}

// Function to retrieve a task from the task queue
task_t* dequeue_task() {
    pthread_mutex_lock(&task_queue_lock);
    while (task_queue_head == NULL && keep_running) {
        pthread_cond_wait(&task_queue_cond, &task_queue_lock);
    }

    task_t* task = NULL;
    if (keep_running) {
        if (task_queue_head != NULL) {
            task = task_queue_head;
            task_queue_head = task_queue_head->next;
            if (task_queue_head == NULL) {
                task_queue_tail = NULL;
            }
        }
    }

    pthread_mutex_unlock(&task_queue_lock);
    return task;
}

void broadcast_task_queue_cond() {
    pthread_cond_broadcast(&task_queue_cond);
}