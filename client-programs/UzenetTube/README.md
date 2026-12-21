# UzenetTube

Live-streaming YouTube and video client for the 8-bit **Uzebox** (`ATmega644 @ 28.636363 MHz`, `128 KiB` `23LC1024` SPI RAM, and ESP8266 UzeNet v4 firmware with `AT+UNMUX` + `AT+COPROC=1`).

## Features
- **160×144 Native 1:1 4×4 Color Cell Compression (CCC) @ 30 fps** (`40×36 = 1,440` blocks = `23,040` pixels, **+64% more pixels** than `160×88` with zero vertical line-doubling; unrolled `8.000` cycles/px AVR assembly scanline kernel with `TCNT1L` jitter compensation and simultaneous `40 B/line` SPI RAM prefetch using pre-XORed `diff` and `lsr`-ordered odd subrows).
- **15,734.26 Hz 4-bit IMA-ADPCM Audio** (1 sample per NTSC scanline into `OCR2A` PWM, 1,024-byte SRAM ring buffer, 16-bit saturating AVR decoder).
- **120 KiB SPI RAM Stream Ring + 8 KiB CCC Framebuffer Region** (`0x00000..0x1DFFF` ring buffer, `0x1E000..0x1F67F` `5,760 B` active framebuffer — `23,008 B` Flash `35.1%`, `2,773 B` internal SRAM `67.7%`).
- **3.58 Mbaud Turbo UART + Escalating Rebuffer & Adaptive Bitrate:** Negotiates `3,579,545` baud (`UBRR0=0, U2X0=1`, `80` cycles/byte) with a blank-line HSYNC midpoint UART RX catch to prevent `DOR0` overruns and streams **`24 KB/s`** (~`16.0 KB/s` video across 70 VBLANK lines), automatically falling back to `1.79 Mbaud` (`14 KB/s`) if a noisy physical link fails the probe. On repeated underruns, escalates the SPI RAM rebuffer target (`56 KiB` initial -> `80 KiB` -> `96 KiB` -> `108 KiB`) and steps down bitrate live (`24 -> 18 -> 14 -> 11 KB/s`) over Stream 0 (`0x22`) with zero `ffmpeg` restart.
- **Simultaneous SNES Joypad, SNES Mouse & Uzebus PS/2 Keyboard Support** (auto-detected on Port 1 and Port 2 in VBLANK with zero active-scanline overhead — verified `0` active scanline overruns and exact `0-px` edge spread at 60.054 Hz).
- **Zero-JSON Binary Control & A/V Protocol over UMX1** (`Stream 0`: `PING`, `SEARCH`, `THUMB`, `PLAY`, `SEEK`, `STOP` + credit/pull/rate opcodes; `Stream 1`: `.uzv` AvTick stream in `<=248 B` `0xA6` short coprocessor frames at `3.58 Mbaud` / `1.79 Mbaud` UART).
- **On-TV 40×18 Browser**: starter playlist, direct-typing or QWERTY YouTube search, instant `160×144` JPEG thumbnail preview, pause, `±15 s` seek, and toggleable OSD buffer bar.

## Controls

### SNES Joypad (and Web Emulator Keyboard Mapping)

| SNES Pad | Web Emulator Key | Menu / Browser | Search Screen | Video Playback |
| --- | --- | --- | --- | --- |
| D-Pad | Arrow Keys | Move selection | Move QWERTY cursor | — |
| **A** | **S** | Play selected video | Type selected key | — |
| **B** | **A** | Close thumbnail | Backspace | — |
| **X** | **W** | Fetch `160×88` thumbnail | — | — |
| **Y** | **Q** | Open YouTube search | — | Toggle bottom OSD bar |
| **START** | **Enter** | Play selected video | Submit search | Pause / Resume |
| **L / R** | **Left / Right Shift** | — | — | Seek `-15 s` / `+15 s` |
| **SELECT** | **Tab** | — | Cancel search | Stop & return to menu |

