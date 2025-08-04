#ifndef TASK_QUEUE_H
#define TASK_QUEUE_H

#include <pthread.h>
#include <signal.h>

// Task queue for thread pool
typedef struct task {
    int client_socket;
    struct task* next;
} task_t;

// Global variables for the task queue
extern task_t* task_queue_head; // Declares & Guarantees that this variable (task_queue_head) exists elsewhere
extern task_t* task_queue_tail;
extern pthread_mutex_t task_queue_lock;
extern pthread_cond_t task_queue_cond;
extern volatile sig_atomic_t keep_running;

// Function prototypes
void initialize_task_queue();
void destroy_task_queue();
void enqueue_task(int client_socket);
task_t* dequeue_task();
void broadcast_task_queue_cond();

#endif // TASK_QUEUE_H