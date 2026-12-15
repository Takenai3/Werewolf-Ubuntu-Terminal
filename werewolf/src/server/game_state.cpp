#include "server/game_state.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <queue>
#include <set>
#include <sstream>

namespace werewolf {

namespace {

std::string to_lower(const std::string& s) {
    std::string out = s;
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return out;
}

bool is_valid_username(const std::string& name) {
    if (name.size() < 2 || name.size() > 20) {
        return false;
    }
    for (unsigned char c : name) {
        if (!std::isalnum(c) && c != '_' && c != '-') {
            return false;
        }
    }
    return true;
}

} // namespace

GameState::GameState(SendCallback send_cb, double time_scale)
    : send_cb_(std::move(send_cb)),
      time_scale_(time_scale > 0.0 ? time_scale : 1.0),
      rng_(std::random_device{}()) {}

std::string GameState::role_name(Role r) {
    switch (r) {
        case Role::WEREWOLF: return "SOI";
        case Role::SEER:     return "TIEN_TRI";
        case Role::WITCH:    return "PHU_THUY";
        case Role::HUNTER:   return "THO_SAN";
        case Role::CUPID:    return "CUPID";
        case Role::VILLAGER: return "DAN_LANG";
        default:             return "NONE";
    }
}

std::string GameState::role_description(Role r) {
    switch (r) {
        case Role::WEREWOLF:
            return "Ma Soi: Ban dem chat rieng (/w) va thong nhat can 1 nguoi (/act <ten>). Thang khi Soi >= nguoi khong phai Soi.";
        case Role::SEER:
            return "Tien Tri: Moi dem duoc soi 1 nguoi (/act <ten>) de biet la SOI hay DAN.";
        case Role::WITCH:
            return "Phu Thuy: Co 1 binh Cuu (/witch save) va 1 binh Doc (/witch kill <ten>) dung trong ca van (co the dung ca 2 trong 1 dem).";
        case Role::HUNTER:
            return "Tho San: Co the ghim muc tieu (/act <ten>). Khi chet duoc ban keo theo 1 nguoi trong 15s.";
        case Role::CUPID:
            return "Cupid: Dem 1 ghep doi 2 nguoi yeu nhau (/cupid <ten1> <ten2>). Neu 1 nguoi chet, nguoi kia chet theo.";
        case Role::VILLAGER:
            return "Dan Lang: Thao luan ban ngay va bo phieu treo co Ma Soi.";
        default:
            return "";
    }
}

std::string GameState::phase_name(Phase p) {
    switch (p) {
        case Phase::LOBBY:        return "LOBBY";
        case Phase::NIGHT_CUPID:  return "NIGHT_CUPID";
        case Phase::NIGHT_WOLF:   return "NIGHT_WOLF";
        case Phase::NIGHT_SEER:   return "NIGHT_SEER";
        case Phase::NIGHT_WITCH:  return "NIGHT_WITCH";
        case Phase::HUNTER_SHOOT: return "HUNTER_SHOOT";
        case Phase::DAY_ANNOUNCE: return "DAY_ANNOUNCE";
        case Phase::DAY_DISCUSS:  return "DAY_DISCUSS";
        case Phase::DAY_VOTE:     return "DAY_VOTE";
        case Phase::DAY_DEFENSE:  return "DAY_DEFENSE";
        case Phase::DAY_VERDICT:  return "DAY_VERDICT";
        default:                  return "UNKNOWN";
    }
}

Player* GameState::find_player(int fd) {
    auto it = players_.find(fd);
    return (it != players_.end()) ? &it->second : nullptr;
}

const Player* GameState::find_player(int fd) const {
    auto it = players_.find(fd);
    return (it != players_.end()) ? &it->second : nullptr;
}

Player* GameState::find_player_by_name(const std::string& name) {
    std::string target_lower = to_lower(trim(name));
    for (auto& kv : players_) {
        if (kv.second.logged_in && to_lower(kv.second.username) == target_lower) {
            return &kv.second;
        }
    }
    return nullptr;
}

bool GameState::username_exists(const std::string& name) const {
    std::string target_lower = to_lower(name);
    for (const auto& kv : players_) {
        if (kv.second.logged_in && !kv.second.disconnected &&
            to_lower(kv.second.username) == target_lower) {
            return true;
        }
    }
    return false;
}

std::vector<Player*> GameState::active_players() {
    std::vector<Player*> res;
    for (auto& kv : players_) {
        if (kv.second.logged_in && !kv.second.disconnected) {
            res.push_back(&kv.second);
        }
    }
    return res;
}

std::vector<Player*> GameState::alive_players() {
    std::vector<Player*> res;
    for (auto& kv : players_) {
        if (kv.second.logged_in && !kv.second.disconnected && kv.second.alive) {
            res.push_back(&kv.second);
        }
    }
    return res;
}

std::vector<Player*> GameState::alive_wolves() {
    std::vector<Player*> res;
    for (auto& kv : players_) {
        if (kv.second.logged_in && !kv.second.disconnected &&
            kv.second.alive && kv.second.role == Role::WEREWOLF) {
            res.push_back(&kv.second);
        }
    }
    return res;
}

Player* GameState::find_alive_role(Role r) {
    for (auto& kv : players_) {
        if (kv.second.logged_in && !kv.second.disconnected &&
            kv.second.alive && kv.second.role == r) {
            return &kv.second;
        }
    }
    return nullptr;
}

void GameState::send_to(int fd, const std::string& packet) {
    Player* p = find_player(fd);
    if (p != nullptr && !p->disconnected && send_cb_) {
        send_cb_(fd, packet);
    }
}

void GameState::broadcast_all(const std::string& packet) {
    for (auto& kv : players_) {
        if (kv.second.logged_in && !kv.second.disconnected) {
            send_to(kv.first, packet);
        }
    }
}

void GameState::broadcast_wolves(const std::string& packet) {
    for (auto& kv : players_) {
        if (kv.second.logged_in && !kv.second.disconnected &&
            kv.second.alive && kv.second.role == Role::WEREWOLF) {
            send_to(kv.first, packet);
        }
    }
}

void GameState::broadcast_ghosts(const std::string& packet) {
    for (auto& kv : players_) {
        if (kv.second.logged_in && !kv.second.disconnected && !kv.second.alive) {
            send_to(kv.first, packet);
        }
    }
}

void GameState::on_connect(int fd) {
    Player p;
    p.fd = fd;
    players_[fd] = p;
    send_to(fd, make_info("Chao mung den voi Game Ma Soi (Werewolf)! Hay dang nhap bang lenh /login <ten>."));
}

void GameState::transfer_host_if_needed() {
    if (host_fd_ != -1) {
        Player* h = find_player(host_fd_);
        if (h != nullptr && h->logged_in && !h->disconnected) {
            return;
        }
    }
    host_fd_ = -1;
    for (auto& kv : players_) {
        if (kv.second.logged_in && !kv.second.disconnected) {
            host_fd_ = kv.first;
            broadcast_all(make_info("Chu phong moi la: " + kv.second.username));
            return;
        }
    }
}

void GameState::on_disconnect(int fd) {
    Player* p = find_player(fd);
    if (p == nullptr) {
        return;
    }

    bool was_logged_in = p->logged_in;
    std::string uname = p->username;
    bool was_alive = p->alive;

    if (phase_ == Phase::LOBBY) {
        players_.erase(fd);
        if (was_logged_in) {
            broadcast_all(make_info(uname + " da roi phong cho (" +
                                    std::to_string(active_players().size()) + "/" +
                                    std::to_string(MAX_PLAYERS) + ")."));
            transfer_host_if_needed();

            // Check if remaining players are >= MIN_PLAYERS and all READY
            auto act = active_players();
            if (static_cast<int>(act.size()) >= MIN_PLAYERS &&
                std::all_of(act.begin(), act.end(), [](Player* pl) { return pl->ready; })) {
                start_game();
            }
        }
        return;
    }

    // Active game disconnect handling
    p->disconnected = true;
    p->alive = false;

    if (!was_logged_in) {
        players_.erase(fd);
        return;
    }

    transfer_host_if_needed();

    if (was_alive) {
        broadcast_all(make_info(uname + " da ngat ket noi dot ngot va bi loai khoi van choi!"));
        // Propagate lover death if disconnected player had a lover
        if (p->lover_fd != -1) {
            Player* partner = find_player(p->lover_fd);
            if (partner != nullptr && partner->alive && !partner->disconnected) {
                partner->alive = false;
                broadcast_all(make_info(partner->username + " (cap doi Cupid) da chet theo " + uname + "!"));
            }
        }
        if (check_win_condition()) {
            return;
        }
    }

    // Check if the current phase was waiting specifically on this disconnected player
    if (phase_ == Phase::NIGHT_CUPID && p->role == Role::CUPID) {
        enter_night_wolf();
    } else if (phase_ == Phase::NIGHT_WOLF) {
        wolf_votes_.erase(fd);
        auto wolves = alive_wolves();
        if (!wolves.empty() && wolf_votes_.size() >= wolves.size()) {
            finish_night_wolf();
        }
    } else if (phase_ == Phase::NIGHT_SEER && p->role == Role::SEER) {
        enter_night_witch();
    } else if (phase_ == Phase::NIGHT_WITCH && p->role == Role::WITCH) {
        resolve_night();
    } else if (phase_ == Phase::HUNTER_SHOOT && fd == pending_hunter_fd_) {
        resolve_hunter_shot(-1);
    } else if (phase_ == Phase::DAY_VOTE) {
        day_votes_.erase(fd);
        auto alive = alive_players();
        if (!alive.empty() && day_votes_.size() >= alive.size()) {
            finish_day_vote();
        }
    } else if (phase_ == Phase::DAY_DEFENSE && fd == accused_fd_) {
        broadcast_all(make_info("Nguoi bi de cu da roi phong. Chuyen sang dem."));
        start_night();
    } else if (phase_ == Phase::DAY_VERDICT) {
        if (fd == accused_fd_) {
            broadcast_all(make_info("Nguoi bi de cu da roi phong. Chuyen sang dem."));
            start_night();
        } else {
            verdicts_.erase(fd);
            auto alive = alive_players();
            size_t eligible = 0;
            for (Player* pl : alive) {
                if (pl->fd != accused_fd_) {
                    eligible++;
                }
            }
            if (verdicts_.size() >= eligible) {
                finish_day_verdict();
            }
        }
    }
}

void GameState::handle_command(int fd, const std::string& line) {
    Player* p = find_player(fd);
    if (p == nullptr || p->disconnected) {
        return;
    }

    std::string trimmed = trim(line);
    if (trimmed.empty()) {
        return;
    }

    auto fields = split_fields(trimmed);
    std::string cmd = to_upper(trim(fields[0]));

    if (cmd == CMD_LOGIN) {
        cmd_login(*p, fields);
        return;
    }

    if (!p->logged_in) {
        send_to(fd, make_error("Ban can dang nhap truoc! Dung: /login <ten>"));
        return;
    }

    if (cmd == CMD_LIST) {
        send_player_list(fd);
    } else if (cmd == CMD_READY) {
        cmd_ready(*p);
    } else if (cmd == CMD_START) {
        cmd_start(*p);
    } else if (cmd == CMD_CHAT) {
        std::string msg = (fields.size() >= 2) ? trim(fields[1]) : "";
        cmd_chat(*p, msg);
    } else if (cmd == CMD_WOLF_CHAT) {
        std::string msg = (fields.size() >= 2) ? trim(fields[1]) : "";
        cmd_wolf_chat(*p, msg);
    } else if (cmd == CMD_ACTION) {
        std::string target = (fields.size() >= 2) ? trim(fields[1]) : "";
        cmd_action(*p, target);
    } else if (cmd == CMD_CUPID) {
        std::string t1 = (fields.size() >= 2) ? trim(fields[1]) : "";
        std::string t2 = (fields.size() >= 3) ? trim(fields[2]) : "";
        cmd_cupid(*p, t1, t2);
    } else if (cmd == CMD_WITCH) {
        cmd_witch(*p, fields);
    } else if (cmd == CMD_VOTE) {
        std::string target = (fields.size() >= 2) ? trim(fields[1]) : "";
        cmd_vote(*p, target);
    } else if (cmd == CMD_VERDICT) {
        std::string dec = (fields.size() >= 2) ? trim(fields[1]) : "";
        cmd_verdict(*p, dec);
    } else {
        send_to(fd, make_error("Lenh khong hop le: " + cmd));
    }
}

void GameState::cmd_login(Player& p, const std::vector<std::string>& fields) {
    if (p.logged_in) {
        send_to(p.fd, make_error("Ban da dang nhap voi ten: " + p.username));
        return;
    }
    if (phase_ != Phase::LOBBY) {
        send_to(p.fd, make_error("Van choi dang dien ra! Vui long doi van sau."));
        return;
    }
    if (static_cast<int>(active_players().size()) >= MAX_PLAYERS) {
        send_to(p.fd, make_error("Phong da day (toi da 12 nguoi)!"));
        return;
    }
    if (fields.size() < 2) {
        send_to(p.fd, make_error("Cu phap: LOGIN|<username>"));
        return;
    }

    std::string uname = trim(fields[1]);
    if (!is_valid_username(uname)) {
        send_to(p.fd, make_error("Ten khong hop le (2-20 ky tu, chi gom chu, so, _, -)."));
        return;
    }
    if (username_exists(uname)) {
        send_to(p.fd, make_error("Ten '" + uname + "' da ton tai! Hay chon ten khac."));
        return;
    }

    p.username = uname;
    p.logged_in = true;
    p.ready = false;
    p.alive = true;

    if (host_fd_ == -1) {
        host_fd_ = p.fd;
    }

    send_to(p.fd, make_info("Dang nhap thanh cong! Xin chao " + p.username +
                            (p.fd == host_fd_ ? " [CHU PHONG]" : "") + "."));
    send_to(p.fd, make_phase("LOBBY", 0));

    broadcast_all(make_info(p.username + " da tham gia phong (" +
                            std::to_string(active_players().size()) + "/" +
                            std::to_string(MAX_PLAYERS) + "). Can toi thieu " +
                            std::to_string(MIN_PLAYERS) + " nguoi de bat dau."));
}

void GameState::cmd_ready(Player& p) {
    if (phase_ != Phase::LOBBY) {
        send_to(p.fd, make_error("Chi co the READY trong phong cho (LOBBY)."));
        return;
    }
    p.ready = !p.ready;
    auto act = active_players();
    int ready_count = 0;
    for (Player* pl : act) {
        if (pl->ready) {
            ready_count++;
        }
    }
    broadcast_all(make_info(p.username + (p.ready ? " da SAN SANG!" : " da huy san sang.") +
                            " (" + std::to_string(ready_count) + "/" +
                            std::to_string(act.size()) + " READY)"));

    if (static_cast<int>(act.size()) >= MIN_PLAYERS && ready_count == static_cast<int>(act.size())) {
        broadcast_all(make_info("Tat ca nguoi choi da san sang! Bat dau van choi..."));
        start_game();
    }
}

void GameState::cmd_start(Player& p) {
    if (phase_ != Phase::LOBBY) {
        send_to(p.fd, make_error("Van choi da bat dau roi."));
        return;
    }
    if (p.fd != host_fd_) {
        send_to(p.fd, make_error("Chi chu phong moi co quyen /start."));
        return;
    }
    auto act = active_players();
    if (static_cast<int>(act.size()) < MIN_PLAYERS) {
        send_to(p.fd, make_error("Can toi thieu " + std::to_string(MIN_PLAYERS) +
                                 " nguoi de bat dau (hien tai: " +
                                 std::to_string(act.size()) + ")."));
        return;
    }
    broadcast_all(make_info("Chu phong " + p.username + " da bat dau van choi!"));
    start_game();
}

void GameState::send_player_list(int fd) {
    std::ostringstream oss;
    oss << "Danh sach nguoi choi (" << active_players().size() << "): ";
    bool first = true;
    for (const auto& kv : players_) {
        const Player& pl = kv.second;
        if (!pl.logged_in || pl.disconnected) {
            continue;
        }
        if (!first) {
            oss << ", ";
        }
        first = false;
        oss << pl.username;
        if (phase_ == Phase::LOBBY) {
            oss << "[" << (pl.ready ? "READY" : "WAIT") << (pl.fd == host_fd_ ? ",HOST" : "") << "]";
        } else {
            oss << "[" << (pl.alive ? "SONG" : "CHET") << "]";
        }
    }
    send_to(fd, make_info(oss.str()));
}

void GameState::cmd_chat(Player& p, const std::string& msg) {
    if (msg.empty()) {
        return;
    }

    if (phase_ == Phase::LOBBY) {
        broadcast_all(make_msg(CH_VILLAGE, p.username, msg));
        return;
    }

    // Dead players always chat on the Ghost channel (visible only to dead players)
    if (!p.alive) {
        broadcast_ghosts(make_msg(CH_GHOST, p.username, msg));
        return;
    }

    // Night phases: alive players cannot public chat
    if (phase_ == Phase::NIGHT_CUPID || phase_ == Phase::NIGHT_WOLF ||
        phase_ == Phase::NIGHT_SEER || phase_ == Phase::NIGHT_WITCH ||
        phase_ == Phase::HUNTER_SHOOT) {
        send_to(p.fd, make_error("Ban dem khong the chat cong khai! (Neu la Soi, dung /w <tin nhan>)"));
        return;
    }

    // Defense phase: only accused speaks publicly
    if (phase_ == Phase::DAY_DEFENSE) {
        if (p.fd != accused_fd_) {
            send_to(p.fd, make_error("Dang la luot bien ho! Vui long giu im lang."));
            return;
        }
        broadcast_all(make_msg(CH_DEFENSE, p.username, msg));
        return;
    }

    // Day phases: public village chat
    broadcast_all(make_msg(CH_VILLAGE, p.username, msg));
}

void GameState::cmd_wolf_chat(Player& p, const std::string& msg) {
    if (msg.empty()) {
        return;
    }
    if (phase_ != Phase::NIGHT_WOLF) {
        send_to(p.fd, make_error("Chi duoc dung chat Soi trong pha NIGHT_WOLF!"));
        return;
    }
    if (!p.alive || p.role != Role::WEREWOLF) {
        send_to(p.fd, make_error("Chi Ma Soi con song moi duoc dung kenh chat Soi!"));
        return;
    }
    broadcast_wolves(make_msg(CH_WOLF, p.username, msg));
}

void GameState::cmd_cupid(Player& p, const std::string& target1, const std::string& target2) {
    if (phase_ != Phase::NIGHT_CUPID) {
        send_to(p.fd, make_error("Khong phai pha cua Cupid!"));
        return;
    }
    if (!p.alive || p.role != Role::CUPID) {
        send_to(p.fd, make_error("Ban khong phai Cupid!"));
        return;
    }
    if (target1.empty() || target2.empty()) {
        send_to(p.fd, make_error("Cu phap: /cupid <ten1> <ten2>"));
        return;
    }

    Player* p1 = find_player_by_name(target1);
    Player* p2 = find_player_by_name(target2);
    if (p1 == nullptr || p2 == nullptr || !p1->alive || !p2->alive || p1->disconnected || p2->disconnected) {
        send_to(p.fd, make_error("Mot trong 2 muc tieu khong ton tai hoac khong con song!"));
        return;
    }
    if (p1->fd == p2->fd) {
        send_to(p.fd, make_error("Phai chon 2 nguoi choi khac nhau!"));
        return;
    }

    p1->lover_fd = p2->fd;
    p2->lover_fd = p1->fd;

    send_to(p.fd, make_msg(CH_SECRET, "CUPID",
                           "Ban da ghep doi thanh cong " + p1->username + " va " + p2->username + "!"));

    bool is_mixed = (p1->role == Role::WEREWOLF) != (p2->role == Role::WEREWOLF);
    std::string extra = is_mixed
                            ? " [PHE THU 3] Hai ban la cap doi Soi-Dan! Thang neu chi con 2 ban song sot!"
                            : " Neu 1 nguoi chet, nguoi kia se chet theo!";

    send_to(p1->fd, make_msg(CH_LOVER, "CUPID",
                             "Ban da duoc ghep doi voi " + p2->username +
                             " (Vai tro: " + role_name(p2->role) + ")." + extra));
    send_to(p2->fd, make_msg(CH_LOVER, "CUPID",
                             "Ban da duoc ghep doi voi " + p1->username +
                             " (Vai tro: " + role_name(p1->role) + ")." + extra));

    enter_night_wolf();
}

void GameState::cmd_action(Player& p, const std::string& target_name) {
    if (target_name.empty()) {
        send_to(p.fd, make_error("Vui long nhap ten muc tieu: /act <ten>"));
        return;
    }

    Player* target = find_player_by_name(target_name);
    if (target == nullptr || target->disconnected || !target->alive) {
        send_to(p.fd, make_error("Muc tieu '" + target_name + "' khong ton tai hoac da chet!"));
        return;
    }

    // 1. Hunter Shoot Phase (even though Hunter is marked dead, pending_hunter_fd_ allows shooting)
    if (phase_ == Phase::HUNTER_SHOOT) {
        if (p.fd != pending_hunter_fd_) {
            send_to(p.fd, make_error("Dang la luot Tho San chon muc tieu keo theo!"));
            return;
        }
        if (target->fd == p.fd) {
            send_to(p.fd, make_error("Khong the tu ban chinh minh!"));
            return;
        }
        resolve_hunter_shot(target->fd);
        return;
    }

    if (!p.alive) {
        send_to(p.fd, make_error("Nguoi da chet khong the dung ky nang!"));
        return;
    }

    // 2. Hunter pinning a target during Night phases
    if (p.role == Role::HUNTER &&
        (phase_ == Phase::NIGHT_CUPID || phase_ == Phase::NIGHT_WOLF ||
         phase_ == Phase::NIGHT_SEER || phase_ == Phase::NIGHT_WITCH)) {
        if (target->fd == p.fd) {
            send_to(p.fd, make_error("Khong the tu ghim chinh minh!"));
            return;
        }
        p.hunter_pinned_fd = target->fd;
        send_to(p.fd, make_msg(CH_SECRET, "THO_SAN",
                               "Ban da ghim muc tieu: " + target->username +
                               " (se tu dong ban neu ban chet va khong chon lai)."));
        return;
    }

    // 3. Werewolf night bite
    if (phase_ == Phase::NIGHT_WOLF) {
        if (p.role != Role::WEREWOLF) {
            send_to(p.fd, make_error("Hien tai khong phai luot ky nang cua ban!"));
            return;
        }
        if (target->fd == p.fd) {
            send_to(p.fd, make_error("Ma Soi khong the tu can chinh minh!"));
            return;
        }

        wolf_votes_[p.fd] = target->fd;
        broadcast_wolves(make_msg(CH_WOLF, "SYSTEM",
                                  p.username + " da chon muc tieu can: " + target->username));

        auto wolves = alive_wolves();
        if (wolf_votes_.size() >= wolves.size()) {
            finish_night_wolf();
        }
        return;
    }

    // 4. Seer night inspection
    if (phase_ == Phase::NIGHT_SEER) {
        if (p.role != Role::SEER) {
            send_to(p.fd, make_error("Hien tai khong phai luot cua ban!"));
            return;
        }
        if (seer_acted_) {
            send_to(p.fd, make_error("Ban da soi trong dem nay roi!"));
            return;
        }
        if (target->fd == p.fd) {
            send_to(p.fd, make_error("Ban khong the tu soi chinh minh!"));
            return;
        }

        seer_acted_ = true;
        std::string verdict = (target->role == Role::WEREWOLF) ? "SOI" : "DAN";
        send_to(p.fd, make_msg(CH_SECRET, "TIEN_TRI",
                               "Ket qua soi [" + target->username + "]: " + verdict));

        enter_night_witch();
        return;
    }

    send_to(p.fd, make_error("Ban khong the dung /act trong pha " + phase_name(phase_) + "!"));
}

void GameState::cmd_witch(Player& p, const std::vector<std::string>& fields) {
    if (phase_ != Phase::NIGHT_WITCH) {
        send_to(p.fd, make_error("Khong phai pha cua Phu Thuy!"));
        return;
    }
    if (!p.alive || p.role != Role::WITCH) {
        send_to(p.fd, make_error("Ban khong phai Phu Thuy!"));
        return;
    }
    if (fields.size() < 2) {
        send_to(p.fd, make_error("Cu phap: /witch save | /witch kill <ten> | /witch skip"));
        return;
    }

    std::string act = to_upper(trim(fields[1]));

    if (act == "SKIP") {
        send_to(p.fd, make_msg(CH_SECRET, "PHU_THUY", "Ban da ket thuc luot Phu Thuy."));
        resolve_night();
        return;
    }

    if (act == "SAVE") {
        if (!witch_has_save_) {
            send_to(p.fd, make_error("Ban da dung het binh Cuu roi!"));
            return;
        }
        if (wolf_target_fd_ == -1) {
            send_to(p.fd, make_error("Dem nay khong co ai bi Soi can de cuu!"));
            return;
        }
        Player* victim = find_player(wolf_target_fd_);
        witch_saved_tonight_ = true;
        witch_has_save_ = false;
        send_to(p.fd, make_msg(CH_SECRET, "PHU_THUY",
                               "Ban da dung binh Cuu de cuu " +
                               (victim ? victim->username : std::string("nan nhan")) + "!"));

        // If no poison remaining or already poisoned tonight, finish witch phase
        if (!witch_has_poison_ || witch_poison_target_fd_ != -1) {
            resolve_night();
        } else {
            send_to(p.fd, make_msg(CH_SECRET, "PHU_THUY",
                                   "Ban van con binh Doc. Dung /witch kill <ten> hoac /witch skip de ket thuc."));
        }
        return;
    }

    if (act == "KILL") {
        if (!witch_has_poison_) {
            send_to(p.fd, make_error("Ban da dung het binh Doc roi!"));
            return;
        }
        if (fields.size() < 3 || trim(fields[2]).empty()) {
            send_to(p.fd, make_error("Cu phap: /witch kill <ten>"));
            return;
        }
        std::string tname = trim(fields[2]);
        Player* target = find_player_by_name(tname);
        if (target == nullptr || target->disconnected || !target->alive) {
            send_to(p.fd, make_error("Muc tieu '" + tname + "' khong ton tai hoac da chet!"));
            return;
        }
        if (target->fd == p.fd) {
            send_to(p.fd, make_error("Khong the tu dau doc chinh minh!"));
            return;
        }

        witch_poison_target_fd_ = target->fd;
        witch_has_poison_ = false;
        send_to(p.fd, make_msg(CH_SECRET, "PHU_THUY",
                               "Ban da dung binh Doc len " + target->username + "!"));

        // If cannot save anymore (no save potion or no wolf target), finish witch phase
        if (!witch_has_save_ || wolf_target_fd_ == -1) {
            resolve_night();
        } else {
            send_to(p.fd, make_msg(CH_SECRET, "PHU_THUY",
                                   "Ban van con binh Cuu. Dung /witch save hoac /witch skip de ket thuc."));
        }
        return;
    }

    send_to(p.fd, make_error("Hanh dong Phu Thuy khong hop le (chi chap nhan SAVE, KILL, SKIP)."));
}

void GameState::cmd_vote(Player& p, const std::string& target_name) {
    if (phase_ != Phase::DAY_VOTE) {
        send_to(p.fd, make_error("Khong phai pha bo phieu (DAY_VOTE)!"));
        return;
    }
    if (!p.alive) {
        send_to(p.fd, make_error("Nguoi da chet khong duoc bo phieu!"));
        return;
    }
    if (target_name.empty()) {
        send_to(p.fd, make_error("Cu phap: /vote <ten> hoac /vote skip"));
        return;
    }

    if (to_upper(target_name) == "SKIP") {
        day_votes_[p.fd] = -1;
        broadcast_all(make_info(p.username + " da chon bo phieu trong (SKIP)."));
    } else {
        Player* target = find_player_by_name(target_name);
        if (target == nullptr || target->disconnected || !target->alive) {
            send_to(p.fd, make_error("Muc tieu '" + target_name + "' khong ton tai hoac da chet!"));
            return;
        }
        if (target->fd == p.fd) {
            send_to(p.fd, make_error("Khong the tu bo phieu cho chinh minh!"));
            return;
        }
        // Cupid rule: lovers CANNOT vote each other
        if (p.lover_fd == target->fd) {
            send_to(p.fd, make_error("Hai nguoi yeu nhau (Cupid) KHONG DUOC phep vote nhau!"));
            return;
        }

        day_votes_[p.fd] = target->fd;
        broadcast_all(make_info(p.username + " da bo phieu de cu: " + target->username));
    }

    auto alive = alive_players();
    if (day_votes_.size() >= alive.size()) {
        finish_day_vote();
    }
}

void GameState::cmd_verdict(Player& p, const std::string& decision) {
    if (phase_ != Phase::DAY_VERDICT) {
        send_to(p.fd, make_error("Khong phai pha bieu quyet (DAY_VERDICT)!"));
        return;
    }
    if (!p.alive) {
        send_to(p.fd, make_error("Nguoi da chet khong duoc bieu quyet!"));
        return;
    }
    if (p.fd == accused_fd_) {
        send_to(p.fd, make_error("Nguoi bi de cu khong duoc tham gia bieu quyet!"));
        return;
    }

    std::string dec = to_upper(decision);
    if (dec != "KILL" && dec != "SAVE") {
        send_to(p.fd, make_error("Chi duoc chon /kill hoac /save (VERDICT|KILL hoac VERDICT|SAVE)."));
        return;
    }

    verdicts_[p.fd] = (dec == "KILL");
    broadcast_all(make_info(p.username + " da bieu quyet: " + dec));

    auto alive = alive_players();
    size_t eligible = 0;
    for (Player* pl : alive) {
        if (pl->fd != accused_fd_) {
            eligible++;
        }
    }
    if (verdicts_.size() >= eligible) {
        finish_day_verdict();
    }
}

int GameState::scaled_duration(int base_seconds) const {
    if (base_seconds <= 0) {
        return 0;
    }
    int scaled = static_cast<int>(std::round(base_seconds * time_scale_));
    return std::max(1, scaled);
}

void GameState::set_phase(Phase next_phase, int base_duration_sec, bool announce_phase) {
    phase_ = next_phase;
    int dur = scaled_duration(base_duration_sec);
    phase_deadline_ = Clock::now() + std::chrono::seconds(dur);
    warned_10s_ = (dur <= 12); // Don't warn at 10s if the phase itself is very short
    if (announce_phase) {
        broadcast_all(make_phase(phase_name(next_phase), dur));
    }
}

void GameState::assign_roles() {
    auto act = active_players();
    size_t n = act.size();

    int num_wolves = 2;
    if (n >= 12) {
        num_wolves = 4;
    } else if (n >= 9) {
        num_wolves = 3;
    }

    std::vector<Role> deck;
    for (int i = 0; i < num_wolves; ++i) {
        deck.push_back(Role::WEREWOLF);
    }
    deck.push_back(Role::SEER);
    deck.push_back(Role::WITCH);
    deck.push_back(Role::HUNTER);
    if (n >= 7) {
        deck.push_back(Role::CUPID);
    }
    while (deck.size() < n) {
        deck.push_back(Role::VILLAGER);
    }

    std::shuffle(deck.begin(), deck.end(), rng_);

    for (size_t i = 0; i < n; ++i) {
        Player* pl = act[i];
        pl->role = deck[i];
        pl->alive = true;
        pl->lover_fd = -1;
        pl->hunter_pinned_fd = -1;
        pl->hunter_shot_used = false;
        send_to(pl->fd, make_role(role_name(pl->role), role_description(pl->role)));
    }

    // Inform Werewolves about their pack members
    auto wolves = alive_wolves();
    std::string pack_list;
    for (size_t i = 0; i < wolves.size(); ++i) {
        if (i > 0) pack_list += ", ";
        pack_list += wolves[i]->username;
    }
    broadcast_wolves(make_msg(CH_WOLF, "SYSTEM", "Dong bon Ma Soi cua ban: " + pack_list));
}

void GameState::start_game() {
    // Clean out any old disconnected records
    for (auto it = players_.begin(); it != players_.end(); ) {
        if (!it->second.logged_in || it->second.disconnected) {
            it = players_.erase(it);
        } else {
            ++it;
        }
    }

    night_number_ = 0;
    witch_has_save_ = true;
    witch_has_poison_ = true;
    pending_hunter_fd_ = -1;
    accused_fd_ = -1;

    assign_roles();
    broadcast_all(make_info("Van choi Ma Soi chinh thuc bat dau! So nguoi choi: " +
                            std::to_string(active_players().size()) + "."));
    start_night();
}

void GameState::start_night() {
    night_number_++;
    wolf_votes_.clear();
    wolf_target_fd_ = -1;
    seer_acted_ = false;
    witch_saved_tonight_ = false;
    witch_poison_target_fd_ = -1;
    morning_death_names_.clear();

    broadcast_all(make_info("=== DEM THU " + std::to_string(night_number_) + " BUONG XUONG! Ca lang di ngu... ==="));

    if (night_number_ == 1 && find_alive_role(Role::CUPID) != nullptr) {
        enter_night_cupid();
    } else {
        enter_night_wolf();
    }
}

void GameState::enter_night_cupid() {
    set_phase(Phase::NIGHT_CUPID, DURATION_CUPID);
    Player* cupid = find_alive_role(Role::CUPID);
    if (cupid == nullptr) {
        enter_night_wolf();
        return;
    }
    send_to(cupid->fd, make_msg(CH_SECRET, "CUPID",
                                "Cupid oi thuc day! Hay chon 2 nguoi yeu nhau bang lenh: /cupid <ten1> <ten2>"));
}

void GameState::enter_night_wolf() {
    set_phase(Phase::NIGHT_WOLF, DURATION_WOLF);
    broadcast_wolves(make_msg(CH_WOLF, "SYSTEM",
                              "Ma Soi thuc day! Chat rieng bang /w <tin> va chon nguoi can bang /act <ten>."));
    Player* hunter = find_alive_role(Role::HUNTER);
    if (hunter != nullptr) {
        send_to(hunter->fd, make_msg(CH_SECRET, "THO_SAN",
                                     "Tho San co the ghim truoc muc tieu bang /act <ten> (tuy chon)."));
    }
}

void GameState::finish_night_wolf() {
    if (wolf_votes_.empty()) {
        wolf_target_fd_ = -1;
        broadcast_wolves(make_msg(CH_WOLF, "SYSTEM", "Dem nay bay Soi khong chon can ai."));
    } else {
        std::map<int, int> counts;
        int max_votes = 0;
        for (const auto& kv : wolf_votes_) {
            counts[kv.second]++;
            if (counts[kv.second] > max_votes) {
                max_votes = counts[kv.second];
            }
        }
        std::vector<int> tied;
        for (const auto& kv : counts) {
            if (kv.second == max_votes) {
                tied.push_back(kv.first);
            }
        }
        std::uniform_int_distribution<size_t> dist(0, tied.size() - 1);
        wolf_target_fd_ = tied[dist(rng_)];
        Player* victim = find_player(wolf_target_fd_);
        broadcast_wolves(make_msg(CH_WOLF, "SYSTEM",
                                  "Muc tieu bi Soi can dem nay: " +
                                  (victim ? victim->username : std::string("khong xac dinh"))));
    }
    enter_night_seer();
}

void GameState::enter_night_seer() {
    Player* seer = find_alive_role(Role::SEER);
    if (seer == nullptr) {
        enter_night_witch();
        return;
    }
    set_phase(Phase::NIGHT_SEER, DURATION_SEER);
    send_to(seer->fd, make_msg(CH_SECRET, "TIEN_TRI",
                               "Tien Tri thuc day! Hay chon 1 nguoi de soi bang lenh: /act <ten>"));
}

void GameState::enter_night_witch() {
    Player* witch = find_alive_role(Role::WITCH);
    if (witch == nullptr || (!witch_has_save_ && !witch_has_poison_)) {
        resolve_night();
        return;
    }
    set_phase(Phase::NIGHT_WITCH, DURATION_WITCH);

    std::string prompt = "Phu Thuy thuc day! ";
    if (witch_has_save_) {
        if (wolf_target_fd_ != -1) {
            Player* victim = find_player(wolf_target_fd_);
            prompt += "Dem nay [" + (victim ? victim->username : std::string("?")) +
                      "] bi Soi can. Dung /witch save de cuu. ";
        } else {
            prompt += "Dem nay khong ai bi Soi can. ";
        }
    } else {
        prompt += "(Ban da het binh Cuu). ";
    }

    if (witch_has_poison_) {
        prompt += "Ban con binh Doc: /witch kill <ten>. ";
    } else {
        prompt += "(Ban da het binh Doc). ";
    }
    prompt += "Go /witch skip de bo qua/ket thuc luot.";

    send_to(witch->fd, make_msg(CH_SECRET, "PHU_THUY", prompt));
}

void GameState::apply_deaths(const std::vector<int>& victim_fds, bool record_for_morning, const std::string& reason) {
    std::queue<std::pair<int, std::string>> q;
    for (int fd : victim_fds) {
        if (fd != -1) {
            q.push({fd, reason});
        }
    }

    while (!q.empty()) {
        int vfd = q.front().first;
        std::string vreason = q.front().second;
        q.pop();

        Player* v = find_player(vfd);
        if (v == nullptr || !v->alive) {
            continue;
        }

        v->alive = false;
        if (record_for_morning) {
            morning_death_names_.push_back(v->username);
        } else {
            broadcast_all(make_info(v->username + " da chet (" + vreason + ")."));
        }

        send_to(v->fd, make_info("Ban da chet! Tu gio ban chi co the chat voi cac hon ma khac."));

        // Trigger Hunter shoot if this dying player is the Hunter
        if (v->role == Role::HUNTER && !v->hunter_shot_used && !v->disconnected) {
            pending_hunter_fd_ = v->fd;
        }

        // Propagate Cupid lover heartbreak death
        if (v->lover_fd != -1) {
            Player* partner = find_player(v->lover_fd);
            if (partner != nullptr && partner->alive) {
                q.push({partner->fd, "chet theo nguoi yeu Cupid " + v->username});
            }
        }
    }
}

void GameState::resolve_night() {
    std::vector<int> victims;
    if (wolf_target_fd_ != -1 && !witch_saved_tonight_) {
        victims.push_back(wolf_target_fd_);
    }
    if (witch_poison_target_fd_ != -1) {
        victims.push_back(witch_poison_target_fd_);
    }

    pending_hunter_fd_ = -1;
    apply_deaths(victims, /*record_for_morning=*/true, "chet trong dem");

    if (pending_hunter_fd_ != -1 && !alive_players().empty()) {
        enter_hunter_shoot(pending_hunter_fd_, Phase::DAY_ANNOUNCE);
        return;
    }

    enter_day_announce();
}

void GameState::enter_hunter_shoot(int hunter_fd, Phase resume_after) {
    pending_hunter_fd_ = hunter_fd;
    after_hunter_phase_ = resume_after;
    set_phase(Phase::HUNTER_SHOOT, DURATION_HUNTER);

    Player* hunter = find_player(hunter_fd);
    if (hunter == nullptr || hunter->disconnected) {
        resolve_hunter_shot(-1);
        return;
    }

    broadcast_all(make_info("Tho San da trung don chi mang va co " +
                            std::to_string(scaled_duration(DURATION_HUNTER)) +
                            "s de ban keo theo 1 nguoi!"));
    send_to(hunter->fd, make_msg(CH_SECRET, "THO_SAN",
                                 "Ban da chet! Hay nhanh chong chon 1 nguoi de keo theo bang lenh: /act <ten>"));
}

void GameState::resolve_hunter_shot(int target_fd) {
    Player* hunter = find_player(pending_hunter_fd_);
    int final_target = target_fd;

    if (hunter != nullptr) {
        hunter->hunter_shot_used = true;
        // If timed out without explicit shot, fire at pre-pinned target if still alive
        if (final_target == -1 && hunter->hunter_pinned_fd != -1) {
            Player* pinned = find_player(hunter->hunter_pinned_fd);
            if (pinned != nullptr && pinned->alive && !pinned->disconnected) {
                final_target = pinned->fd;
            }
        }
    }

    pending_hunter_fd_ = -1;

    if (final_target != -1) {
        Player* target = find_player(final_target);
        if (target != nullptr && target->alive) {
            broadcast_all(make_info("PANG! Tho San da ban ha " + target->username + " truoc khi nham mat!"));
            bool record_morning = (after_hunter_phase_ == Phase::DAY_ANNOUNCE);
            apply_deaths({final_target}, record_morning, "bi Tho San ban keo theo");
        }
    } else {
        broadcast_all(make_info("Tho San da khong ban ai truoc khi chet."));
    }

    if (after_hunter_phase_ == Phase::DAY_ANNOUNCE) {
        enter_day_announce();
    } else {
        if (!check_win_condition()) {
            start_night();
        }
    }
}

void GameState::enter_day_announce() {
    set_phase(Phase::DAY_ANNOUNCE, DURATION_DAY_ANNOUNCE);
    broadcast_all(make_info("=== TROI DA SANG (NGAY " + std::to_string(night_number_) + ") ==="));

    if (morning_death_names_.empty()) {
        broadcast_all(make_info("Dem qua la mot dem yen binh! Khong ai bi thiet mang."));
    } else {
        std::string names;
        for (size_t i = 0; i < morning_death_names_.size(); ++i) {
            if (i > 0) names += ", ";
            names += morning_death_names_[i];
        }
        broadcast_all(make_info("Dem qua, nhung nguoi sau da bi thiet mang: " + names + " (khong tiet lo vai tro)."));
    }

    check_win_condition();
}

void GameState::enter_day_discuss() {
    set_phase(Phase::DAY_DISCUSS, DURATION_DAY_DISCUSS);
    broadcast_all(make_info("Pha THAO LUAN bat dau! Moi nguoi con song hay thao luan de tim ra Ma Soi."));
}

void GameState::enter_day_vote() {
    day_votes_.clear();
    accused_fd_ = -1;
    set_phase(Phase::DAY_VOTE, DURATION_DAY_VOTE);
    broadcast_all(make_info("Pha BO PHIEU DE CU! Dung /vote <ten> de de cu treo co hoac /vote skip de bo qua."));
}

void GameState::finish_day_vote() {
    std::map<int, int> counts;
    int max_votes = 0;
    for (const auto& kv : day_votes_) {
        if (kv.second != -1) {
            counts[kv.second]++;
            if (counts[kv.second] > max_votes) {
                max_votes = counts[kv.second];
            }
        }
    }

    std::vector<int> top_candidates;
    for (const auto& kv : counts) {
        if (kv.second == max_votes && max_votes > 0) {
            top_candidates.push_back(kv.first);
        }
    }

    if (top_candidates.size() != 1) {
        broadcast_all(make_info("Khong co ai bi dua len gian treo co (hoa phieu cao nhat hoac khong co phieu)."));
        start_night();
        return;
    }

    int nominated_fd = top_candidates[0];
    Player* accused = find_player(nominated_fd);
    if (accused == nullptr || !accused->alive) {
        start_night();
        return;
    }

    broadcast_all(make_info(accused->username + " nhan nhieu phieu nhat (" +
                            std::to_string(max_votes) + " phieu) va bi dua len gian bien ho!"));
    enter_day_defense(nominated_fd);
}

void GameState::enter_day_defense(int accused_fd) {
    accused_fd_ = accused_fd;
    set_phase(Phase::DAY_DEFENSE, DURATION_DAY_DEFENSE);
    Player* accused = find_player(accused_fd_);
    if (accused != nullptr) {
        broadcast_all(make_info("Luot bien ho cua " + accused->username +
                                "! Chi " + accused->username + " duoc noi trong pha nay."));
    }
}

void GameState::enter_day_verdict() {
    verdicts_.clear();
    set_phase(Phase::DAY_VERDICT, DURATION_DAY_VERDICT);
    Player* accused = find_player(accused_fd_);
    broadcast_all(make_info("BIEU QUYET SONG/CHET cho [" +
                            (accused ? accused->username : std::string("?")) +
                            "]! Nhung nguoi con song khac hay dung /kill hoac /save."));
}

void GameState::finish_day_verdict() {
    int kill_votes = 0;
    int save_votes = 0;
    for (const auto& kv : verdicts_) {
        if (kv.second) {
            kill_votes++;
        } else {
            save_votes++;
        }
    }

    Player* accused = find_player(accused_fd_);
    std::string acc_name = accused ? accused->username : "nguoi bi de cu";
    broadcast_all(make_info("Ket qua bieu quyet cho " + acc_name +
                            ": KILL = " + std::to_string(kill_votes) +
                            " | SAVE = " + std::to_string(save_votes)));

    int executed_fd = accused_fd_;
    accused_fd_ = -1;

    if (kill_votes > save_votes && accused != nullptr && accused->alive) {
        broadcast_all(make_info(acc_name + " da bi dan lang treo co!"));
        pending_hunter_fd_ = -1;
        apply_deaths({executed_fd}, /*record_for_morning=*/false, "bi treo co");

        if (pending_hunter_fd_ != -1 && !alive_players().empty()) {
            enter_hunter_shoot(pending_hunter_fd_, Phase::NIGHT_WOLF);
            return;
        }
        if (check_win_condition()) {
            return;
        }
    } else {
        broadcast_all(make_info(acc_name + " da duoc tha song!"));
    }

    start_night();
}

bool GameState::check_win_condition() {
    if (phase_ == Phase::LOBBY) {
        return false;
    }

    auto alive = alive_players();
    int alive_total = static_cast<int>(alive.size());
    int wolves = 0;
    int non_wolves = 0;
    for (Player* pl : alive) {
        if (pl->role == Role::WEREWOLF) {
            wolves++;
        } else {
            non_wolves++;
        }
    }

    // 1. Third Party (Mixed Cupid Couple: 1 Wolf + 1 Non-Wolf) wins if only the 2 of them survive
    if (alive_total == 2 && alive[0]->lover_fd == alive[1]->fd) {
        bool mixed = (alive[0]->role == Role::WEREWOLF) != (alive[1]->role == Role::WEREWOLF);
        if (mixed) {
            end_game("PHE_THU_3_CAP_DOI",
                     "Cap doi Soi-Dan (" + alive[0]->username + " & " + alive[1]->username +
                     ") la 2 nguoi song sot cuoi cung va gianh chien thang!");
            return true;
        }
    }

    // 2. Villagers win if all Werewolves are dead
    if (wolves == 0) {
        end_game("DAN_LANG", "Tat ca Ma Soi da bi tieu diet! Phe Dan Lang chien thang!");
        return true;
    }

    // 3. Werewolves win if alive Wolves >= alive Non-Wolves
    if (wolves >= non_wolves) {
        end_game("MA_SOI", "So luong Ma Soi (" + std::to_string(wolves) +
                           ") >= so nguoi con lai (" + std::to_string(non_wolves) +
                           ")! Phe Ma Soi chien thang!");
        return true;
    }

    return false;
}

void GameState::end_game(const std::string& winner_team, const std::string& reason) {
    std::ostringstream summary;
    summary << reason << " -- Bang vai tro: ";
    bool first = true;
    for (const auto& kv : players_) {
        const Player& pl = kv.second;
        if (!pl.logged_in) continue;
        if (!first) summary << ", ";
        first = false;
        summary << pl.username << "=" << role_name(pl.role)
                << "(" << (pl.alive ? "SONG" : "CHET") << ")";
    }
    broadcast_all(make_gameover(winner_team, summary.str()));
    reset_to_lobby();
}

void GameState::reset_to_lobby() {
    phase_ = Phase::LOBBY;
    night_number_ = 0;
    wolf_votes_.clear();
    wolf_target_fd_ = -1;
    day_votes_.clear();
    verdicts_.clear();
    accused_fd_ = -1;
    pending_hunter_fd_ = -1;
    morning_death_names_.clear();

    for (auto it = players_.begin(); it != players_.end(); ) {
        if (it->second.disconnected) {
            it = players_.erase(it);
        } else {
            it->second.ready = false;
            it->second.alive = true;
            it->second.role = Role::NONE;
            it->second.lover_fd = -1;
            it->second.hunter_pinned_fd = -1;
            it->second.hunter_shot_used = false;
            ++it;
        }
    }
    transfer_host_if_needed();
    broadcast_all(make_phase("LOBBY", 0));
    broadcast_all(make_info("Phong da tro ve LOBBY. Go /ready hoac /start (chu phong) de choi van moi!"));
}

void GameState::tick(Clock::time_point now) {
    if (phase_ == Phase::LOBBY) {
        return;
    }

    auto remaining = std::chrono::duration_cast<std::chrono::seconds>(phase_deadline_ - now).count();

    if (!warned_10s_ && remaining <= 10 && remaining > 0) {
        warned_10s_ = true;
        broadcast_all(make_info("Con " + std::to_string(remaining) + " giay cho pha " + phase_name(phase_) + "!"));
    }

    if (now < phase_deadline_) {
        return;
    }

    // Current phase timed out -> advance FSM
    switch (phase_) {
        case Phase::NIGHT_CUPID:
            enter_night_wolf();
            break;
        case Phase::NIGHT_WOLF:
            finish_night_wolf();
            break;
        case Phase::NIGHT_SEER:
            enter_night_witch();
            break;
        case Phase::NIGHT_WITCH:
            resolve_night();
            break;
        case Phase::HUNTER_SHOOT:
            resolve_hunter_shot(-1);
            break;
        case Phase::DAY_ANNOUNCE:
            enter_day_discuss();
            break;
        case Phase::DAY_DISCUSS:
            enter_day_vote();
            break;
        case Phase::DAY_VOTE:
            finish_day_vote();
            break;
        case Phase::DAY_DEFENSE:
            enter_day_verdict();
            break;
        case Phase::DAY_VERDICT:
            finish_day_verdict();
            break;
        case Phase::LOBBY:
            break;
    }
}

} // namespace werewolf
