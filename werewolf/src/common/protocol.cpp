#include "common/protocol.h"

#include <algorithm>
#include <cctype>

namespace werewolf {

bool LineBuffer::append(const char* data, size_t len) {
    if (len == 0) {
        return true;
    }
    if (buf_.size() + len > MAX_BUFFER_SIZE) {
        return false;
    }
    buf_.append(data, len);
    return true;
}

bool LineBuffer::pop_line(std::string& out_line) {
    size_t pos = buf_.find('\n');
    if (pos == std::string::npos) {
        return false;
    }
    out_line = buf_.substr(0, pos);
    if (!out_line.empty() && out_line.back() == '\r') {
        out_line.pop_back();
    }
    buf_.erase(0, pos + 1);
    return true;
}

void LineBuffer::clear() {
    buf_.clear();
}

size_t LineBuffer::size() const {
    return buf_.size();
}

std::string sanitize_field(const std::string& input) {
    std::string out;
    out.reserve(input.size());
    for (char c : input) {
        if (c == '\r' || c == '\n') {
            out.push_back(' ');
        } else if (c == '|') {
            out.push_back('/');
        } else {
            out.push_back(c);
        }
    }
    return out;
}

std::string trim(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        start++;
    }
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        end--;
    }
    return s.substr(start, end - start);
}

std::string to_upper(const std::string& s) {
    std::string out = s;
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
        return static_cast<char>(std::toupper(c));
    });
    return out;
}

std::vector<std::string> split_fields(const std::string& line) {
    std::vector<std::string> fields;
    size_t start = 0;
    while (true) {
        size_t pos = line.find('|', start);
        if (pos == std::string::npos) {
            fields.push_back(line.substr(start));
            break;
        }
        fields.push_back(line.substr(start, pos - start));
        start = pos + 1;
    }
    return fields;
}

std::string build_packet(const std::vector<std::string>& fields) {
    std::string out;
    for (size_t i = 0; i < fields.size(); ++i) {
        if (i > 0) {
            out.push_back('|');
        }
        out += sanitize_field(fields[i]);
    }
    out.push_back('\n');
    return out;
}

std::string make_info(const std::string& msg) {
    return build_packet({PKT_INFO, msg});
}

std::string make_error(const std::string& msg) {
    return build_packet({PKT_ERROR, msg});
}

std::string make_phase(const std::string& phase_name, int duration_sec) {
    return build_packet({PKT_PHASE, phase_name, std::to_string(duration_sec)});
}

std::string make_role(const std::string& role_name, const std::string& desc) {
    return build_packet({PKT_ROLE, role_name, desc});
}

std::string make_msg(const std::string& channel, const std::string& sender, const std::string& content) {
    return build_packet({PKT_MSG, channel, sender, content});
}

std::string make_gameover(const std::string& winner_team, const std::string& summary) {
    return build_packet({PKT_GAMEOVER, winner_team, summary});
}

} // namespace werewolf
