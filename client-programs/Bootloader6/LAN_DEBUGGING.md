# Bootloader 6 LAN Debugging, Remote Control & OTA Automation

**Bootloader 6 (BL6)** includes an opt-in HTTP control, telemetry, and upload server on **TCP port `6060`** directly inside the UzeNet ESP8266 firmware. Using only Python 3's standard library on a LAN host, you can inspect live firmware health, capture pixel-exact RGB332 screenshots, read the on-device debug ring log, inject SNES joypad/mouse/keyboard input, tune lwIP `TCP_WND` live, write files to the SD card at `CMD25` multi-block speed, flash games in under a second, update the 4 KiB ATmega644 bootloader hands-free via SPI RAM, and deliver zero-retransmit ESP8266 Wi-Fi OTA updates — **without swapping SD cards or attaching an AVRISP mkII**.

> [!TIP]
> Everything in this guide uses zero-dependency host scripts already in `uzenet-main`:
> - [`bl6_ctl.py`](../../custom-firmware/tools/bl6_ctl.py) — full remote control, screenshots, debug log, buffer tuning, SD write, and hands-free AVR bootloader updates.
> - [`bl6_push.py`](tools/bl6_push.py) — streamlined ROM build–flash–run pusher (with `--wait`, `--lz4`, and `--save`) for `Makefile` integration.
> - Companion docs: [BOOTLOADER6.md](BOOTLOADER6.md) · [CUSTOM_LOADING.md](CUSTOM_LOADING.md)

---

## 1. Enabling LAN Control (`:6060`) & Operating Model

1. Boot your Uzebox into Bootloader 6 (hold any joypad button or PS/2 key at reset if **Auto-Boot** is set to `LAST GAME`).
2. Press **Select** (or `F2` / `F10`) to open **Settings** and toggle **LAN Push: `ON (:6060)`** (persisted in ESP8266 NVS; also toggleable from AVR software via `COPROC_SYS_BL6_PUSH`).
3. Note the Uzebox's LAN IPv4 address displayed in the Settings footer (e.g., `192.168.0.11`). You can export it once for convenience:

```bash
export BL6_HOST=192.168.0.11
```

### Key Runtime Behaviors to Know
- **Active only in Bootloader 6**: Port `6060` is bound only while the Uzebox is inside the BL6 menu — never while a game or UNOS is running.
- **`LAN CONTROL` On-Screen Overlay**: Whenever a host captures `/scr`, injects `/in`, tunes `/buf`, or pushes `/p`, `/sd`, `/w`, or `/bl`, BL6 draws a small boxed **`LAN CONTROL`** indicator on screen for ~3 seconds so it is always obvious on TV/CRT that a remote tool is driving the console rather than the UI being stuck.
- **Automatic `:6060` Reclaim During HTTPS TLS**: During `[ONLINE]` catalog sync (`https://uzenet.us/api/roms`) and HTTPS `X:SAVE` downloads, the ESP8266 intentionally closes the `:6060` listener (`un_boot6_reclaim_tls_heap`) to keep a `>= 20 KiB` contiguous DRAM block free for `mbedTLS` `secp384r1` (`P-384`) handshakes. Expect brief `Connection refused` responses while TLS is active — BL6 automatically reopens `:6060` the moment it returns to the idle UI.
- **Passive-FIN Socket Hygiene**: Every `:6060` handler sends `Connection: close` and drains the peer's `FIN` briefly so the PC takes `TIME_WAIT` instead of leaving `216 B` lwIP `tcp_pcb` islands pinned in ESP8266 DRAM for 120 seconds. Rapid polling (`GET /s`, `/scr`, `/log`) produces **0 B** net heap drop.

---

## 2. Complete `:6060` HTTP API Reference

Implemented in [`custom-firmware/firmware/un_boot6.inc`](../../custom-firmware/firmware/un_boot6.inc):

