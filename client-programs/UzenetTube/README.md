# UzenetTube

Live-streaming YouTube and video client for the 8-bit **Uzebox** (`ATmega644 @ 28.636363 MHz`, `128 KiB` `23LC1024` SPI RAM, and ESP8266 UzeNet v4 firmware with `AT+UNMUX` + `AT+COPROC=1`).

## Features
- **Scene-Cut Adaptive Dual-Mode Native 1:1 Video @ 30 fps** (exact same `1,344`-cycle / `46.93 µs` active scanline width — zero aspect jump on mode switch!):
  - **Mode 0 (Color `4×4` CCC):** **`192×144`** (`48×36 = 1,728` blocks = `27,648` pixels @ `7.000 cyc/px`, `192 B/row`, `48 B/line` SPI prefetch, `6,912 B` FB) for rich multi-color live-action scenes.
  - **Mode 1 (Hi-Res `8×4` CCC):** **`224×144`** (`28×36 = 1,008` blocks = `32,256` pixels @ `6.000 cyc/px`, `168 B/row`, `42 B/line` SPI prefetch, `6,048 B` FB) automatically selected on keyframes/scene cuts for crisp text, title cards, menus, and sharp edges (`FLAG_MODE_HIRES = 0x20`).
- **Naked-Assembly `TIMER1_COMPA_vect` + 4-Cycle Branch-Equalized AVR Pixel Primitive:** Exact-phase 262-line NTSC sync with `0` active scanline overruns, exact `0-px` edge spread (`54..1397`, `1,344` cyc), plain `fg`/`bg`/MSB-first patterns (no XOR, no nibble reversal), and dual blank-line UART RX catch (`<= 135`-cycle max blind window at `3.58 Mbaud`).
- **Perceptual Server-Side Encoder (`libuzenettube.so`):** Joint RGB332 `±1` endpoint coordinate refinement (`+1.5–2.5 dB` PSNR), `ffmpeg` `unsharp` + subtle contrast/saturation pre-filter, phase-aligned CRT dual-mode scoring, and motion-adaptive half-rate (`VTYPE_SKIP`) on extreme low-bucket pans (~`828 fps` C99 single-core throughput).
- **Self-Healing 15,734.26 Hz 4-bit IMA-ADPCM Audio:** 1 sample per NTSC scanline into `OCR2A` PWM, 1,024-byte SRAM ring buffer with self-healing phase guard (`0` rail hits, `0` discontinuity clicks across live Mode 0 ↔ Mode 1 switches).
- **120 KiB SPI RAM Stream Ring + 8 KiB CCC Framebuffer Region** (`0x00000..0x1DFFF` ring buffer, `0x1E000..0x1FAFF` `<= 6,912 B` active framebuffer — `27,666 B` Flash `42.2%`, `3,008 B` internal SRAM `73.4%`).
- **3.58 Mbaud Turbo UART + Escalating Rebuffer & Adaptive Bitrate:** Negotiates `3,579,545` baud (`UBRR0=0, U2X0=1`, `80` cycles/byte) with VBLANK-guarded control UCP framing and streams **`24 KB/s`**, falling back to `1.79 Mbaud` (`14 KB/s`) if a noisy physical link fails the probe. On repeated underruns, escalates SPI RAM rebuffer target (`56 -> 80 -> 96 -> 108 KiB`) and steps down bitrate live (`24 -> 18 -> 14 -> 11 KB/s`) over Stream 0 (`0x22`).
- **Simultaneous SNES Joypad, SNES Mouse & Uzebus PS/2 Keyboard Support** (auto-detected on Port 1 and Port 2 in VBLANK with zero active-scanline overhead).
- **Zero-JSON Binary Control & A/V Protocol over UMX1** (`Stream 0`: `PING`, `SEARCH`, `THUMB`, `PLAY`, `SEEK`, `STOP` + credit/pull/rate opcodes; `Stream 1`: `.uzv` AvTick stream in `<= 248 B` `0xA6` short coprocessor frames).
- **On-TV 48×18 Browser**: starter playlist, direct-typing or QWERTY YouTube search, instant `192×144` JPEG thumbnail preview, pause, `±15 s` seek, and toggleable OSD buffer bar.

## Controls

### SNES Joypad (and Web Emulator Keyboard Mapping)

| SNES Pad | Web Emulator Key | Menu / Browser | Search Screen | Video Playback |
| --- | --- | --- | --- | --- |
| D-Pad | Arrow Keys | Move selection | Move QWERTY cursor | — |
| **A** | **S** | Play selected video | Type selected key | — |
| **B** | **A** | Close thumbnail | Backspace | — |
| **X** | **W** | Fetch `192×144` thumbnail | — | — |
| **Y** | **Q** | Open YouTube search | — | Toggle bottom OSD bar |
| **START** | **Enter** | Play selected video | Submit search | Pause / Resume |
| **L / R** | **Left / Right Shift** | — | — | Seek `-15 s` / `+15 s` |
| **SELECT** | **Tab** | — | Cancel search | Stop & return to menu |

### SNES Mouse (Port 1 or Port 2, auto-detected)
- **Menu / Browser:** Move cursor to highlight any video row; **Left Click** plays (or clicks `Q:` header / footer buttons); **Right Click** previews a `192×144` thumbnail.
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
YouTube often gates video playback from cloud/datacenter IPs with `"Sign in to confirm you're not a bot"`. Built-in demo reels (`/var/lib/uzenet-tube/demos/`), live YouTube search, and `192×144` thumbnails work without cookies; to activate live YouTube playback:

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
make -C avr clean all EXTRA_CFLAGS='-DUZENETTUBE_UMX_HOST=\"127.0.0.1\"'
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
