#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <iostream>
#include <mutex>
#include <queue>
#include <random>
#include <thread>
#include <vector>

/* Caso 3: 1 agente e 12 fumantes (4 de cada tipo) sem deadlock e sem starvation */

const int POR_TIPO = 4;
const int TOTAL_FUMANTES = POR_TIPO * 3;
const char *NOMES[3] = {"Papel", "Tabaco", "Fosforo"};

std::mutex mtx;
std::condition_variable cv_agente, cv_fumante;
bool mesa_ocupada = false;
int fumante_atual = -1;
std::queue<int> filas[3];
int fumados[TOTAL_FUMANTES] = {0};

int main(int argc, char *argv[]) {
    int qtd_cigarros = (argc >= 2) ? std::atoi(argv[1]) : 10;
    int tempo_fumo_ms = (argc >= 3) ? std::atoi(argv[2]) : 2000;

    for (int t = 0; t < 3; t++) {
        for (int k = 0; k < POR_TIPO; k++) {
            filas[t].push(t * POR_TIPO + k);
        }
    }

    std::vector<std::thread> threads;
    for (int id = 0; id < TOTAL_FUMANTES; id++) {
        threads.emplace_back([id, qtd_cigarros, tempo_fumo_ms]() {
            int tipo = id / POR_TIPO;
            for (int c = 1; c <= qtd_cigarros; c++) {
                std::unique_lock<std::mutex> lock(mtx);
                cv_fumante.wait(lock, [id]() { return mesa_ocupada && fumante_atual == id; });
                lock.unlock();

                std::this_thread::sleep_for(std::chrono::milliseconds(tempo_fumo_ms));
                fumados[id] = c;

                lock.lock();
                if (c < qtd_cigarros) filas[tipo].push(id);
                mesa_ocupada = false;
                fumante_atual = -1;
                lock.unlock();
                cv_agente.notify_one();
            }
        });
    }

    std::thread th_agente([qtd_cigarros]() {
        std::mt19937 rng(std::random_device{}());
        for (int r = 0; r < TOTAL_FUMANTES * qtd_cigarros; r++) {
            std::unique_lock<std::mutex> lock(mtx);
            cv_agente.wait(lock, []() { return !mesa_ocupada; });

            std::vector<int> disponiveis;
            for (int t = 0; t < 3; t++) {
                if (!filas[t].empty()) disponiveis.push_back(t);
            }
            if (disponiveis.empty()) break;

            int tipo = disponiveis[rng() % disponiveis.size()];
            fumante_atual = filas[tipo].front();
            filas[tipo].pop();
            mesa_ocupada = true;
            lock.unlock();
            cv_fumante.notify_all();
        }
    });

    th_agente.join();
    for (auto &t : threads) t.join();

    int total = 0;
    for (int i = 0; i < TOTAL_FUMANTES; i++) {
        std::cout << "Fumante " << i << " (" << NOMES[i / POR_TIPO] << "): "
                  << fumados[i] << " cigarros\n";
        total += fumados[i];
    }
    std::cout << "Total fumado: " << total << " cigarros.\n";
    return 0;
}
