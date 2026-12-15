# Werewolf (Ma Sói) — Network Programming Project (IT4062)

Terminal-based multiplayer **Werewolf (Ma Sói)** game built in **C++17** using **POSIX TCP Sockets** (`poll()` non-blocking server + `select()` ANSI terminal client).

## Folder Structure

```text
Project/
├── README.md                     # Project overview (this file)
├── Docs/
│   ├── installation-guide.md     # Full installation, build, and LAN multiplayer guide
│   └── how-to-play.md            # Complete game rules, roles, phases, and commands
└── werewolf/
    ├── Makefile                  # Builds ./werewolf_server and ./werewolf_client
    ├── README.md                 # Technical architecture & quick Vietnamese summary
    └── src/
        ├── common/               # Text protocol & LineBuffer TCP stream framing
        ├── server/               # GameState FSM & poll() TCP server
        └── client/               # select() CLI client with ANSI colors
```

## Quick Start

1. **Install & Build:** Follow [Docs/installation-guide.md](./Docs/installation-guide.md) (or run `cd werewolf && make`).
2. **Learn the Rules & Commands:** Read [Docs/how-to-play.md](./Docs/how-to-play.md).
3. **Run Locally:**
   ```bash
   cd werewolf
   ./werewolf_server 5555
   # In 6–12 player terminals:
   ./werewolf_client 127.0.0.1 5555 Player1
   ```
