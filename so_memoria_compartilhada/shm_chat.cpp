#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <iostream>
#include <pthread.h>
#include <string>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

/*
 * Troca de mensagens, arquivos e broadcast entre processos via memoria compartilhada POSIX.
 * Uso:
 *   Terminal 1: ./shm_chat criar
 *   Terminal 2+: ./shm_chat
 */

const char *SHM_NOME = "/so_shm_chat";
const size_t BUF_TAM = 4096;

enum Modo { LIVRE = 0, MSG = 1, ARQUIVO = 2, BROADCAST = 3 };

struct Canal {
    pthread_mutex_t mtx;
    pthread_cond_t cv_dados;
    pthread_cond_t cv_lido;

    int modo;
    pid_t remetente;
    size_t tamanho;
    int eof;
    int pronto;

    int broadcast_id;
    int alvo_leitores;
    int leitores_ok;

    char dados[BUF_TAM];
};

Canal *abrir_canal(bool criar, int &fd_out) {
    if (criar) shm_unlink(SHM_NOME);
    int flags = criar ? (O_CREAT | O_RDWR) : O_RDWR;
    int fd = shm_open(SHM_NOME, flags, 0666);
    if (fd < 0) {
        perror("shm_open");
        return nullptr;
    }
    if (criar && ftruncate(fd, sizeof(Canal)) != 0) {
        perror("ftruncate");
        close(fd);
        return nullptr;
    }
    void *ptr = mmap(nullptr, sizeof(Canal), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (ptr == MAP_FAILED) {
        perror("mmap");
        close(fd);
        return nullptr;
    }
    Canal *c = static_cast<Canal *>(ptr);
    if (criar) {
        std::memset(c, 0, sizeof(Canal));
        pthread_mutexattr_t ma;
        pthread_mutexattr_init(&ma);
        pthread_mutexattr_setpshared(&ma, PTHREAD_PROCESS_SHARED);
        pthread_mutex_init(&c->mtx, &ma);
        pthread_mutexattr_destroy(&ma);

        pthread_condattr_t ca;
        pthread_condattr_init(&ca);
        pthread_condattr_setpshared(&ca, PTHREAD_PROCESS_SHARED);
        pthread_cond_init(&c->cv_dados, &ca);
        pthread_cond_init(&c->cv_lido, &ca);
        pthread_condattr_destroy(&ca);
    }
    fd_out = fd;
    return c;
}

void enviar_msg(Canal *c) {
    std::string msg;
    std::cout << "Mensagem: ";
    if (!std::getline(std::cin, msg)) return;

    pthread_mutex_lock(&c->mtx);
    while (c->modo != LIVRE) pthread_cond_wait(&c->cv_lido, &c->mtx);

    size_t n = std::min(msg.size(), BUF_TAM - 1);
    std::memcpy(c->dados, msg.data(), n);
    c->dados[n] = '\0';
    c->tamanho = n;
    c->remetente = getpid();
    c->modo = MSG;
    c->pronto = 1;
    pthread_cond_broadcast(&c->cv_dados);

    while (c->pronto != 0) pthread_cond_wait(&c->cv_lido, &c->mtx);
    c->modo = LIVRE;
    pthread_cond_broadcast(&c->cv_lido);
    pthread_mutex_unlock(&c->mtx);
}

void ler_msg(Canal *c) {
    pthread_mutex_lock(&c->mtx);
    while (!(c->modo == MSG && c->pronto == 1)) pthread_cond_wait(&c->cv_dados, &c->mtx);
    std::string msg(c->dados, c->tamanho);
    pid_t from = c->remetente;
    c->pronto = 0;
    pthread_cond_broadcast(&c->cv_lido);
    pthread_mutex_unlock(&c->mtx);
    std::cout << "De PID " << from << ": " << msg << "\n";
}

void enviar_arquivo(Canal *c) {
    std::string caminho;
    std::cout << "Arquivo de origem: ";
    if (!std::getline(std::cin, caminho)) return;
    std::ifstream in(caminho, std::ios::binary);
    if (!in) {
        std::cout << "Nao foi possivel abrir o arquivo.\n";
        return;
    }

    pthread_mutex_lock(&c->mtx);
    while (c->modo != LIVRE) pthread_cond_wait(&c->cv_lido, &c->mtx);
    c->modo = ARQUIVO;
    c->remetente = getpid();

    while (true) {
        in.read(c->dados, BUF_TAM);
        size_t lidos = static_cast<size_t>(in.gcount());
        bool acabou = in.eof() || lidos == 0;
        c->tamanho = lidos;
        c->eof = acabou ? 1 : 0;
        c->pronto = 1;
        pthread_cond_broadcast(&c->cv_dados);
        while (c->pronto != 0) pthread_cond_wait(&c->cv_lido, &c->mtx);
        if (acabou) break;
    }
    c->modo = LIVRE;
    pthread_cond_broadcast(&c->cv_lido);
    pthread_mutex_unlock(&c->mtx);
    std::cout << "Arquivo enviado.\n";
}

void receber_arquivo(Canal *c) {
    std::string destino;
    std::cout << "Salvar arquivo em: ";
    if (!std::getline(std::cin, destino)) return;
    std::ofstream out(destino, std::ios::binary);
    if (!out) {
        std::cout << "Nao foi possivel criar o destino.\n";
        return;
    }

    pthread_mutex_lock(&c->mtx);
    while (true) {
        while (!(c->modo == ARQUIVO && c->pronto == 1)) pthread_cond_wait(&c->cv_dados, &c->mtx);
        if (c->tamanho > 0) out.write(c->dados, static_cast<std::streamsize>(c->tamanho));
        int acabou = c->eof;
        c->pronto = 0;
        pthread_cond_broadcast(&c->cv_lido);
        if (acabou) break;
    }
    pthread_mutex_unlock(&c->mtx);
    std::cout << "Arquivo recebido.\n";
}

void enviar_broadcast(Canal *c) {
    int n_leitores = 0;
    std::cout << "Quantos processos vao ler: ";
    if (!(std::cin >> n_leitores) || n_leitores <= 0) return;
    std::cin.ignore(10000, '\n');
    std::string msg;
    std::cout << "Mensagem broadcast: ";
    if (!std::getline(std::cin, msg)) return;

    pthread_mutex_lock(&c->mtx);
    while (c->modo != LIVRE) pthread_cond_wait(&c->cv_lido, &c->mtx);
    size_t n = std::min(msg.size(), BUF_TAM - 1);
    std::memcpy(c->dados, msg.data(), n);
    c->dados[n] = '\0';
    c->tamanho = n;
    c->remetente = getpid();
    c->alvo_leitores = n_leitores;
    c->leitores_ok = 0;
    c->broadcast_id++;
    c->modo = BROADCAST;
    c->pronto = 1;
    pthread_cond_broadcast(&c->cv_dados);

    while (c->leitores_ok < c->alvo_leitores) pthread_cond_wait(&c->cv_lido, &c->mtx);
    c->pronto = 0;
    c->modo = LIVRE;
    pthread_cond_broadcast(&c->cv_lido);
    pthread_mutex_unlock(&c->mtx);
    std::cout << "Broadcast lido por " << n_leitores << " processos.\n";
}

void ler_broadcast(Canal *c) {
    pthread_mutex_lock(&c->mtx);
    while (!(c->modo == BROADCAST && c->pronto == 1)) pthread_cond_wait(&c->cv_dados, &c->mtx);
    int id = c->broadcast_id;
    std::string msg(c->dados, c->tamanho);
    c->leitores_ok++;
    pthread_cond_broadcast(&c->cv_lido);
    while (c->modo == BROADCAST && c->broadcast_id == id && c->leitores_ok < c->alvo_leitores) {
        pthread_cond_wait(&c->cv_lido, &c->mtx);
    }
    pthread_mutex_unlock(&c->mtx);
    std::cout << "Broadcast recebido: " << msg << "\n";
}

int main(int argc, char *argv[]) {
    bool criar = (argc >= 2 && std::string(argv[1]) == "criar");
    int fd = -1;
    Canal *c = abrir_canal(criar, fd);
    if (!c) return 1;

    int op = -1;
    while (true) {
        std::cout << "\n1-Enviar msg | 2-Ler msg | 3-Enviar arquivo | 4-Receber arquivo | "
                  << "5-Broadcast | 6-Ler broadcast | 7-Limpar shm | 0-Sair\nOpcao: ";
        if (!(std::cin >> op)) break;
        std::cin.ignore(10000, '\n');
        if (op == 0) break;
        if (op == 1) enviar_msg(c);
        else if (op == 2) ler_msg(c);
        else if (op == 3) enviar_arquivo(c);
        else if (op == 4) receber_arquivo(c);
        else if (op == 5) enviar_broadcast(c);
        else if (op == 6) ler_broadcast(c);
        else if (op == 7) {
            shm_unlink(SHM_NOME);
            std::cout << "Memoria compartilhada removida.\n";
        }
    }

    munmap(c, sizeof(Canal));
    close(fd);
    return 0;
}