| Method & Path | Purpose | Notes |
|---|---|---|
| `GET /s` | Extended JSON status & hardware telemetry | Zero side effects (does not show `LAN CONTROL` overlay). |
| `GET /scr` | Pixel-exact binary `BL6S` framebuffer snapshot | Zero extra ESP8266 heap allocation; decoded to ASCII or PNG host-side by `bl6_ctl.py`. |
| `GET /log[?clr=1]` | Timestamped 512 B circular debug ring log | Lazily allocated only when `lan_push=1`; pass `?clr=1` to clear after reading. |
| `GET /in?...` | Inject synthetic joypad, mouse, or PS/2 input | `m=<hex>`, `x=<0..227>&y=<0..183>&c=<L\|R>`, `k=<hex>`, `n=<1..60>` hold frames. |
| `GET /buf[?...]` | Query or override runtime lwIP `TCP_WND` & OTA timeout | `p=0..3` profile, `w=1440..8640` bytes, `t=5000..60000` ms (`AT+USEROTA` timeout). |
| `POST /p` | Direct flash `<= 60 KiB` `.UZE` + boot | Supports `C:<CRC32>`, `T:<title>`, `Z:1` + `U:<raw_len>` chunked 512 B LZ4, persistent 256 B Delta skip, and atomic SPI RAM staging (`OP_FLASH_SPIRAM`). |
| `POST /p?f=NAME.EXT[&boot=0\|1]` | Write 8.3 file to SD root (+ boot unless `boot=0`) | Uses fast `CMD25` multi-block SD writes when `BL6_FLAG_FAST_SD` is set; atomic overwrite with FAT dedup. |
| `POST /sd?f=NAME.EXT[&boot=0\|1]` | Write 8.3 file to SD root (defaults to `boot=0`) | Alias `POST /w?f=NAME.EXT`. Uses a 15 s body receive timeout to survive TCP Zero-Window Probes on multi-hundred-KiB ROMs. |
| `POST /bl[?boot=0\|1]` | Stage 4 KiB AVR bootloader into SPI RAM `BJMB` (`0x1A000`) | Validates `0xB007 0x10AD` signature and optional `C:<CRC32>`; `boot=1` auto-launches `BJTOV5.UZE` from SD. |
| `GET /dbg[?on=0\|1&c=86&r=24]` | Toggle sticky `:6060` App Debug mode | Keeps `:6060` alive after BL6 boots an app (`UNTool`, `UNOS`, games); serves `/s`, `/log`, `/buf`, `/in`, `/fw`, plus AVR-polled `BL6A` `/scr` text snapshots via `COPROC_SYS_APP_DBG (23)`. |
| `POST /fw` | Direct ESP8266 firmware OTA (`esp-at.bin`) | Supports `C:<CRC32>` and `Expect: 100-continue` (erases inactive OTA slot *before* replying `100 Continue`), streams at `~100 KiB/s`, flips `otadata`, sends `OP_RECONNECT (0x0F)`, and reboots hands-free into BL6 (~23 s total, zero AVR flash wear). |

### `GET /s` JSON Telemetry Fields

```json
{
  "ok": 1, "sd": 1, "ip": "192.168.0.11", "lz4": 1, "fw": "BD07EDBA",
  "h": 27216, "l": 23744, "ovf": 0, "ferr": 0, "drp": 0, "bf": 0,
  "v": 0, "ph": 20, "st": 2, "sel": 0, "top": 0, "roms": 29, "net": 48,
  "mx": 114, "my": 92, "cat": 0, "ts": 0,
  "wnd": 4320, "nbp": 0, "otams": 20000,
  "sp": 1, "sph": 42, "spm": 2, "bj": 0, "af": 243, "ndg": 0,
  "msg": ""
}
```

