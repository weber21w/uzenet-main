# UzenetOS (UNOS)

A SymbOS-inspired **288×216** graphical desktop operating system for the 8-bit **Uzebox** (ATmega644 + 128 KiB SPI RAM + SD/Bootloader 5), accelerated by the **UzeNet ESP8266 Coprocessor** over a `1,789,772 bps` UART link.

## Architecture

- **Display (`288×216` @ 5 clocks/pixel, 2bpp)**: Custom packed SPI-RAM scanline mode (`videoModeUzeOS/`) with an Enterprise-128 style **4+4 split palette** (separate 4-color workspace and 4-color taskbar palettes, 8 switchable themes including *EP128 SymbOS*, *SymbOS Amber*, and *Amber CRT*).
- **ESP8266 Coprocessor Compositor (`1.79 Mbps`)**: Offloads the 15.5 KiB packed 2bpp framebuffer, clipping, bevels, lines, circles, 5×7 font & 16×16 desktop icon glyph runs, and `DIRTY_RLE` dirty-rectangle streaming to the ESP8266 (`AT+COPROC=1,1789772,20480`).
- **Storage & Bootloader 5**: Reads the real SD/FAT root directory on boot (`bootlib_min.s`) and stores documents, Paint strokes, Command Prompt scrollback, and a 16 KiB live Radio PCM ring buffer in SPI RAM Bank 1. Launches native `.UZE` ROMs via Bootloader 5 with a `"This will rewrite flash"` confirmation dialog and EEPROM `"Dont remind again"` preference.
- **Input**: Auto-detected SNES Mouse (Port 1/2), Uzebus PS/2 Keyboard (Port 2), and simultaneous SNES Joypad fallback.
- **Audio**: VSYNC-scheduled 15,734 Hz double-buffered PCM (`2 × 262 B`) driving either a 3-voice chiptune synthesizer or live **UzeNet Radio** streaming over `COPROC_CMD_UMX_IO` (`7.87 kHz` 2-bit ADPCM with 2× linear interpolation or `15.73 kHz` 1-bit ADPCM).

## Built-in Applications

1. **Files** — Real SD/FAT root browser + Bootloader 5 `.UZE` ROM launcher
2. **Text Editor** — SPI RAM Bank 1 document editor with PS/2 and on-screen keyboard
3. **Paint** — Pen, box, and circle drawing canvas in SPI RAM Bank 1
4. **Minesweeper** — 8×6 board with flood-fill reveal and right-click flagging
5. **Calculator** — 4-function desktop calculator
6. **Control Panel** — 8 split-palette 4+4 themes + `.UZE` launch warning preference
7. **Command Prompt** — Interactive shell (`dir`, `cat`, `run`, `play`, `radio`, `rate`, `theme`, `mem`, `cls`, `help`)
8. **Music Player** — 3-voice chiptune synth + live UzeNet Radio UMX1 ADPCM streaming

## Building

```bash
make -C default clean && make -C default
make -C default check
```

Produces standalone `default/UNOS.UZE` (~43.9 KiB). Copy `UNOS.UZE` to your SD card root (requires 128 KiB SPI RAM and UzeNet ESP8266 firmware with `AT+COPROC=1` and `AT+UNMUX`).

## Live Radio Server (Optional for Native CUzeBoxEX)

```bash
# Built-in 3 musical synth stations (UMX1 UDP on 127.0.0.1:19991):
python3 tools/unos_radio_server.py

# Stream any MP3 / WAV / internet radio URL via ffmpeg:
python3 tools/unos_radio_server.py --input https://ice1.somafm.com/groovesalad-128-mp3

# Also expose a browser WebSocket bridge (used on https://uzenet.us/try/):
python3 tools/unos_radio_server.py --port 0 --ws-host 127.0.0.1 --ws-port 8446
```
