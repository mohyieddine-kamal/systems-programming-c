#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct {
    pthread_t t[11];
    pthread_cond_t cond;
    pthread_mutex_t mutex;
    int val;
} moniteur;

moniteur* m;

// ----- Incrémentation -----
void incr() {
    pthread_mutex_lock(&m->mutex);
    m->val++;

    if (m->val == 10) {
        pthread_cond_signal(&m->cond);
    }

    pthread_mutex_unlock(&m->mutex);
}

// ----- Thread hello -----
void* hello(void* arg) {
    printf("Hello world!\n");
    incr();
    return NULL;
}

// ----- Attendre 10 hello -----
void attendre() {
    pthread_mutex_lock(&m->mutex);

    while (m->val < 10) {
        pthread_cond_wait(&m->cond, &m->mutex);
    }

    pthread_mutex_unlock(&m->mutex);
}

// ----- Thread done -----
void* done(void* arg) {
    attendre();
    printf("Done!\n");
    return NULL;
}

// ----- Main -----
int main() {
    m = malloc(sizeof(moniteur));
    m->val = 0;

    pthread_mutex_init(&m->mutex, NULL);
    pthread_cond_init(&m->cond, NULL);

    // Lancer thread "done" en premier (il attendra)
    pthread_create(&m->t[10], NULL, done, NULL);

    // Lancer 10 threads hello
    for (int i = 0; i < 10; i++) {
        pthread_create(&m->t[i], NULL, hello, NULL);
    }

    // Join
    for (int i = 0; i < 11; i++) {
        pthread_join(m->t[i], NULL);
    }

    pthread_mutex_destroy(&m->mutex);
    pthread_cond_destroy(&m->cond);
    free(m);

    return 0;
}