| Field | Meaning & Healthy Target |
|---|---|
| `fw` | 32-bit hex `UN_BUILD_ID` of the running ESP8266 firmware (confirms OTA updates unambiguously). |
| `h` / `l` | Free ESP8266 heap (`esp_get_free_heap_size()`) and **largest contiguous free block** in bytes. Healthy idle BL6: `h >= 20,000`, `l >= 17,000` (typically `~27 KiB` / `~23 KiB` after transparent-link teardown). |
| `ovf` / `ferr` / `drp` / `bf` | IRAM UART0 fast-ISR counters: hardware FIFO overflows, framing errors, RX ring drops, and false `PD1` BREAK pulses. **All four should remain `0`** during normal operation at `1.79 Mbps`. |
| `v` | Active UI view (`0`=`SD`, `1`=`ONLINE`, `2`=`SETTINGS`, `3`=`COLORS`, `4`=`LIVE`, `5`=`DIAG`, `6`=`WIFI`, `7`=`ROM_INFO`). |
| `ph` / `st` | Internal BL6 state-machine phase (`BL6_PHASE_*`) and session state (`BL6_STATE_*`). |
| `sel` / `top` / `roms` / `net` | Selected row index, scroll offset, SD ROM count, and fetched online catalog entry count. |
| `mx` / `my` | Current SNES mouse coordinates (`0..227`, `0..183`). |
| `cat` / `ts` | Async HTTPS catalog fetch stage (`0` = idle) and TLS diagnostic step. |
| `wnd` / `nbp` / `otams` | Active lwIP `TCP_WND` override (bytes), net-buffer profile (`0`..`3`), and `AT+USEROTA` read timeout (ms). |
| `sp` / `sph` / `spm` | 128 KiB SPI RAM detected (`1`/`0`), plus warm-boot SPI RAM cache hits and misses. |
| `bj` | BootJacker `BJMB` post-reboot result: `0` = none, `1` = `BJOK` (`BL6 AVR UPDATED OK!`), `2` = `BJER` (error). |
| `af` | AVR capability bitmask reported during `BL6-RPC` handshake: bit 0 `SD_OK`, bit 1 `MOUSE`, bit 2 `OP_ERR`, bit 3 `KBD`, bit 4 `PA7_FLOW`, bit 5 `FAST_PROG`, bit 6 `SPIRAM`, bit 7 `FAST_SD` (`243` = `0xF3` = all capabilities + SD + mouse). |
| `ndg` | Count of self-healing `250 ms` `OP_END_FRAME` anti-deadlock nudges sent while idle in `BL6_STATE_WAIT_TICK` (healthy baseline: `0`; non-zero proves a transient UART glitch recovered automatically without freezing). |
| `msg` | Current BL6 footer status banner (e.g., `SAVED TO SD`, `ONLINE SYNC OK`, `BL6 AVR UPDATED OK!`). |

### `GET /scr` Binary Framebuffer Format (`BL6S`)

`/scr` streams BL6's live display state directly from `UnBoot6Host` with **zero temporary heap allocation**:

| Offset | Size | Contents |
|---:|---:|---|
| `0` | `16 B` | Header: `'B','L','6','S'`, `cols` (`38`), `rows` (`23`), `font_custom` (`0\|1`), `view_mode`, `int16_le mouse_x`, `int16_le mouse_y`, `sel`, `roms`, `net`, `phase`. |
| `16` | `cols × rows` (`874 B`) | `vram` glyph indices (`0..127`). |
| `890` | `32 B` | `pal_fg[16]` + `pal_bg[16]` (RGB332). |
| `922` | `rows × 8` (`184 B`) | `linecol[184]` per-scanline `(fg << 4) \| bg`. |
| `1106` | `16 B` | `ui_ctrl[16]` (`icon_y`, `cur_col_p1`, `hl_line`, `hl_color`, `video_flags`, ..., `cur_y`). |
| `1122` | `256 B` | `icon_buf[256]` (`16×16` raw RGB332 game icon). |
| `1378` | `180 B` | `cur_buf[180]` (`18×10` interleaved RGB332 cursor window). |
| `1558` | `0` or `1,024 B` | Custom row-interleaved `ram_font[1024]` (present only when `font_custom == 1`; otherwise `bl6_ctl.py` extracts the default font from `un_boot6_host.c`). |

---

## 3. Host CLI Recipes (`bl6_ctl.py` & `bl6_push.py`)

### Inspecting State, Text, Screenshots & Logs

