# How to Play — Werewolf (Ma Sói) Terminal Game

Welcome to the complete player guide for the **Werewolf (Ma Sói)** terminal multiplayer game. This guide explains the rules, roles, turn-by-turn phases, commands, color indicators, edge cases, and win conditions.

> **Looking for setup & LAN multiplayer instructions?** See [installation-guide.md](./installation-guide.md).

---

## 1. Game Overview

**Werewolf (Ma Sói)** is a social deduction game for **6 to 12 players** played over TCP in the terminal.
- Players are secretly divided into **Villagers** (who want to find and lynch all Werewolves) and **Werewolves** (who secretly eliminate villagers at night while blending in during the day).
- In games with **7 or more players**, **Cupid** joins the village and links two players as Lovers — creating a potential **Third Party (Couple)** if a Werewolf and a non-Werewolf are paired together.
- The game alternates between **Night** (secret skills & private Werewolf chat) and **Day** (public discussion, nomination voting, defense speech, and life/death verdict) until one team wins.

---

## 2. Lobby & Starting a Match

1. **Connect & Log In:**
   - Start your client with a username:
     ```bash
     ./werewolf_client <SERVER_IP> 5555 <YourName>
     ```
   - Or connect first and type `/login <YourName>`.
   - Usernames must be **2–20 characters** (letters, digits, `_`, `-`) and **unique** in the room.
2. **Host Privileges:**
   - The **first player** to log in automatically becomes the **Room Host (`[CHU PHONG]`)**.
   - If the host leaves the lobby, host status automatically transfers to the next player.
3. **Starting the Game:**
   - At least **6 players** are required (maximum **12**).
   - The game starts automatically as soon as **all players** in the lobby type `/ready`, **OR** the Host can start immediately by typing `/start`.
4. **Checking Who's in the Room:**
   - Type `/list` at any time to see every player's status (`READY`/`WAIT` in lobby, `SONG`/`CHET` during a match).

---

## 3. Roles & Balancing

### Role Distribution Table

| Players | Werewolf (`SOI`) | Seer (`TIEN_TRI`) | Witch (`PHU_THUY`) | Hunter (`THO_SAN`) | Cupid (`CUPID`) | Villager (`DAN_LANG`) |
|:---:|:---:|:---:|:---:|:---:|:---:|:---:|
| **6** | 2 | 1 | 1 | 1 | 0 | 1 |
| **7** | 2 | 1 | 1 | 1 | 1 | 1 |
| **8** | 2 | 1 | 1 | 1 | 1 | 2 |
| **9** | 3 | 1 | 1 | 1 | 1 | 2 |
| **10** | 3 | 1 | 1 | 1 | 1 | 3 |
| **11** | 3 | 1 | 1 | 1 | 1 | 4 |
| **12** | 4 | 1 | 1 | 1 | 1 | 4 |

### Detailed Role Abilities

#### Ma Sói (`SOI` — Werewolf Team)
- At game start, all Werewolves receive a private red message listing their pack members.
- During **`NIGHT_WOLF`**, Werewolves can talk privately using `/w <message>` (invisible to everyone else) and choose a victim using `/act <player_name>`.
- The player with the most wolf votes is bitten. If there is a tie, one of the tied targets is chosen randomly.

#### Tiên Tri (`TIEN_TRI` — Villager Team)
- During **`NIGHT_SEER`**, choose 1 alive player (other than yourself) with `/act <player_name>`.
- The server immediately replies privately telling you whether that player is **`SOI`** (Werewolf) or **`DAN`** (Non-Werewolf).

#### Phù Thủy (`PHU_THUY` — Villager Team)
- You have **two one-time potions** for the entire match:
  - **Save Potion (`/witch save`):** Saves the player who was just bitten by the Werewolves tonight.
  - **Poison Potion (`/witch kill <player_name>`):** Eliminates any alive player (other than yourself) tonight.
- During **`NIGHT_WITCH`**, if you still have the Save potion, the server secretly tells you who the Werewolves bit.
- You may use **one potion, both potions in the same night**, or neither (`/witch skip` to finish early).
- If you have used both potions, `NIGHT_WITCH` is skipped on subsequent nights.

