#include <cerrno>
#include <csignal>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <poll.h>
#include <sstream>
#include <string>
#include <sys/inotify.h>
#include <unistd.h>

namespace fs = std::filesystem;

volatile sig_atomic_t parar = 0;

void tratar_sinal(int) {
    parar = 1;
}

std::string agora() {
    std::time_t t = std::time(nullptr);
    std::tm tm_local{};
    localtime_r(&t, &tm_local);
    std::ostringstream oss;
    oss << std::put_time(&tm_local, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}

void registrar_log(std::ofstream &log, const std::string &evento, const std::string &nome) {
    std::string linha = agora() + " | PID=" + std::to_string(getpid()) + " | " + evento + " | " + nome;
    std::cout << linha << std::endl;
    if (log.is_open()) {
        log << linha << std::endl;
        log.flush();
    }
}

void copiar_item(const fs::path &src, const fs::path &dst) {
    std::error_code ec;
    if (!fs::exists(src, ec)) return;
    if (fs::is_directory(src, ec)) {
        fs::create_directories(dst, ec);
    } else if (fs::is_regular_file(src, ec)) {
        fs::copy_file(src, dst, fs::copy_options::overwrite_existing, ec);
    }
}

int main(int argc, char *argv[]) {
    if (argc < 3) {
        std::cerr << "Uso: " << argv[0] << " <dir_origem> <dir_backup> [arquivo_log]\n";
        return 1;
    }

    fs::path origem = argv[1];
    fs::path backup = argv[2];
    fs::path log_path = (argc >= 4) ? argv[3] : "backup.log";

    std::error_code ec;
    if (!fs::is_directory(origem, ec)) {
        std::cerr << "Diretorio de origem invalido.\n";
        return 1;
    }
    fs::create_directories(backup, ec);
    std::ofstream log(log_path, std::ios::app);

    std::signal(SIGINT, tratar_sinal);
    std::signal(SIGTERM, tratar_sinal);

    int fd = inotify_init1(IN_NONBLOCK);
    if (fd < 0) {
        perror("inotify_init1");
        return 1;
    }

    uint32_t mask = IN_CREATE | IN_CLOSE_WRITE | IN_DELETE | IN_MOVED_FROM | IN_MOVED_TO;
    int wd = inotify_add_watch(fd, origem.c_str(), mask);
    if (wd < 0) {
        perror("inotify_add_watch");
        close(fd);
        return 1;
    }

    registrar_log(log, "INICIO", origem.string());

    alignas(struct inotify_event) char buf[8192];
    struct pollfd pfd{fd, POLLIN, 0};

    while (!parar) {
        int r = poll(&pfd, 1, 200);
        if (r <= 0) continue;

        ssize_t len = read(fd, buf, sizeof(buf));
        if (len <= 0) continue;

        ssize_t i = 0;
        while (i < len) {
            auto *ev = reinterpret_cast<struct inotify_event *>(buf + i);
            if (ev->len > 0) {
                std::string nome(ev->name);
                fs::path src = origem / nome;
                fs::path dst = backup / nome;

                if (ev->mask & IN_CREATE) {
                    copiar_item(src, dst);
                    registrar_log(log, "CREATE", nome);
                }
                if (ev->mask & IN_CLOSE_WRITE) {
                    copiar_item(src, dst);
                    registrar_log(log, "MODIFY", nome);
                }
                if (ev->mask & IN_MOVED_TO) {
                    copiar_item(src, dst);
                    registrar_log(log, "MOVED_TO", nome);
                }
                if (ev->mask & (IN_DELETE | IN_MOVED_FROM)) {
                    fs::remove_all(dst, ec);
                    registrar_log(log, (ev->mask & IN_DELETE) ? "DELETE" : "MOVED_FROM", nome);
                }
            }
            i += static_cast<ssize_t>(sizeof(struct inotify_event) + ev->len);
        }
    }

    registrar_log(log, "FIM", origem.string());
    inotify_rm_watch(fd, wd);
    close(fd);
    return 0;
}
