# UzeNet Coprocessor — Emulator Efficiency Primitives & Flags Guide

This guide explains the **architectural reasoning**, **NTSC VBLANK timing math**, **wire formats**, and **measured efficiencies** behind the universal emulator-acceleration flags and opcodes in the UzeNet Coprocessor (`uzenet_coproc.h`, `uzenet_coproc.c`, and `tools/vmcc/`).

Every primitive here is strictly **machine-agnostic**: none of them hardcode a specific retro console or computer. Instead, each targets one of the real hardware bottlenecks shared across all 20+ Uzebox coprocessor emulators (6502, Z80/SM83, 6809, CP1610, and VM-emulated CPUs like F8, COSMAC 1802, and CHIP-8).

---

## Why These Primitives Exist: The NTSC VBLANK Bottleneck

An NTSC Uzebox frame lasts **`16.68 ms`** (`262` scanlines × `63.55 µs`), split unevenly between two phases:

| Frame Phase | Scanlines (`FRAME_LINES=208`) | Duration | What AVR Can Do |
|---|---:|---:|---|
| **Active Display** | `208` lines | **`13.22 ms`** (79%) | SPI-RAM scanline video kernel owns CPU & interrupts — **no UART RX polling** |
| **Vertical Blanking (VBLANK)** | `54` lines | **`3.43 ms`** (21%) | Safe UART window (`~614 B` theoretical max at `1,789,772 bps`) |

Without overlap and batching, a naive emulator frame executes **serially inside VBLANK**:

```text
Legacy Serial VBLANK (3.43 ms budget):
  [VM_STEP / CPU_STEP: 1.8–3.1 ms] -> [APU_RENDER: 0.3 ms] -> [10x FB_READ_LINES: 1.5 ms]
                                                               ^-- OVERRUNS VBLANK!
                                                                   Causes multi-frame strip tearing
```

Every optimization below attacks a specific slice of that timeline:

| Primitive / Flag | Bottleneck Eliminated | Measured Efficiency Gain |
|---|---|---|
| **`COPROC_FLAG_DEFER_RSP` (`0x08`) + `COPROC_CMD_ASYNC_POLL` (`0x1D`)** | Serial ESP8266 compute stalling AVR during VBLANK | **3.8× usable compute budget** (`3.4 ms → 13.2 ms`), **`0.0 ms` VBLANK compute stall** |
| **`COPROC_CMD_FB_READ_DIRTY_BATCH` (`0x28`)** | 8–16 separate `FB_READ_LINES` UART handshakes per frame | **4–10× fewer UART round-trips**, atomic `sent_mask` eliminates partial-frame tearing |
| **`COPROC_VM_SYS_CPU_STEP` (`0x07`) / `SYS_CPU_IRQ` (`0x08`) + `SYS_MEMOP` (`0x06`, `SLOT_COPY`)** | Multiple AVR↔ESP round-trips for CPU step, banking, custom chips, & scanline IRQs | **1 single UART call per frame** for hybrid native-CPU + custom-chip emulators |
| **`COPROC_VM_EXT_LD_CODE16` (`15`) + `JMP_REG` (`14`) + `vmcc` Jump Tables + `SYS_MEMOP`** | O(N) `if/else` opcode dispatch & bytecode `memcpy`/`memset`/`memcmp` loops | **`3.38×` faster VM execution** (`12,307 → 3,639` VM steps), **`0 B` data RAM** for jump tables |
| **`COPROC_FB_OP_BITMAP_SCALE` (`0x23`) + `COPROC_FB_OP_TILE_BLIT` (`0x24`)** | Expanding/scaling 1/2/4bpp VRAM rows in VM bytecode (`50–70%` of frame time) | **`>50×` faster** (`~16,500` VM steps / `3.9 ms` → `~15` VM steps + `< 0.1 ms` native C) |
| **`COPROC_APU_W_PIN_BATCH` (`0x13`)** | 8 B/edge `COPROC_APU_W_PIN_EDGE` overhead for bit-banged speakers & DACs | **`2.67×` denser** (`3 B/edge` vs `8 B/edge`), zero 32-bit timestamp wrap bugs |
| **`COPROC_CMD_FRAME_SYNC` (`0x1E` / `0x93`)** | 3 separate VBLANK UART handshakes (`ASYNC_POLL` + `APU_RENDER` + `FB_READ_DIRTY_BATCH`) | **1 single VBLANK packet/frame**, saves ~`0.4–0.6 ms` UART turnaround + framing overhead |
| **`COPROC_BMSCALE_FLAG_AA2X` (`1<<3`)** | Dropped 1-pixel columns when downscaling 256–320 px 1/2bpp text to 160 px Uzebox width | **Zero dropped glyph strokes** — 4-level luminance / subpixel AA via `pal[0..3]` |
| **`COPROC_FB_OP_SCANLINE_CTL` (`0x25`)** | 100+ per-scanline `TILE_BLIT`/`BITMAP_SCALE` draw ops for parallax & HUD splits | **1 single blit call** with `6 B/line` arena copperlist (scroll X/Y, palette shift, blanking) |
| **Stateful `APU_MMIO_BIND` (`SN76489`/`AY8910`/`LO_HI`)** | Polling/decoding multi-byte PSG/sound-chip writes on AVR or in VM bytecode | **0 AVR cycles & 0 UART audio writes** — guest CPU writes directly to hardware PSG ports |
| **`COPROC_CMD_STATE_SNAP` (`0x1F` / `0x94`)** | Slow custom AVR↔ESP state dumps, or no save states / instant rewind / netplay resync | **Zero-heap two-pass PackBits + IEEE CRC32** save/restore to arena slot or ESP Flash (`4–8×` smaller) |