#### Thợ Săn (`THO_SAN` — Villager Team)
- During any night phase, you may optionally **pre-pin** a target with `/act <player_name>`.
- Whenever you die (whether killed at night or lynched during the day), the server triggers a special **15-second `HUNTER_SHOOT`** phase.
- Use `/act <player_name>` within 15 seconds to take one alive player down with you! If the timer expires without a new command, your pre-pinned target (if still alive) is shot automatically.

#### Cupid (`CUPID` — Villager Team, 7+ Players)
- On **Night 1** (`NIGHT_CUPID`), link two distinct alive players with `/cupid <player1> <player2>` (you may include yourself).
- Both linked players receive a private purple message revealing **each other's username and role**.
- **Special Couple Rules:**
  - Lovers **cannot vote for each other** during `DAY_VOTE`.
  - **Heartbreak Chain:** If either Lover dies (night kill, poison, lynch, Hunter shot, or abrupt disconnect), the other Lover dies immediately with them!
  - If Cupid links **1 Werewolf + 1 Non-Werewolf**, they form a **Third Party** and win together if only the two of them remain alive.

#### Dân Làng (`DAN_LANG` — Villager Team)
- No special night powers. Use observation, social deduction, and day voting to expose and lynch the Werewolves.

---

## 4. Turn-by-Turn Phase Walkthrough

Every round follows a strict state machine driven by server timers. Phases that wait on specific actors (Cupid, Wolves, Seer, Witch, Hunter, Voting, Verdict) advance early as soon as all eligible players finish acting!

```text
LOBBY
  │
  ▼
[Night 1 only, 7+ players] NIGHT_CUPID (25s)
  │
  ▼
NIGHT_WOLF (30s) ──► NIGHT_SEER (20s) ──► NIGHT_WITCH (25s)
                                                 │
                              (if Hunter died)   ├──► HUNTER_SHOOT (15s) ──┐
                                                 ▼                         │
                                           DAY_ANNOUNCE (4s) ◄─────────────┘
                                                 │ (check win condition)
                                                 ▼
                                           DAY_DISCUSS (60s)
                                                 │
                                                 ▼
                                            DAY_VOTE (30s)
                                                 │
                              (tie / all skip)   ├──► Next Night
                                                 ▼ (unique highest votes)
                                           DAY_DEFENSE (30s)
                                                 │
                                                 ▼
                                           DAY_VERDICT (20s)
                                                 │
                              (KILL > SAVE &     ├──► HUNTER_SHOOT (15s) ──┐
                               accused=Hunter)   ▼                         │
                                       (check win condition) ◄─────────────┘
                                                 │
                                                 ▼
                                             Next Night
```

### Phase Details

| Phase | Default Timer | Who Can Act / Talk |
|---|---|---|
| `LOBBY` | Unlimited | Everyone can chat publicly, `/ready`, `/list`; Host can `/start`. |
| `NIGHT_CUPID` | 25s | Only Cupid (`/cupid <p1> <p2>`). Dead players (if any) can ghost chat. |
| `NIGHT_WOLF` | 30s | Alive Wolves (`/w <msg>`, `/act <target>`). Alive Hunter may pre-pin (`/act <target>`). Public chat disabled. |
| `NIGHT_SEER` | 20s | Alive Seer (`/act <target>`). |
| `NIGHT_WITCH` | 25s | Alive Witch (`/witch save`, `/witch kill <target>`, `/witch skip`). |
| `HUNTER_SHOOT` | 15s | Dying Hunter (`/act <target>`). |
| `DAY_ANNOUNCE` | 4s | Server announces overnight deaths (names only, **roles stay hidden**). |
| `DAY_DISCUSS` | 60s | Alive players chat publicly (`<msg>` or `/chat <msg>`). Dead players chat privately in Ghost channel. |
| `DAY_VOTE` | 30s | Alive players nominate 1 player (`/vote <name>`) or pass (`/vote skip`). Lovers cannot vote each other. |
| `DAY_DEFENSE` | 30s | **Only the accused player** can speak publicly to defend themselves. |
| `DAY_VERDICT` | 20s | All **other** alive players vote `/kill` or `/save`. Accused is lynched only if `KILL > SAVE`. |

---

## 5. Complete Command Reference

Type `/help` inside the client at any time to print this reference.

