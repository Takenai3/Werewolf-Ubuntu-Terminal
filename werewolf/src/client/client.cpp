#include "common/protocol.h"

#include <arpa/inet.h>
#include <cctype>
#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <netinet/in.h>
#include <sstream>
#include <string>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>

namespace {

// ANSI Color Codes
constexpr const char* CLR_RESET   = "\033[0m";
constexpr const char* CLR_YELLOW  = "\033[1;33m"; // System / INFO / PHASE
constexpr const char* CLR_WHITE   = "\033[0;37m"; // Village chat
constexpr const char* CLR_BWHITE  = "\033[1;37m";
constexpr const char* CLR_RED     = "\033[1;31m"; // Wolf chat
constexpr const char* CLR_ERR     = "\033[0;91m"; // Error
constexpr const char* CLR_BLUE    = "\033[1;34m"; // Role / Secret skill
constexpr const char* CLR_PURPLE  = "\033[1;35m"; // Lover / Secret
constexpr const char* CLR_CYAN    = "\033[1;36m"; // Defense speech
constexpr const char* CLR_GRAY    = "\033[0;90m"; // Ghost chat
constexpr const char* CLR_GREEN   = "\033[1;32m"; // Game Over banner

volatile sig_atomic_t g_running = 1;

void signal_handler(int /*sig*/) {
    g_running = 0;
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

bool send_all(int fd, const std::string& data) {
    size_t sent = 0;
    while (sent < data.size()) {
        ssize_t n = send(fd, data.data() + sent, data.size() - sent, 0);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return false;
        }
        if (n == 0) {
            return false;
        }
        sent += static_cast<size_t>(n);
    }
    return true;
}

void print_help() {
    std::cout << CLR_YELLOW
              << "\n==================== HUONG DAN LENH ====================\n"
              << "  /login <ten>           : Dang nhap vao phong cho\n"
              << "  /ready                 : San sang / huy san sang (tu chay khi >=6 & all READY)\n"
              << "  /start                 : Chu phong bat dau game ngay (>=6 nguoi)\n"
              << "  /list                  : Xem danh sach nguoi choi (SONG/CHET)\n"
              << "  /chat <tin> hoac <tin> : Chat lang (ban ngay) hoac chat ma (khi da chet)\n"
              << "  /w <tin>               : Chat rieng cua phe Ma Soi (ban dem)\n"
              << "  /act <ten>             : Ky nang ban dem (Soi can / Tien Tri soi / Tho San ghim/ban)\n"
              << "  /cupid <ten1> <ten2>   : Cupid ghep doi 2 nguoi (Dem 1)\n"
              << "  /witch save            : Phu Thuy dung binh Cuu\n"
              << "  /witch kill <ten>      : Phu Thuy dung binh Doc\n"
              << "  /witch skip            : Phu Thuy bo qua / ket thuc luot\n"
              << "  /vote <ten|skip>       : De cu treo co ban ngay (hoac skip)\n"
              << "  /kill  |  /save        : Bieu quyet Giet (KILL) hoac Tha (SAVE)\n"
              << "  /help                  : Hien thi bang huong dan nay\n"
              << "  /quit                  : Thoat khoi tro choi\n"
              << "========================================================\n"
              << CLR_RESET << std::flush;
}

void render_server_packet(const std::string& line) {
    auto fields = werewolf::split_fields(line);
    if (fields.empty()) {
        return;
    }

    const std::string& type = fields[0];

    if (type == werewolf::PKT_INFO && fields.size() >= 2) {
        std::cout << CLR_YELLOW << "[SYSTEM] " << fields[1] << CLR_RESET << "\n";
    } else if (type == werewolf::PKT_ERROR && fields.size() >= 2) {
        std::cout << CLR_ERR << "[ERROR] " << fields[1] << CLR_RESET << "\n";
    } else if (type == werewolf::PKT_PHASE && fields.size() >= 3) {
        std::cout << CLR_YELLOW << "\n--------------------------------------------------------\n"
                  << ">>> PHA HIEN TAI: " << fields[1];
        if (fields[2] != "0") {
            std::cout << " (" << fields[2] << " giay)";
        }
        std::cout << " <<<\n"
                  << "--------------------------------------------------------"
                  << CLR_RESET << "\n";
    } else if (type == werewolf::PKT_ROLE && fields.size() >= 3) {
        std::cout << CLR_BLUE << "\n********************************************************\n"
                  << " VAI TRO CUA BAN: " << fields[1] << "\n"
                  << " MO TA: " << fields[2] << "\n"
                  << "********************************************************"
                  << CLR_RESET << "\n";
    } else if (type == werewolf::PKT_MSG && fields.size() >= 4) {
        const std::string& ch = fields[1];
        const std::string& sender = fields[2];
        const std::string& content = fields[3];

        if (ch == werewolf::CH_WOLF) {
            std::cout << CLR_RED << "[SOI - " << sender << "] " << content << CLR_RESET << "\n";
        } else if (ch == werewolf::CH_GHOST) {
            std::cout << CLR_GRAY << "[HON MA - " << sender << "] " << content << CLR_RESET << "\n";
        } else if (ch == werewolf::CH_SECRET) {
            std::cout << CLR_BLUE << "[MAT - " << sender << "] " << content << CLR_RESET << "\n";
        } else if (ch == werewolf::CH_LOVER) {
            std::cout << CLR_PURPLE << "[CAP DOI - " << sender << "] " << content << CLR_RESET << "\n";
        } else if (ch == werewolf::CH_DEFENSE) {
            std::cout << CLR_CYAN << "[BIEN HO - " << sender << "] " << content << CLR_RESET << "\n";
        } else {
            std::cout << CLR_BWHITE << "[" << sender << "] " << CLR_WHITE << content << CLR_RESET << "\n";
        }
    } else if (type == werewolf::PKT_GAMEOVER && fields.size() >= 3) {
        std::cout << CLR_GREEN << "\n========================================================\n"
                  << " KET THUC VAN CHOI! PHE CHIEN THANG: " << fields[1] << "\n"
                  << " " << fields[2] << "\n"
                  << "========================================================\n"
                  << CLR_RESET;
    } else {
        std::cout << CLR_YELLOW << "[SERVER] " << line << CLR_RESET << "\n";
    }
    std::cout << std::flush;
}

// Translates CLI user input into a protocol packet; returns empty string if local-only or invalid.
std::string translate_user_input(const std::string& raw_line, bool& should_quit) {
    std::string line = werewolf::trim(raw_line);
    if (line.empty()) {
        return "";
    }

    if (line[0] != '/') {
        return werewolf::build_packet({werewolf::CMD_CHAT, line});
    }

    std::istringstream iss(line);
    std::string cmd;
    iss >> cmd;
    std::string cmd_upper = werewolf::to_upper(cmd);

    std::string rest;
    std::getline(iss, rest);
    rest = werewolf::trim(rest);

    if (cmd_upper == "/HELP" || cmd_upper == "/H") {
        print_help();
        return "";
    }
    if (cmd_upper == "/QUIT" || cmd_upper == "/EXIT") {
        should_quit = true;
        return "";
    }
    if (cmd_upper == "/LOGIN") {
        if (rest.empty()) {
            std::cout << CLR_ERR << "[CLI] Cu phap: /login <username>" << CLR_RESET << "\n";
            return "";
        }
        return werewolf::build_packet({werewolf::CMD_LOGIN, rest});
    }
    if (cmd_upper == "/READY") {
        return werewolf::build_packet({werewolf::CMD_READY});
    }
    if (cmd_upper == "/START") {
        return werewolf::build_packet({werewolf::CMD_START});
    }
    if (cmd_upper == "/LIST") {
        return werewolf::build_packet({werewolf::CMD_LIST});
    }
    if (cmd_upper == "/CHAT") {
        if (rest.empty()) {
            return "";
        }
        return werewolf::build_packet({werewolf::CMD_CHAT, rest});
    }
    if (cmd_upper == "/W" || cmd_upper == "/WOLF") {
        if (rest.empty()) {
            std::cout << CLR_ERR << "[CLI] Cu phap: /w <tin nhan soi>" << CLR_RESET << "\n";
            return "";
        }
        return werewolf::build_packet({werewolf::CMD_WOLF_CHAT, rest});
    }
    if (cmd_upper == "/ACT" || cmd_upper == "/ACTION") {
        if (rest.empty()) {
            std::cout << CLR_ERR << "[CLI] Cu phap: /act <ten_muc_tieu>" << CLR_RESET << "\n";
            return "";
        }
        return werewolf::build_packet({werewolf::CMD_ACTION, rest});
    }
    if (cmd_upper == "/CUPID") {
        std::istringstream args(rest);
        std::string t1, t2;
        args >> t1 >> t2;
        if (t1.empty() || t2.empty()) {
            std::cout << CLR_ERR << "[CLI] Cu phap: /cupid <ten1> <ten2>" << CLR_RESET << "\n";
            return "";
        }
        return werewolf::build_packet({werewolf::CMD_CUPID, t1, t2});
    }
    if (cmd_upper == "/WITCH") {
        std::istringstream args(rest);
        std::string sub, target;
        args >> sub >> target;
        if (sub.empty()) {
            std::cout << CLR_ERR << "[CLI] Cu phap: /witch save | /witch kill <ten> | /witch skip" << CLR_RESET << "\n";
            return "";
        }
        return werewolf::build_packet({werewolf::CMD_WITCH, werewolf::to_upper(sub), target});
    }
    if (cmd_upper == "/VOTE") {
        if (rest.empty()) {
            std::cout << CLR_ERR << "[CLI] Cu phap: /vote <ten> hoac /vote skip" << CLR_RESET << "\n";
            return "";
        }
        return werewolf::build_packet({werewolf::CMD_VOTE, rest});
    }
    if (cmd_upper == "/KILL") {
        return werewolf::build_packet({werewolf::CMD_VERDICT, "KILL"});
    }
    if (cmd_upper == "/SAVE") {
        return werewolf::build_packet({werewolf::CMD_VERDICT, "SAVE"});
    }

    std::cout << CLR_ERR << "[CLI] Lenh khong xac dinh: " << cmd << ". Go /help de xem danh sach lenh." << CLR_RESET << "\n";
    return "";
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc < 3 || argc > 4) {
        std::cerr << "Usage: " << argv[0] << " <Server_IP> <Port_Number> [Username]\n"
                  << "Example: " << argv[0] << " 127.0.0.1 5555 Alice\n";
        return 1;
    }