---

## 1. Active-Video Compute Overlap (`COPROC_FLAG_DEFER_RSP` + `COPROC_CMD_ASYNC_POLL`)

### Reasoning
During the `13.22 ms` active display window, the ATmega644 cannot poll `UDR0` without dropping scanlines, so the ESP8266 normally sits **100% idle** during active video and only starts computing once VBLANK begins.

By flagging a heavy command (`VM_STEP`, `CPU_STEP`, `FB_DRAW`, `EXEC_CHAIN`, `PORTAL_RENDER`) with **`COPROC_FLAG_DEFER_RSP` (`1u << 3`, `0x08`)**:
1. At the **end of VBLANK** (right before active video starts), AVR transmits the small request packet (`~18 B`, taking `< 0.10 ms`).
2. `coproc_handle_packet()` executes the command immediately on the ESP8266 **while AVR draws the `208` active scanlines**, capturing the response inside a lazily allocated `ctx->async_buf` (`0 B` heap when unused) and emitting **zero UART bytes** so AVR's RX buffer never overruns.
3. At the **start of the next VBLANK**, AVR sends **`COPROC_CMD_ASYNC_POLL (0x1D)`** (`0 B` or `1 B` payload) and immediately receives the already-finished response with **`0.0 ms` compute stall** — leaving the entire `3.43 ms` VBLANK exclusively for audio PCM and dirty video strip transfers!

```text
Pipelined Active-Video Overlap:
  VBLANK N:     [ASYNC_POLL (0.1 ms)] -> [APU_RENDER (0.3 ms)] -> [FB_READ_DIRTY_BATCH (0.6 ms)] -> [VM_STEP | DEFER_RSP (0.1 ms)]
  ACTIVE N:     |<------------------ AVR draws 208 scanlines (13.22 ms) ------------------>|
                |<====== ESP8266 computes frame N+1 in parallel (up to ~12 ms!) ======>|
```

