# UzeNet Coprocessor (`CONFIG_UN_COPROC`)

Opt-in, fixed-firmware coprocessor shared identically between the ESP8266/ESP32-C3 firmware (`custom-firmware/src/uzenet_coproc*.c`, `custom-firmware/firmware/un_coproc.inc`) and `cuzebox-ex` (`third_party/uzenet/`, `cu_esp_coproc.inc`, gated behind `CU_ESP_AT_FW_UZENET`).

Design goals:
- **Single official firmware** (no per-game Xtensa RAM uploads) so CUEX keeps exact high-level parity.
- **Zero static arena/framebuffer/engine DRAM** while idle — all large buffers are lazily allocated and freed on `COPROC_CMD_EXIT` / `COPROC_PA7_FLOW`.
- **Targets shipped UzeNet PCBs** (`PD0`/`PD1` UART + `PA7`/`GPIO0`). No mandatory `HSPI`.
- **Reuses UzeNet networking** via idle-boundary `0x7E`/`0xA5` UART muxing (no duplicate raw UDP stack).
- **Generic 8-bit primitives** (SM83 CPU mode flag, declarative pager bank mapper, MMIO write-trap log, planar 2bpp/4bpp tilemap + OAM sprite blitter) instead of hardcoded console emulators.

## Footprint (ESP8266 Xtensa LX106, `-std=c99 -Os -mlongcalls`)
| Object | `.text`/`.rodata`/`.literal` | `.data`/`.bss` |
| :--- | ---: | ---: |
| `uzenet_coproc.o` | `37,706 B` | `0 B` |
| `uzenet_coproc_cpu.o` | `22,458 B` | `0 B` |
| **Total** | **`60,164 B` (~58.8 KiB)** | **`0 B`** |

Measured on real linked ESP8266 `--nano --coproc --lan-room --unmux` builds (IPv6 still enabled):
- **1 MiB single-slot (all-in w/ `--boot6`, optimized)**: **`840,720 B` / `851,968 B` app slot → `11,248 B` (~11.0 KiB) free** (down from `841,376 B`, `-656 B` linked flash; `CONFIG_UN_BOOT6_HOST=y`, `CONFIG_UN_BOOT6_HTTP=y`; includes `UMX_IO` bridge, `borrow_net`, extended Z80, and `PACKED_2BPP`/`DIRTY_RLE`/`CLIP`/`BLIT_COPY`/`GLYPH_RUN`). All five core `.o` files have `0 B` `.data`/`.bss`.
- **1 MiB single-slot (without `--boot6`, prior to `UMX_IO` bridge)**: **`796,240 B` / `851,968 B` app slot → `55,728 B` (~54.4 KiB) free**.
- **2 MiB dual-OTA (without `--boot6`, prior to `UMX_IO` bridge)**: **`840,064 B` / `917,504 B` app slot → `77,440 B` (~75.6 KiB) free** (ELF: `text=735,606 B`, `data=104,368 B`, `bss=31,352 B`).
- Optional `--no-ipv6` reclaims an additional `~15.9 KiB` if ever needed.
- See [OS_RUNTIME.md](OS_RUNTIME.md) for the minimal ATmega644 OS runtime contract (`borrow_net`, `AT+UNMUX`, and `COPROC_CMD_UMX_IO`).

## Entry, Exit & UART Muxing
- Query: `AT+COPROC?` → `+COPROC:1,1` / `OK`
- Standalone enter: `AT+COPROC=<mode>[,<baud>[,<arena_bytes>[,<borrow_net>]]]` (`mode=1` UART; `mode=0` exits)
  - `borrow_net=1` borrows idle static `un_client` (`7,360 B`) directly as the arena with zero heap allocation (`uc_reset(&un_client)` on exit; falls back to heap under `CONFIG_UN_LAZY_CLIENT`).
  - `"\r\nOK\r\n"` is emitted raw **before** activating the TX fence (`ucp_active = true`).
  - `baud` switches UART after `uart_wait_tx_done()`; `COPROC_CMD_EXIT` restores saved baud.