```bash
CTL=custom-firmware/tools/bl6_ctl.py

# 1. Wait until BL6 is up after a reset or OTA reboot:
python3 "$CTL" --host "$BL6_HOST" wait-ready --timeout 30

# 2. Check heap, UART counters, SPI RAM, TCP_WND, and current phase:
python3 "$CTL" --host "$BL6_HOST" status

# 3. Dump the live 38x23 screen as plain ASCII (marks highlighted row with '>'):
python3 "$CTL" --host "$BL6_HOST" txt

# 4. Capture a pixel-exact 2x-scaled PNG screenshot (including icon & mouse cursor):
python3 "$CTL" --host "$BL6_HOST" shot /tmp/bl6_screen.png --scale 2

# 5. Read (and optionally clear) the circular ESP8266 debug ring log:
python3 "$CTL" --host "$BL6_HOST" log
python3 "$CTL" --host "$BL6_HOST" log --clear
```

### Driving UI & Testing Mouse/Joypad Flows Remotely

```bash
# Inject SNES joypad buttons (UP, DOWN, LEFT, RIGHT, A, B, X, Y, START, SELECT, L1, R1, or hex mask):
python3 "$CTL" --host "$BL6_HOST" press RIGHT             # Switch to [ONLINE] tab
python3 "$CTL" --host "$BL6_HOST" press DOWN --hold 2     # Move cursor down 1 row
python3 "$CTL" --host "$BL6_HOST" press A+START --hold 4  # Combo press

# Move SNES mouse cursor and click (x in 0..227, y in 0..183):
python3 "$CTL" --host "$BL6_HOST" mouse 114 48 --click L
python3 "$CTL" --host "$BL6_HOST" mouse 180 12 --click R

# Toggle sticky :6060 App Debug (stays alive after booting UNTool / UNOS / games) & inject keys:
python3 "$CTL" --host "$BL6_HOST" dbg on
python3 "$CTL" --host "$BL6_HOST" key ENTER
```

### Fast ROM Iteration & Large SD File Uploads

```bash
# Fast direct flash (<= 60 KiB ROM, zero SD writes, auto LZ4 + 256 B Delta skip):
python3 client-programs/Bootloader6/tools/bl6_push.py "$BL6_HOST" build/game.uze --wait

# Save a large (> 60 KiB) ROM or data file to SD root WITHOUT rebooting (uses CMD25 multi-block):
python3 "$CTL" --host "$BL6_HOST" push build/UNOS.UZE --sd UNOS.UZE --no-boot

# Save to SD root AND immediately boot it:
python3 "$CTL" --host "$BL6_HOST" push build/UNOS.UZE --sd UNOS.UZE
```

> [!NOTE]
> `POST /p` (without `?f=`) enforces the `61,440 B` (60 KiB) ATmega644 direct flash limit and rejects ROMs with extra SD data or `.DEP` tails. Always pass `--sd NAME.UZE` (in `bl6_ctl.py`) or `--save NAME.UZE` (in `bl6_push.py`) for ROMs larger than 60 KiB such as `UNOS.UZE` or `UN_TOOL.UZE`.

---

## 4. Live `TCP_WND` Tuning & Wire-Level Verification

With `custom-firmware/tools/tcp_wnd_overlay.py`, lwIP's per-socket receive window is adjustable at runtime **without disconnecting Wi-Fi** — either over LAN via `GET /buf` or from ATmega644 code via `COPROC_SYS_NET_BUF_CTL` (`op = 22`):

| Profile (`p`) | CLI Name | `TCP_WND` | Intended Use |
|---:|---|---:|---|
| `0` | `default` | `4,320 B` (`3 MSS`) | Balanced baseline; BL6 auto-lowers to `2,880 B` during TLS and legacy SD writes (or `4,320 B` with `BL6_FLAG_FAST_SD`). |
| `1` | `heap` | `2,880 B` (`2 MSS`) | Tightest lwIP RX footprint to maximize contiguous DRAM for `mbedTLS` or heavy Coprocessor workloads. |
| `2` | `fast` | `7,200 B` (`5 MSS`) | Highest streaming throughput when the consumer drains continuously (RAM/HTTP/UMX1). |
| `3` | `<bytes>` | `1,440..8,640 B` | Explicit window clamp (`1..6 MSS`), plus optional `--ota-ms 5000..60000` for `AT+USEROTA`. |

