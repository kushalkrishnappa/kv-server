/*
 * db client for CS5600 Lab3
 *
 * this is a really ugly piece of code, need to clean it up before the
 * next time I assign it.
 *
 * Peter Desnoyers, 2020
 *
 * 2021 fall: modified by CS5600 staff
 */

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <zlib.h>
#include <pthread.h>
#include <argp.h>
#include <assert.h>

#include "lab3.h"

/* --------- argument parsing ---------- */

static struct argp_option options[] = {
    {"set",          'S', "KEY",  0, "set KEY to VALUE"},
    {"get",          'G', "KEY",  0, "get value for KEY"},
    {"delete",       'D', "KEY",  0, "delete KEY"},
    {"quit",         'q',  0,     0, "send QUIT command"},
    {"test",         'T', "#threads",  0, "run your concurrency test with given number of threads"},
    {0}
};

enum {OP_SET = 1, OP_GET = 2, OP_DELETE = 3, OP_QUIT = 4, OP_TEST = 5};

struct args {
    int nthreads;
    int count;
    int port;
    int max;
    int op;
    char *key;
    char *val;
    char *logfile;
    FILE *logfp;
    struct sockaddr_in addr;
};

static error_t parse_opt(int key, char *arg, struct argp_state *state)
{
    struct args *a = state->input;
    switch (key) {
    case ARGP_KEY_INIT:
        a->nthreads = 1;
        a->count = 1000;
        a->port = 5600;
        a->max = 200;
        a->logfp = NULL;
        break;

    case 'l':
        a->logfile = arg;
        if ((a->logfp = fopen(arg, "w")) == NULL)
            fprintf(stderr, "Error opening logfile : %s : %s\n", arg,
                    strerror(errno)), exit(1);
        break;

    case 'q':
        a->op = OP_QUIT;
        break;

    case 'G':
        a->op = OP_GET;
        if (strlen(arg) > 30)
            printf("key must be <= 30 chars\n"), argp_usage(state);
        a->key = arg;
        break;

    case 'S':
        a->op = OP_SET;
        if (strlen(arg) > 30)
            printf("key must be <= 30 chars\n"), argp_usage(state);
        a->key = arg;
        break;

    case 'T':
        a->op = OP_TEST;
        a->nthreads = atoi(arg);
        if (a->nthreads == 0) {
            printf("#threads must be a number\n"), argp_usage(state);
        }
        break;

    case 'D':
        a->op = OP_DELETE;
        if (strlen(arg) > 30)
            printf("key must be <= 30 chars\n"), argp_usage(state);
        a->key = arg;
        break;

    case 'n':
        a->count = atoi(arg); break;

    case 'p':
        a->port = atoi(arg);
        break;

    case ARGP_KEY_ARG:
        if (state->arg_num == 0 && a->op == OP_SET) {
            a->val = arg;
        printf("val set to %s\n", arg);
    }
        else
            argp_usage(state);
        break;
    }
    return 0;
}

static struct argp argp = { options, parse_opt, NULL, NULL};

/* --------- everything else ---------- */

int do_connect(struct sockaddr_in *addr)
{
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0 || connect(sock, (struct sockaddr*)addr, sizeof(*addr)) < 0)
        fprintf(stderr, "can't connect: %s\n", strerror(errno)), exit(0);
    return sock;
}


void do_del(struct args *args, char *name, char *result, int quiet)
{
    int sock = do_connect(&args->addr);

    struct request rq;
    snprintf(rq.name, sizeof(rq.name), "%s", name);

    rq.op_status = 'D';
    int val = write(sock, &rq, sizeof(rq));
    if ((val = read(sock, &rq, sizeof(rq))) < 0)
        printf("DEL: REPLY: READ ERROR: %s\n", strerror(errno));
    else if (val < sizeof(rq))
        printf("DEL: REPLY: SHORT READ: %d\n", val);
    else if (rq.op_status != 'K' && !quiet)
        printf("DEL: FAILED (%c)\n", rq.op_status);
    else if (!quiet)
        printf("ok\n");

    if (result != NULL)
        *result = rq.op_status;

    close(sock);
}

