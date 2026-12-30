# FreeTennis — 16-Color 3D Coprocessor & UzeNet v4 Edition

A complete 16-color 4bpp 3D tennis simulation for the Uzebox (ATmega644 @ 28.636 MHz) powered by the latest UzeNet ESP8266 graphics coprocessor firmware, 128 KiB SPI RAM, IMA ADPCM soundtrack + SFX, and UzeNet v4 online lockstep multiplayer.

## Build Footprint

- **Program Flash**: `61,126 B / 61,440 B` (`99.5%` of the 60 KiB app ceiling)
- **Static SRAM**: `2,701 B / 4,096 B` (`1,395 B` free stack headroom)
- **Single-File ROM**: `default/FreeTennis.uze` (`225,436 B`, build `2026122302`, with `UZFILES1` trailer bundling `data/FREETEN.DAT`)
- **Online Sprite Arena**: `7,952 B / 8,192 B` (28 original FreeTennis 0.4.8 poses, 16-color indexed, fits real ESP8266 online arena budget)

## Features

### 16-Color 4bpp True-3D Stadium Renderer (`coproc/`)
- **160x112 4bpp SPI-RAM Video Kernel (`coproc/video_4bpp.S`)**: Cycle-exact `9.000` clocks/pixel direct 23LC1024 streaming (`150` blanking lines/field -> `~14.5 HW FPS`) through 3 page-aligned PROGMEM RGB332 palette tables (Hard Court, Wimbledon Grass, Roland-Garros Clay) with zero SRAM LUT overhead and active-line back-porch UART RX capture (`256 B` ISR ring).
- **ESP8266 Coprocessor Pipeline (`coproc/ft_coproc.c`, `coproc/ft_render3d.c`)**:
  - Standalone `AT+COPROC=1,0` at `1.79 Mbaud` (`UBRR=1`) with overlapped `NO_ACK` display-list TX and 18-cycle/byte inline ASM SPI RAM burst writes, plus online idle-boundary `0x7E`/`0xA5` muxing inside active PA7 UzeNet v4 sessions.
  - Official coprocessor opcodes (`COPROC_FB_FLAG_PACKED_4BPP`, `COPROC_FB_PACK_RLE`, `ROTOZOOM`, `TRI_FLAT`, `CIRCLE`, `LINE`, `RECT`, `ARENA_LOAD`).
  - Fast AVR hardware `MULS`/`MULSU` + Q18 reciprocal LUT 3D transforms with steep near-top-down full-court camera (`DYNAMIC` ~53.4°, `BROADCAST` ~58° locked, `CLOSE` ~45°, title `ORBIT`, plus automatic near-side mirrored camera for Online Seat 1).
  - Full doubles court with all 4 corners & behind-baseline apron visible, sleek backwall scoreboard & tiered cheering stands, 3D umpire chair, mowed perspective court bands, regulation ITF lines, bounce impact ring, 3D sagging net with posts & center strap, depth-scaled `ROTOZOOM` player sprites + contact shadows, and 3D shaded optic-yellow ball with spin-colored speed trail.
- **Zero-VRAM-Overhead HUD (`coproc/ft_hud.c`)**: 8-pixel top scoreboard & 16-pixel bottom stamina/callout bars written directly to SPI RAM outside the `160x88` 3D viewport.

### Authentic FreeTennis Physics, AI & Game Modes (`Tennis*.c`, `coproc/ft_main.c`)
- Full X/Z movement, 800 cm per-point sprint stamina, profile fatigue, fixed-point 3D ball physics, Hard/Grass/Clay bounce/friction curves, topspin/slice/lob/volley/smash/stretch/dive strokes, tactical 15-zone CPU AI, and Mats / Ivan / Pete player profiles.
- **Modes**: Quick 1P Match, 3-Round Grand Slam World Tour (Clay -> Grass -> Hard), Local 2P Versus, Online 2P UzeNet v4 Versus, CPU Exhibition, and Options with EEPROM career stats (`W-L`, trophies, preferences).

### IMA ADPCM Audio & Single-UZE Asset Pack (`coproc/ft_audio.c`, `coproc/ft_sd_pack.c`)
- 15,734 Hz 8-bit PWM audio driven directly from the video HSYNC ISR.
- 8 PROGMEM IMA ADPCM sound effects (hard/normal racket hits, bounce, net cord, fault/out, crowd cheer, menu navigation) mixed with 3 seamless-looping IMA ADPCM music tracks (`Title`, `Match`, `Victory`) streamed from SPI RAM.
- Self-contained single-`.uze` distribution (`UZFILES1` trailer) with optional standalone `data/FREETEN.DAT` SD fallback.

### UzeNet v4 Online Multiplayer (`network/FreeTennisNet.c`)
- `UZROMID1` identity (`"FREETEN1"`), PA7 v4 protocol (`un_minimal.c`, `un_wire.c`), automatic `UN_SET_BAUD` negotiation (`894,886` -> `149,148` -> `115,200` bps), live `UM_STATUS_TEXT` v2 lobby messages, warm `UM_CANCEL_WAIT` cancel/rejoin, `UM_BARRIER` sync, Step-0 match setup exchange, and bit-exact 2 B/seat `UM_EXCHANGE` lockstep with mirrored Seat 1 controls and clean peer-left handling.

## Controls

- **Title**: `LEFT`/`RIGHT` select mode, `SELECT` cycle court surface, `X` toggle music, `A`/`START` confirm.
- **In-Match**:
  - `D-Pad`: Move / aim deep or short
  - `A`: Topspin / serve / contextual volley or smash
  - `B`: Slice / slice serve
  - `Y`: Lob
  - `X`: Sprint (800 cm per-point budget)
  - `L`/`R` + shot: Cross-court / sideline aim (`L+R` + shot: dive save)
  - `START`: Pause menu (offline)
  - `SELECT`: Cycle court surface (offline)
  - `START+SELECT`: Cleanly leave online match

## Building & Verification

```bash
# Regenerate sprites, ADPCM SFX/music, and FREETEN.DAT
python3 tools/gen_freetennis_assets.py --root .

# Build AVR firmware and bundle single-file default/FreeTennis.uze
make -C default

# Run automated solo verification (CUzeBoxEX + 1.79M coproc + stack guard)
python3 tools/verify_solo_rom.py

# Run automated paired 2P online verification (local TLS/UDP UzeNet v4 server + 2 AVRs)
python3 tools/verify_pair_rom.py
```