```bash
# Query active window, default window, Wi-Fi RX packet cap, OTA timeout, and heap:
python3 "$CTL" --host "$BL6_HOST" buf

# Switch profiles live:
python3 "$CTL" --host "$BL6_HOST" buf heap
python3 "$CTL" --host "$BL6_HOST" buf fast
python3 "$CTL" --host "$BL6_HOST" buf 2880 --ota-ms 25000
python3 "$CTL" --host "$BL6_HOST" buf default --ota-ms 20000
```

### Measuring the True Advertised Wire Window on Linux (`TCP_INFO`)
To verify that the ESP8266's lwIP stack actually advertised your new `TCP_WND` in its `SYN-ACK` (not just a JSON echo), read Linux's `struct tcp_info` `tcpi_snd_wnd` right after connecting:

```python
import socket, struct

def measure_wire_wnd(host: str, port: int = 6060) -> int:
    with socket.create_connection((host, port), timeout=5.0) as s:
        raw = s.getsockopt(socket.SOL_TCP, socket.TCP_INFO, 256)
        # Offset 228 on Linux x86_64/arm64 is u32 tcpi_snd_wnd (peer's advertised RCV window)
        synack_wnd = struct.unpack_from("I", raw, 228)[0]
        s.sendall(b"GET /s HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n")
        s.recv(4096)
        return synack_wnd
```

---

## 5. Hands-Free ESP8266 Wi-Fi Firmware OTA (`POST /fw`, Binary `FW_OTA`, & Legacy `AT+USEROTA`)

### Recommended: Direct `:6060` Push via `bl6_ctl.py fw-update` (~23 s, Zero AVR Flash Wear)
The fastest, cleanest way to deploy a new `esp-at.bin` to live hardware is directly over BL6 `:6060` using `POST /fw` — **no `AT+USEROTA`, no AVR trigger ROM, no separate HTTP server, and zero ATmega644 flash writes**:

```bash
python3 custom-firmware/tools/bl6_ctl.py --host "$BL6_HOST" fw-update /path/to/esp-at.bin --wait-reboot 35
```

How it stays 100% retransmit-free and hands-free:
1. `bl6_ctl.py` sends `POST /fw` with `Content-Length`, `C:<IEEE_CRC32>`, and **`Expect: 100-continue`**, waiting before transmitting any body bytes.
2. The ESP8266 sets `TCP_WND = 2880 B`, sends an `OP_END_FRAME` keepalive to the AVR, erases the inactive OTA partition (`esp_ota_begin`, ~10–11 s while **zero** body packets are in flight), and only then replies `HTTP/1.1 100 Continue`.
3. `bl6_ctl.py` streams `esp-at.bin` in Linux `TCP_INFO`-paced 1 KiB chunks (`~100 KiB/s`, ~9 s for a 904 KiB image) while the ESP8266 writes flash, verifies the IEEE CRC32 and `0xE9` image header, flips `otadata`, replies `200 OK {"ok":1,"bytes":...,"crc":"...","reboot":1}`, sends **`OP_RECONNECT (0x0F)`** to the AVR, and calls `esp_restart()`.
4. Bootloader 6 on the AVR immediately re-initializes to `9600` baud (`bl6_reenter`), sends a 2-frame `33.3 ms` `PD1` BREAK, probes `1B 'B' 'L' '6'` (6 s window), and pops straight back onto `:6060` running the new `fw` build in **~23 seconds end-to-end**.

### Binary Coprocessor OTA (`COPROC_CMD_FW_OTA` `0x57`) for AVR Apps & Shells
AVR programs (such as `UN_TOOL.UZE` or `UNOS`) can trigger ESP8266 firmware updates without dropping out of binary Coprocessor mode into text `AT+USEROTA`:
- **`COPROC_OTA_OP_BEGIN (0)` / `WRITE (1)` / `FINISH (2)` / `ABORT (3)`**: Stream an `esp-at.bin` image from SD card over binary UART framing with IEEE CRC32 verification and automatic post-reply reboot (set `COPROC_OTA_FLAG_NO_REBOOT` bit 0 to defer reboot).
- **`COPROC_OTA_OP_FETCH_URL (4)`**: Pass an HTTP/HTTPS URL string directly in the binary command payload (`10..239 B`). The ESP8266 runs the lean `un_user_ota_exec()` streamer under `un_user_ota_net_guard()`, replies `COPROC_RSP_FW_OTA` (`COPROC_OTA_ST_OK`), and reboots into the new slot cleanly.