void do_set(struct args *args, char *name, void *data, int len, char *result, int quiet)
{
    int sock = do_connect(&args->addr);

    struct request rq;
    snprintf(rq.name, sizeof(rq.name), "%s", name);
    int val;

    rq.op_status = 'W';
    sprintf(rq.len, "%d", len);
    write(sock, &rq, sizeof(rq));
    write(sock, data, len);
    if ((val = read(sock, &rq, sizeof(rq))) < 0)
        printf("WRITE: REPLY: READ ERROR: %s\n", strerror(errno));
    else if (val < sizeof(rq))
        printf("WRITE: REPLY: SHORT READ: %d\n", val);
    else if (rq.op_status != 'K' && !quiet)
        printf("WRITE: FAILED (%c)\n", rq.op_status);
    else if (!quiet)
        printf("ok\n");

    if (result != NULL)
        *result = rq.op_status;
    close(sock);
}

void do_quit(struct args *args)
{
    int sock = do_connect(&args->addr);
    struct request rq;
    rq.op_status = 'Q';
    write(sock, &rq, sizeof(rq));
    /* if both sides close-on-exit you won't get TIME_WAIT */
}

void do_get(struct args *args, char *name, void *data, int *len_p, char *result)
{
    int val, sock = do_connect(&args->addr);
    struct request rq;
    snprintf(rq.name, sizeof(rq.name), "%s", name);

    rq.op_status = 'R';
    sprintf(rq.len, "%d", 0);
    write(sock, &rq, sizeof(rq));
    if ((val = read(sock, &rq, sizeof(rq))) < 0)
        printf("READ: REPLY: READ ERROR: %s\n", strerror(errno));
    else if (val < sizeof(rq))
        printf("READ: REPLY: SHORT READ: %d\n", val);
    else if (rq.op_status != 'K')
        printf("READ: FAILED (%c)\n", rq.op_status);
    else {
        int len = atoi(rq.len);
        char buf[len];

        for (void *ptr = buf, *max = ptr+len; ptr < max; ) {
            int n = read(sock, ptr, max-ptr);
            if (n < 0) {
                printf("READ DATA: READ ERROR: %s\n", strerror(errno));
                break;
            }
            ptr += n;
        }
        if (data != NULL) {
            memcpy(data, buf, len);
            *len_p = len;
        }
        else
            printf("=\"%.*s\"\n", len, buf);
    }

    if (result != NULL)
        *result = rq.op_status;

    close(sock);
}


// === concurrency test ===
// helper functions
// (feel free to modify helper functions)

// helper function: generate random string
void randstr(char *buf, int len)
{
    for (int i = 0; i < len; i++)
        buf[i] = 'A' + (random() % 25);
}

// helper function: generate random keys
void gen_randkey(char *buf) {
    int len = random() % 30;
    randstr(buf, len);
}

// helper function: generate random values
void gen_randval(char *buf) {
    int len = random() % 4096;
    randstr(buf, len);
}

#define OPS 200
#define KEYS_PER_THREAD 8
#define HOT_KEYS 4
#define VAL_BUF 4097

static pthread_mutex_t fail_lock = PTHREAD_MUTEX_INITIALIZER;
static int fail_count = 0;
static pthread_barrier_t start_barrier;

struct targ {
    struct args *a;
    int tid;
    int nthreads;
    unsigned int seed;
    pthread_t th;
};

// record a failure; only the first few are printed
static void fail(int tid, const char *fmt, ...)
{
    va_list ap;
    pthread_mutex_lock(&fail_lock);
    if (fail_count < 10) {
        printf("FAIL (thread %d): ", tid);
        va_start(ap, fmt);
        vprintf(fmt, ap);
        va_end(ap);
        printf("\n");
    }
    fail_count++;
    pthread_mutex_unlock(&fail_lock);
}

// thread-safe version of randstr (random() is not used in workers)
static void randstr_r(unsigned int *seed, char *buf, int len)
{
    for (int i = 0; i < len; i++)
        buf[i] = 'A' + (rand_r(seed) % 25);
}

// test-only get: quiet on miss, zeroed request, len = bytes actually received
static void t_get(struct args *a, char *name, void *data, int *len_p, char *result)
{
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0 || connect(sock, (struct sockaddr *)&a->addr, sizeof(a->addr)) < 0) {
        fprintf(stderr, "can't connect: %s\n", strerror(errno));
        exit(1);
    }
    struct request rq;
    memset(&rq, 0, sizeof(rq));
    snprintf(rq.name, sizeof(rq.name), "%s", name);
    rq.op_status = 'R';
    sprintf(rq.len, "%d", 0);
    write(sock, &rq, sizeof(rq));
    if (read(sock, &rq, sizeof(rq)) == sizeof(rq) && rq.op_status == 'K') {
        int want = atoi(rq.len), got = 0, n;
        char buf[want > 0 ? want : 1];

        while (got < want && (n = read(sock, buf + got, want - got)) > 0)
            got += n;
        memcpy(data, buf, got);
        *len_p = got;
    }
    *result = rq.op_status;
    close(sock);
}