    int port = 0;
    if (!parse_port(argv[2], port)) {
        std::cerr << "Error: Invalid port number '" << argv[2] << "'\n";
        return 1;
    }

    int sock_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (sock_fd < 0) {
        std::perror("socket() failed");
        return 1;
    }

    sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(static_cast<uint16_t>(port));
    if (inet_pton(AF_INET, argv[1], &server_addr.sin_addr) <= 0) {
        std::cerr << "Error: Invalid IP address '" << argv[1] << "'\n";
        close(sock_fd);
        return 1;
    }

    if (connect(sock_fd, reinterpret_cast<sockaddr*>(&server_addr), sizeof(server_addr)) < 0) {
        std::perror("connect() failed");
        close(sock_fd);
        return 1;
    }

    struct sigaction sa{};
    sa.sa_handler = signal_handler;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, nullptr);
    sigaction(SIGTERM, &sa, nullptr);
    std::signal(SIGPIPE, SIG_IGN);

    std::cout << CLR_GREEN
              << "=========================================================\n"
              << " Da ket noi toi Werewolf Server tai " << argv[1] << ":" << port << "\n"
              << " Go /help de xem huong dan lenh choi game.\n"
              << "=========================================================\n"
              << CLR_RESET << std::flush;

    if (argc == 4) {
        std::string pkt = werewolf::build_packet({werewolf::CMD_LOGIN, argv[3]});
        if (!send_all(sock_fd, pkt)) {
            std::cerr << CLR_ERR << "Khong the gui lenh LOGIN!" << CLR_RESET << "\n";
            close(sock_fd);
            return 1;
        }
    } else {
        std::cout << CLR_YELLOW << "Nhap ten nhan vat cua ban (hoac bo trong de dung /login sau): " << CLR_RESET << std::flush;
        std::string uname;
        if (std::getline(std::cin, uname)) {
            uname = werewolf::trim(uname);
            if (!uname.empty()) {
                std::string pkt = werewolf::build_packet({werewolf::CMD_LOGIN, uname});
                send_all(sock_fd, pkt);
            }
        }
    }

    werewolf::LineBuffer server_buf;
    werewolf::LineBuffer stdin_buf;
    char tmp[4096];
    bool stdin_closed = false;

    while (g_running) {
        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(sock_fd, &rfds);
        int max_fd = sock_fd;
        if (!stdin_closed) {
            FD_SET(STDIN_FILENO, &rfds);
            if (STDIN_FILENO > max_fd) {
                max_fd = STDIN_FILENO;
            }
        }

        timeval tv{0, 200000}; // 200ms
        int ready = select(max_fd + 1, &rfds, nullptr, nullptr, &tv);
        if (ready < 0) {
            if (errno == EINTR) {
                continue;
            }
            std::perror("select() failed");
            break;
        }
        if (ready == 0) {
            continue;
        }

        // 1. Incoming packets from Server
        if (FD_ISSET(sock_fd, &rfds)) {
            ssize_t n = recv(sock_fd, tmp, sizeof(tmp), 0);
            if (n <= 0) {
                std::cout << CLR_ERR << "\n[!] Mat ket noi toi Server." << CLR_RESET << "\n";
                break;
            }
            server_buf.append(tmp, static_cast<size_t>(n));
            std::string srv_line;
            while (server_buf.pop_line(srv_line)) {
                render_server_packet(srv_line);
            }
        }

        // 2. User input from STDIN
        if (!stdin_closed && FD_ISSET(STDIN_FILENO, &rfds)) {
            ssize_t n = read(STDIN_FILENO, tmp, sizeof(tmp));
            if (n <= 0) {
                stdin_closed = true;
                break;
            }
            stdin_buf.append(tmp, static_cast<size_t>(n));
            std::string user_line;
            while (stdin_buf.pop_line(user_line)) {
                bool should_quit = false;
                std::string pkt = translate_user_input(user_line, should_quit);
                if (should_quit) {
                    std::cout << CLR_YELLOW << "Tam biet! Hen gap lai trong van sau." << CLR_RESET << "\n";
                    g_running = 0;
                    break;
                }
                if (!pkt.empty()) {
                    if (!send_all(sock_fd, pkt)) {
                        std::cout << CLR_ERR << "[!] Loi khi gui du lieu toi Server." << CLR_RESET << "\n";
                        g_running = 0;
                        break;
                    }
                }
            }
        }
    }

    close(sock_fd);
    return 0;
}
