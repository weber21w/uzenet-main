# Sokoban World (Uzebox — Authentic PC Engine Audio & 2P UzeNet Co-op)

Single-ROM Uzebox edition of **Sokoban World** (`SOKOWRLD.UZE`, `114,176 B`, Room ROM ID `SOKOCOP1`, build `3`) combining all single-player features, authentic dual-mode PC Engine (HuC6280) audio, and 12 mathematically proven 2-player-only co-op stages playable locally or online over UzeNet.

- **Program Flash:** `61,378 B` / `61,440 B` (Bootloader 5/6 safe, `UZROMID1` marker `SOKOCOP1` build `3`)
- **SRAM:** `3,784 B` / `4,096 B` (`0 B` static co-op/net BSS — board and UzeNet buffers live in reserved Mode-3 user RAM tiles)
- **Embedded Data:** `SOKOWRLD.DAT` v6 (`SW06`, `52,224 B` — 2×50 stock levels + demos, 52 custom slots, `PCE5` audio/VM, 12 co-op stages)
- **SPI RAM:** Not required
- **Play online:** <https://uzenet.us/try/?rom=SOKOCOP1> · **Download:** <https://uzenet.us/api/roms/132/download>

## Features

1. **Single-Player (100 Stock Levels + Editor + Mouse):**
   - Two 50-level episodes with built-in demo solutions across 5 visual themes (Japan, Egypt, China, South Pole, America)
   - 52 custom SD level slots (backward-compatible v2–v6 layout) and on-console Level Editor
   - Full SNES joypad and SNES mouse support with shortest-path BFS routing
2. **Dual-Mode PC Engine (HuC6280) Music & SFX:**
   - **Mode 0 (Stock AVR):** 6-channel `15.734 kHz` HuC6280 wavetable PSG + LFSR drums
   - **Mode 1 (UzeNet Coprocessor):** `31.468 kHz` zero-LUT `BRR4-f01` streaming from the Soukoban World (PCE) driver VM with 18-bit LFSR noise
   - **Mode 2 (Online UzeNet Co-op):** 5-channel `15.734 kHz` AVR HuC6280 PSG mixed simultaneously with cycle-exact HSYNC UART0 RX/TX (`0` DOR0 overruns); automatically resumes Mode 1 `31.468 kHz` Coprocessor audio on disconnect
3. **2-Player Co-op (Local 2P & UzeNet Online 2P):**
   - **12 mathematically proven 2-Player-Only stages** (`tools/verify_coop_levels.py`: 0 solo solutions for P1 or P2 alone; 12/12 cooperatively solvable)
   - **All 5 cooperative mechanics:**
     1. Classic 2P Interlock / Shaft Liberation
     2. Pressure Plates & Retractable Gates (all-switches-held `AND` logic, safe prop-open)
     3. Color-Coded Crates (Red `P1`-only, Blue `P2`-only)
     4. Frictionless Ice Floor + Human Backstop (either player catches sliding crates)
     5. Heavy 2P Tandem Crates (`2P` steel crate requiring Line Brace or Flanking Assist)
   - Online UzeNet matchmaking (`SOKOCOP1`, `UM_DEFER`, `UM_AUTO_DELAY | 2`, `1 B/seat × 2 seats`) with automatic SoftAP/LAN fallback (binary `COPROC_SYS_ROOM_CTL`, AUTO) when no WAN session is active

## Controls

- **Main Menu:** `Up`/`Down` select (`NEW GAME` / `CONTINUE` / `CO-OP` / `CUSTOM` / `EDITOR`), `Start` confirm
- **Solo Gameplay:** `D-Pad` move/push, `B`/`Y` fast walk, `A` undo, `X` redo, `Select` retry, `Start` pause; SNES Mouse left-click to walk/push, right-click menu/cancel
- **Co-op Gameplay:** `D-Pad` move/push, `B`/`Y` fast walk, `Select` retry stage, `L`/`R` previous/next stage, `Start` pause (Local 2P) or disconnect to Co-op Menu (UzeNet 2P)

## Building & Verification

```bash
cd default
make UZEBOX_ROOT=/path/to/uzebox clean all check
```

Copy only `default/SOKOWRLD.uze` (renamed to `SOKOWRLD.UZE`) to your SD card root.