// run fn on n threads, each phase starting together at the barrier
static void run_phase(struct args *a, int n, void *(*fn)(void *))
{
    struct targ *t = calloc(n, sizeof(*t));
    assert(t != NULL);
    pthread_barrier_init(&start_barrier, NULL, n);
    for (int i = 0; i < n; i++) {
        t[i].a = a;
        t[i].tid = i;
        t[i].nthreads = n;
        t[i].seed = (unsigned int)random();
        if (pthread_create(&t[i].th, NULL, fn, &t[i]) != 0) {
            perror("pthread_create");
            exit(1);
        }
    }
    for (int i = 0; i < n; i++)
        pthread_join(t[i].th, NULL);
    pthread_barrier_destroy(&start_barrier);
    free(t);
}

// phase 1: each thread owns private keys and checks against a local model
static void *phase1_thread(void *arg)
{
    struct targ *t = arg;
    char *model[KEYS_PER_THREAD] = {0};
    int mlen[KEYS_PER_THREAD] = {0};
    char key[32], val[VAL_BUF], got[VAL_BUF], result;
    int len;

    pthread_barrier_wait(&start_barrier);
    for (int i = 0; i < OPS; i++) {
        int j = rand_r(&t->seed) % KEYS_PER_THREAD;
        int r = rand_r(&t->seed) % 100;
        snprintf(key, sizeof(key), "p%d_%d", t->tid, j);

        if (r < 50) {
            len = 0;
            result = 0;
            t_get(t->a, key, got, &len, &result);
            if (model[j] != NULL) {
                if (result != 'K')
                    fail(t->tid, "get %s: got %c, expected K", key, result);
                else if (len != mlen[j] || memcmp(got, model[j], len) != 0)
                    fail(t->tid, "get %s: value mismatch (len %d, expected %d)",
                         key, len, mlen[j]);
            } else if (result != 'X') {
                fail(t->tid, "get %s: got %c, expected X (absent)", key, result);
            }
        } else if (r < 85) {
            len = 1 + rand_r(&t->seed) % 4095;
            randstr_r(&t->seed, val, len);
            result = 0;
            do_set(t->a, key, val, len, &result, 1);
            if (result != 'K') {
                fail(t->tid, "set %s: got %c, expected K", key, result);
            } else {
                free(model[j]);
                model[j] = malloc(len);
                assert(model[j] != NULL);
                memcpy(model[j], val, len);
                mlen[j] = len;
            }
        } else {
            result = 0;
            do_del(t->a, key, &result, 1);
            if (result != 'K')
                fail(t->tid, "del %s: got %c, expected K", key, result);
            else {
                free(model[j]);
                model[j] = NULL;
            }
        }
    }

    for (int j = 0; j < KEYS_PER_THREAD; j++) {
        snprintf(key, sizeof(key), "p%d_%d", t->tid, j);
        do_del(t->a, key, NULL, 1);
        free(model[j]);
    }
    return NULL;
}