### Wire Format & Poll Modes
- **Flag**: `#define COPROC_FLAG_DEFER_RSP (1u << 3)` in `coproc_hdr_t.flags`. Ignored on `PING`, `EXIT`, and `ASYNC_POLL`.
- **Command**: `COPROC_CMD_ASYNC_POLL = 0x1D`, optional 1-byte payload `coproc_cmd_async_poll_t { uint8_t flags; }`:
  - `flags = 0` (**Fast Unwrap**, default): If a deferred response is ready, clears `async_ready` and emits the **exact original response opcode** (e.g., `COPROC_RSP_VM_RESULT` or `COPROC_RSP_CPU_RESULT`) directly with the poll's `seq`. If nothing is ready, replies `COPROC_RSP_ASYNC_STATUS (0x92)` with `ready = 0`.
  - `COPROC_ASYNC_POLL_ENVELOPE (1u << 0)`: Wraps the cached reply in `coproc_rsp_async_status_t { ready, orig_opcode, orig_seq, reserved }` + payload bytes.
  - `COPROC_ASYNC_POLL_PEEK (1u << 1)`: Reads status/payload without clearing `async_ready`.

### AVR Usage Pattern
```c
/* Frame N start of VBLANK: collect frame N-1 result (0.0 ms wait!) */
if (g_async_inflight) {
    if (cp_send_cmd(COPROC_CMD_ASYNC_POLL, NULL, 0, COPROC_RSP_VM_RESULT)) {
        /* merge dirty strips from VM result */
    }
    g_async_inflight = 0;
}
UosAudioService();
pull_dirty_batch(); /* entire VBLANK available for audio + video! */

/* End of VBLANK: fire next frame with DEFER_RSP -> runs during active display */
ucp_avr_tx_frame(COPROC_CMD_VM_STEP, cp_next_seq(),
                 COPROC_FLAG_NO_CRC | COPROC_FLAG_DEFER_RSP,
                 &step_pkt, sizeof(step_pkt), cp_put, 0);
g_async_inflight = 1;
```

---

## 2. Multi-Strip Dirty Batch Readback (`COPROC_CMD_FB_READ_DIRTY_BATCH = 0x28`)

### Reasoning
Previously, reading `10` dirty 4-line strips required **`10` separate `COPROC_CMD_FB_READ_LINES` round-trips**. Each request paid 6–12 bytes of framing, ESP8266 RX/TX turnaround latency, and an AVR `sync_phase` guard check. Worse, if VBLANK ran out mid-loop, strips read before the cutoff reflected frame `N` while unread strips reflected frame `N-1`, causing visible horizontal tearing across moving sprites.

**`COPROC_CMD_FB_READ_DIRTY_BATCH (0x28)`** packs as many dirty strips as fit inside `max_bytes` into a **single `COPROC_RSP_FB_BATCH (0xA2)` packet**, returning an exact `sent_mask[8]` bitmask and `next_strip` cursor for round-robin fairness:

```c
typedef struct COPROC_PACKED {
    uint8_t  strip_lines;   /* Lines per strip (1..16, 0 => 4) */
    uint8_t  pack_mode;     /* COPROC_FB_PACK_RAW / RLE / DIRTY_RLE */
    uint16_t max_bytes;     /* Max reply payload (e.g. 480 B; 0 => COPROC_MAX_PAYLOAD) */
    uint8_t  start_strip;   /* Round-robin start strip (0..63) */
    uint8_t  flags;         /* COPROC_FB_BATCH_AUTO_DIRTY (1<<0): OR ctx->fb_dirty_rows */
    uint8_t  dirty_mask[8]; /* Caller's 64-strip bitmask (up to 256 lines @ 4 lines/strip) */
} coproc_cmd_fb_read_dirty_batch_t; /* 14 B */
```

- **`COPROC_FB_BATCH_AUTO_DIRTY (1u << 0)`**: Automatically ORs the coprocessor's internal `ctx->fb_dirty_rows[32]` directly into the scan mask, so emulators don't even have to track dirty strips manually!
- **Atomic strip clearing**: `ctx->fb_dirty_rows` is cleared **only** for strips completely emitted in `sent_mask[8]`. On AVR, simply do `for (i = 0; i < 8; i++) g_dirty_strips[i] &= ~rsp.sent_mask[i];` — a dropped or truncated batch never loses a dirty bit.
- **Zero-copy strip payload**: Each strip record (`{ uint8_t strip_idx; uint8_t line_count; uint16_t data_len; }`) carries the exact same `RAW`/`RLE`/`DIRTY_RLE` scanline payload as `COPROC_CMD_FB_READ_LINES`, so existing AVR RLE decoders work unchanged.

