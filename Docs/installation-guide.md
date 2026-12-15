# Installation & Multiplayer LAN Setup Guide — Werewolf (Ma Sói)

This guide explains how to install dependencies, compile the **Werewolf (Ma Sói)** server and client, run a local test game, and host multiplayer sessions across **different devices on the same Wi-Fi / LAN**.

> **Already installed and ready to play?** See [how-to-play.md](./how-to-play.md) for the complete game rules and command list.

---

## 1. System Requirements

- **Supported Operating Systems:**
  - **Ubuntu / Debian Linux** (20.04, 22.04, 24.04+) — native
  - **Windows 10 / 11** using **WSL 2 (Ubuntu)**
  - **macOS** (with Xcode Command Line Tools / `g++` or `clang++`)
- **Build Tools:** `g++` (C++17 support) and `make`
- **Network:** TCP port `5555` (default, configurable to any port `1–65535`)

---

## 2. Installing Build Tools

### Option A: Windows 10 / 11 (via WSL 2 Ubuntu)

1. Open **PowerShell as Administrator** and install WSL 2 with Ubuntu (skip if already installed):
   ```powershell
   wsl --install -d Ubuntu
   ```
   *(Restart Windows if prompted, then open the **Ubuntu** app from the Start Menu and create your Linux username/password.)*
2. Inside the **Ubuntu** terminal, install `g++` and `make`:
   ```bash
   sudo apt update
   sudo apt install -y build-essential
   ```
3. Verify installation:
   ```bash
   g++ --version
   make --version
   ```

### Option B: Native Ubuntu / Debian Linux

```bash
sudo apt update
sudo apt install -y build-essential
```

### Option C: macOS

```bash
xcode-select --install
```

---

## 3. Getting the Project & Compiling

1. Copy the `Project/` folder onto your machine (every player needs at least `Project/werewolf/` to build the client; only the host needs to run the server).
2. Open your terminal and navigate into `Project/werewolf`:
   - **On Windows WSL 2** (example path on drive `D:`):
     ```bash
     cd /mnt/d/lapTrinhMang/Project/werewolf
     ```
   - **On Linux / macOS:**
     ```bash
     cd /path/to/Project/werewolf
     ```
3. Compile both server and client:
   ```bash
   make clean && make
   ```
   - To compile **only the client** (on friend/player machines):
     ```bash
     make werewolf_client
     ```
4. Verify the two executables were generated:
   ```bash
   ls -l werewolf_server werewolf_client
   ```

---

## 4. Quick Local Test (Single Computer)

You can test the full game on one machine before playing with friends:

1. **Terminal 1 (Start Server):**
   ```bash
   ./werewolf_server 5555
   ```
   *(Optional: add `--fast` to shorten phase timers by 5x for fast testing: `./werewolf_server 5555 --fast`.)*
2. **Terminals 2–7 (Connect 6 Players):**
   ```bash
   ./werewolf_client 127.0.0.1 5555 Player1
   ./werewolf_client 127.0.0.1 5555 Player2
   ./werewolf_client 127.0.0.1 5555 Player3
   ./werewolf_client 127.0.0.1 5555 Player4
   ./werewolf_client 127.0.0.1 5555 Player5
   ./werewolf_client 127.0.0.1 5555 Player6
   ```
3. On `Player1`'s terminal (Host), type `/start` — or have all 6 players type `/ready`.

---

## 5. Playing Multiplayer Across Different Devices (Same LAN / Wi-Fi)

The server listens on `0.0.0.0` (`INADDR_ANY`), so any device on the same Wi-Fi/LAN can connect to the host's LAN IP. Follow the steps matching your **Host** machine's OS.

---

### Scenario A: Host Machine is Windows 10/11 Running WSL 2 (Ubuntu)

By default, WSL 2 runs inside a virtual NAT subnet, so Windows must forward TCP port `5555` into WSL 2 and allow it through Windows Defender Firewall.

#### Step 1 — Start the Server & Get Your WSL IP (Ubuntu Terminal)
```bash
hostname -I
# Example output: 172.24.112.50   <-- write this down as <WSL_IP>

cd /mnt/d/lapTrinhMang/Project/werewolf
./werewolf_server 5555
```

#### Step 2 — Find Your Windows LAN IP (Windows PowerShell)
Open **PowerShell** and run:
```powershell
ipconfig
```
Under **Wireless LAN adapter Wi-Fi** (or **Ethernet adapter**), note your **IPv4 Address** (for example: `192.168.1.15`). Share this IP with your friends!

