# UzeNet Coprocessor — Overview, Transport & Arena

The **UzeNet Coprocessor (`CONFIG_UN_COPROC`)** turns the UzeNet ESP8266 (or ESP32-C3) module into a fixed-firmware, high-speed math, graphics, audio, VM, guest-CPU, and storage coprocessor over the existing UzeNet UART (`PD0`/`PD1`) and flow-control pin (`PA7`/`GPIO0`). The exact same portable C99 engine (`custom-firmware/src/uzenet_coproc*.c`) runs identically on real ESP8266 hardware and inside **CUzeBoxEX**.

## Design Principles

- **Convergent, Flexible Primitives — Only Hardcode the Universal Core**: Every command family in the Coprocessor was arrived at by comparing the real requirements of many different games, desktop OS workloads, and retro hardware architectures to find a **central set of composable building blocks** that covers all of them cleanly. Firmware only hardcodes what those workloads *universally* have in common (e.g., standard CPU ISAs, declarative bank-switch rules, 4 KiB paging, generic waveform/ADPCM/BRR4 voices, planar tile/sprite compositing, BSP/portal math, and sandboxed VM bytecode) — **never a full hardcoded emulator or single-game engine**. Anything machine-specific or game-specific (custom mappers, control schemes, gameplay rules, UI layout) stays completely flexible inside each Uzebox `.UZE` ROM or its Coprocessor VM script.
- **Single Official Firmware**: No per-game Xtensa binary uploads — every game targets one standardized command set (`custom-firmware/include/uzenet_coproc.h`) with 1:1 parity in CUzeBoxEX, and new games or systems can be built without waiting for firmware changes.
- **Zero Static DRAM While Idle**: All arenas, framebuffers, APU voice banks, and guest CPU structures are lazily allocated on entry and freed on `COPROC_CMD_EXIT`.
- **Standard UzeNet PCB Compatible**: Uses standard `PD0`/`PD1` UART and `PA7`/`GPIO0` — no mandatory HSPI wiring.
- **Seamless Online Muxing**: Inside an active PA7 UzeNet session, idle `0xA5`/`0xA6` boundaries automatically route frames to the coprocessor without tearing down networking.

---

## Documentation Suite

| Guide | Topics Covered |
|---|---|
| **[Overview & Transport](COPROC_OVERVIEW.md)** *(this page)* | Entry/exit, baud rates, `0xA5`/`0xA6` framing, PA7 mux, Arena slots, `EXEC_CHAIN`, `un_coproc_avr.h` client |
| **[2D/3D Graphics & 2.5D Portal Renderer](COPROC_GRAPHICS.md)** | `FB_CONFIG` (`1bpp`/`2bpp`/`4bpp`/`8bpp`/`HAM4`), 35 `FB_OP_*` primitives, Tilemaps, TMS9918A/STIC, `PORTAL_RENDER`, readback packing |
| **[3D Math, Physics, AI & Compression](COPROC_COMPUTE.md)** | `WALK_TREE`, `XFORM_PROJECT`, `SORT_INDEX`, `RAY_BATCH`, `COLLIDE_BATCH`, `MATH_BATCH`, `PHYS_BATCH`, A*, Flow Field, FOV, ProcGen, Lightmap, Hash/TRNG, LZ4/Inflate/RLE |
| **[32-Voice APU, Spatial SFX & Voice Chat](COPROC_AUDIO.md)** | 32-voice APU (12 sources incl. SNES BRR4, SID, OPL2, ADPCM), ADSR/Filter/Echo, Pin/DAC, UMX1 Radio, UZMOD, MMIO Bind, Voice Chat & Phone GW |
| **[Bit Rate Reduction X (`BRRX` 1–4 Bit Audio)](BRRX_AUDIO.md)** | `BRR1`–`BRR4` block audio architecture, SNR benchmarks vs. `dconvert` ADPCMx / `FAST16` / IMA ADPCM, AVR HSYNC vs. VBlank decoders, Coprocessor & UzeMic uses |
| **[16-Bit VM, Fibers & `vmcc` C Compiler](COPROC_VM.md)** | `VM_CONFIG`/`VM_STEP`, cooperative fibers, v1 ISA & syscalls, `vmcc.py` Tiny-C compiler, UNOS `.UAP` apps |
| **[Guest CPU Emulation Offload](COPROC_CPUS.md)** | 6502, Z80/SM83 (`LR35902`), 68000, CP1610, 6809 cores, 4 KiB LRU pager, bank mapping, MMIO logs/hooks, virtual beam clock |
| **[Emulator Efficiency Primitives & Flags](COPROC_EMULATOR_OPTIMIZATION.md)** | Active-video overlap (`DEFER_RSP`/`ASYNC_POLL`), `FRAME_SYNC` VBLANK combo, dirty-strip batching, VM↔CPU bridge, jump tables, `BITMAP_SCALE`+`AA2X`, `SCANLINE_CTL`, stateful PSG `APU_MMIO_BIND`, `STATE_SNAP`, `PIN_BATCH` |
| **[Flash Cache, OTA, Clock & UMX1](COPROC_SYSTEM.md)** | Raw flash & wear-leveled `FLASH_SLOT` cache, dual-slot `FW_OTA`, NTP/RTC `CLOCK`, `UMX_IO` multi-stream tunnel |

