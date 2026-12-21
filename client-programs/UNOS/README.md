# UzenetOS (UNOS) — Workstation 2.0

A SymbOS-inspired **288×216** graphical desktop operating system for the 8-bit **Uzebox** (ATmega644 + 128 KiB SPI RAM + SD/Bootloader 5/6), accelerated by the **UzeNet ESP8266 Coprocessor** over a `1,789,772 bps` UART link.

Try it live in the browser at **https://uzenet.us/try/** or download `UNOS.UZE` from **https://uzenet.us/roms.html**.

## Architecture

- **Display (`288×216` @ 5 clocks/pixel, 2bpp)**: Custom packed SPI-RAM scanline mode (`videoModeUzeOS/`) with an Enterprise-128 style **4+4 split palette** (separate 4-color workspace and 4-color taskbar palettes), 8 built-in themes (incl. *EP128 SymbOS*, *SymbOS Amber*, *Amber CRT*) plus a live **Custom 4+4 RGB332 Theme Editor**, and 5 tiled 8×8 dithered wallpapers (`COPROC_FB_OP_ROTOZOOM`).
- **ESP8266 Coprocessor Compositor (`1.79 Mbps`)**: Offloads the 15.5 KiB packed 2bpp framebuffer, clipping, bevels, lines, circles, sprites, 5×7 font & 16×16 desktop icon glyph runs, `DIRTY_RLE` dirty-rectangle streaming, 4 MiB persistent flash storage, 16-bit Q16.16 VM, and Z80 CPU engines (`AT+COPROC=1,1789772,20480`).
- **Dual Storage — SD FAT + Resizable `UNOSFS` Container (`U:/`)**:
  - Browse normal SD FAT16/FAT32 files and subdirectories (`..`, `[DIR]`, `.UZE`, `.TXT`, `.UAP`, `.BMP`) and launch native `.UZE` ROMs via Bootloader 5/6 (sends `AT+UNRETURN="UNOS.UZE"` for Bootloader 6 return-to-UNOS, with flash-rewrite confirmation & `"Dont remind again"` preference).
  - Mounts a single-file **UNOSFS v1 container filesystem (`U:/`)** (4 KiB blocks, up to 48 files / 3,840 KiB) backed by `SD:/UNOSFS.IMG` (via CMD17/CMD24) or automatically by the ESP8266 4 MiB Flash store — resizable live from inside UNOS via `fs resize <KB>`.
- **Multi-Stream UMX1 Hub (`COPROC_CMD_UMX_IO`)**:
  - **Stream 1 (Audio)**: 7 live UzeNet Radio stations (3 built-in 3-voice synth stations + 4 live SomaFM internet radio streams via `ffmpeg`) streamed as 7.87 kHz 2-bit / 15.73 kHz 1-bit ADPCM into a 16 KiB SPI-RAM PCM ring buffer.
  - **Stream 2 (Chat + NTP)**: Multi-user live lobby chat and automatic real-time NTP clock sync on the taskbar.
  - **Stream 3 (Web, Images, Package Repo & Tiny-C Compiler)**: Sliding-window flow-controlled Retro Web/Gopher browser, 96×56 2bpp Floyd-Steinberg dithered Net Image streamer, `pkg list` / `pkg install <name>` repository, and `vcc` Tiny-C → Coprocessor 16-bit VM compiler.
- **Persistent State (ESP 4 MiB Flash)**: Saves and restores Theme, Custom 4+4 RGB332 palette, Wallpaper, Window positions, Text Editor docs, Paint canvas, and `U:/` UNOSFS files across reboots.
- **Input & Clipboard**: Simultaneous SNES Mouse (Port 1/2), Uzebus PS/2 Keyboard (Port 2), and SNES Joypad support, plus a 256-byte System Clipboard (`Ctrl+C`/`Ctrl+V` and toolbar buttons across Edit, Calc, and Cmd).

## Built-in Applications (14 Apps)

1. **Files** — SD/FAT subdirectory browser + `U:/` UNOSFS drive switcher + `.UZE` / `.UAP` / `.TXT` / `.BMP` launcher
2. **Text Editor** — 512 B scrollable SPI-RAM editor with PS/2 & on-screen keyboard, Copy/Paste, Flash save
3. **UNOS Paint** — Pixel-accurate `96×56` 2bpp canvas (freehand pen, box, circle, real scanline flood-fill, undo, Flash save)
4. **Minesweeper** — 8×6 board with flood-fill reveal and right-click flagging
5. **Calculator** — 4-function desktop calculator with Copy/Paste
6. **Control Panel** — 8 themes + Custom 4+4 RGB332 palette editor, 5 wallpapers, BL6 `AT+UNRETURN` toggle, Flash Save
7. **Command Prompt** — Full shell: `dir`, `u:`, `sd:`, `fs`, `fs resize <KB>`, `fs format`, `rm`, `cat`, `run`, `vmasm <src> <out>` (100% offline on-device 2-pass VM assembler), `vcc <src> <out>` (Tiny-C VM compiler), `pkg list`, `pkg install <name>`, `play`, `radio`, `rate`, `theme`, `wall`, `save`, `clip`, `mem`, `cls`, `help`
8. **Music / Radio** — 3-voice chiptune synth + 7 live UzeNet Radio / SomaFM stations
9. **System Monitor** — Live AVR free SRAM bar, Radio ring fill, UNOSFS size, UMX1 status, underrun counter, frame count
10. **Snake** — Classic Snake mini-game with score & best tracking
11. **Image Viewer** — 96×56 2bpp viewer (Saturn, Synth Horizon, Paint snapshot, SD 24-bit `.BMP`, live UzeNet dithered Net Image)
12. **Z80 / .UAPP** — Interactive ESP8266 Z80 machine-code console (`fib N`, `mul A B`, live PC/CYC), VM Bounce 4-ball physics, Q16.16 VM Mandelbrot fractal, and generic `.UAP` loader/runner
13. **Chat** — Live multi-user UzeNet Lobby Chat + real-time NTP clock sync
14. **Web** — Retro Web & Gopher browser (`Home`, `News` HN RSS, `Wx` weather, `Goph` Floodgap Gopher, arbitrary URLs)

## Building

```bash
make -C default clean && make -C default
make -C default check
```

Produces Bootloader 5/6-safe `default/UNOS.UZE` (`61,382 B` program / `61,894 B` total, `3,408 B` AVR SRAM, 0 warnings). Copy `UNOS.UZE` to your SD card root (requires 128 KiB SPI RAM and UzeNet ESP8266 firmware with `AT+COPROC=1` and `AT+UNMUX`).

## Multi-Stream UzeNet Hub Server

```bash
# Native CUzeBoxEX / ESP8266 UMX1 UDP hub (default 127.0.0.1:19991):
python3 tools/unos_radio_server.py

# Browser WebSocket bridge (used on https://uzenet.us/try/):
python3 tools/unos_radio_server.py --port 0 --ws-host 127.0.0.1 --ws-port 8446
```

*Verification status: Verified end-to-end in native `CUzeBoxEX` and Emscripten/Chromium WebAssembly (0 SPI faults, 0 audio underruns, 0 coprocessor errors). Physical ATmega644 + ESP8266 hardware remains untested.*
