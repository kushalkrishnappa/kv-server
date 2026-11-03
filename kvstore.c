#include "kvstore.h"


// Exercise 4: finish implementing kvstore
// one lock guards the whole store
static pthread_mutex_t kv_lock = PTHREAD_MUTEX_INITIALIZER;

// caller must hold kv_lock
static int find(kvstore_t *kv, char *key) {
    for (int i = 0; i < TABLE_MAX; i++) {
        if (kv->keys[i].stat == 1 && strcmp(kv->keys[i].key, key) == 0)
            return i;
    }
    return -1;
}


/* read a key from the key-value store.
 *
 * if key doesn't exist, return NULL.
 *
 * NOTE: kv-store must be implemented as a monitor.
 */
char* kv_read(kvstore_t *kv, char *key) {
    char *copy = NULL;

    pthread_mutex_lock(&kv_lock);
    int i = find(kv, key);
    if (i >= 0) {
        copy = malloc(strlen(kv->values[i]) + 1);
        if (copy != NULL)
            strcpy(copy, kv->values[i]);
    }
    pthread_mutex_unlock(&kv_lock);
    return copy;
}


/* write a key-value pair into the kv-store.
 *
 * - if the key exists, overwrite the old value.
 * - if key doesn't exit,
 *     -- insert one if the number of keys is smaller than TABLE_MAX
 *     -- return failure if the number of keys equals TABLE_MAX
 * - return 0 for success; return 1 for failures.
 *
 * notes:
 * - the "val" locates in stack, you must copy the string to
 *   kv-store's own memory. (hint: use malloc)
 * - the "val" is a null-terminated string. Pay attention to how many bytes you
 *   need to allocate. (hint: you need an extra to store '\0').
 * - Read "man strlen" and "man strcpy" to see how they handle string length.
 *
 * NOTE: kv-store must be implemented as a monitor.
 */

int kv_write(kvstore_t *kv, char *key, char *val) {
    int ret = 1;

    pthread_mutex_lock(&kv_lock);
    // empty values are rejected
    if (val[0] != '\0') {
        int i = find(kv, key);
        if (i < 0) {
            for (int j = 0; j < TABLE_MAX; j++) {
                if (kv->keys[j].stat == 0) {
                    i = j;
                    break;
                }
            }
            if (i >= 0) {
                char *copy = malloc(strlen(val) + 1);
                if (copy != NULL) {
                    strcpy(copy, val);
                    snprintf(kv->keys[i].key, sizeof(kv->keys[i].key), "%s", key);
                    kv->keys[i].stat = 1;
                    kv->values[i] = copy;
                    ret = 0;
                }
            }
        } else {
            char *copy = malloc(strlen(val) + 1);
            if (copy != NULL) {
                strcpy(copy, val);
                free(kv->values[i]);
                kv->values[i] = copy;
                ret = 0;
            }
        }
    }
    pthread_mutex_unlock(&kv_lock);
    return ret;
}


/* delete a key-value pair from the kv-store.
 *
 * - if the key exists, delete it.
 * - if the key doesn't exits, do nothing.
 *
 * NOTE: kv-store must be implemented as a monitor.
 */
void kv_delete(kvstore_t *kv, char *key) {
    pthread_mutex_lock(&kv_lock);
    int i = find(kv, key);
    if (i >= 0) {
        free(kv->values[i]);
        kv->values[i] = NULL;
        kv->keys[i].stat = 0;
    }
    pthread_mutex_unlock(&kv_lock);
}


// print kv-store's contents to stdout
// note: use any format that you like; this is mostly for debugging purpose
void kv_dump(kvstore_t *kv) {
    pthread_mutex_lock(&kv_lock);
    for (int i = 0; i < TABLE_MAX; i++) {
        if (kv->keys[i].stat == 1)
            printf("%s = \"%s\"\n", kv->keys[i].key, kv->values[i]);
    }
    pthread_mutex_unlock(&kv_lock);
}