---

## 3. Coexisting VM + Native CPU Bridge (`SYS_CPU_STEP`, `SYS_CPU_IRQ`, `SYS_MEMOP`)

### Reasoning
Previously, `ctx->vm` and `ctx->exec.cpu*` shared a mutually exclusive `union`, so native CPU cores (`6502`, `Z80`/`SM83`, `CP1610`, `6809`) could only be driven from AVR over UART. Every scanline split, custom sound-chip register translation, or software video pass required extra AVR↔ESP round-trips.

Decoupling `coproc_vm_state_t vm` (72 B) from `ctx->exec` allows **a `vmcc` glue program and any native CPU core to be active simultaneously**, controlled via three new VM syscalls:

| Syscall | ID | Arguments (`r1..r4`) | Return (`r1`, `r2`) | Purpose |
|---|---:|---|---|---|
| `COPROC_VM_SYS_MEMOP` | `0x06` | `r1=op` (`0=memcpy`, `1=memset`, `2=memcmp`, `3=slot_copy`), `r2=dst`, `r3=src/val`, `r4=len` | `r1=0` (or `memcmp` diff) | Native C speed (`30×` faster than VM loops) + cross-slot copies (`0xFF` = VM data slot) |
| `COPROC_VM_SYS_CPU_STEP` | `0x07` | `r1=cycle_budget`, `r2=flags` | `r1=cycles_run`, `r2=status \| (fault_page<<16)` | Step active `6502` / `Z80` / `SM83` (`COPROC_CPU_LR35902`) / `CP1610` / `6809` natively from VM |
| `COPROC_VM_SYS_CPU_IRQ` | `0x08` | `r1=irq_type` (`COPROC_CPU_IRQ_*`), `r2=vector` | `r1=0` / `-1` | Assert IRQ / NMI / level / FIRQ on the native CPU directly from VM (e.g., scanline `LY==LYC` or timer IRQs) |

### Hybrid Emulator Pattern (1 UART Call Per Frame!)
```c
/* Inside a tiny vmcc glue program (e.g., Game Boy SM83 / C64 / BBC / Spectrum): */
#include "vmcc.h"
for (int line = 0; line < 144; line++) {
    __cpu_step(456, 0);                        /* Run 1 scanline of native SM83! */
    if (line == lyc) __cpu_irq(0, 0x48);       /* Trigger LCD STAT IRQ with 0 UART trips */
    /* Render 1 scanline via __fb_draw(&tile_blit_op, sizeof(tile_blit_op)) */
}
__cpu_irq(0, 0x40);                            /* VBlank IRQ */
__cpu_step(4560, 0);                           /* VBlank CPU cycles */
```

- **Convenience Alias**: `#define COPROC_CPU_LR35902 COPROC_CPU_Z80` documents that Game Boy's Sharp LR35902 / SM83 runs natively on the Z80 core via `COPROC_CPU_CFG_SM83` (`1u << 1`), and can be stepped directly from `SYS_CPU_STEP`.
- **Automatic `vmcc` Runtime Speedup**: `tools/vmcc/runtime.c` implements standard C `memcpy`, `memset`, and `memcmp` via `__memop(...)`, so existing VM programs automatically get native speed and smaller bytecode with zero source changes.

---

## 4. VM Code-Slot Jump Tables (`LD_CODE16` + `JMP_REG`) & `vmcc` Codegen

### Reasoning
VM-emulated CPUs (Fairchild F8 in `UChannelF`, COSMAC 1802 in `UStudioII`, CHIP-8/SCHIP in `UCHIP8`) spend ~30–40% of their execution time dispatching opcodes. Previously, `vmcc` lowered every `switch` into a linear `O(N)` chain of `LDI + CMP + BR.EQ` instructions.