### SNES Mouse (Port 1 or Port 2, auto-detected)
- **Menu / Browser:** Move cursor to highlight any video row; **Left Click** plays (or clicks `Q:` header / footer buttons); **Right Click** previews a `160×88` thumbnail.
- **Search Screen:** Hover and **Left Click** any QWERTY key, `BS`, `GO`, or footer button; **Right Click** backspaces (or cancels when empty).
- **Thumbnail Preview:** **Left Click** plays; **Right Click** returns to menu.
- **Video Playback:** **Left Click** toggles Pause/Resume; **Right Click** stops & returns to menu.

### Uzebox PS/2 Keyboard (Uzebus adapter, Port 1 or Port 2)
- **Menu / Browser:** `Up`/`Down` move selection, `Enter` plays, `X`/`T` fetches thumbnail, `/`/`Y`/`F`/`Tab` opens search.
- **Search Screen:** Type directly (`A-Z`, `0-9`, `Space`, `-`), `Backspace` deletes, `Enter` submits search, `Esc` cancels.
- **Video Playback:** `Space`/`Enter` pauses/resumes, `Left`/`Right` seeks `-15 s`/`+15 s`, `O`/`Y` toggles OSD bar, `Esc`/`Q`/`Tab` stops.

## Server Installation & YouTube Cookies Setup

To install the `uzenet-tube.service` sidecar (UMX1 UDP `:8444` + WebSocket `/tube/ws` for the web emulator) on Ubuntu/Debian:

```bash
chmod +x install-uzenet-tube.sh
sudo ./install-uzenet-tube.sh
```

Or install with a YouTube cookies file in one step:

```bash
sudo ./install-uzenet-tube.sh --cookies-file /path/to/cookies.txt
```

### Enabling Live YouTube Playback on Cloud / Datacenter Servers
YouTube often gates video playback from cloud/datacenter IPs with `"Sign in to confirm you're not a bot"`. Built-in demo reels (`/var/lib/uzenet-tube/demos/`), live YouTube search, and `160×88` thumbnails work without cookies; to activate live YouTube playback:

1. Open a fresh **Private / Incognito browser window**, sign in to YouTube (ideally a dedicated account), export `youtube.com` cookies in **Netscape `cookies.txt`** format (e.g. via *"Get cookies.txt LOCALLY"*), then **immediately close that Private window** without browsing YouTube in it so YouTube does not rotate the session cookies.
2. Copy `cookies.txt` to your server and install it with restricted permissions readable by the `uzenet` service user:
   ```bash
   sudo install -o root -g uzenet -m 0640 cookies.txt /etc/uzenet/tube-cookies.txt
   ```
3. **No service restart is required** — `umx_server.py` checks `/etc/uzenet/tube-cookies.txt` dynamically on every play request.
4. Verify on the server:
   ```bash
   sudo -u uzenet /usr/local/bin/yt-dlp --cookies /etc/uzenet/tube-cookies.txt --simulate --get-title "https://www.youtube.com/watch?v=Te6MFoJr91E"
   ```

## Building from Source

### 1. AVR Firmware (`UZETUBE.UZE`)
Requires `avr-gcc`, `avr-objcopy`, `avr-size`, and `python3`.

```bash
# Default build (connects to uzenet.us:8444)
make -C avr

# Localhost development build (connects to 127.0.0.1:8444)
make -C avr clean all CFLAGS+='-DUZENETTUBE_UMX_HOST=\"127.0.0.1\"'
```

### 2. Server-Side Helper (`umx_server.py` + C99 encoder `libuzenettube.so`)
```bash
make
python3 umx_server.py --host 127.0.0.1 --port 8444 --demo-dir out --allow-local-paths
```

## Directory Layout
- `avr/` — ATmega644 C + AVR assembly firmware (`video_ccc.S`, `snes_pad.c`, `coproc_uzenet.c`, `stream_decoder.c`, `adpcm_avr.c`, `ui_menu.c`, `main.c`)
- `csrc/` — Fast C99 4×4 CCC + IMA-ADPCM encoder (`uzenettube_core.c`)
- `uzenettube/` — Python streaming pipeline, UMX1 codec, protocol packer, and companion web remote
- `umx_server.py` — Multi-session UMX1 UDP + WebSocket streaming server
- `install-uzenet-tube.sh` — Ubuntu systemd + Caddy + YouTube cookies installer
- `tls_server.py` — Legacy direct TLS 1.2 server & YouTube search helper
- `docs/` — Protocol and firmware notes
