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
| **[2D/3D Graphics & 2.5D Portal Renderer](COPROC_GRAPHICS.md)** | `FB_CONFIG` (`1bpp`/`2bpp`/`4bpp`/`8bpp`/`HAM4`), 34 `FB_OP_*` primitives, Tilemaps, TMS9918A/STIC, `PORTAL_RENDER`, readback packing |
| **[3D Math, Physics, AI & Compression](COPROC_COMPUTE.md)** | `WALK_TREE`, `XFORM_PROJECT`, `SORT_INDEX`, `RAY_BATCH`, `COLLIDE_BATCH`, `MATH_BATCH`, `PHYS_BATCH`, A*, Flow Field, FOV, ProcGen, Lightmap, Hash/TRNG, LZ4/Inflate/RLE |
| **[32-Voice APU, Spatial SFX & Voice Chat](COPROC_AUDIO.md)** | 32-voice APU (12 sources incl. SNES BRR4, SID, OPL2, ADPCM), ADSR/Filter/Echo, Pin/DAC, UMX1 Radio, UZMOD, MMIO Bind, Voice Chat & Phone GW |
| **[16-Bit VM, Fibers & `vmcc` C Compiler](COPROC_VM.md)** | `VM_CONFIG`/`VM_STEP`, cooperative fibers, v1 ISA & syscalls, `vmcc.py` Tiny-C compiler, UNOS `.UAP` apps |
| **[Guest CPU Emulation Offload](COPROC_CPUS.md)** | 6502, Z80/SM83, 68000, CP1610, 6809 cores, 4 KiB LRU pager, bank mapping, MMIO logs/hooks, virtual beam clock |
| **[Flash Cache, OTA, Clock & UMX1](COPROC_SYSTEM.md)** | Raw flash & wear-leveled `FLASH_SLOT` cache, dual-slot `FW_OTA`, NTP/RTC `CLOCK`, `UMX_IO` multi-stream tunnel |

---

## 1. Binary Entry, Exit & UART Baud Rates

### Zero-AT Binary Probe Entry (No `AT+COPROC`)
No ASCII AT command is required to enter Coprocessor mode. From any idle UART baud (e.g. `9600` or `115200`), or inside an active PA7 UzeNet session, the client ROM simply sends a **CRC-8-verified `COPROC_CMD_PING (0x01)`** frame (`0xA5 0x01 ...`):

- **Default Open (`7 B`, `len = 0`)**: `0xA5, 0x01, seq, 0x00, 0x00, 0x00, crc8` (e.g. `{ 0xA5, 0x01, 0x00, 0x00, 0x00, 0x00, 0x7A }` for `seq = 0`) — opens with default arena and current baud.
- **Configured Open (`15 B`, `len = 8`)**: `coproc_cmd_ping_open_t`:
  ```c
  #define COPROC_OPEN_FLAG_BORROW_NET (1u << 0)

  typedef struct {
      uint32_t baud;         /* 0 = keep current baud; else switch AFTER PONG TX drains */
      uint16_t arena_bytes;  /* 0 = default; 0xFFFF = 65536 (clamped/OOM > 32 KiB on ESP8266) */
      uint8_t  flags;        /* Bit 0: BORROW_NET (zero-heap borrow of idle 7,360 B un_client) */
      uint8_t  reserved;     /* 0 */
  } coproc_cmd_ping_open_t;
  ```
- **Response**:
  - If Coprocessor firmware is present and the arena fits: enters standalone mode, replies **`COPROC_RSP_PONG (0x81)`** at the current baud, drains TX, and switches to `baud` if non-zero.
  - If the requested `arena_bytes` exceeds available RAM: stays inactive and replies `COPROC_RSP_ERROR (COPROC_ERR_ARENA_OOM)` at the current baud so multi-tier callers can immediately retry a smaller size.
  - If no Coprocessor is present (or stock AT firmware): no `PONG` reply arrives.
- **Exit**: Send **`COPROC_CMD_EXIT (0xFF)`** to free all arena/FB/engine DRAM and restore the saved UART baud rate.
- **AVR helper**: `ucp_avr_tx_open(seq, baud, arena_bytes, open_flags, put_fn, user)` in `un_coproc_avr.h`.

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
    uint8_t  flags;   /* Bit 0: NO_ACK, Bit 1: CHAIN_CONT, Bit 2: NO_CRC */
    uint16_t length;  /* Little-endian payload bytes (0..2048) */
} coproc_hdr_t;
```
- **CRC-8/MAXIM** (poly `0x8C`, init `0x00`) covers header + payload unless `COPROC_FLAG_NO_CRC` (bit `2`) is set (replies mirror `NO_CRC`).
- **`COPROC_FLAG_NO_ACK` (bit `0`)**: Suppresses `COPROC_RSP_ACK` on write-only commands (`ARENA_LOAD`, `FB_DRAW`, `APU_WRITE`, etc.) to double throughput.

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