Two single-word extended instructions in opcode `0xF` (using the two previously unused sub-opcodes `14` and `15`) enable **zero-RAM constant-time `O(1)` jump tables**:
- **`COPROC_VM_EXT_JMP_REG = 14`** (`[0xF][14][0:4][rb:4]`): `pc = (uint16_t)r[rb]`
- **`COPROC_VM_EXT_LD_CODE16 = 15`** (`[0xF][15][ra:4][rb:4]`): `r[ra] = code_word[r[rb]]` (bounds-checked against `code_words`)

### Automatic `vmcc` Optimization
Whenever a C `switch` has **`>= 4` cases**, `span = (max - min + 1) <= 256`, and density **`cases * 2 >= span`** (`>= 50%`), `vmcc` (`gen.py` + `asm.py`) automatically emits:
1. Bounds check `(val - min) >= span` → `br.hs default`
2. Table lookup `ldsym r14, .swjt` → `add r_idx, r_idx, r14` → `ldcode16 r14, [r_idx]` → `jmp r14`
3. Inline 16-bit target word table `.swjt` directly in the **read-only code slot** (**`0 B` of VM data RAM consumed**).

### Measured Benchmark (`vmrun` on `uzenet_coproc.c`)
200 iterations of a 16-way opcode dispatch + 256-byte `memset`/`memcpy`:
- **Before (`if/else` chain + byte loops)**: `12,307` VM steps (`~2.92 ms` @ 160 MHz ESP8266)
- **After (`switch` jump table + `SYS_MEMOP`)**: **`3,639` VM steps (`~0.86 ms`)** — **`3.38×` speedup**!

---

## 5. Native Display-List Scaled Bitmap & Planar Tile Blitters (`0x23`, `0x24`)

### Reasoning
Previously, `COPROC_CMD_FB_TILE_BLIT (0x24)` and `COPROC_CMD_FB_BLIT_BITMAP (0x25)` were only reachable as top-level UART commands (not from inside `VM_SYS_FB_DRAW`), and neither performed arbitrary nearest-neighbor X/Y scaling (such as `64×32 → 160×192`, `128×64 → 160×192`, `102×58 → 160×192`, or `160×160 → 160×192`). As a result, VM emulators spent `50–70%` of their frame budget expanding 1bpp/2bpp VRAM rows into packed 4bpp strips in bytecode.

### `COPROC_FB_OP_BITMAP_SCALE (0x23)` (`coproc_fb_op_bitmap_scale_t`, `44 B`)
Invocable from both `COPROC_CMD_FB_DRAW` and VM `__fb_draw()`:
- **Formats (`fmt`)**: `0 = 1BPP`, `1 = 2BPP_CHUNKY` (4 px/B), `2 = 2BPP_PLANAR` (row-split lo/hi planes), `3 = 4BPP_PACKED` (2 px/B).
- **Flags**:
  - `COPROC_BMSCALE_FLAG_TRANSP0 (1<<0)`: Skip source index `0` (overlay sprites/planes).
  - `COPROC_BMSCALE_FLAG_LSB_FIRST (1<<1)`: Pixel 0 in LSB instead of MSB.
  - `COPROC_BMSCALE_FLAG_DIRTY_MASK (1<<2)`: Skip source rows `y < 64` whose bit in `dirty_lo`/`dirty_hi` is `0` — only changed VRAM rows are expanded and marked dirty in `ctx->fb_dirty_rows`!
- **Zero-divide inner loop + fast vertical duplication**: Uses integer Bresenham accumulators for arbitrary `src_w×src_h → dst_w×dst_h` scaling. When `dst_h > src_h` (e.g., `64×32 → 160×192`), each source row is expanded **once** and the remaining 5 identical FB rows are copied with a single 80-byte `memcpy`!
- **Zero-side-effect probe**: Passing `src_w == 0 || src_h == 0` is a clean ACK no-op.