// phase 2: all threads hammer shared keys; check values are self-consistent
static void *phase2_thread(void *arg)
{
    struct targ *t = arg;
    int *last_seen = malloc(HOT_KEYS * t->nthreads * sizeof(int));
    int seq[HOT_KEYS] = {0};
    char key[32], val[VAL_BUF], got[VAL_BUF], payload[VAL_BUF], result;
    int len;

    assert(last_seen != NULL);
    for (int i = 0; i < HOT_KEYS * t->nthreads; i++)
        last_seen[i] = -1;

    pthread_barrier_wait(&start_barrier);
    for (int i = 0; i < OPS; i++) {
        int k = rand_r(&t->seed) % HOT_KEYS;
        int r = rand_r(&t->seed) % 100;
        snprintf(key, sizeof(key), "hot_%d", k);

        if (r < 60) {
            len = 0;
            result = 0;
            t_get(t->a, key, got, &len, &result);
            if (result == 'K') {
                char rkey[32];
                int wtid, wseq;
                unsigned long crc;
                char *p1, *p2, *p3, *p4, *end;

                got[len] = '\0';
                p1 = strchr(got, '|');
                p2 = p1 ? strchr(p1 + 1, '|') : NULL;
                p3 = p2 ? strchr(p2 + 1, '|') : NULL;
                p4 = p3 ? strchr(p3 + 1, '|') : NULL;
                if (p4 == NULL || p1 - got >= (int)sizeof(rkey)) {
                    fail(t->tid, "get %s: malformed value (len %d)", key, len);
                    continue;
                }
                memcpy(rkey, got, p1 - got);
                rkey[p1 - got] = '\0';
                wtid = atoi(p1 + 1);
                wseq = atoi(p2 + 1);
                crc = strtoul(p4 + 1, &end, 10);
                if (strcmp(rkey, key) != 0)
                    fail(t->tid, "get %s: value belongs to key %s", key, rkey);
                else if (wtid < 0 || wtid >= t->nthreads)
                    fail(t->tid, "get %s: bad writer tid %d", key, wtid);
                else if (*end != '\0' ||
                         crc != crc32(0, (Bytef *)(p3 + 1), p4 - p3 - 1))
                    fail(t->tid, "get %s: crc mismatch (torn value?)", key);
                else if (wseq < last_seen[k * t->nthreads + wtid])
                    fail(t->tid, "get %s: writer %d seq went back %d -> %d", key,
                         wtid, last_seen[k * t->nthreads + wtid], wseq);
                else
                    last_seen[k * t->nthreads + wtid] = wseq;
            } else if (result != 'X') {
                fail(t->tid, "get %s: unexpected status %c", key, result);
            }
        } else if (r < 90) {
            int plen = 1 + rand_r(&t->seed) % 3000;
            randstr_r(&t->seed, payload, plen);
            len = snprintf(val, sizeof(val), "%s|%d|%d|", key, t->tid, seq[k]);
            memcpy(val + len, payload, plen);
            len += plen;
            len += snprintf(val + len, sizeof(val) - len, "|%lu",
                            (unsigned long)crc32(0, (Bytef *)payload, plen));
            result = 0;
            do_set(t->a, key, val, len, &result, 1);
            if (result != 'K')
                fail(t->tid, "set %s: got %c, expected K", key, result);
            else
                seq[k]++;
        } else {
            result = 0;
            do_del(t->a, key, &result, 1);
            if (result != 'K' && result != 'X')
                fail(t->tid, "del %s: unexpected status %c", key, result);
        }
    }
    free(last_seen);
    return NULL;
}

// phase 3: threads fill the table in parallel, main checks the full-table rules
static void *phase3_thread(void *arg)
{
    struct targ *t = arg;
    char key[32], val[32], result;

    pthread_barrier_wait(&start_barrier);
    for (int i = t->tid; i < TABLE_MAX; i += t->nthreads) {
        snprintf(key, sizeof(key), "f_%d", i);
        snprintf(val, sizeof(val), "fill%d", i);
        result = 0;
        do_set(t->a, key, val, strlen(val), &result, 1);
        if (result != 'K')
            fail(t->tid, "fill %s: got %c, expected K", key, result);
    }
    return NULL;
}

static void phase3_checks(struct args *a)
{
    char key[32], got[VAL_BUF], result;
    int len;

    for (int i = 0; i < TABLE_MAX; i++) {
        char want[32];
        snprintf(key, sizeof(key), "f_%d", i);
        snprintf(want, sizeof(want), "fill%d", i);
        len = 0;
        result = 0;
        t_get(a, key, got, &len, &result);
        if (result != 'K' || len != (int)strlen(want) || memcmp(got, want, len) != 0)
            fail(-1, "read back %s: got status %c len %d", key, result, len);
    }

    result = 0;
    do_set(a, "f_extra", "x", 1, &result, 1);
    if (result != 'X')
        fail(-1, "set f_extra on full table: got %c, expected X", result);

    result = 0;
    do_set(a, "f_0", "newval", 6, &result, 1);
    if (result != 'K')
        fail(-1, "overwrite f_0 on full table: got %c, expected K", result);
    len = 0;
    result = 0;
    t_get(a, "f_0", got, &len, &result);
    if (result != 'K' || len != 6 || memcmp(got, "newval", 6) != 0)
        fail(-1, "read back f_0: got status %c len %d", result, len);

    result = 0;
    do_del(a, "f_1", &result, 1);
    if (result != 'K')
        fail(-1, "del f_1: got %c, expected K", result);
    result = 0;
    do_set(a, "f_extra", "x", 1, &result, 1);
    if (result != 'K')
        fail(-1, "set f_extra after freeing a slot: got %c, expected K", result);

    result = 0;
    do_set(a, "f_extra2", "y", 1, &result, 1);
    if (result != 'X')
        fail(-1, "set f_extra2 on refilled table: got %c, expected X", result);

    for (int i = 0; i < TABLE_MAX; i++) {
        snprintf(key, sizeof(key), "f_%d", i);
        do_del(a, key, NULL, 1);
    }
    do_del(a, "f_extra", NULL, 1);
    do_del(a, "f_extra2", NULL, 1);
}