| Command | Shortcut / Alias | Description |
|---|---|---|
| `/login <name>` | — | Log into the server with a unique username |
| `/ready` | — | Toggle Ready status in the lobby |
| `/start` | — | *(Host only)* Start the game immediately (requires ≥ 6 players) |
| `/list` | — | Display all players and their current status |
| `/chat <message>` | Just type `<message>` | Public chat (Lobby / Day / Defense) or Ghost chat (if dead) |
| `/w <message>` | `/wolf <message>` | Private Werewolf chat during `NIGHT_WOLF` |
| `/act <name>` | `/action <name>` | Wolf bite, Seer inspect, Hunter pin, or Hunter final shot |
| `/cupid <n1> <n2>` | — | Cupid links two players as Lovers on Night 1 |
| `/witch save` | — | Witch uses Save potion on the Wolf victim |
| `/witch kill <name>` | — | Witch uses Poison potion on a target |
| `/witch skip` | — | Witch skips / ends Witch phase early |
| `/vote <name>` | `/vote skip` | Nominate a player for trial (or skip voting) |
| `/kill` | — | Vote to execute the accused during `DAY_VERDICT` |
| `/save` | — | Vote to spare the accused during `DAY_VERDICT` |
| `/help` | `/h` | Display in-game command help |
| `/quit` | `/exit` | Disconnect and exit the client |

---

## 6. Terminal Color Legend (ANSI)

The client uses ANSI terminal colors so you can immediately distinguish message channels:

| Color | Prefix | Meaning |
|---|---|---|
| **Yellow** | `[SYSTEM]` / `>>> PHA HIEN TAI <<<` | Server announcements, phase changes, countdowns, vote tallies |
| **White** | `[PlayerName]` | Public village chat |
| **Bright Red** | `[SOI - PlayerName]` | Private Werewolf chat (visible ONLY to alive Werewolves) |
| **Blue** | `[MAT - ...]` / `VAI TRO CUA BAN` | Your secret role and private skill prompts/results |
| **Purple** | `[CAP DOI - CUPID]` | Secret Cupid lover notifications |
| **Cyan** | `[BIEN HO - PlayerName]` | Accused player's defense speech |
| **Gray** | `[HON MA - PlayerName]` | Ghost chat (visible ONLY to dead players) |
| **Light Red** | `[ERROR]` | Invalid command or disallowed action |
| **Green** | `KET THUC VAN CHOI!` | Game Over banner with winner and full role reveal |

---

## 7. Win Conditions & Disconnect Rules

Win conditions are checked automatically after every death (night resolution, Hunter shot, day lynch, or abrupt disconnect) in this exact priority order:

1. **Third Party — Mixed Cupid Couple (`PHE_THU_3_CAP_DOI`) wins** if **exactly 2 players** remain alive, they are Cupid Lovers, and one is a Werewolf while the other is a Non-Werewolf.
2. **Villagers (`DAN_LANG`) win** if **0 Werewolves** remain alive.
3. **Werewolves (`MA_SOI`) win** if **alive Werewolves $\ge$ alive Non-Werewolves**.

**Abrupt Disconnects:**
- If a player closes their terminal mid-game, they are marked dead/eliminated (triggering Cupid heartbreak if they had a lover), the server re-checks win conditions, and any phase waiting on that player automatically advances so the game never stalls.

---

## 8. Quick Example Round (6 Players)

1. `Player1`–`Player6` connect and run `/ready` (or `Player1` runs `/start`).
2. **Night 1 (`NIGHT_WOLF`):** `Player2` and `Player5` (Werewolves) type `/w bite Player4` then both type `/act Player4`.
3. **Night 1 (`NIGHT_SEER`):** `Player1` (Seer) types `/act Player2` → privately receives `Ket qua soi [Player2]: SOI`.
4. **Night 1 (`NIGHT_WITCH`):** `Player3` (Witch) sees `Player4` was bitten and types `/witch save` to save them, then `/witch skip` to keep their poison for later.
5. **Day 1 (`DAY_ANNOUNCE` → `DAY_DISCUSS`):** Server announces nobody died. `Player1` claims Seer and reveals `Player2` is a Werewolf!
6. **Day 1 (`DAY_VOTE` → `DAY_DEFENSE` → `DAY_VERDICT`):** Players type `/vote Player2`. `Player2` gets 30s to defend themselves. Everyone else types `/kill` → `Player2` is lynched!
7. The game continues to **Night 2** until all Werewolves are eliminated or Werewolves outnumber/equal the remaining villagers.