---

## 1. Binary Entry, Exit & UART Baud Rates

### Universal 3 ms UART BREAK Soft-Reset & Zero-AT Binary Open (v2)
No ASCII AT command, `+++` escape, or `PD3` hardware reboot is required to enter Coprocessor mode.

1. **Universal 3 ms UART BREAK (`PD1` TXD0 Low)**:
   - Before probing, the AVR releases `PA7`/`PD3` open-drain (Hi-Z input — never drive 5 V push-pull into 3.3 V ESP pins!), disconnects `TXEN0`, holds `PD1` LOW for `3 ms`, returns `PD1` HIGH, and waits `~6 ms`.
   - ESP8266 hardware (`UART_BRK_DET_INT_RAW`) and CUzeBoxEX cleanly exit any prior Coprocessor, Bootloader 6, PA7, or AT passthrough session and snap UART0 back to **9600 baud idle** — **without dropping Wi-Fi or rebooting the module**.
2. **One-Shot Binary `COPROC_CMD_PING (0x01)` Open v2 (`15 B`, `len = 8`)**:
   Send a CRC-8-verified `0xA5 0x01` frame carrying `coproc_cmd_ping_open_t`:
   ```c
   #define COPROC_OPEN_FLAG_BORROW_NET  (1u << 0) /* Always borrow idle static net DRAM */
   #define COPROC_OPEN_FLAG_ARENA_RANGE (1u << 1) /* arena_bytes = min_kb | (max_kb << 8) */
   #define COPROC_OPEN_FLAG_AUTO_BORROW (1u << 2) /* Try heap first; fall back to borrow_net */
   #define COPROC_OPEN_FLAG_SHORT_ACK   (1u << 3) /* Reply 3B [0xA6,0x81,0x00] at 9600 before baud switch */
   #define COPROC_OPEN_ARENA_RANGE(min_kb, max_kb) \
       ((uint16_t)(((uint16_t)(min_kb) & 0xFFu) | (((uint16_t)(max_kb) & 0xFFu) << 8)))

   typedef struct {
       uint32_t baud;         /* 0 = keep current baud; else switch AFTER reply TX drains */
       uint16_t arena_bytes;  /* 0=default, 0xFFFF=64KiB, exact bytes, or ARENA_RANGE(min,max) */
       uint8_t  flags;        /* COPROC_OPEN_FLAG_* */
       uint8_t  reserved;     /* 0 */
   } coproc_cmd_ping_open_t;
   ```
   - **Default Open (`7 B`, `len = 0`)** (`{ 0xA5, 0x01, 0x00, 0x00, 0x00, 0x00, 0x7A }`) remains supported for defaults.
   - **Best-Fit Arena (`ARENA_RANGE` + `AUTO_BORROW`)**: Firmware steps down from `min(max_kb, 30 KiB)` to `min_kb` on ESP8266 (or grants full `max_kb` up to `64 KiB` in CUzeBoxEX/ESP32), automatically falling back to borrowing idle static net DRAM if heap is fragmented.
   - **Overrun-Proof `SHORT_ACK`**: Replies with just **3 bytes** `[0xA6, 0x81, 0x00]` (or 4 bytes `[0xA6, 0xFE, 0x01, COPROC_ERR_ARENA_OOM]` on OOM) at `9600` baud — preventing 2-byte ATmega644 UART RX FIFO overruns — then switches directly to `baud`. The AVR immediately switches `UBRR0` and sends a 3-byte short `PING` (`0xA6 0x01 0x00`) at high speed to read the full 20-byte `coproc_rsp_pong_t` (`arena_cap`, `capabilities`, `ext_caps`) in `~0.13 ms`.
   - **Pipelined Init**: Send `ARENA_RESET`, `FB_CONFIG`, `APU_CONFIG`, etc. with `COPROC_FLAG_NO_ACK | COPROC_FLAG_NO_CRC` followed by one `PING` barrier to cut startup round-trips and flash size.
