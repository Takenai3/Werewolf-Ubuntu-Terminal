#include "common/protocol.h"
#include "server/game_state.h"

#include <arpa/inet.h>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <map>
#include <netinet/in.h>
#include <poll.h>
#include <string>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>

namespace {

volatile sig_atomic_t g_running = 1;

void signal_handler(int /*sig*/) {
    g_running = 0;
}

bool set_nonblocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0) {
        return false;
    }
    return fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0;
}

bool parse_port(const char* s, int& out_port) {
    if (s == nullptr || *s == '\0') {
        return false;
    }
    for (size_t i = 0; s[i] != '\0'; ++i) {
        if (!std::isdigit(static_cast<unsigned char>(s[i]))) {
            return false;
        }
    }
    long val = std::strtol(s, nullptr, 10);
    if (val < 1 || val > 65535) {
        return false;
    }
    out_port = static_cast<int>(val);
    return true;
}

struct ClientSocket {
    int fd = -1;
    std::string peer_addr;
    werewolf::LineBuffer in_buf;
    std::string out_buf;
    bool close_after_flush = false;
};

} // namespace

int main(int argc, char* argv[]) {
    int port = werewolf::DEFAULT_PORT;
    double time_scale = 1.0;

    if (const char* env_scale = std::getenv("WEREWOLF_TIME_SCALE")) {
        double v = std::atof(env_scale);
        if (v > 0.0 && v <= 5.0) {
            time_scale = v;
        }
    }

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--fast") {
            time_scale = 0.2;
        } else if (arg == "--scale" && i + 1 < argc) {
            double v = std::atof(argv[++i]);
            if (v > 0.0 && v <= 5.0) {
                time_scale = v;
            }
        } else if (arg == "-h" || arg == "--help") {
            std::cout << "Usage: " << argv[0] << " [Port_Number] [--fast | --scale <factor>]\n"
                      << "Default port: " << werewolf::DEFAULT_PORT << "\n";
            return 0;
        } else {
            if (!parse_port(arg.c_str(), port)) {
                std::cerr << "Error: Invalid argument or port '" << arg << "'\n";
                std::cerr << "Usage: " << argv[0] << " [Port_Number] [--fast]\n";
                return 1;
            }
        }
    }

    struct sigaction sa{};
    sa.sa_handler = signal_handler;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, nullptr);
    sigaction(SIGTERM, &sa, nullptr);
    std::signal(SIGPIPE, SIG_IGN);

    int listen_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_fd < 0) {
        std::perror("socket() failed");
        return 1;
    }

    int opt = 1;
    if (setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        std::perror("setsockopt(SO_REUSEADDR) failed");
        close(listen_fd);
        return 1;
    }

    if (!set_nonblocking(listen_fd)) {
        std::perror("set_nonblocking(listen_fd) failed");
        close(listen_fd);
        return 1;
    }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(static_cast<uint16_t>(port));

    if (bind(listen_fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        std::perror("bind() failed");
        close(listen_fd);
        return 1;
    }

    if (listen(listen_fd, SOMAXCONN) < 0) {
        std::perror("listen() failed");
        close(listen_fd);
        return 1;
    }

    std::map<int, ClientSocket> sockets;

    auto enqueue_send = [&](int fd, const std::string& packet) {
        auto it = sockets.find(fd);
        if (it == sockets.end()) {
            return;
        }
        // Prevent unbounded memory growth on stalled clients
        if (it->second.out_buf.size() + packet.size() > werewolf::MAX_BUFFER_SIZE * 4) {
            it->second.close_after_flush = true;
            return;
        }
        it->second.out_buf.append(packet);
    };

    werewolf::GameState game(enqueue_send, time_scale);

    std::cout << "=========================================================\n"
              << " Werewolf (Ma Soi) TCP Server listening on port " << port << "\n"
              << " Multiplexing: poll() (200ms tick) | Time scale: " << time_scale << "x\n"
              << " Press Ctrl+C to shut down cleanly.\n"
              << "=========================================================\n";

    constexpr int POLL_TIMEOUT_MS = 200;
    char recv_tmp[4096];

    while (g_running) {
        std::vector<pollfd> pfds;
        pfds.reserve(1 + sockets.size());

        pollfd listen_pfd{};
        listen_pfd.fd = listen_fd;
        listen_pfd.events = POLLIN;
        pfds.push_back(listen_pfd);

        for (const auto& kv : sockets) {
            pollfd pfd{};
            pfd.fd = kv.first;
            pfd.events = POLLIN;
            if (!kv.second.out_buf.empty()) {
                pfd.events |= POLLOUT;
            }
            pfds.push_back(pfd);
        }

        int ready = poll(pfds.data(), static_cast<nfds_t>(pfds.size()), POLL_TIMEOUT_MS);
        if (ready < 0) {
            if (errno == EINTR) {
                continue;
            }
            std::perror("poll() error");
            break;
        }

        // 1. Accept new client connections
        if (ready > 0 && (pfds[0].revents & POLLIN)) {
            while (true) {
                sockaddr_in cli_addr{};
                socklen_t cli_len = sizeof(cli_addr);
                int cli_fd = accept(listen_fd, reinterpret_cast<sockaddr*>(&cli_addr), &cli_len);
                if (cli_fd < 0) {
                    if (errno == EAGAIN || errno == EWOULDBLOCK) {
                        break;
                    }
                    if (errno == EINTR) {
                        continue;
                    }
                    std::perror("accept() error");
                    break;
                }

                if (!set_nonblocking(cli_fd)) {
                    close(cli_fd);
                    continue;
                }

                char ip_buf[INET_ADDRSTRLEN]{};
                inet_ntop(AF_INET, &cli_addr.sin_addr, ip_buf, sizeof(ip_buf));
                std::string peer = std::string(ip_buf) + ":" + std::to_string(ntohs(cli_addr.sin_port));

                ClientSocket cs;
                cs.fd = cli_fd;
                cs.peer_addr = peer;
                sockets[cli_fd] = std::move(cs);

                std::cout << "[+] Connected: " << peer << " (FD: " << cli_fd << ")\n";
                game.on_connect(cli_fd);
            }
        }

        // 2. Handle readable/writable/errored client sockets
        std::vector<int> to_disconnect;

        for (size_t i = 1; i < pfds.size(); ++i) {
            int fd = pfds[i].fd;
            short rev = pfds[i].revents;
            if (rev == 0) {
                continue;
            }

            auto it = sockets.find(fd);
            if (it == sockets.end()) {
                continue;
            }

            bool drop = false;

            // Flush outgoing data first if writable
            if (rev & POLLOUT) {
                while (!it->second.out_buf.empty()) {
                    ssize_t n = send(fd, it->second.out_buf.data(), it->second.out_buf.size(), 0);
                    if (n > 0) {
                        it->second.out_buf.erase(0, static_cast<size_t>(n));
                    } else if (n < 0) {
                        if (errno == EINTR) {
                            continue;
                        }
                        if (errno == EAGAIN || errno == EWOULDBLOCK) {
                            break;
                        }
                        drop = true;
                        break;
                    } else {
                        drop = true;
                        break;
                    }
                }
                if (it->second.out_buf.empty() && it->second.close_after_flush) {
                    drop = true;
                }
            }

            // Read incoming data if readable
            if (!drop && (rev & POLLIN)) {
                while (true) {
                    ssize_t n = recv(fd, recv_tmp, sizeof(recv_tmp), 0);
                    if (n > 0) {
                        if (!it->second.in_buf.append(recv_tmp, static_cast<size_t>(n))) {
                            enqueue_send(fd, werewolf::make_error("Dong du lieu qua dai!"));
                            drop = true;
                            break;
                        }
                        std::string line;
                        while (it->second.in_buf.pop_line(line)) {
                            if (line.size() > werewolf::MAX_LINE_LENGTH) {
                                enqueue_send(fd, werewolf::make_error("Goi tin vuot qua gioi han!"));
                                continue;
                            }
                            game.handle_command(fd, line);
                        }
                    } else if (n == 0) {
                        drop = true;
                        break;
                    } else {
                        if (errno == EINTR) {
                            continue;
                        }
                        if (errno == EAGAIN || errno == EWOULDBLOCK) {
                            break;
                        }
                        drop = true;
                        break;
                    }
                }
            }

            if (!drop && (rev & (POLLERR | POLLHUP | POLLNVAL))) {
                drop = true;
            }

            if (drop) {
                to_disconnect.push_back(fd);
            }
        }

        // Process disconnections safely outside pollfd iteration
        for (int fd : to_disconnect) {
            auto it = sockets.find(fd);
            if (it != sockets.end()) {
                std::cout << "[-] Disconnected: " << it->second.peer_addr << " (FD: " << fd << ")\n";
                close(fd);
                sockets.erase(it);
                game.on_disconnect(fd);
            }
        }

        // 3. Drive game phase timers
        game.tick(werewolf::GameState::Clock::now());

        // Opportunistic immediate flush of newly queued outbound packets
        for (auto it = sockets.begin(); it != sockets.end(); ) {
            bool drop = false;
            while (!it->second.out_buf.empty()) {
                ssize_t n = send(it->first, it->second.out_buf.data(), it->second.out_buf.size(), 0);
                if (n > 0) {
                    it->second.out_buf.erase(0, static_cast<size_t>(n));
                } else if (n < 0) {
                    if (errno == EINTR) {
                        continue;
                    }
                    if (errno == EAGAIN || errno == EWOULDBLOCK) {
                        break;
                    }
                    drop = true;
                    break;
                } else {
                    drop = true;
                    break;
                }
            }
            if (drop) {
                int dead_fd = it->first;
                std::cout << "[-] Write error, closing: " << it->second.peer_addr << " (FD: " << dead_fd << ")\n";
                close(dead_fd);
                it = sockets.erase(it);
                game.on_disconnect(dead_fd);
            } else {
                ++it;
            }
        }
    }

    std::cout << "\n[*] Shutting down Werewolf Server...\n";
    for (const auto& kv : sockets) {
        close(kv.first);
    }
    close(listen_fd);
    return 0;
}
