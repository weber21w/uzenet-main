# UzeNetWhiteBoard

A networked **16-color collaborative whiteboard with full-duplex multi-user voice chat** for the **Uzebox** (ATmega644 + 128 KiB SPI RAM + UzeNet ESP8266 Coprocessor + optional UzeMic), powered by a **server-central UMX1 architecture** that completely bypasses the 4- and 8-player UzeNet Room limits.

## Architecture

### 1. Server-Central UMX1 Hub (`server/wb_server.py`)
- Uses a single authenticated **UMX1** (`COPROC_CMD_UMX_IO`) UDP tunnel (`SID = 0x555A5742 "UZWB"`, default UDP port `8449`, plus optional WebSocket bridge on `127.0.0.1:8450` for browser WASM).
- **No 4- or 8-player ceiling**: Rooms default to **64 concurrent users** (`--max-users`) with persistent Room 1 (`LOBBY`) plus on-demand custom rooms.
- **Two concurrent logical streams over one NAT-friendly tunnel**:
  - **Stream 1 (`UMX_SVC_WB = 0x0A`)**: Room management, authoritative `160×176` 4bpp canvas state, compact drawing op broadcasts (`PEN`, `LINE`, `RECT`, `CIRCLE`, `FLOOD_FILL`, `TEXT`, `CLEAR`, `UNDO`), live multi-user cursors, **16-level server undo**, and **PackBits RLE late-joiner snapshot sync**.
  - **Stream 2 (`UMX_SVC_AUDIO = 0x05`, `UMX_FLAG_UNRELIABLE`)**: Real-time **server-side N-minus-1 voice mixer**. Decodes 3,933 Hz 4-bit IMA-ADPCM from any number of simultaneous talkers (no 4-peer ESP limit), subtracts each listener's own audio for zero self-echo, computes 3-bit VU + active speaker count, and returns a self-synchronizing 40-byte IMA-ADPCM4 packet per frame.

### 2. UzeNet Coprocessor GPU (`1,789,772 bps`)
- Requests a compact **22 KiB arena** (`18 KiB` fallback) — fits cleanly alongside `UMX1` on ESP8266.
- Uses `COPROC_FB_FLAG_PACKED_4BPP` (`160×176` packed 4bpp = `14,080 B`), `SLOT_FONT` (`475 B` 5×7 ASCII font), and `COPROC_CMD_FB_DRAW` primitives (`LINE`, `RECT`, `CIRCLE`, `FLOOD_FILL`, `GLYPH_RUN`, `CLEAR`, `SPRITE`).
- Streams only changed canvas rows via `COPROC_FB_PACK_DIRTY_RLE` (0 B shadow FB on ESP8266) into **SPI RAM Bank 1** (clean canvas mirror) and **SPI RAM Bank 0** (live display).
- **Non-Destructive 60 FPS Overlay**: Restores cursor bounding patches from Bank 1 → Bank 0 each frame so local pointer + up to 8 live remote collaborator cursors (with green talking badges) never corrupt the shared canvas.

### 3. Display, Input & Audio
- **Display (`160×208` 16-color 4bpp)**: Cycle-exact SPI-RAM scanline mode (`videoModeWB/`, 1,820 clocks/line) with a vibrant 16-color Whiteboard RGB332 palette (`y=0..15` Top Toolbar, `y=16..191` Shared Canvas, `y=192..207` 16-Color Palette + User Count + Live 7-segment Voice VU meter).
- **Port 1**: Auto-detected **SNES Mouse** or **SNES Joypad**.
- **Port 2**: Auto-detected **UzeMic** (ATtiny85 UzeBus `0xA0..0xAF`, configured at `3,933 Hz` 4-bit IMA-ADPCM, `33 B/frame`).
- **Speaker**: 15,734 Hz double-buffered PCM DAC (`soundMixerUOSBuffered.s`) with 4× linear interpolation from a 256-byte voice jitter ring + subtle UI clicks/chimes.

## Controls

| Input | Action |
| :--- | :--- |
| **Mouse / D-Pad** | Move cursor across canvas, top toolbar, and bottom 16-color palette |
| **Left Click / `A`** | Draw / click toolbar button / select color swatch |
| **Right Click / `B`** | Toggle Eraser / cancel active shape drag / close menu |
| **`Y`** | Cycle tool (`PN` Pen, `LN` Line, `BX` Box, `CR` Circle, `FL` Fill, `ER` Erase, `TX` Text) |
| **`X`** | Cycle active color (`0..15`) |
| **`SELECT`** | Cycle brush size (`1..3`), toggle Filled/Outline (`BX`/`CR`), or cycle Text stamp (`TX`) |
| **`L` / `R`** | Hold for **Push-to-Talk (PTT)** voice transmission |
| **`START` / `NT` button** | Open Network, Room List, Server (`UZENET.US` / `127.0.0.1`), Voice Mode & Sync/Clear modal |
| **`VC` button** | Cycle voice mode (`PTT` → `OPEN` → `LOOP` self-test → `MUTE`) |

## Building

```bash
make -C default clean && make -C default
```

Produces `default/UzeNetWhiteBoard.UZE` (`~19.5 KiB` Flash / `~2.5 KiB` AVR SRAM, 0 warnings, Bootloader 5/6 safe) with `.UZE` peripheral hints for 128 KiB SPI RAM, ESP8266, and Mouse.

Optional build flags:
- `EXTRA_CFLAGS="-DWB_DEFAULT_LOCAL=1"` — default server target to `127.0.0.1:8449`
- `EXTRA_CFLAGS="-DWB_AUTO_CONNECT_LOCAL=1 -DWB_DEFAULT_LOCAL=1"` — auto-join local Room 1 `LOBBY` on boot

## Running the Central Server

```bash
# Public UDP (8449) + WebSocket bridge (127.0.0.1:8450), up to 64 users/room:
python3 server/wb_server.py --host 0.0.0.0 --port 8449 --ws-port 8450 --max-users 64

# With persistent room canvas snapshots on disk:
python3 server/wb_server.py --save-dir ./wb_data
```

## Verification

```bash
python3 tests/test_wb_server.py
```

Verified end-to-end:
- 16+ concurrent UMX1 UDP clients + WebSocket bridge client in the same room (bypassing 4/8 player room limits).
- Broadcast & authoritative 160×176 4bpp parity for `RECT`, `CIRCLE`, `FLOOD_FILL`, `TEXT`, `UNDO`, and bit-exact late-joiner PackBits RLE snapshot sync.
- 6 simultaneous speakers mixed server-side (N-minus-1, zero self-echo, accurate talker counts & VU).
- Live headless `CUzeBoxEX` ATmega644 ROM + virtual UzeMic (`--mic-p2 --mic-source sine`) booting, initializing the 4bpp Coprocessor GPU, joining `wb_server.py`, broadcasting live cursors, receiving peer drawing/voice packets, and transmitting live UzeMic IMA-ADPCM4 audio mixed to remote peers.
- *Physical ATmega644 + ESP8266 + ATtiny85 UzeMic hardware remains untested.*