- Online muxing (inside an active PA7 UzeNet session): a `0xA5` byte when `un_session.rx.count == 0 && !(un_session.rx.flags & 2)` routes that frame to the coprocessor (`8 KiB` ESP / `16 KiB` CUEX online arena).

### ATmega644 Baud Dividers (`28,636,360 Hz`)
| Rate | AVR | ESP8266 (`80 MHz`) | Notes |
| :--- | :--- | :--- | :--- |
| `894,886 bps` | `U2X0=0, UBRR0=1` | `~0%` err | Safe fallback |
| `1,789,772 bps` | `U2X0=0, UBRR0=0` (or `U2X0=1, UBRR0=1`) | `-0.67%` err | 160 cyc/byte, ~2,983 B/field |
| `3,579,545 bps` | `U2X0=1, UBRR0=0` | `+1.59%` err | 80 cyc/byte, ideal for `PA7`-gated blanking bursts |

Use `COPROC_CMD_SET_BAUD` with `COPROC_FLAG_NO_ACK` to switch mid-session without waiting on `AT+UART`.

## Framing (`0xA5` / `0xA6`)
Standard 6-byte little-endian header + payload (`0..2048 B`) + optional 1-byte CRC-8/MAXIM (poly `0x8C`, init `0x00`):
- Header: `magic=0xA5`, `opcode`, `seq`, `flags`, `length (u16 LE)`
- `flags`: bit 0 `COPROC_FLAG_NO_ACK`, bit 1 `COPROC_FLAG_CHAIN_CONT`, bit 2 `COPROC_FLAG_NO_CRC` (omits footer and mirrors in replies).

Short 3-byte header (`0xA6`, implicitly `NO_CRC`, `seq=0`, replies mirror `0xA6` when `len <= 255`):
- Header: `magic=0xA6`, `opcode`, `length (u8, 0..255)` (saves 4 B/frame vs CRC-enabled `0xA5`, accepted at idle `0x7E` mux boundaries).

