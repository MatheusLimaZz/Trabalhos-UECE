#define _DEFAULT_SOURCE

#include <pthread.h>
#include <semaphore.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

/* Caso 2: 1 agente e 3 fumantes sem deadlock e sem starvation */

enum { PAPEL = 0, TABACO = 1, FOSFORO = 2 };
const char *NOMES[3] = {"Papel", "Tabaco", "Fosforo"};

sem_t sem_agente, sem_ing[3], sem_fumante[3];
pthread_mutex_t mtx = PTHREAD_MUTEX_INITIALIZER;
bool na_mesa[3] = {false, false, false};
bool fim = false;

int qtd_cigarros = 10;
int tempo_fumo_ms = 2000;
int fumados[3] = {0, 0, 0};

void *pusher(void *arg) {
    int ing = *(int *)arg;
    int o1 = (ing + 1) % 3;
    int o2 = (ing + 2) % 3;

    while (1) {
        sem_wait(&sem_ing[ing]);
        pthread_mutex_lock(&mtx);
        if (fim) {
            pthread_mutex_unlock(&mtx);
            break;
        }
        if (na_mesa[o1]) {
            na_mesa[o1] = false;
            sem_post(&sem_fumante[o2]);
        } else if (na_mesa[o2]) {
            na_mesa[o2] = false;
            sem_post(&sem_fumante[o1]);
        } else {
            na_mesa[ing] = true;
        }
        pthread_mutex_unlock(&mtx);
    }
    return NULL;
}

void *fumante(void *arg) {
    int id = *(int *)arg;
    for (int i = 1; i <= qtd_cigarros; i++) {
        sem_wait(&sem_fumante[id]);
        printf("Fumante (%s) fumando cigarro %d/%d\n", NOMES[id], i, qtd_cigarros);
        usleep((useconds_t)tempo_fumo_ms * 1000);
        fumados[id] = i;
        sem_post(&sem_agente);
    }
    return NULL;
}

void *agente(void *arg) {
    (void)arg;
    int faltam[3] = {qtd_cigarros, qtd_cigarros, qtd_cigarros};
    srand((unsigned int)time(NULL));

    for (int r = 0; r < qtd_cigarros * 3; r++) {
        sem_wait(&sem_agente);
        int opcoes[3], n = 0;
        for (int t = 0; t < 3; t++) {
            if (faltam[t] > 0) opcoes[n++] = t;
        }
        int escolhido = opcoes[rand() % n];
        faltam[escolhido]--;
        sem_post(&sem_ing[(escolhido + 1) % 3]);
        sem_post(&sem_ing[(escolhido + 2) % 3]);
    }

    sem_wait(&sem_agente);
    pthread_mutex_lock(&mtx);
    fim = true;
    pthread_mutex_unlock(&mtx);
    for (int t = 0; t < 3; t++) sem_post(&sem_ing[t]);
    return NULL;
}

int main(int argc, char *argv[]) {
    if (argc >= 2) qtd_cigarros = atoi(argv[1]);
    if (argc >= 3) tempo_fumo_ms = atoi(argv[2]);

    sem_init(&sem_agente, 0, 1);
    for (int t = 0; t < 3; t++) {
        sem_init(&sem_ing[t], 0, 0);
        sem_init(&sem_fumante[t], 0, 0);
    }

    pthread_t ta, tp[3], tf[3];
    int ids[3] = {0, 1, 2};
    for (int t = 0; t < 3; t++) {
        pthread_create(&tp[t], NULL, pusher, &ids[t]);
        pthread_create(&tf[t], NULL, fumante, &ids[t]);
    }
    pthread_create(&ta, NULL, agente, NULL);

    pthread_join(ta, NULL);
    for (int t = 0; t < 3; t++) {
        pthread_join(tf[t], NULL);
        pthread_join(tp[t], NULL);
    }

    printf("Total fumado: %d cigarros.\n", fumados[0] + fumados[1] + fumados[2]);
    return 0;
}