3. **Shared AVR Bootstrap Header (`custom-firmware/client/un_coproc_boot.h`)**:
   Drop-in ~100-line header implementing open-drain pin release, 3 ms `PD1` BREAK, `SREG`/`cli()`-safe `ucp_boot_open()` / `ucp_boot_open_exact()`, standard 1-byte error codes (`UCP_BOOT_OK=0..4`), and `ucp_boot_send_noack()` / `ucp_boot_barrier()`.
4. **Exit**: Send **`COPROC_CMD_EXIT (0xFF)`** to free all arena/FB/engine DRAM and restore the saved UART baud rate.

### ATmega644 Baud Dividers (`28.636360 MHz`)

| Rate | AVR Registers | ESP8266 Error | Best Use |
|---|---|---|---|
| `894,886 bps` | `U2X0=0, UBRR0=1` | `~0%` | Conservative high-speed fallback |
| `1,789,772 bps` | `U2X0=0, UBRR0=0` (or `U2X0=1, UBRR0=1`) | `-0.67%` | **Recommended default** (`160 cy/byte`, ~`2,983 B`/field) |
| `3,579,545 bps` | `U2X0=1, UBRR0=0` | `+1.59%` | Burst streaming (`80 cy/byte`) during `PA7`-gated VBlank |

Use **`COPROC_CMD_SET_BAUD (0x14)`** (`coproc_cmd_set_baud_t`: `{ uint32_t baud; uint8_t flags; uint8_t reserved[3]; }`, `baud=0` restores saved baud) with `COPROC_FLAG_NO_ACK` to change speed mid-session without dropping back to AT mode.

---

## 2. Packet Framing (`0xA5` and `0xA6`)

### Standard Frame (`0xA5`, 6-byte header + payload + optional 1-byte CRC-8)
```c
typedef struct {
    uint8_t  magic;   /* 0xA5 (COPROC_SYNC_MAGIC) */
    uint8_t  opcode;  /* COPROC_CMD_* or COPROC_RSP_* */
    uint8_t  seq;     /* Rolling sequence byte echoed in reply */
    uint8_t  flags;   /* Bit 0: NO_ACK, Bit 1: CHAIN_CONT, Bit 2: NO_CRC, Bit 3: DEFER_RSP */
    uint16_t length;  /* Little-endian payload bytes (0..2048) */
} coproc_hdr_t;
```
- **CRC-8/MAXIM** (poly `0x8C`, init `0x00`) covers header + payload unless `COPROC_FLAG_NO_CRC` (bit `2`) is set (replies mirror `NO_CRC`).
- **`COPROC_FLAG_NO_ACK` (bit `0`)**: Suppresses `COPROC_RSP_ACK` on write-only commands (`ARENA_LOAD`, `FB_DRAW`, `APU_WRITE`, etc.) to double throughput.
- **`COPROC_FLAG_DEFER_RSP` (bit `3`) + `COPROC_CMD_ASYNC_POLL (0x1D)` / `COPROC_CMD_FRAME_SYNC (0x1E)`**: Executes commands during AVR's `13.2 ms` active scanline display with `0.0 ms` VBLANK stall; `FRAME_SYNC` merges async poll + APU audio + dirty FB strips into ONE packet/frame.
- **`COPROC_CMD_STATE_SNAP (0x1F)`**: Zero-heap two-pass PackBits + IEEE CRC32 save-state snapshot & restore to an arena slot or ESP8266 Flash offset (see [COPROC_EMULATOR_OPTIMIZATION.md](COPROC_EMULATOR_OPTIMIZATION.md)).

### Short Frame (`0xA6`, 3-byte header, `0..255` B payload)
```text
[0xA6][opcode][length_u8][payload...]
```
- Implicitly `NO_CRC` and `seq=0`; saves 4 bytes/packet over CRC-enabled `0xA5`. Replies mirror `0xA6` whenever reply length `<= 255`.

---

## 3. Arena Slots & Batch Chaining

Static assets (fonts, textures, tilemaps, VM code/data, 3D meshes, nav grids, APU samples) live in numbered arena slots loaded once via **`COPROC_CMD_ARENA_LOAD (0x03)`**:

```c
typedef struct {
    uint8_t  slot_id;      /* Slot index (0..COPROC_MAX_ARENA_SLOTS-1) */
    uint8_t  buf_type;     /* COPROC_BUF_* (0x00..0x0D) */
    uint16_t byte_offset;  /* Offset within slot (stream chunks up to ~1 KiB) */
    uint16_t total_bytes;  /* Full allocation size for this slot */
} coproc_cmd_arena_load_t;
```

### Buffer Types (`COPROC_BUF_*`)
`0x00 RAW`, `0x01 TEX_LUT`, `0x02 PLANE_TREE`, `0x03 SEGMENTS_2D`, `0x04 VERTS_3D`, `0x05 PRIMS_3D`, `0x06 SPRITE_SHEET`, `0x07 TILEMAP`, `0x08 VM_CODE`, `0x09 VM_DATA`, `0x0A CPU_MEM`, `0x0B NAV_GRID`, `0x0C APU_DATA`, `0x0D PORTAL_SCENE`.

- **`COPROC_CMD_ARENA_RESET (0x02)`**: Resets all arena slot allocations in one call (`0 B` payload).
- **`COPROC_CMD_PING (0x01)`**: Replies `COPROC_RSP_PONG (0x81)` with protocol version, feature bitmask, `arena_cap`, and `arena_used`.
- **`COPROC_CMD_EXEC_CHAIN (0x04)`**: Executes multiple sub-commands packed as `[opcode, reserved, len_u16_le, payload...]` in a single UART round-trip (only the last sub-command's reply is emitted).

---

## 4. Programmable `PA7` / `GPIO0` Hardware Mux

Beyond default open-drain UART flow control, **`COPROC_CMD_PA7_MODE (0x15)`** and **`COPROC_CMD_PA7_STAGE (0x16)`** repurpose `PA7` for zero-latency scanline/VBlank synchronization:

| Mode | Value | Behavior |
|---|---:|---|
| `COPROC_PA7_FLOW` | `0` | Default open-drain UART pause/resume |
| `COPROC_PA7_TX_ARM` | `1` | Fires a staged `1..128 B` burst (matching ESP8266 UART0 TX FIFO) on `PA7` edge |
| `COPROC_PA7_STEP_TICK` | `2` | Advances step/tick counter on `PA7` edge |
| `COPROC_PA7_IRQ_OUT` | `3` | ESP pulls `PA7` low whenever staged/response data is ready |

Flags: `COPROC_PA7_FLAG_REPEAT` (bit `0`, auto re-arm), `COPROC_PA7_FLAG_RISING` (bit `1`, rising vs falling edge), `COPROC_PA7_FLAG_RAW` (bit `2`, omit `0xA5` header on staged burst).

---

## 5. AVR Client Header (`un_coproc_avr.h`)

Include `custom-firmware/client/un_coproc_avr.h` on the ATmega644 for a zero-dependency streaming TX/RX helper:

```c
#include "uzenet_coproc.h"
#include "un_coproc_avr.h"

static ucp_avr_rx_t rx;
static uint8_t rx_buf[512];

void send_ping(void) {
    ucp_avr_rx_init(&rx, rx_buf, sizeof(rx_buf));
    ucp_avr_tx_frame(COPROC_CMD_PING, 1, COPROC_FLAG_NO_CRC, NULL, 0, my_uart_put, NULL);
    /* Feed incoming UART bytes into ucp_avr_rx_feed(&rx, byte) until UCP_RX_FRAME */
}
```

### Standard Error Codes (`COPROC_RSP_ERROR = 0xFE`)

| Code | Macro | Meaning |
|---:|---|---|
| `0x01` | `COPROC_ERR_BAD_OPCODE` | Unknown opcode |
| `0x02` | `COPROC_ERR_BAD_LENGTH` | Payload shorter/longer than required |
| `0x03` | `COPROC_ERR_BAD_SLOT` | Invalid or unallocated arena slot |
| `0x04` | `COPROC_ERR_ARENA_OOM` | Arena or heap allocation failed |
| `0x05` | `COPROC_ERR_UNSUPPORTED` | Feature disabled in this firmware build |
| `0x06` | `COPROC_ERR_VM_FAULT` | VM division by zero / bad opcode / OOB memory |
| `0x07` | `COPROC_ERR_CPU_FAULT` | Guest CPU fault / unconfigured core |
| `0x09` | `COPROC_ERR_FLASH_RANGE` | Flash address out of bounds or outside `FLASH_SLOT` span |
| `0x0A` | `COPROC_ERR_DECOMP_FAIL` | Corrupt LZ4 / Deflate / PackBits stream |
