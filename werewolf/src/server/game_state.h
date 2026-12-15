#ifndef WEREWOLF_GAME_STATE_H
#define WEREWOLF_GAME_STATE_H

#include "common/protocol.h"

#include <chrono>
#include <functional>
#include <map>
#include <random>
#include <string>
#include <vector>

namespace werewolf {

enum class Role {
    NONE,
    WEREWOLF,
    SEER,
    WITCH,
    HUNTER,
    CUPID,
    VILLAGER
};

enum class Phase {
    LOBBY,
    NIGHT_CUPID,
    NIGHT_WOLF,
    NIGHT_SEER,
    NIGHT_WITCH,
    HUNTER_SHOOT,
    DAY_ANNOUNCE,
    DAY_DISCUSS,
    DAY_VOTE,
    DAY_DEFENSE,
    DAY_VERDICT
};

struct Player {
    int fd = -1;
    std::string username;
    bool logged_in = false;
    bool ready = false;
    bool alive = true;
    bool disconnected = false;
    Role role = Role::NONE;
    int lover_fd = -1;              // Coupled player's fd (Cupid), -1 if none
    int hunter_pinned_fd = -1;      // Optional target pre-pinned by Hunter at night
    bool hunter_shot_used = false;
};

class GameState {
public:
    using SendCallback = std::function<void(int fd, const std::string& packet)>;
    using Clock = std::chrono::steady_clock;

    explicit GameState(SendCallback send_cb, double time_scale = 1.0);

    // Connection lifecycle
    void on_connect(int fd);
    void on_disconnect(int fd);

    // Incoming framed command line from client fd
    void handle_command(int fd, const std::string& line);

    // Periodic timer tick called by poll() loop
    void tick(Clock::time_point now);

    // Read-only helpers
    Phase current_phase() const { return phase_; }
    static std::string role_name(Role r);
    static std::string role_description(Role r);
    static std::string phase_name(Phase p);

private:
    // Player lookup helpers
    Player* find_player(int fd);
    const Player* find_player(int fd) const;
    Player* find_player_by_name(const std::string& name);
    bool username_exists(const std::string& name) const;
    std::vector<Player*> active_players();
    std::vector<Player*> alive_players();
    std::vector<Player*> alive_wolves();
    Player* find_alive_role(Role r);

    // Messaging & visibility helpers
    void send_to(int fd, const std::string& packet);
    void broadcast_all(const std::string& packet);
    void broadcast_wolves(const std::string& packet);
    void broadcast_ghosts(const std::string& packet);
    void send_player_list(int fd);

    // Command handlers
    void cmd_login(Player& p, const std::vector<std::string>& fields);
    void cmd_ready(Player& p);
    void cmd_start(Player& p);
    void cmd_chat(Player& p, const std::string& msg);
    void cmd_wolf_chat(Player& p, const std::string& msg);
    void cmd_action(Player& p, const std::string& target_name);
    void cmd_cupid(Player& p, const std::string& target1, const std::string& target2);
    void cmd_witch(Player& p, const std::vector<std::string>& fields);
    void cmd_vote(Player& p, const std::string& target_name);
    void cmd_verdict(Player& p, const std::string& decision);

    // Game FSM transitions
    int scaled_duration(int base_seconds) const;
    void set_phase(Phase next_phase, int base_duration_sec, bool announce_phase = true);
    void start_game();
    void assign_roles();
    void start_night();
    void enter_night_cupid();
    void enter_night_wolf();
    void finish_night_wolf();
    void enter_night_seer();
    void enter_night_witch();
    void resolve_night();
    void enter_hunter_shoot(int hunter_fd, Phase resume_after);
    void resolve_hunter_shot(int target_fd);
    void enter_day_announce();
    void enter_day_discuss();
    void enter_day_vote();
    void finish_day_vote();
    void enter_day_defense(int accused_fd);
    void enter_day_verdict();
    void finish_day_verdict();

    // Death propagation (handles Cupid lover chain & Hunter trigger)
    void apply_deaths(const std::vector<int>& victim_fds, bool record_for_morning, const std::string& reason);

    // Win condition & reset
    bool check_win_condition();
    void end_game(const std::string& winner_team, const std::string& reason);
    void reset_to_lobby();
    void transfer_host_if_needed();

    SendCallback send_cb_;
    double time_scale_ = 1.0;
    std::mt19937 rng_;

    std::map<int, Player> players_;
    int host_fd_ = -1;

    Phase phase_ = Phase::LOBBY;
    int night_number_ = 0;
    Clock::time_point phase_deadline_;
    bool warned_10s_ = false;

    // Night state
    std::map<int, int> wolf_votes_;     // wolf_fd -> target_fd
    int wolf_target_fd_ = -1;
    bool seer_acted_ = false;
    bool witch_has_save_ = true;
    bool witch_has_poison_ = true;
    bool witch_saved_tonight_ = false;
    int witch_poison_target_fd_ = -1;
    std::vector<std::string> morning_death_names_;

    // Hunter shoot state
    int pending_hunter_fd_ = -1;
    Phase after_hunter_phase_ = Phase::DAY_ANNOUNCE;

    // Day vote & verdict state
    std::map<int, int> day_votes_;      // voter_fd -> target_fd (-1 for SKIP)
    int accused_fd_ = -1;
    std::map<int, bool> verdicts_;      // voter_fd -> true (KILL), false (SAVE)
};

} // namespace werewolf

#endif // WEREWOLF_GAME_STATE_H