## Command Families (`include/uzenet_coproc.h`)
- **System / Arena / Link**: `PING` (`0x01`), `ARENA_RESET` (`0x02`), `ARENA_LOAD` (`0x03`), `EXEC_CHAIN` (`0x04`), `SET_BAUD` (`0x14`), `PA7_MODE` (`0x15`: `FLOW`/`TX_ARM`/`STEP_TICK`/`IRQ_OUT`), `PA7_STAGE` (`0x16`, up to `128 B`), `EXIT` (`0xFF`).
- **3D / 2D / AI / Crypto / Compression**: `WALK_TREE` (`0x05`), `XFORM_PROJECT` (`0x06`, near-plane clip), `SORT_INDEX` (`0x07`), `RAY_BATCH` (`0x08`), `COLLIDE_BATCH` (`0x09`), `MATH_BATCH` (`0x0A`), `SPATIAL_SFX` (`0x0B`), `PATHFIND` (`0x0C`), `STATE_HASH` (`0x0D`, FNV-1a + TRNG), `DECOMPRESS` (`0x0E`, LZ4), `SPAN_WALLS` (`0x0F`), `FLOW_FIELD` (`0x12`), `GRID_FOV` (`0x13`), `INFLATE` (`0x17`, RFC 1951 raw Deflate).
- **Framebuffer**: `FB_CONFIG` (`0x20`, incl. `COPROC_FB_FLAG_PACKED_2BPP = 1<<5` storing 4 px/byte MSB-first so `288×216` / `320×200` fits inside the `16 KiB` FB cap), `FB_DRAW` (`0x21`: `CLEAR`/`RECT`/`LINE`/`TRI_FLAT`/`SPRITE`/`TILEMAP`/`MODE7`/`FLOOD_FILL`/`CIRCLE`/`TRI_Z`/`BLEND_STATE`/`ROTOZOOM` — RGB332 `ALPHA50`/`ALPHA25`/`ALPHA75`/`ADD`/`SUB`/`MUL_TINT`/`BAYER50`/`SILHOUETTE`/`XOR` + Q16.16 inverse-mapped affine sprite blit — plus `CLIP` `0x0D`, `BLIT_COPY` `0x0E`, `GLYPH_RUN` `0x0F`, and the batched textured raster ops `COL_CLIP`..`LIGHT_TABLE` `0x10`–`0x14`), `FB_READ_LINES` (`0x22`: `1/2/4/8BPP`/`HAM4` × `RAW`/`RLE`/`XOR_RLE`/`DIRTY_XOR`/`BTC4`/`DIRTY_RLE` `0x05`/`CCC` `0x06` + `EVEN`/`ODD`/`DELTA`), `FB_SAMPLE` (`0x23`), `FB_TILE_BLIT` (`0x24`, generic 1/2/4bpp planar tilemap + OAM sprites with `XFLIP`/`YFLIP`/`BG_PRI`/`SPR_PAL_B4` OBP1/8×16/`x_start`/`x_count`/`attr_off`), `FB_BLIT_BITMAP` (`0x25`, generic 1/2/4bpp raw VRAM blitter supporting `LINEAR`, `CELL8`, `APPLE_HGR` 7px/byte+artifact, and `SPEC_192`+attr).
  - **Packed 2bpp GUI Primitives (`COPROC_FB_FLAG_PACKED_2BPP` + `0 B` shadow FB)**:
    - `COPROC_FB_FLAG_PACKED_2BPP` (`1u << 5` on `FB_CONFIG`): stores 4 pixels/byte MSB-first (`width` divisible by 4, e.g. `288×216 = 15,552 B <= 16,384 B`) directly matching 2bpp SPI RAM byte order; tracks dirty scanlines in a 32-byte bitmask (`fb_dirty_rows[32]`, up to 256 rows, `0 B` shadow FB).
    - `COPROC_FB_PACK_DIRTY_RLE` (`0x05` on `FB_READ_LINES`): emits a `ceil(line_count/8)` dirty-row bitmask followed by `RLE`-compressed scanlines only for dirty rows in `[start_line, start_line + line_count)` and clears their dirty bits as they are read.
    - `COPROC_FB_OP_CLIP` (`0x0D`, `coproc_fb_op_clip_t`): sets scissor rect `(x, y, w, h)` for subsequent `FB_DRAW` ops (`w==0 || h==0` resets to full FB).
    - `COPROC_FB_OP_BLIT_COPY` (`0x0E`, `coproc_fb_op_blit_copy_t`): overlap-safe intra-framebuffer rectangle copy `(sx, sy) -> (dx, dy, w, h)` for window drags and scrolling.
    - `COPROC_FB_OP_GLYPH_RUN` (`0x0F`, `coproc_fb_op_glyph_run_t` + `count` byte IDs): renders a string of 1bpp glyphs or icons from an arena `font_slot` (`COPROC_GLYPH_FLAG_OPAQUE = 1<<0`, `COPROC_GLYPH_FLAG_COLMAJ = 1<<1` for column-major fonts like `5×7`, or row-major for `16×16` icons).
    - Batched textured raster ops, generic building blocks for software 2.5D/3D renderers (`coproc_fb_op_*` in `uzenet_coproc.h`). Each op carries a batch of runs and counts as one op for VM `SYS FB_DRAW` fuel. All honour `CLIP` and the blend state; older firmware answers `COPROC_ERR_BAD_OPCODE`, so clients probe instead of using a capability bit (all 32 are taken).
      - `COL_CLIP` (`0x10`): per-column `[top, bottom)` clip buffer (`OPEN`/`SET`/`INTERSECT`), allocated on first use and reset by `FB_CONFIG`. Ops with `COPROC_RASTER_COLCLIP` stay inside it (portal windows, sprite occlusion).
      - `TEX_COLUMNS` (`0x11`): vertical runs from a column-major texture (`1 << log2_h` rows), Q16.16 `v0`/`dv`, rows wrap (walls).
      - `TEX_SPANS` (`0x12`): horizontal runs from a row-major `2^w × 2^h` texture, Q16.16 `u0`/`v0`/`du`/`dv`, both wrap (floors, ceilings).
      - `SPRITE_SCALED` (`0x13`): a sheet region scaled to `dst_w × dst_h`, nearest sampling at pixel centres, `FLIP_X` (billboards).
      - `LIGHT_TABLE` (`0x14`): selects `count` 256-byte remap tables in a slot; ops with `COPROC_RASTER_LIGHT` draw `table[min(light, count-1)][texel]` (shading, fog, tints).
      - `COPROC_RASTER_TRANSPARENT` skips texel `0`.
    - `COPROC_FB_PACK_CCC` (`0x06` on `FB_READ_LINES`): `BTC4` blocks in the UzenetTube CCC kernel's row layout (`fg/bg` pairs, then `pat_hi`, then `pat_lo`; MSB = leftmost pixel), so an AVR can write the bytes straight into its SPI RAM framebuffer. Whole block rows only; `start_line` must be a multiple of 4.