### `COPROC_FB_OP_TILE_BLIT (0x24)` (`coproc_fb_op_tile_blit_t`)
A thin `FB_DRAW` display-list wrapper (`op = 0x24` followed by `coproc_cmd_fb_tile_blit_t`) that invokes the exact existing native `fb_planar_tile_blit()` renderer (1bpp, 2bpp planar, 2bpp packed, 4bpp planar tilemaps + up to 64 OAM sprites with H/V flip, 8×16, and BG priority) directly from inside a `vmcc` VM with zero UART round-trips.

---

## 6. Compact Batched Pin/DAC Edges (`COPROC_APU_W_PIN_BATCH = 0x13`)

### Reasoning
Machines with 1-bit speakers or CPU-driven DACs (ZX Spectrum beeper, Acorn Atom, Commodore PET CB2, CoCo 6-bit DAC, Channel F, Apple II) often emit 10–60 edge transitions per frame. Sending individual `COPROC_APU_W_PIN_EDGE (0x0D)` records costs `8 bytes/edge` (`480 B` for 60 edges) and requires maintaining 32-bit absolute cycle timestamps per edge.

**`COPROC_APU_W_PIN_BATCH (0x13)`** packs a header (`4 B`) plus `count` (`1..64`) delta-timestamped **`3-byte` entries**:

```c
typedef struct COPROC_PACKED {
    uint16_t dt_cycles;   /* Delta guest cycles since previous edge / last_cycle */
    int8_t   level;       /* -127..+127 target pin/DAC level */
} coproc_apu_pin_batch_entry_t; /* 3 B */

typedef struct COPROC_PACKED {
    uint8_t  op;          /* COPROC_APU_W_PIN_BATCH (0x13) */
    uint8_t  flags;       /* bit 0: STOP_PAT, bit 1: FLUSH (final entry keeps level) */
    uint8_t  count;       /* 1..64 entries */
    uint8_t  reserved;
} coproc_apu_op_pin_batch_t;
```

- **2.67× wire & VM buffer reduction**: 20 edges drop from `160 B` (`20 × 8 B`) down to **`64 B`** (`4 + 20 × 3 B`).
- **Seamless integration**: Feeds straight into the existing `COPROC_APU_W_PIN_CFG` anti-aliased box integrator (`apu_pin_advance()`), advancing `a->pin->last_cycle += dt_cycles` cleanly without 32-bit wrap ambiguity.
- **Flags**: `COPROC_APU_PIN_BATCH_STOP_PAT (1<<0)` stops any active VIA shift-register pattern before replaying the batch; `COPROC_APU_PIN_BATCH_FLUSH (1<<1)` keeps the pin's previous level on the final entry so the caller can flush to end-of-frame in the exact same batch.

---

## 7. Single-Packet VBLANK Combo (`COPROC_CMD_FRAME_SYNC = 0x1E` / `0x93`)

### Reasoning
Even with `DEFER_RSP` and `FB_READ_DIRTY_BATCH`, an emulator VBLANK still performs **three sequential UART round-trips**:
1. `COPROC_CMD_ASYNC_POLL` (collect deferred CPU/VM result)
2. `COPROC_CMD_APU_RENDER` (fetch 1 frame of ADPCM/PCM audio)
3. `COPROC_CMD_FB_READ_DIRTY_BATCH` (fetch changed framebuffer strips)

Each round-trip costs `6–12 B` of framing plus ESP8266 UART RX/TX turnaround latency. **`COPROC_CMD_FRAME_SYNC (0x1E)`** collapses all three into **ONE single command and ONE `COPROC_RSP_FRAME_SYNC (0x93)` reply** per frame:

```text
Single-Packet Pipelined VBLANK:
  VBLANK N:   [FRAME_SYNC (18 B tx -> async + audio + dirty strips in 1 rx)] -> [STEP | DEFER_RSP (tx only)]
  ACTIVE N:   |<----------- AVR draws 208 scanlines (13.22 ms) ----------->|
              |<====== ESP8266 runs frame N+1 CPU/VM + GPU render ========>|
```

