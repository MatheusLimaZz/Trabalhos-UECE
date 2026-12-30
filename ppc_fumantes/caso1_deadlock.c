#define _DEFAULT_SOURCE

#include <pthread.h>
#include <semaphore.h>
#include <stdio.h>
#include <unistd.h>

/* Caso 1: demonstracao do deadlock no Problema dos Fumantes */

sem_t sem_agente;
sem_t sem_papel, sem_tabaco, sem_fosforo;
int concluido = 0;

void *agente(void *arg) {
    (void)arg;
    sem_wait(&sem_agente);
    printf("Agente colocou papel e tabaco na mesa.\n");
    sem_post(&sem_papel);
    sem_post(&sem_tabaco);
    sem_wait(&sem_agente);
    return NULL;
}

void *fumante_fosforo(void *arg) {
    (void)arg;
    sem_wait(&sem_papel);
    printf("Fumante com fosforo pegou papel e espera tabaco...\n");
    usleep(50000);
    sem_wait(&sem_tabaco);
    concluido = 1;
    sem_post(&sem_agente);
    return NULL;
}

void *fumante_papel(void *arg) {
    (void)arg;
    sem_wait(&sem_tabaco);
    printf("Fumante com papel pegou tabaco e espera fosforo...\n");
    usleep(50000);
    sem_wait(&sem_fosforo);
    concluido = 1;
    sem_post(&sem_agente);
    return NULL;
}

void *fumante_tabaco(void *arg) {
    (void)arg;
    sem_wait(&sem_fosforo);
    printf("Fumante com tabaco pegou fosforo e espera papel...\n");
    usleep(50000);
    sem_wait(&sem_papel);
    concluido = 1;
    sem_post(&sem_agente);
    return NULL;
}

int main(void) {
    sem_init(&sem_agente, 0, 1);
    sem_init(&sem_papel, 0, 0);
    sem_init(&sem_tabaco, 0, 0);
    sem_init(&sem_fosforo, 0, 0);

    pthread_t ta, tf, tp, tt;
    pthread_create(&tf, NULL, fumante_fosforo, NULL);
    pthread_create(&tp, NULL, fumante_papel, NULL);
    pthread_create(&tt, NULL, fumante_tabaco, NULL);
    usleep(30000);
    pthread_create(&ta, NULL, agente, NULL);

    sleep(1);
    if (!concluido) {
        printf("Deadlock detectado: os fumantes travaram esperando ingredientes.\n");
        fflush(stdout);
        _exit(0);
    }

    pthread_join(ta, NULL);
    pthread_join(tf, NULL);
    pthread_join(tp, NULL);
    pthread_join(tt, NULL);
    return 0;
}