- **Execution Engines (mutually exclusive `exec` union)**:
  - Bytecode VM: `VM_CONFIG`/`VM_STEP`/`VM_FIBER_CTL`/`VM_FIBER_STEP` (`0x30–0x33`). Standard v1 ISA includes packed `Z/N/V/C` flags (`72 B` state, `0 B` overhead), `ADDI` (`OP_SYS` with `rd=1..15`), `SYS_FB_DRAW` (`SYS 0x02`: non-recursive `COPROC_FB_OP_*` display-list flush from `VM_DATA`, `r1=off`, `r2=len` → `r1=err`), `BR` unsigned/overflow conditions (`7..14`: `LO`/`HS`/`HI`/`LS`/`MI`/`PL`/`VS`/`VC`), `BIT` ops `9..15` (`MUL`/`SDIV`/`UDIV`/`SMOD`/`UMOD`/`SXTB`/`ZXTH`), and `CALL` extended ops `3..13` (2-word signed `int16_t` offset `LD8`/`LD16`/`LD32`/`ST8`/`ST16`/`ST32`/`LD8S`/`LD16U`, 3-word `LDI32`, 2-word `BR16`, and 2-word `CALL16`). No extra capability bit is used. `tools/vmcc/` compiles a C subset to it; see [tools/vmcc/README.md](tools/vmcc/README.md).
  - Guest CPUs: `CPU_CONFIG` (`0x40`, incl. `COPROC_CPU_CFG_SM83` for Z80), `CPU_STEP` (`0x41`), `CPU_IRQ` (`0x42`), `CPU_PAGER` (`0x43`, 4 KiB LRU `FLASH`/`HOST`), `CPU_PAGE_LOAD` (`0x44`), `CPU_MMIO` (`0x45`, 32 B mailbox), `CPU_BANK_MAP` (`0x46`, up to 4 declarative bank-switch rules w/ `ZERO_IS_1`/`SWALLOW_WR`), `CPU_MMIO_LOG` (`0x47`, lazy 64-entry trap ring w/ `PASS_THROUGH`/`DRAIN`/`TRAP_READS`/`Z80_IO` → `COPROC_RSP_MMIO_LOG` `0xC1`, or `COPROC_MMIO_LOG_COMPACT` when `log_hi - log_lo <= 255` → `COPROC_RSP_MMIO_LOG_COMPACT` `0xC2` with 2 B `{off, val}` entries).
  - Exact Z80 and SM83 `DAA` (`0x27`) supported.
  - Extended Z80 opcode coverage (with `sm83_mode` kept isolated): `RLCA`/`RRCA`/`RLA`/`RRA`, `EX (SP),HL`, `LD SP,HL`, `ED` (`ADC`/`SBC HL,rr`, `RLD`/`RRD`, `LDD`/`LDDR`, `CPI`/`CPIR`/`CPD`/`CPDR`, `INI`/`INIR`/`IND`/`INDR`, `OUTI`/`OTIR`/`OUTD`/`OTDR`), and `DD`/`FD` (`IX`/`IY+d` + full `DDCB`/`FDCB` bit/shift/rotate).
