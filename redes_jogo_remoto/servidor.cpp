#include <arpa/inet.h>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iostream>
#include <netinet/in.h>
#include <sstream>
#include <string>
#include <sys/socket.h>
#include <unistd.h>

/* Servidor TCP para Jogo da Velha (2 jogadores) */

bool enviar_linha(int sock, const std::string &s) {
    std::string msg = s + "\n";
    size_t sent = 0;
    while (sent < msg.size()) {
        ssize_t n = send(sock, msg.data() + sent, msg.size() - sent, MSG_NOSIGNAL);
        if (n <= 0) return false;
        sent += static_cast<size_t>(n);
    }
    return true;
}

bool receber_linha(int sock, std::string &out) {
    out.clear();
    char ch = 0;
    while (true) {
        ssize_t n = recv(sock, &ch, 1, 0);
        if (n <= 0) return false;
        if (ch == '\n') return true;
        if (ch != '\r') out.push_back(ch);
    }
}

bool venceu(const char t[9], char s) {
    const int linhas[8][3] = {
        {0, 1, 2}, {3, 4, 5}, {6, 7, 8},
        {0, 3, 6}, {1, 4, 7}, {2, 5, 8},
        {0, 4, 8}, {2, 4, 6}
    };
    for (auto &l : linhas) {
        if (t[l[0]] == s && t[l[1]] == s && t[l[2]] == s) return true;
    }
    return false;
}

bool cheio(const char t[9]) {
    for (int i = 0; i < 9; i++) {
        if (t[i] == '-') return false;
    }
    return true;
}

void log_evento(std::ofstream &log, const std::string &msg) {
    std::cout << msg << std::endl;
    if (log.is_open()) {
        log << msg << std::endl;
        log.flush();
    }
}

int main(int argc, char *argv[]) {
    int porta = (argc >= 2) ? std::atoi(argv[1]) : 5555;
    int max_partidas = (argc >= 3) ? std::atoi(argv[2]) : 1;

    std::ofstream log("jogo.log", std::ios::app);

    int srv = socket(AF_INET, SOCK_STREAM, 0);
    if (srv < 0) {
        perror("socket");
        return 1;
    }

    int opt = 1;
    setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(static_cast<uint16_t>(porta));

    if (bind(srv, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) < 0 || listen(srv, 2) < 0) {
        perror("bind/listen");
        close(srv);
        return 1;
    }

    log_evento(log, "Servidor aguardando 2 jogadores na porta " + std::to_string(porta));

    int jog[2];
    const char simb[2] = {'X', 'O'};
    for (int i = 0; i < 2; i++) {
        jog[i] = accept(srv, nullptr, nullptr);
        if (jog[i] < 0) {
            perror("accept");
            close(srv);
            return 1;
        }
        enviar_linha(jog[i], "BEMVINDO " + std::to_string(i + 1) + " " + simb[i]);
        log_evento(log, "Jogador " + std::to_string(i + 1) + " conectado (" + simb[i] + ")");
    }

    for (int p = 0; p < max_partidas; p++) {
        char tab[9];
        for (int i = 0; i < 9; i++) tab[i] = '-';
        int vez = 0;

        while (true) {
            std::string estado(tab, 9);
            enviar_linha(jog[0], "TAB " + estado);
            enviar_linha(jog[1], "TAB " + estado);
            enviar_linha(jog[vez], "SUA_VEZ");
            enviar_linha(jog[1 - vez], "AGUARDE");

            int pos = -1;
            std::string linha;
            while (receber_linha(jog[vez], linha)) {
                pos = std::atoi(linha.c_str());
                if (pos >= 1 && pos <= 9 && tab[pos - 1] == '-') break;
                enviar_linha(jog[vez], "INVALIDA");
            }
            if (pos < 1 || pos > 9) break;

            tab[pos - 1] = simb[vez];
            log_evento(log, "Jogador " + std::to_string(vez + 1) + " jogou na casa " + std::to_string(pos));

            if (venceu(tab, simb[vez])) {
                std::string fim_tab(tab, 9);
                std::string res = (vez == 0) ? "FIM VITORIA_1" : "FIM VITORIA_2";
                enviar_linha(jog[0], "TAB " + fim_tab);
                enviar_linha(jog[1], "TAB " + fim_tab);
                enviar_linha(jog[0], res);
                enviar_linha(jog[1], res);
                log_evento(log, res);
                break;
            }
            if (cheio(tab)) {
                std::string fim_tab(tab, 9);
                enviar_linha(jog[0], "TAB " + fim_tab);
                enviar_linha(jog[1], "TAB " + fim_tab);
                enviar_linha(jog[0], "FIM EMPATE");
                enviar_linha(jog[1], "FIM EMPATE");
                log_evento(log, "FIM EMPATE");
                break;
            }
            vez = 1 - vez;
        }
    }

    enviar_linha(jog[0], "ENCERRAR");
    enviar_linha(jog[1], "ENCERRAR");
    close(jog[0]);
    close(jog[1]);
    close(srv);
    return 0;
}
