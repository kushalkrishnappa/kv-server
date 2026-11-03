#include "stats.h"

// Exercise 3: fix concurrency bugs by Monitor

// These statistics should be implemented as a Monitor,
// which keeps track of dbserver's status

int n_writes = 0;  // number of writes
int n_reads = 0;   // number of reads
int n_deletes = 0; // number of deletes
int n_fails = 0;   // number of failed operations


static pthread_mutex_t sm = PTHREAD_MUTEX_INITIALIZER;

void inc_write() {
    pthread_mutex_lock(&sm);
    n_writes++;
    pthread_mutex_unlock(&sm);
}

void inc_read() {
    pthread_mutex_lock(&sm);
    n_reads++;
    pthread_mutex_unlock(&sm);
}

void inc_delete() {
    pthread_mutex_lock(&sm);
    n_deletes++;
    pthread_mutex_unlock(&sm);
}

void inc_fail() {
    pthread_mutex_lock(&sm);
    n_fails++;
    pthread_mutex_unlock(&sm);
}


int get_writes() {
    pthread_mutex_lock(&sm);
    int v = n_writes;
    pthread_mutex_unlock(&sm);
    return v;
}

int get_reads() {
    pthread_mutex_lock(&sm);
    int v = n_reads;
    pthread_mutex_unlock(&sm);
    return v;
}

int get_deletes() {
    pthread_mutex_lock(&sm);
    int v = n_deletes;
    pthread_mutex_unlock(&sm);
    return v;
}

int get_fails() {
    pthread_mutex_lock(&sm);
    int v = n_fails;
    pthread_mutex_unlock(&sm);
    return v;
}