/*
 * Exercise 5:
 * Write your own concurrency tests.
 *
 * You should (these are *suggestions* not requirements):
 *
 *  - create multiple threads and send concurrent operations to dbserver
 *
 *  - try to produce unnatural schedules and interleaving too
 *
 *  - you don't have to follow the six rules or always use monitor here
 *    because this is for debugging purpose. For example,
 *
 *    -- you can use sleep,
 *
 *    -- and feel free to use synchronization primitives (e.g., mutexes)
 *    whatever way you like
 *
 *  - to check correctness, we suggest you to compare your writes and check
 *  the return values from reads. How? remember your write values and compare
 *  the values when you read from the same keys.
 *
 *  - hints:
 *    -- read "do_get/do_set/do_del" to see how to issue these operations
 *    -- you can use the above helper functions to generate keys/values
 *    -- if you want share data between multiple threads, protect the shared data with mutex!
 *       (note: you will not lose points due to coding style in Exercise 5.)
 */
void do_test(struct args *a)
{
    // report a dropped connection as a test failure instead of dying on SIGPIPE
    signal(SIGPIPE, SIG_IGN);
    // below is a simple single-threaded test
    char data[4096];
    int len = 4096;
    char result;

    do_set(a, "key0", "val0", strlen("val0"), NULL, 1);
    do_get(a, "key0", &data, &len, NULL);
    data[len] = '\0';    // why we add this? for strcmp
    assert (strcmp(data,"val0") == 0);

    do_del(a, "key0", NULL, 1);
    printf("Expected to see: \"READ: FAILED (X)\" below\n");
    do_get(a, "key0", &data, &len, &result); // should have a READ ERROR
    data[len] = '\0';
    assert (result == 'X');


    // fix random seed; easier to reproduce your bugs
    srandom(5600);

    int num_threads = a->nthreads;
    int p1_threads = num_threads;

    // phase 1 keys must never hit the table limit
    if (p1_threads * KEYS_PER_THREAD >= TABLE_MAX) {
        p1_threads = (TABLE_MAX - 1) / KEYS_PER_THREAD;
        printf("note: phase 1 limited to %d threads (table size)\n", p1_threads);
    }

    printf("phase 1: private keys, %d threads\n", p1_threads);
    run_phase(a, p1_threads, phase1_thread);

    printf("phase 2: shared hot keys, %d threads\n", num_threads);
    run_phase(a, num_threads, phase2_thread);
    for (int k = 0; k < HOT_KEYS; k++) {
        char key[32];
        snprintf(key, sizeof(key), "hot_%d", k);
        do_del(a, key, NULL, 1);
    }

    printf("phase 3: full table, %d threads\n", num_threads);
    run_phase(a, num_threads, phase3_thread);
    phase3_checks(a);

    if (fail_count > 0) {
        printf("TEST FAILED (%d failures)\n", fail_count);
        exit(1);
    }
    printf("TEST PASSED\n");
}



int main(int argc, char **argv)
{
    struct args args;
    memset(&args, 0, sizeof(args));

    argp_parse(&argp, argc, argv, 0, 0, &args);

    args.addr = (struct sockaddr_in){
        .sin_family = AF_INET,
        .sin_port = htons(args.port),
        .sin_addr.s_addr = inet_addr("127.0.0.1")}; /* localhost */

    if (args.op == OP_SET)
        do_set(&args, args.key, args.val, strlen(args.val), NULL, 0);
    else if (args.op == OP_GET)
        do_get(&args, args.key, NULL, NULL, NULL);
    else if (args.op == OP_DELETE)
        do_del(&args, args.key, NULL, 0);
    else if (args.op == OP_QUIT)
        do_quit(&args);
    else if (args.op == OP_TEST)
        do_test(&args);
    else
        printf("See usage: \"dbclient --help\"\n");
}

