# Adventures of Lolo Collection (Uzebox Mode 74)

A single-file Uzebox port combining **429 puzzle rooms** across four classic HAL Laboratory titles plus a brand-new **100-room 2-Player Co-op campaign**, running at a locked **60 FPS** in **4bpp Video Mode 74** (`192×208`, 48 RAM tiles, custom AVR ASM 4bpp sprite compositor with inline palette remap, zero-frame-lag controller polling), **100% 128 KB SPI RAM-resident assets** (`spiram=2`, zero runtime SD I/O), a **dual-mode custom inline audio engine** (authentic NES 2A03 simulator + optional UzeNet 31.468 kHz BRR4-8 Coprocessor audio), **60 FPS Online 2P Co-op over UzeNet v4** with **Port 2 Keyboard Chat** and **3,933 Hz UzeMic Voice**, and **Alter Ego shared EEPROM saves**:

- **Adventures of Lolo** (NES) — 50 rooms (`1-1` .. `10-5`)
- **Adventures of Lolo 2 + PRO** (NES) — 54 rooms (`1-1` .. `10-5`, `PRO-1` .. `PRO-4`)
- **Adventures of Lolo 3** (NES) — 110 rooms (`TRN-01` .. `TRN-10`, `1-1` .. `20-5`, with Lala & directional Moby whales)
- **Eggerland Mystery** (MSX) — 115 rooms (`EM-001` .. `EM-100`, `EX-01` .. `EX-15`)
- **2P Co-op Campaign** (Custom) — **100 solver-verified rooms** (`C1-1` .. `C20-5`) playable locally on 2 SNES pads or online over UzeNet v4, featuring **Ice Tiles & Human Backstops**, **Pressure Plates & Retractable Iron Gates**, **Polarity Switches**, and **Partner-Egging**

## Features

- **100% 128 KB SPI RAM-Resident Engine (`spiram=2`, Required):** Probes 128 KB SPI RAM at boot (cleanly halting on `ERR: NO SPI RAM` if absent) and streams the entire compact 109.5 KB `ADV_LOLO.DAT` v4 pack (all 429 rooms at 144 B/room, Title/Ending banners, 8 BRR4 instruments, 8 BGM tracks, 18 SFX, and 47 UI screen scripts) linearly into SPI RAM once at boot. After boot, the SD card is never touched again — guaranteeing ~0.35-scanline audio refills, ~1.5-scanline instant room loads, zero SD-card latency jitter, and zero dropped sprite frames.
- **Authentic NES 2A03 Inline Simulator (`SOUND_MIXER=3`):** Streams real 60 Hz `$4000–$400F` register captures extracted directly from the native HAL 6502 sound drivers inside your Lolo 1, 2, and 3 ROMs (8 full tracks + 18 2A03 SFX, bipolar Pulse 1/2, 16-step Triangle, 15-bit LFSR Noise, exact 262 samples/frame continuous synthesis, zero-bias 5.2 kHz LPF).
- **Optional UzeNet 31.468 kHz Native BRR4-8 Coprocessor Audio (Auto-Detected at Boot):** Probes UART0 at boot for compatible UzeNet coprocessor firmware (`COPROC_EXT_CAP_APU` + `COPROC_APU_OUT_MONO_BRR4_8`). When detected, displays `COPROCESSOR ENHANCED` on the title screen, uploads 8 custom SNES SPC700 BRR4 instruments with castle echo from SPI RAM, switches UART0 to **275,350 bps** (`UBRR0=12, U2X0=1`, 0.00% AVR error, 2× RX drain/scanline, 48-block pipelined ring buffer with 3-frame self-healing UART drop watchdog), and streams true **31.468 kHz** (exact `524` samples/frame) native 8-bit DSP → BRR4 audio across all 262 NTSC lines. Live `BRR4` / `2A03` A/B toggling is available in Pause and Sound Test.
- **Local & Pipelined 60 FPS Online 2P Co-op (UzeNet v4 PA7 Lockstep):** Play all 100 custom co-op rooms locally (Port 1 Lolo + Port 2 Lala) or online over UzeNet (`room_rom_id = ADVLOLO1`) with active-video-overlapped lockstep exchange, shared shot pool, synchronized 60 FPS pause & room skip, automatic BRR4 coprocessor handoff/recovery, and four co-op-specific mechanics across Floors 6–20 (Ice Tiles & Human Backstops, Pressure Plates & Retractable Iron Gates, Polarity Switches flipping all arrows/currents 180°, and Partner-Egging for living shields & river ferries).
- **Port 2 Uzebox Keyboard Chat (Online):** Type live messages directly in the Row-25 chat bar during online co-op games (`1:` / `2:` banners) with automatic bottom-border tile restoration.
- **3,933 Hz Asymmetric UzeMic Voice (Online):** Auto-detects a Port 2 UzeMic (`MIC:P2`) in the online lobby and streams full-duplex compressed voice (`ADPCM4` uplink / signed `PCM8` downlink) over the UzeNet v4 voice channel with `-6 dB` music auto-ducking.
- **Alter Ego Shared EEPROM Progress (`AE_EEPROM_ID = 0x45`):** Stores per-pack highest unlocked room (including 2P Co-op), last played room, and audio preferences in the unused spare bytes `data[16..23]` of Alter Ego's EEPROM block without touching Alter Ego's 16 episode slots (`data[0..15]`).