- **Flags (`coproc_cmd_frame_sync_t.flags`)**:
  - `COPROC_FSYNC_AUTO_DIRTY (1<<0)`: OR firmware `ctx->fb_dirty_rows[]` into `dirty_mask`.
  - `COPROC_FSYNC_INCLUDE_ASYNC (1<<1)`: Attach cached deferred reply payload (and clear `async_ready` unless `COPROC_FSYNC_PEEK_ASYNC` is set).
  - `COPROC_FSYNC_INCLUDE_AUDIO (1<<2)`: Render `audio_samples` in `audio_fmt` (optional `COPROC_FSYNC_AUDIO_DECIM2`) right after the async payload.
- **Reply layout (`coproc_rsp_frame_sync_t`, 24 B)**: Header reports exact `async_bytes`, `audio_bytes`, `strips_sent`, `sent_mask[8]`, `next_strip`, and `COPROC_FSYNC_RSP_MORE_DIRTY`, followed contiguously by `[async_payload][audio_payload][strip records...]`.

---

## 8. 2×1 Anti-Aliased / Subpixel Downscaling (`COPROC_BMSCALE_FLAG_AA2X`)

### Reasoning
Classic 8-bit computers (C64, BBC Micro, ZX Spectrum, MSX, Acorn Atom, Atari 800XL) render `256–320 px` wide text and graphics, while Uzebox SPI-RAM video modes typically display `160 px` wide. Nearest-neighbor `2:1` horizontal scaling drops every odd pixel column, making 1-pixel-wide vertical text stems vanish (`'m'`, `'w'`, `'i'`, `'l'`).

Setting **`COPROC_BMSCALE_FLAG_AA2X (1u << 3)`** on `COPROC_FB_OP_BITMAP_SCALE (0x23)` samples **both** `sx` and `sx + 1` per output pixel whenever `src_w > dst_w`:
- **1bpp (`COPROC_BMSCALE_FMT_1BPP`)**: Emits `idx = p0 | (p1 << 1)` (`0..3`) mapped through `pal[0..3]`. Putting `{bg, mid, mid, fg}` produces clean 3-level grayscale/green-phosphor anti-aliasing; putting `{bg, left_tint, right_tint, fg}` yields directional subpixel clarity with zero extra cost!
- **2bpp (`2BPP_CHUNKY` / `2BPP_PLANAR`)**: Emits `idx = (p0 + p1 + 1) >> 1` (`0..3`) mapped through `pal[0..3]`.

---

## 9. Per-Scanline Raster Split / Copperlist (`COPROC_FB_OP_SCANLINE_CTL = 0x25`)

### Reasoning
Status bars, parallax horizons, road curves, and mid-frame palette swaps (NES/SMS/GB `LY==LYC`, C64 raster IRQs, Atari DLI, Amiga Copper) previously required emitting dozens of separate `TILE_BLIT` or `BITMAP_SCALE` draw ops.

**`COPROC_FB_OP_SCANLINE_CTL (0x25)`** (`8 B`) binds an arena-slot table of `coproc_scanline_entry_t` (`6 B/line`: `{ int16_t scroll_x, scroll_y; uint8_t pal_shift, flags; }`) indexed by output scanline `y` (`slot = 0xFF` disables). Both `fb_planar_tile_blit()` and `fb_bitmap_scale()` honor it natively on every scanline:
- `COPROC_SCANLINE_OVERRIDE_X (1<<0)`: Replace `scroll_x` (or wrap source bitmap X offset).
- `COPROC_SCANLINE_OVERRIDE_Y (1<<1)`: Replace `scroll_y` (or source bitmap row).
- `COPROC_SCANLINE_PAL_SHIFT (1<<2)`: Add `pal_shift` (mod 16) to the BG/bitmap palette index.
- `COPROC_SCANLINE_BLANK (1<<3)`: Blank scanline `y` with `pal[0]`.

---