- **Flash Store (callback-backed)**: `FLASH_INFO`/`FLASH_WRITE`/`FLASH_LOAD` (`0x50–0x52`).
- **`UMX1` Bridge (callback-backed, `COPROC_CAP_UMX_BRIDGE`)**: `UMX_IO` (`0x60`) → `RSP_UMX_IO` (`0xE0`) — `POLL`/`OPEN`/`CLOSE`/`RESET`/`SEND` with raw binary payloads up to `256 B` while standalone `AT+COPROC` fences AT text writes (backed by a lazy 4-slot event FIFO, `0 B` idle; verified live in headless `cuzebox-ex` ↔ `server/umx_helper.py` → `PASS 0x7F` at frame 91, incl. `borrow_net` and binary `0x00` byte echo).

## AVR Client & Verification
- Header-only zero-heap ATmega644 helper: `client/un_coproc_avr.h` (streaming `0xA5`/`0xA6` TX/RX, `NO_CRC`, optional `UCP_AVR_CRC8_FAST=1` 256 B `PROGMEM` CRC-8 LUT, `RLE`/`DIRTY_XOR`/`BTC4` decoders, `895k`/`1.79M`/`3.58M` baud helpers, open-drain `PA7` pulse, constant-cycle `RXC0` poll, `MMIO_LOG` + compact `{off, val}` mixer dispatchers).
- Tests:
  - `tests/test_coproc.c` (22 suites: core, `0xA6` short frames, VM/fibers, 6502/Z80/68000/SM83/`DAA`, pager, bank mapper, `MMIO_LOG` + compact drain, planar tile blit, `DIRTY_XOR`/`BTC4`, Deflate stored/fixed/dynamic Huffman, RGB332 blend/rotozoom, extended Z80 `IX`/`IY+d`/`DDCB`/`ED` opcodes, packed 2bpp GUI FB, `COPROC_CMD_UMX_IO` bridge, and the textured raster ops + `CCC` pack).
  - `tests/test_coproc_client.c` (7 end-to-end `un_coproc_avr.h` ↔ `uzenet_coproc.c` loopback tests, incl. `0xA6`, compact `MMIO_LOG`, and `UCP_AVR_CRC8_FAST=1` LUT equivalence).
  - `tests/avr_coproc_probe.c` (`2,420 B` default / `2,750 B` w/ `PROGMEM` CRC-8 LUT, `768 B` BSS).
  - `tests/avr_coproc_smoke.c` (`6,512 B` text / `100 B` data / `399 B` bss, 14-stage live `cuzebox-ex --headless` ROM verifying `AT+COPROC`, `PING`, `DIRTY_XOR`, `1.79M`/`3.58M` `UBRR0=0` UART, `PA7` `TX_ARM` + `IRQ_OUT`, `SM83` + `MMIO_LOG`, `FB_TILE_BLIT` + `BTC4`, simulated latency via `Timer1`, `0xA6` short frames + compact 2 B `MMIO_LOG`, and clean `EXIT` → `PASS 0xFF 0x3F`).

## Build & Sync Scripts
- Sync to CUEX: `python3 custom-firmware/tools/sync_emulator.py <path-to-cuzebox-ex>` (excludes the 5 ESP-only `.c` files).
- 1 MiB firmware build (requires pinned ESP-AT checkout): `python3 custom-firmware/tools/build_firmware.py --single-slot-1m --coproc --output <dir>`.
- `cuzebox-ex` uses a rough emulator-only 160 MHz cycle model in `cu_esp_coproc.inc` (deferred reply queue, `IRQ_OUT` held busy while pending, pipelined replies chained cumulatively). Calibrate constants against real ESP8266 hardware once flashed.