## Building From Your Own Original ROMs

No copyrighted Nintendo or HAL Laboratory tiles, sprites, puzzle layouts, or music files are included in this repository. **100% of original game graphics, classic room data, and 2A03 audio streams** are extracted automatically at build time by `tools/build_lolo_assets.py` from your own legally obtained original ROM files.

### 1. Supply the 4 Original ROMs

Create a `roms/` folder in this directory and place your 4 ROM files inside it (either loose `.nes`/`.rom`/`.mx1` files or `.zip` archives — filenames do not matter, as ROMs are identified automatically by content):

1. `Adventures of Lolo (USA)` (NES, 64 KB PRG+CHR)
2. `Adventures of Lolo 2 (USA)` (NES, 64 KB PRG+CHR)
3. `Adventures of Lolo 3 (USA)` (NES, 256 KB PRG+CHR)
4. `Eggerland Mystery (Japan)` (MSX, 32 KB ROM)

### 2. Build

If placed inside `uzebox/demos/Lolo/`:

```bash
make -C default
```

Or build from a standalone clone by pointing `UZEBOX_ROOT` at your Uzebox repository checkout (and optionally `ROMS_DIR` at your ROM folder):

```bash
make -C default UZEBOX_ROOT=/path/to/uzebox ROMS_DIR=/path/to/your/roms
```

You can also run the co-op puzzle solver verifier independently:

```bash
python3 tools/verify_coop_solver.py
```

### 3. Play on Hardware, CUzebox, or UzeNet Web Emulator

Requires **128 KB SPI RAM** (`spiram=2`). The build produces a **single self-contained ROM** at `default/ADV_LOLO.uze` (~170 KB, with the compact 109.5 KB 429-room + 8-track 2A03 + BRR4 + UI data pack `ADV_LOLO.DAT` appended directly after the 60 KB program image via `packrom`). Copy only `ADV_LOLO.uze` to your Uzebox SD card — no separate `.DAT` file is needed.

## Clean Open-Source Repository Layout

Only clean open-source code, custom co-op level generators, and asset extraction scripts are tracked (no commercial ROMs, no extracted graphics/music/maps, and no build artifacts):

- `main.c`, `gameinfo.properties`, `default/Makefile`, `.gitignore`, `README.md`
- `src/`: `kconf.h`, `lolo_audio.h`, `lolo_audio_inline.S`, `lolo_blit.S`, `lolo_bootlib.S`, `lolo_coproc.h`, `lolo_logic.h`, `lolo_m74.S`, `lolo_m74_scloop.S`, `lolo_net.h`, `lolo_render.h`, `lolo_sd.h`, `lolo_types.h`, `lolo_ui.h`, `lolo_video_core.S`, `un_minimal.h`, `un_minimal_avr.S`, `un_wire.h`
- `tools/`: `build_lolo_assets.py`, `coop_levels.py`, `coop_floors_1_10.py`, `coop_floors_11_20.py`, `verify_coop_solver.py`
