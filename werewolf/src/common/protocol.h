#ifndef WEREWOLF_PROTOCOL_H
#define WEREWOLF_PROTOCOL_H

#include <cstddef>
#include <string>
#include <vector>

namespace werewolf {

constexpr int DEFAULT_PORT = 5555;
constexpr int MIN_PLAYERS = 6;
constexpr int MAX_PLAYERS = 12;
constexpr size_t MAX_LINE_LENGTH = 4096;
constexpr size_t MAX_BUFFER_SIZE = 65536;

// Phase default durations (seconds)
constexpr int DURATION_CUPID = 25;
constexpr int DURATION_WOLF = 30;
constexpr int DURATION_SEER = 20;
constexpr int DURATION_WITCH = 25;
constexpr int DURATION_HUNTER = 15;
constexpr int DURATION_DAY_ANNOUNCE = 4;
constexpr int DURATION_DAY_DISCUSS = 60;
constexpr int DURATION_DAY_VOTE = 30;
constexpr int DURATION_DAY_DEFENSE = 30;
constexpr int DURATION_DAY_VERDICT = 20;

// Client -> Server commands
constexpr const char* CMD_LOGIN = "LOGIN";
constexpr const char* CMD_READY = "READY";
constexpr const char* CMD_START = "START";
constexpr const char* CMD_CHAT = "CHAT";
constexpr const char* CMD_WOLF_CHAT = "WOLF_CHAT";
constexpr const char* CMD_ACTION = "ACTION";
constexpr const char* CMD_CUPID = "CUPID";
constexpr const char* CMD_WITCH = "WITCH";
constexpr const char* CMD_VOTE = "VOTE";
constexpr const char* CMD_VERDICT = "VERDICT";
constexpr const char* CMD_LIST = "LIST";

// Server -> Client packet types
constexpr const char* PKT_INFO = "INFO";
constexpr const char* PKT_ERROR = "ERROR";
constexpr const char* PKT_PHASE = "PHASE";
constexpr const char* PKT_ROLE = "ROLE";
constexpr const char* PKT_MSG = "MSG";
constexpr const char* PKT_GAMEOVER = "GAMEOVER";

// Message channels
constexpr const char* CH_VILLAGE = "VILLAGE";
constexpr const char* CH_WOLF = "WOLF";
constexpr const char* CH_GHOST = "GHOST";
constexpr const char* CH_SECRET = "SECRET";
constexpr const char* CH_LOVER = "LOVER";
constexpr const char* CH_DEFENSE = "DEFENSE";

// Line framing buffer for TCP byte streams (handles sticky & fragmented packets)
class LineBuffer {
public:
    // Appends received bytes; returns false if buffer limit is exceeded.
    bool append(const char* data, size_t len);

    // Extracts the next '\n'-terminated line (stripping trailing '\r').
    // Returns true if a full line was extracted into out_line.
    bool pop_line(std::string& out_line);

    void clear();
    size_t size() const;

private:
    std::string buf_;
};

// Sanitizes a protocol field so it never contains '|', '\r', or '\n'.
std::string sanitize_field(const std::string& input);

// Trims leading and trailing whitespace.
std::string trim(const std::string& s);

// Converts ASCII string to uppercase.
std::string to_upper(const std::string& s);

// Splits a line by '|' delimiter, preserving empty fields.
std::vector<std::string> split_fields(const std::string& line);

// Joins fields with '|' and terminates with '\n'.
std::string build_packet(const std::vector<std::string>& fields);

// Convenience builders for Server -> Client packets
std::string make_info(const std::string& msg);
std::string make_error(const std::string& msg);
std::string make_phase(const std::string& phase_name, int duration_sec);
std::string make_role(const std::string& role_name, const std::string& desc);
std::string make_msg(const std::string& channel, const std::string& sender, const std::string& content);
std::string make_gameover(const std::string& winner_team, const std::string& summary);

} // namespace werewolf

#endif // WEREWOLF_PROTOCOL_H
