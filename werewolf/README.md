# Werewolf (Ma Sói) — Terminal Multiplayer Game (C++17 / POSIX TCP Socket)

Đồ án môn **Lập trình mạng (IT4062)** chạy trên môi trường **Ubuntu Linux / WSL 2**.

## 1. Kiến trúc & Điểm nổi bật

- **Ngôn ngữ:** C++17, biên dịch bằng `g++ -std=c++17 -Wall -Wextra -O2`.
- **Server (`./werewolf_server`):**
  - Dùng **I/O Multiplexing `poll()`** với timeout `200ms` để vừa phục vụ đồng thời nhiều Client (6–12 người chơi), vừa điều khiển bộ đếm thời gian (Timer) cho từng pha trong game mà không bị block.
  - Xử lý **TCP Stream Framing** bằng `LineBuffer` tách chính xác theo `\n` (chống lỗi dính gói & cắt gói).
  - Hàng đợi gửi bất đồng bộ (`out_buf` + `POLLOUT`) đảm bảo không client nào làm nghẽn server.
  - Xử lý **ngắt kết nối đột ngột (disconnect)**: nếu đang trong ván, tự động đánh dấu chết/rời phòng, kích hoạt chết theo cặp đôi Cupid (nếu có), kiểm tra điều kiện thắng và tránh treo pha hiện tại.
- **Client (`./werewolf_client`):**
  - Dùng **`select()`** trên `STDIN_FILENO` và `sock_fd` để nhận tin nhắn real-time trong khi người dùng đang gõ lệnh.
  - Phân biệt màu sắc bằng mã **ANSI**:
    - **Vàng:** Thông báo hệ thống (`INFO`, `PHASE`)
    - **Trắng:** Chat làng (`VILLAGE`)
    - **Đỏ:** Chat riêng của phe Ma Sói (`WOLF`)
    - **Xanh dương / Tím:** Vai trò, kỹ năng mật (`ROLE`, `SECRET`) và thông báo Cặp đôi Cupid (`LOVER`)
    - **Xanh ngọc:** Lời biện hộ (`DEFENSE`)
    - **Xám:** Kênh Hồn ma cho người đã chết (`GHOST`)
    - **Xanh lá:** Thông báo kết thúc ván (`GAMEOVER`)

## 2. Cấu trúc thư mục

```text
.
├── Makefile
├── README.md
└── src/
    ├── common/
    │   ├── protocol.h       # Hằng số giao thức, bộ đệm dòng LineBuffer
    │   └── protocol.cpp     # Hàm parse/format gói tin ngăn cách bởi '|' và '\n'
    ├── server/
    │   ├── game_state.h     # Định nghĩa Role, Phase, Player, GameState FSM
    │   ├── game_state.cpp   # Luật chơi, chia vai cân bằng, xử lý Đêm/Ngày, điều kiện thắng
    │   └── server.cpp       # TCP Server non-blocking + vòng lặp poll()
    └── client/
        └── client.cpp       # TCP Client + select() + CLI thân thiện + màu ANSI
```

## 3. Phân bổ vai trò (6–12 người chơi)

| Số người chơi | Ma Sói | Tiên Tri | Phù Thủy | Thợ Săn | Cupid | Dân Làng |
|:---:|:---:|:---:|:---:|:---:|:---:|:---:|
| 6 | 2 | 1 | 1 | 1 | 0 | 1 |
| 7 | 2 | 1 | 1 | 1 | 1 | 1 |
| 8 | 2 | 1 | 1 | 1 | 1 | 2 |
| 9 | 3 | 1 | 1 | 1 | 1 | 2 |
| 10 | 3 | 1 | 1 | 1 | 1 | 3 |
| 11 | 3 | 1 | 1 | 1 | 1 | 4 |
| 12 | 4 | 1 | 1 | 1 | 1 | 4 |

## 4. Biên dịch trên Ubuntu (WSL 2)

Mở terminal Ubuntu và di chuyển vào thư mục dự án:

```bash
cd /mnt/d/lapTrinhMang/Project/werewolf
make clean && make
```

Sau khi biên dịch thành công, thư mục sẽ có 2 file thực thi:
- `./werewolf_server`
- `./werewolf_client`

## 5. Hướng dẫn chạy Server & Client

### Khởi động Server
```bash
# Chạy với thời gian chuẩn theo luật (mặc định cổng 5555)
./werewolf_server 5555

# (Tùy chọn) Chạy chế độ tăng tốc timer (x0.2) để demo nhanh khi bảo vệ đồ án
./werewolf_server 5555 --fast
```

### Khởi động Client
```bash
# Cách 1: Truyền tên trực tiếp qua dòng lệnh
./werewolf_client 127.0.0.1 5555 Alice

# Cách 2: Nhập tên tương tác sau khi kết nối
./werewolf_client 127.0.0.1 5555
```

## 6. Bảng lệnh người chơi (Client CLI)