## 10. Stateful Sound-Chip Decoders on `COPROC_CMD_APU_MMIO_BIND`

### Reasoning
Legacy `APU_MMIO_BIND` only supported stateless 1-byte direct parameter writes. Real 8-bit PSGs use multi-byte stateful protocols (SN76489 latch+data nibbles, AY-3-8910 index+data ports, NES/GB/SID 11/12-bit lo+hi period pairs), forcing emulators to log MMIO writes and replay/translate them on AVR or in VM bytecode every frame.

Extending `coproc_apu_mmio_rule_t.flags` bits `2..4` (`COPROC_APU_MMIO_MODE_*`) decodes all three universal hardware families **directly inside `apu_mmio_write_cb()`** at guest write time (**`0` AVR cycles, `0` UART bytes**):
- **`COPROC_APU_MMIO_MODE_SN76489` (`1<<2`)**: Single-port latch/data decoder for TI SN76489 / SMS / ColecoVision / SG-1000 / BBC Micro — decodes 3× 10-bit tone dividers, white/periodic noise (incl. ch2-clocked noise), and 4-bit `-2 dB` log attenuation across `voices[base..base+3]`.
- **`COPROC_APU_MMIO_MODE_AY8910` (`2<<2`)**: Dual-port index (`lo`) / data (`hi`) decoder for AY-3-8910 / YM2149 / MSX / ZX Spectrum 128K / Intellivision — decodes regs `0..5` (12-bit tone A/B/C), `6` (noise period), `7` (tone/noise mixer enable mask), and `8..10` (4-bit log amplitude) across `voices[base..base+3]`.
- **`COPROC_APU_MMIO_MODE_LO_HI` (`3<<2`)**: Generic 2-byte period latch (`lo` = low byte, `hi` = high byte masked by `r->reserved`) for NES/GB/SID/POKEY voices.
- Clock presets in `r->reg`: `CLK_NTSC` (`3.58/1.79 MHz`), `CLK_PAL` (`3.55/1.77 MHz`), `CLK_4MHZ`, `CLK_1MHZ`. Also properly masks 8-bit Z80 I/O ports (`addr & 0xFF`) when `COPROC_APU_MMIO_Z80_IO` is active and `r->hi <= 0xFF`.

---

## 11. Universal Compressed Save-State Snapshot (`COPROC_CMD_STATE_SNAP = 0x1F` / `0x94`)

### Reasoning
Saving/restoring emulator state over UART from AVR is slow (`16–32 KB` takes >150 ms) and requires custom per-emulator serialization code. **`COPROC_CMD_STATE_SNAP (0x1F)`** provides a universal, single-command save/restore engine for **any** coprocessor emulator:
- **Operations**: `SAVE_SLOT (0)`, `RESTORE_SLOT (1)` (fast in-RAM instant rewind / netplay rollback), `SAVE_FLASH (2)`, `RESTORE_FLASH (3)` (persistent ESP8266 Flash save slots via `flash_write_fn`/`flash_read_fn`).
- **Zero-Heap Two-Pass Streaming**:
  - *Save*: Pass 1 dry-runs PackBits RLE serialization of `{active CPU regs, VM state, MMIO scalars, scanline ctl, APU voices & PSG latches, selected arena slots}` in `0 B` extra heap to compute exact `raw_bytes`, `comp_bytes`, and IEEE `CRC32`; Pass 2 emits the finalized 20-byte `"UZSS"` header followed sequentially by the compressed stream (NOR-flash friendly, never rewrites offset 0).
  - *Restore*: Pass 1 verifies `"UZSS"` magic, version, and full IEEE `CRC32` **before** modifying live state (returning `COPROC_SNAP_ERR_BAD_CRC` on any bit flip while leaving the running emulator untouched); Pass 2 stream-decodes directly back into live CPU/VM/APU/arena memory.
- **Efficiency**: Typical 8-bit machine RAM + registers compresses **`4–8×`** via PackBits in `< 1 ms` with **zero AVR RAM or UART bulk transfer**.