### Legacy Fallback: Zero-Retransmit `AT+USEROTA` HTTP Server
When bootstrapping an older ESP8266 build that predates `POST /fw` (or testing stock `AT+USEROTA` in legacy `UN_TOOL.UZE` releases):

#### Why a Naive HTTP Server Stalls or Aborts
1. Inside `esp_https_ota()` / `un_user_ota_exec()`, the ESP8266 reads the HTTP response headers, **then calls `esp_ota_begin()`**, which erases the full `917 KiB` OTA flash partition for **~8–12 seconds** *before* reading the body.
2. Meanwhile, the ESP8266 has only **`4..6` Wi-Fi RX packet buffers** (`CONFIG_ESP8266_WIFI_RX_PKT_NUM`) and a **`4,320 B` `TCP_WND`**.
3. An unpaced HTTP server (such as `python3 -m http.server`) blasts full 16 KiB TCP bursts during flash erase, overflowing the Wi-Fi RX ring and driving Linux's TCP retransmission timeout (RTO) into multi-second exponential backoff — often exceeding the read timeout and aborting in `CLOSE-WAIT`.

#### The `TCP_INFO`-Paced HTTP Server Technique (`~21 s`, 0 Retransmits)
A tiny Linux Python HTTP server eliminates retransmits completely by pacing writes against kernel `TCP_INFO`:

