#include <arpa/inet.h>
#include <cstdlib>
#include <iostream>
#include <netinet/in.h>
#include <sstream>
#include <string>
#include <sys/socket.h>
#include <unistd.h>

/* Cliente TCP para Jogo da Velha */

bool enviar_linha(int sock, const std::string &s) {
    std::string msg = s + "\n";
    return send(sock, msg.data(), msg.size(), MSG_NOSIGNAL) == static_cast<ssize_t>(msg.size());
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

void mostrar_tabuleiro(const std::string &t) {
    if (t.size() != 9) return;
    std::cout << "\n";
    for (int i = 0; i < 3; i++) {
        std::cout << " " << t[i * 3] << " | " << t[i * 3 + 1] << " | " << t[i * 3 + 2] << "\n";
        if (i < 2) std::cout << "---+---+---\n";
    }
}

int main(int argc, char *argv[]) {
    std::string ip = (argc >= 2) ? argv[1] : "127.0.0.1";
    int porta = (argc >= 3) ? std::atoi(argv[2]) : 5555;

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        perror("socket");
        return 1;
    }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<uint16_t>(porta));
    inet_pton(AF_INET, ip.c_str(), &addr.sin_addr);

    if (connect(sock, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) < 0) {
        perror("connect");
        close(sock);
        return 1;
    }

    std::string linha;
    while (receber_linha(sock, linha)) {
        std::istringstream iss(linha);
        std::string cmd;
        iss >> cmd;

        if (cmd == "BEMVINDO") {
            int id;
            char simb;
            iss >> id >> simb;
            std::cout << "Conectado como Jogador " << id << " (" << simb << "). Posicoes: 1 a 9.\n";
        } else if (cmd == "TAB") {
            std::string estado;
            iss >> estado;
            mostrar_tabuleiro(estado);
        } else if (cmd == "AGUARDE") {
            std::cout << "Aguardando adversario...\n";
        } else if (cmd == "SUA_VEZ" || cmd == "INVALIDA") {
            if (cmd == "INVALIDA") std::cout << "Jogada invalida, tente outra casa.\n";
            std::cout << "Sua jogada (1-9): " << std::flush;
            std::string jogada;
            if (!std::getline(std::cin, jogada)) break;
            enviar_linha(sock, jogada);
        } else if (cmd == "FIM") {
            std::string res;
            iss >> res;
            std::cout << "Resultado: " << res << "\n";
        } else if (cmd == "ENCERRAR") {
            break;
        }
    }

    close(sock);
    return 0;
}
