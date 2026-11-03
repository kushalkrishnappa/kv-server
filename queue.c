#include "queue.h"

// Exercise 2: implement a concurrent queue

static pthread_mutex_t qm = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t qcv = PTHREAD_COND_INITIALIZER;


// add a new task to the end of the queue
// NOTE: queue must be implemented as a monitor
void enqueue(queue_t *q, task_t *t) {
    pthread_mutex_lock(&qm);
    t->next = NULL;
    if (q->head == NULL) {
        q->head = t;
        q->tail = t;
    } else {
        q->tail->next = t;
        q->tail = t;
    }
    q->count++;
    pthread_cond_signal(&qcv);
    pthread_mutex_unlock(&qm);
}

// fetch a task from the head of the queue.
// if the queue is empty, the thread should wait.
// NOTE: queue must be implemented as a monitor
task_t* dequeue(queue_t *q) {
    pthread_mutex_lock(&qm);
    while (q->count == 0) {
        pthread_cond_wait(&qcv, &qm);
    }
    task_t *t = q->head;
    q->head = t->next;
    if (q->head == NULL) {
        q->tail = NULL;
    }
    q->count--;
    pthread_mutex_unlock(&qm);
    return t;
}

// return the number of tasks in the queue.
// NOTE: queue must be implemented as a monitor
int queue_count(queue_t *q) {
    pthread_mutex_lock(&qm);
    int c = q->count;
    pthread_mutex_unlock(&qm);
    return c;
}
