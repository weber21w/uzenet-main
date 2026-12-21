# UzenetTube

Live-streaming YouTube and video client for the 8-bit **Uzebox** (`ATmega644 @ 28.636363 MHz`, `128 KiB` `23LC1024` SPI RAM, and ESP8266 UzeNet v4 firmware with `AT+UNMUX` + `AT+COPROC=1`).

## Features
- **160×88 4×4 Color Cell Compression (CCC) @ 30 fps** (`40×22` blocks, 8.000 cycles/px AVR assembly scanline kernel with `TCNT1L` interrupt-jitter compensation and zero-flicker SPI RAM row-prefetch pipelining).
- **15,734.26 Hz 4-bit IMA-ADPCM Audio** (1 sample per NTSC scanline into `OCR2A` PWM, 1,024-byte SRAM ring buffer, 16-bit saturating AVR decoder).
- **124 KiB SPI RAM Stream Ring + 4 KiB CCC Framebuffer** (`0x00000..0x1EFFF` ring buffer, `0x1F000..0x1FDBF` active framebuffer — `2,656 B` internal SRAM, `16,114 B` Flash).
- **Zero-JSON Binary Control & A/V Protocol over UMX1** (`Stream 0`: `PING`, `SEARCH`, `THUMB`, `PLAY`, `SEEK`, `STOP` + credit/pull opcodes; `Stream 1`: `.uzv` AvTick stream in `<=248 B` `0xA6` short coprocessor frames at `1.79 Mbps` UART).
- **On-TV 40×11 Browser**: starter playlist, on-screen QWERTY YouTube search (`Y`), instant `160×88` JPEG thumbnail preview (`X`), playback (`A`), pause (`START`), `±15 s` seek (`L`/`R`), OSD buffer bar toggle (`Y`), and exit to menu (`SELECT`).

## Controls (SNES Joypad / Web Emulator Keyboard)

| SNES Pad | Web Emulator Key | Menu / Browser | Video Playback |
| --- | --- | --- | --- |
| D-Pad | Arrow Keys | Move selection / keyboard cursor | — |
| **A** | **S** | Play selected video / type key | — |
| **B** | **A** | Close thumbnail / backspace / cancel | — |
| **X** | **W** | Fetch `160×88` thumbnail preview | — |
| **Y** | **Q** | Open QWERTY YouTube search | Toggle bottom buffer OSD bar |
| **START** | **Enter** | Submit search | Pause / Resume |
| **L / R** | **Left / Right Shift** | — | Seek `-15 s` / `+15 s` |
| **SELECT** | **Tab** | — | Stop and return to menu |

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
Requires `gcc`, `python3`, `numpy`, `ffmpeg`, and `yt-dlp` (plus `websockets` if using `--ws-port`).

```bash
# Build fast C99 CCC + ADPCM encoder shared library
make

# Start local UMX1 UDP server (for CUzeBoxEX or ESP8266 hardware)
python3 umx_server.py --host 127.0.0.1 --port 8444 --demo-dir out --allow-local-paths

# Optional: enable WebSocket bridge (:8445) and yt-dlp cookies file
python3 umx_server.py --host 0.0.0.0 --port 8444 --ws-port 8445 \
    --demo-dir /var/lib/uzenet-tube/demos --cookies /etc/uzenet/tube-cookies.txt
```

## Directory Layout
- `avr/` — ATmega644 C + AVR assembly firmware (`video_ccc.S`, `coproc_uzenet.c`, `stream_decoder.c`, `adpcm_avr.c`, `ui_menu.c`, `main.c`)
- `csrc/` — Fast C99 4×4 CCC + IMA-ADPCM encoder (`uzenettube_core.c`)
- `uzenettube/` — Python streaming pipeline, UMX1 codec, protocol packer, and companion web remote
- `umx_server.py` — Multi-session UMX1 UDP + WebSocket streaming server
- `tls_server.py` — Legacy direct TLS 1.2 server & YouTube search helper
- `docs/` — Protocol and firmware notes