#### Step 3 — Forward Port 5555 & Open Windows Firewall (Admin PowerShell)
Open **PowerShell as Administrator** and run:
```powershell
# Forward Windows LAN port 5555 -> WSL 2 IP
netsh interface portproxy add v4tov4 listenport=5555 listenaddress=0.0.0.0 connectport=5555 connectaddress=<WSL_IP>

# Allow inbound TCP 5555 in Windows Firewall
New-NetFirewallRule -DisplayName "Werewolf Server 5555" -Direction Inbound -Protocol TCP -LocalPort 5555 -Action Allow
```
*(Replace `<WSL_IP>` with the IP from Step 1, e.g., `172.24.112.50`.)*

> **Note on WSL 2 Restarts:** WSL 2 may get a new `<WSL_IP>` after a reboot. If friends can't connect on a later day, check `hostname -I` again and re-run the `netsh` command with the updated IP.
>
> **Windows 11 22H2+ Alternative (Mirrored Networking):** You can avoid `netsh portproxy` permanently by creating/editing `C:\Users\<YourUsername>\.wslconfig`:
> ```ini
> [wsl2]
> networkingMode=mirrored
> ```
> Then run `wsl --shutdown` and restart Ubuntu. You will only need the Windows Firewall rule above.

#### Optional Cleanup After Playing (Admin PowerShell)
```powershell
netsh interface portproxy delete v4tov4 listenport=5555 listenaddress=0.0.0.0
Remove-NetFirewallRule -DisplayName "Werewolf Server 5555"
```

---

### Scenario B: Host Machine is Native Ubuntu / Debian Linux

1. Find your LAN IP:
   ```bash
   hostname -I
   # Example: 192.168.1.20
   ```
2. If `ufw` firewall is enabled, allow TCP port `5555`:
   ```bash
   sudo ufw allow 5555/tcp
   ```
3. Start the server:
   ```bash
   cd /path/to/Project/werewolf
   ./werewolf_server 5555
   ```

---

### Scenario C: Host Machine is macOS

1. Find your LAN IP:
   ```bash
   ipconfig getifaddr en0
   # Example: 192.168.1.25
   ```
2. Start the server (click **Allow** if macOS asks for incoming network connections):
   ```bash
   cd /path/to/Project/werewolf
   ./werewolf_server 5555
   ```

---

## 6. Connecting from Other Devices (Players)

Make sure every player is connected to the **same Wi-Fi / LAN network** as the host.

### Standard Client (Linux / WSL / macOS)
After compiling `werewolf_client` (Section 3), connect using the Host's LAN IP (e.g., `192.168.1.15`):
```bash
./werewolf_client 192.168.1.15 5555 Bob
```
- The host can also play on the same computer using `127.0.0.1`:
  ```bash
  ./werewolf_client 127.0.0.1 5555 Alice
  ```

### Zero-Install Fallback (`nc` / Netcat)
Because the protocol is plain text over TCP (`\n`-delimited, `|`-separated), any device with `nc` (Netcat) can join without compiling C++:
```bash
nc 192.168.1.15 5555
```
Then send raw protocol commands directly:
```text
LOGIN|Charlie
READY
CHAT|Hello everyone!
VOTE|Bob
VERDICT|KILL
```

---

## 7. Server Command-Line Options

```bash
./werewolf_server [Port_Number] [--fast | --scale <factor>]
```

| Option | Description |
|---|---|
| `Port_Number` | TCP port to listen on (default: `5555`) |
| `--fast` | Multiplies all phase durations by `0.2x` (great for quick demos) |
| `--scale <factor>` | Custom timer multiplier (e.g., `--scale 0.5` for half-length phases, `--scale 1.5` for longer discussions) |
| `-h`, `--help` | Print usage summary |

---

## 8. Troubleshooting

| Problem | Cause | Solution |
|---|---|---|
| `connect() failed: Connection refused` | Server is not running, wrong port, or WSL `portproxy` points to an old WSL IP | Verify `./werewolf_server 5555` is running; on WSL 2 re-check `hostname -I` and re-run `netsh interface portproxy`. |
| Connection hangs / times out from another PC | Firewall is blocking port `5555` or Wi-Fi is set to **Public** / AP Isolation | Add the inbound firewall rule for TCP `5555`; ensure both devices are on the same LAN (not a guest Wi-Fi with client isolation). |
| `bind() failed: Address already in use` | Another server instance is already using port `5555` | Stop the old server (`Ctrl+C` or `killall werewolf_server`) or pick another port like `./werewolf_server 5556`. |
| Colors look like raw `[1;33m` text | Terminal does not support ANSI escape codes | Use Windows Terminal, Ubuntu WSL terminal, VS Code integrated terminal, or macOS Terminal/iTerm2. |
| `make: command not found` or `g++: command not found` | Compiler tools not installed | Run `sudo apt update && sudo apt install -y build-essential` in Ubuntu. |