| Lệnh người dùng | Gói tin gửi lên Server | Chức năng |
|---|---|---|
| `/login <ten>` | `LOGIN\|<ten>` | Đăng nhập tên duy nhất vào phòng chờ |
| `/ready` | `READY` | Bật/tắt trạng thái sẵn sàng (tự chạy khi >= 6 người và tất cả READY) |
| `/start` | `START` | Chủ phòng ép bắt đầu ngay khi đủ >= 6 người |
| `/list` | `LIST` | Xem danh sách người chơi và trạng thái `SONG`/`CHET` |
| `<tin>` hoặc `/chat <tin>` | `CHAT\|<tin>` | Chat công khai ban ngày, biện hộ, hoặc chat ma nếu đã chết |
| `/w <tin>` | `WOLF_CHAT\|<tin>` | Chat riêng của phe Ma Sói trong pha `NIGHT_WOLF` |
| `/act <ten>` | `ACTION\|<ten>` | Sói cắn (`NIGHT_WOLF`), Tiên tri soi (`NIGHT_SEER`), Thợ săn ghim/bắn (`HUNTER_SHOOT`) |
| `/cupid <ten1> <ten2>` | `CUPID\|<ten1>\|<ten2>` | Cupid ghép đôi 2 người vào Đêm 1 (`NIGHT_CUPID`) |
| `/witch save` | `WITCH\|SAVE\|` | Phù thủy dùng bình Cứu người vừa bị Sói cắn |
| `/witch kill <ten>` | `WITCH\|KILL\|<ten>` | Phù thủy dùng bình Độc hạ 1 người |
| `/witch skip` | `WITCH\|SKIP\|` | Phù thủy bỏ qua / kết thúc lượt sớm |
| `/vote <ten\|skip>` | `VOTE\|<ten\|SKIP>` | Đề cử treo cổ ban ngày (Cặp đôi Cupid không thể vote nhau) |
| `/kill` / `/save` | `VERDICT\|KILL` / `VERDICT\|SAVE` | Biểu quyết treo cổ (`KILL`) hay tha (`SAVE`) sau khi biện hộ |
| `/help` | *(nội bộ)* | Xem bảng hướng dẫn lệnh |
| `/quit` | *(đóng kết nối)* | Rời khỏi trò chơi |

## 7. Kịch bản test nhanh với 6 Terminal trên Ubuntu

1. **Terminal 1 (Server):**
   ```bash
   cd /mnt/d/lapTrinhMang/Project/werewolf
   ./werewolf_server 5555
   ```
   *(Có thể thêm `--fast` nếu muốn các pha đếm ngược nhanh hơn để quay demo).*

2. **Mở 6 Terminal Client (Terminal 2 đến 7):**
   ```bash
   ./werewolf_client 127.0.0.1 5555 Player1
   ./werewolf_client 127.0.0.1 5555 Player2
   ./werewolf_client 127.0.0.1 5555 Player3
   ./werewolf_client 127.0.0.1 5555 Player4
   ./werewolf_client 127.0.0.1 5555 Player5
   ./werewolf_client 127.0.0.1 5555 Player6
   ```

3. **Bắt đầu ván:**
   - Tại Terminal `Player1` (Chủ phòng), gõ `/start` — **hoặc** cả 6 terminal đều gõ `/ready`.
   - Mỗi người nhận thông báo màu xanh dương về vai trò riêng (`SOI`, `TIEN_TRI`, `PHU_THUY`, `THO_SAN`, `DAN_LANG`).

4. **Trải nghiệm Đêm 1 (`NIGHT_WOLF` -> `NIGHT_SEER` -> `NIGHT_WITCH`):**
   - **Pha Sói (`NIGHT_WOLF`):** 2 terminal đóng vai Sói dùng `/w chon Player3 nhe` để chat đỏ với nhau, sau đó dùng `/act Player3` để chọn nạn nhân.
   - **Pha Tiên Tri (`NIGHT_SEER`):** Terminal Tiên Tri dùng `/act Player1` để nhận ngay kết quả mật `SOI` hay `DAN`.
   - **Pha Phù Thủy (`NIGHT_WITCH`):** Terminal Phù Thủy thấy ai vừa bị Sói cắn, có thể dùng `/witch save` để cứu, `/witch kill <ten>` để đầu độc, hoặc `/witch skip` để bỏ qua.
   - Nếu Thợ Săn chết trong đêm, pha `HUNTER_SHOOT` (15s) tự động kích hoạt để Thợ Săn dùng `/act <ten>` kéo theo 1 người.

5. **Trải nghiệm Ban ngày (`DAY_ANNOUNCE` -> `DAY_DISCUSS` -> `DAY_VOTE` -> `DAY_DEFENSE` -> `DAY_VERDICT`):**
   - Server công bố ai chết đêm qua (không lộ vai trò). Người chết thử gõ chat sẽ thấy chỉ hiện ở kênh xám `[HON MA]`.
   - Đến pha `DAY_VOTE`, mọi người gõ `/vote <ten>` (hoặc `/vote skip`).
   - Người nhiều phiếu nhất vào pha `DAY_DEFENSE` để biện hộ.
   - Các người chơi còn lại gõ `/kill` hoặc `/save` ở pha `DAY_VERDICT`. Nếu `KILL > SAVE`, người bị đề cử bị treo cổ và hệ thống kiểm tra điều kiện thắng (`DAN_LANG`, `MA_SOI`, hoặc `PHE_THU_3_CAP_DOI` khi chơi từ 7 người có Cupid).