1. Set `TCP_NODELAY = 1` on the accepted socket and send standard `HTTP/1.1 200 OK` headers with exact `Content-Length` and `Connection: close`.
2. **Prime `2,048 B`** immediately after the headers (fits comfortably inside lwIP's `2,880`/`4,320 B` receive window so the first `esp_http_client_read()` returns immediately once flash erase finishes).
3. **Pause `7.0 s`** while `esp_ota_begin()` erases the OTA slot so Linux never triggers RTO backoff.
4. Stream **`1,024 B` chunks** (`~10 ms` pace), polling `getsockopt(IPPROTO_TCP, TCP_INFO, 104)` (`unacked` at byte offset `24`, `retrans` at `36`, `rto` at `8`) and waiting whenever `unacked >= 2` so the ESP8266's Wi-Fi RX ring never overflows.
5. Wait until `unacked == 0` before closing the socket.

```python
# Minimal Linux TCP_INFO pacing loop inside BaseHTTPRequestHandler.do_GET():
import socket, struct, time

def tcp_unacked(sock):
    raw = sock.getsockopt(socket.IPPROTO_TCP, socket.TCP_INFO, 104)
    return struct.unpack_from("<I", raw, 24)[0]  # tcpi_unacked

self.connection.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
# ... send 200 OK + Content-Length + Connection: close headers ...
with open(fpath, "rb") as f:
    self.wfile.write(f.read(2048)); self.wfile.flush()  # Prime inside 4320 B TCP_WND
    time.sleep(7.0)                                     # Wait out ~8-12 s flash erase
    while (chunk := f.read(1024)):
        t_wait = time.monotonic()
        while tcp_unacked(self.connection) >= 2 and (time.monotonic() - t_wait) < 10.0:
            time.sleep(0.005)
        self.wfile.write(chunk); self.wfile.flush()
        time.sleep(0.010)
    t_end = time.monotonic()
    while tcp_unacked(self.connection) > 0 and (time.monotonic() - t_end) < 5.0:
        time.sleep(0.020)
```

> [!IMPORTANT]
> **Keep the OTA server alive for at least `25 seconds` after logging `COMPLETE`**, and give any AVR OTA trigger ROM a **`65 s`** post-command countdown before soft-resetting. After receiving the final byte, the ESP8266 still validates the image checksum, swaps the `otadata` boot partition, reboots into the new slot, and rejoins Wi-Fi. Cutting power or killing the sequence early can interrupt verification. Confirm the new firmware with `bl6_ctl.py wait-ready` and verify `fw` matches your new `UN_BUILD_ID`.

---

## 6. Hands-Free ATmega644 Bootloader Updates (SPI RAM `BJMB`)

On any Uzebox equipped with **128 KiB SPI RAM**, you can update Bootloader 6 itself (`0xF000–0xFFFF`, `4,096 B`) over Wi-Fi without touching an AVRISP mkII:

```bash
# Option A: Stage thin-fit.hex into SPI RAM BJMB @ 0x1A000 and push BootJacker over LAN:
python3 custom-firmware/tools/bl6_ctl.py --host "$BL6_HOST" bl-update \
    client-programs/Bootloader6/default/thin-fit.hex \
    --bootjacker path/to/BJTOV5.UZE

# Option B: Stage thin-fit.hex and auto-boot BJTOV5.UZE already stored on the SD card:
python3 custom-firmware/tools/bl6_ctl.py --host "$BL6_HOST" bl-update \
    client-programs/Bootloader6/default/thin-fit.hex --boot-sd
```

What happens automatically:
1. `bl6_ctl.py` extracts the exact 4,096-byte `0xF000..0xFFFF` image from `.hex` or raw `.bin`, verifies the BootLib signature `0xB007 0x10AD`, and `POST`s it to `/bl` with its CRC32 (`C:` header).
2. BL6 writes the `4,128 B` `BJMB` v1 mailbox (magic, CRC32, and 4 KiB image) into SPI RAM at **`0x1A000`**.
3. BootJacker (`BJTOV5.UZE`) detects `BJMB`, verifies the CRC32, flashes `0xF000–0xFFFF`, writes `BJOK` (or `BJER`) back into the mailbox, and reboots straight into the new Bootloader 6.
4. `bl6_ctl.py` polls `GET /s` until BL6 comes back online and exits `0` when `"bj": 1` (`"msg": "BL6 AVR UPDATED OK!"`).

---

## 7. Automated Live-Hardware Regression Testing

Because `/s`, `/scr`, `/log`, `/in`, `/buf`, and `/sd` are plain HTTP endpoints, you can run full end-to-end regressions on physical silicon from a single Python script:

1. **Wait for settled idle heap**: Poll `GET /s` until `h >= 20000` and `l >= 17000`, and confirm `ovf == ferr == drp == bf == 0`.
2. **Exercise `[ONLINE]` HTTPS catalog sync**: Inject `press RIGHT`, then poll `GET /s` every `1 s` — catching expected connection-refused errors while `:6060` is reclaimed for TLS — until `net > 0` and `cat == 0`. Verify `wnd` returned to `4320` and `ovf == 0`.
3. **Exercise `X:SAVE` and `[ONLINE]` local-vs-CRC boot**: Navigate with `press DOWN`, inspect the live screen with `txt` or `shot`, trigger `press X` (save to SD) or `press A` (local SD boot when `OK`, or update when `UPD`), and check `msg` and `log`.
4. **Verify all `TCP_WND` profiles on the wire**: Cycle `buf heap`, `buf fast`, `buf 1440`, `buf 8640`, and `buf default`, asserting `measure_wire_wnd()` matches every profile.
5. **Random-phase SD write stress test**: Run multiple `push <rom> --sd TEST.UZE --no-boot` passes separated by small prime/millisecond delays (`4 ms`, `8 ms`, `12 ms`) so requests intentionally land across different NTSC active-video vs. VBlank phases, then assert `ovf == ferr == drp == bf == 0` at the end.

### Quick Symptom → Diagnosis Cheat Sheet

| Symptom | What to Check (`GET /s` / `GET /log`) | Root Cause & Fix |
|---|---|---|
| `Connection refused` on `:6060` | Is Uzebox in BL6 menu? Is `LAN Push: ON`? | Port `6060` closes while a game/UNOS runs and temporarily during `[ONLINE]` TLS sync (`cat != 0`). Wait 10–15 s if syncing, or reset Uzebox into BL6. |
| `ovf > 0`, `ferr > 0`, or `drp > 0` | `GET /s` UART counters + `af` flags | AVR/ESP link pacing violation or missing `BL6_FLAG_PA7_FLOW`. Verify `af` has bit 4 (`0x10`) set and check `un_boot6_io_tx()` VBlank pacing / `BL6_VFLAG_BLANK_PROG` latch timing. |
| `API -2` / `TLS E=7F00` / `DL PIN` | `h` and `l` (largest contiguous block) | ESP8266 heap fragmentation (`l < 16,000 B`). Check for leaked sockets or background transparent link; test with `buf heap` (`2880 B`) and check `GET /log`. |
| `POST /p` returns `400 Bad Request` | Response JSON `{"ok":0,"e":"..."}` | ROM exceeds `60 KiB` or has a `.DEP`/SD tail (use `--sd NAME.UZE` / `--save NAME.UZE`), invalid 8.3 filename, or CRC32 mismatch. |
| BL6 menu freezes or misses Reset after high-baud app | `ndg` in `GET /s`, `bf` counter, and AVR BL6 version | Ensure both ESP8266 and AVR BL6 (`thin-fit.hex`) have the self-healing updates: ESP sends `250 ms` `OP_END_FRAME` nudges (`ndg`) + wakes `un_worker` from ISR on `UART_BRK_DET`; AVR sends a `33.3 ms` 2-frame BREAK, probes `6.0 s`, and runs a `17–21 s` `bl6_uart_rx` dead-link watchdog. |
| App boots from `[ONLINE]` with blinking LED / missing SPI RAM | Compare `.UZE` header CRC32 (`@0x14E`) vs `/api/roms` `rom_crc` and test in `CUzeBoxEX` | Check for ATmega644 `SPSR.WCOL` 16-gap SPI tail collisions (e.g., AVR code linked with `-Wl,--relax` without `-DSPIRAM_RELAX_GUARD=1`) or stale published ROM builds. |

---

## 8. Pre-Flight in `CUzeBoxEX` & Hardware Safety Guardrails

### Catch Timing Bugs Before Flashing Silicon (`CUzeBoxEX`)
Before deploying new firmware or AVR builds over LAN, run them in **CUzeBoxEX** (which embeds the same portable `un_boot6_host.c` core, the real 4 KiB `Bootloader6.hex`, a matching `:6060` LAN push adapter, and cycle-accurate hardware diagnostics):
- **Cycle-accurate SPI `WCOL`**: Catches 1-cycle-too-fast back-to-back SPI writes (like `-Wl,--relax` `spiram_address` tail collisions that return 0 SPI RAM banks on real ATmega644 silicon).
- **Hardware strictness warnings**: Flags dual SPI chip-select conflicts, AVR code driving ESP8266 `PA7` or `PD3` HIGH, SNES mouse shift-register timing faults (Hyperkin ghost clicks), and ESP8266 resource leaks.
- **Headless API**: Script automated frame-step, screenshot, input, and SD tests in CI before running `bl6_ctl.py` on live hardware.

### Non-Negotiable Hardware Safety Rules
- **Never modify ATmega644 fuses**: Standard Uzebox fuses (`E:FF H:D2 L:D7`) protect the 4 KiB boot section (`0xF000–0xFFFF`).
- **Always physically remove the SD card before using an AVRISP mkII**: Holding `RESET` LOW tri-states `PD6` (`SD_CS`), which can float LOW through the `3.3k` divider and contend with ISP on the shared SPI bus. Prefer `:6060` LAN Push and `bl-update` (`BJMB`) over ISP.
- **Never drive `PA7` (ESP GPIO0) or `PD3` (ESP RST) HIGH from AVR**: Always drive them open-drain (output LOW or tri-state input, never 5 V output HIGH into 3.3 V ESP8266 pins).
- **Respect Flash Size Caps**: Keep 1 MiB dual-slot ESP8266 `esp-at.bin < 917,504 B` (`0xE0000`, 896 KiB slot) and ATmega644 BL6 `thin-fit.hex <= 4,096 B`.
