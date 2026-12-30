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

Measured on real linked ESP8266 `--nano --deferred-link --coproc --boot6 --lan-room --unmux` builds (with `CONFIG_UN_VOICE=y` and `CONFIG_UN_NO_IPV6=y` auto-enabled under `--coproc`):
- **2 MiB dual-OTA (all-in w/ `--boot6 --uart0-fast`, `+VOICE`, `+NO_IPV6`)**: **`916,160 B` / `917,504 B` (`0xE0000`) app slot → `1,344 B` free**.
- **2 MiB dual-OTA (all-in w/ `--boot6`, without `--uart0-fast`, `+VOICE`, `+NO_IPV6`)**: **`912,752 B` / `917,504 B` app slot → `4,752 B` free**.
- **1 MiB single-slot (all-in w/ `--boot6 --uart0-fast`, `+VOICE`, `+NO_IPV6`)**: **`829,328 B` / `851,968 B` (`0xD0000`) app slot → `22,640 B` free**.
- **2 MiB dual-OTA (without `--boot6`, w/ `--uart0-fast`, `+VOICE`, IPv6 still enabled)**: **`874,720 B` / `917,504 B` app slot → `42,784 B` free**.
- See [OS_RUNTIME.md](OS_RUNTIME.md) for the minimal ATmega644 OS runtime contract (`borrow_net`, `AT+UNMUX`, and `COPROC_CMD_UMX_IO`).

## IPv6 Runtime Stub (`CONFIG_UN_NO_IPV6`) & Fitting Voice in 2 MiB OTA
- **Why IPv6 was disabled under `--coproc`:** On 2 MiB dual-OTA chips, each app slot (`ota_0`/`ota_1`) is fixed at `0xE0000` (`917,504 B`). With the full coprocessor (`uzenet_coproc.c` + `uzenet_coproc_cpu.c` 6502/Z80/6809/68K/CP1610 + `FLASH_SLOT`), Bootloader 6 host (`--boot6`), `AT+USEROTA`/`http_parser`, LAN Room, UMX1, and deferred link, the 2 MiB image with IPv6 enabled already sat at `916,192 B` (`1,312 B` free without `--uart0-fast`, or `919,600 B` / `-2,096 B` over with `--uart0-fast`). Adding `CONFIG_UN_VOICE` (`un_voice_core.c` + `ucp_voice_*`, `~11.2 KiB`) exceeded the 2 MiB OTA slot by `9,936 B` (`13,440 B` with `--uart0-fast`).
- **How it was made to work safely (ABI-safe stub instead of `CONFIG_LWIP_IPV6=n`):**
  - Disabling `CONFIG_LWIP_IPV6` directly fails to compile in `esp-idf/components/lwip/lwip/src/core/dns.c` (`dnsserver.type = IPADDR_TYPE_V4;` does not exist when `LWIP_IPV6=0`) and, more importantly, breaks binary ABI compatibility with Espressif's prebuilt `libesp8266_at_core.a` blob, which hard-references `ip6addr_ntoa`, `ip_addr_any_type`, and `tcpip_adapter_get_ip6_*` and was compiled against the 20-byte `ip_addr_t` union and IPv6-sized `struct netif`.
  - Instead, `CONFIG_UN_NO_IPV6` (`firmware/Kconfig`) keeps `CONFIG_LWIP_IPV6=y` and `ip6_addr.c` untouched so every shared struct (`ip_addr_t`, `struct netif`, `tcp_pcb`, `udp_pcb`) stays 100% binary-ABI-identical to `libesp8266_at_core.a`, while `tools/feature_overlay.py` wraps `ip6.c`, `nd6.c`, `mld6.c`, `icmp6.c`, and `ethip6.c` with `#ifdef CONFIG_UN_NO_IPV6` minimal no-op/drop stubs (`pbuf_free(p)` on RX, `ERR_RTE`/`NULL`/no-op on TX/timers/MLD6/ND6, retaining `un_mld6_feature_policy` as a no-op). This reclaims **`~14.8 KiB` of flash** and **`~600 B` of `.dram0.bss`** with zero AT-core ABI risk, letting both `CONFIG_UN_VOICE=y` and `CONFIG_UN_UART0_FAST=y` fit inside the `917,504 B` 2 MiB OTA slot.
  - Non-coproc (AT-only) builds leave `CONFIG_UN_NO_IPV6` disabled and retain full IPv6 by default.
- **How to undo / re-enable full IPv6:**
  - **Per-build override (zero code edits):** Pass `--ipv6` to `tools/build_firmware.py` (sets `# CONFIG_UN_NO_IPV6 is not set`). Because `CONFIG_UN_NO_IPV6` is purely preprocessor-gated inside the overlay, rebuilding immediately restores the full upstream lwIP IPv6/ND6/MLD6/ICMPv6/ethip6 stack (if building 2 MiB `--coproc --boot6`, pair `--ipv6` with `--no-voice` or free ~14 KiB elsewhere so the image fits the `917,504 B` OTA slot).
  - **Permanent default revert:** In `tools/build_firmware.py`, change `no_ipv6 = args.no_ipv6 if args.no_ipv6 is not None else bool(args.coproc)` to `no_ipv6 = bool(args.no_ipv6)` (keeping `--no-ipv6` opt-in). To remove the overlay entirely, revert commit `cf3a4c67` (`tools/feature_overlay.py`, `tools/build_firmware.py`, `tools/package_firmware.py`, `firmware/Kconfig`).

## Entry, Exit & UART Muxing
- **Zero-AT Binary Probe Entry** (replaces legacy `AT+COPROC`): send a CRC-8-verified `COPROC_CMD_PING` (`0xA5 0x01`) frame (`len=0` for defaults, or `len=8` `coproc_cmd_ping_open_t` `{ baud, arena_bytes, flags, 0 }` with `COPROC_OPEN_FLAG_BORROW_NET` bit 0).
  - `COPROC_OPEN_FLAG_BORROW_NET` borrows idle static `un_client` (`7,360 B`) directly as the arena with zero heap allocation (`uc_reset(&un_client)` on exit; falls back to heap under `CONFIG_UN_LAZY_CLIENT`).
  - `COPROC_RSP_PONG` is emitted at the current baud before switching UART to `baud` (if non-zero); `COPROC_CMD_EXIT` restores saved baud.
  - Binary diagnostics (`COPROC_CMD_DIAG = 0x59`) and `COPROC_CMD_FW_INFO = 0x56` replace legacy `AT+UNDIAG?`.
- Online muxing (inside an active PA7 UzeNet session): a `0xA5` or `0xA6` byte when `un_session.rx.count == 0 && !(un_session.rx.flags & 2)` routes that frame to the coprocessor (`12 KiB → 8 KiB → 1 KiB` graceful ESP8266 fallback ladder / `16 KiB` CUEX online arena).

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
- `flags`: bit 0 `COPROC_FLAG_NO_ACK`, bit 1 `COPROC_FLAG_CHAIN_CONT`, bit 2 `COPROC_FLAG_NO_CRC` (omits footer and mirrors in replies), bit 3 `COPROC_FLAG_DEFER_RSP` (executes during active video & caches reply for `COPROC_CMD_ASYNC_POLL = 0x1D`).

Short 3-byte header (`0xA6`, implicitly `NO_CRC`, `seq=0`, replies mirror `0xA6` when `len <= 255`):
- Header: `magic=0xA6`, `opcode`, `length (u8, 0..255)` (saves 4 B/frame vs CRC-enabled `0xA5`, accepted at idle `0x7E` mux boundaries).

## Detailed Subsystem Guides
- [Overview, Transport, PA7 Mux & Arena](docs/coproc/COPROC_OVERVIEW.md)
- [2D/3D Graphics, Tilemaps & 2.5D Portal Renderer](docs/coproc/COPROC_GRAPHICS.md)
- [3D Math, Physics, AI & Compression](docs/coproc/COPROC_COMPUTE.md)
- [32-Voice APU, Spatial SFX & Voice Chat](docs/coproc/COPROC_AUDIO.md)
- [16-Bit VM, Fibers & `vmcc` C Compiler](docs/coproc/COPROC_VM.md)
- [Guest CPU Emulation Offload](docs/coproc/COPROC_CPUS.md)
- [Emulator Efficiency Primitives & Flags](docs/coproc/COPROC_EMULATOR_OPTIMIZATION.md)
- [Flash Cache, OTA, Clock & UMX1 Tunnel](docs/coproc/COPROC_SYSTEM.md)

## Command Families (`include/uzenet_coproc.h`)
- **System / Arena / Link**: `PING` (`0x01`), `ARENA_RESET` (`0x02`), `ARENA_LOAD` (`0x03`), `EXEC_CHAIN` (`0x04`), `SET_BAUD` (`0x14`), `PA7_MODE` (`0x15`: `FLOW`/`TX_ARM`/`STEP_TICK`/`IRQ_OUT`), `PA7_STAGE` (`0x16`, up to `128 B`), `EXIT` (`0xFF`).
- **3D / 2D / AI / Crypto / Compression**: `WALK_TREE` (`0x05`), `XFORM_PROJECT` (`0x06`, near-plane clip), `SORT_INDEX` (`0x07`), `RAY_BATCH` (`0x08`), `COLLIDE_BATCH` (`0x09`), `MATH_BATCH` (`0x0A`), `SPATIAL_SFX` (`0x0B`), `PATHFIND` (`0x0C`), `STATE_HASH` (`0x0D`, FNV-1a + TRNG), `DECOMPRESS` (`0x0E`, LZ4), `SPAN_WALLS` (`0x0F`), `PORTAL_RENDER` (`0x10`, `COPROC_CAP_PORTAL_3D`: generic 2.5D BSP + frustum/AABB + projection + portal-aperture HLR supporting Compact 9B/2B/6B/4B and Standard 12B/4B/8B/8B scenes, `OUT_WIRE_LINES` → `COPROC_RSP_LINE_LIST` `0x90`, `OUT_FB_WIRE`/`SOLID`/`TEXTURED` with optional solid `OUTLINE`, `DITHER`, `WRITE_Z`, column-major 1/2/4/8bpp low-res wall textures, perspective-correct `TEX_FLATS` floors/ceilings, cylindrical parallax `sky_slot` skybox, `OUT_WALL_SPANS`, and depth-clipped billboards), `FLOW_FIELD` (`0x12`), `GRID_FOV` (`0x13`), `INFLATE` (`0x17`, RFC 1951 raw Deflate).
- **Framebuffer**: `FB_CONFIG` (`0x20`, incl. `COPROC_FB_FLAG_PACKED_2BPP = 1<<5` storing 4 px/byte MSB-first so `288×216` / `320×200` fits inside the `16 KiB` FB cap), `FB_DRAW` (`0x21`: `CLEAR`/`RECT`/`LINE`/`TRI_FLAT`/`SPRITE`/`TILEMAP`/`MODE7`/`FLOOD_FILL`/`CIRCLE`/`TRI_Z`/`BLEND_STATE`/`ROTOZOOM` — RGB332 `ALPHA50`/`ALPHA25`/`ALPHA75`/`ADD`/`SUB`/`MUL_TINT`/`BAYER50`/`SILHOUETTE`/`XOR` + Q16.16 inverse-mapped affine sprite blit — plus `CLIP` `0x0D`, `BLIT_COPY` `0x0E`, `GLYPH_RUN` `0x0F`), `FB_READ_LINES` (`0x22`: `1/2/4/8BPP`/`HAM4` × `RAW`/`RLE`/`XOR_RLE`/`DIRTY_XOR`/`BTC4`/`DIRTY_RLE` `0x05` + `EVEN`/`ODD`/`DELTA`), `FB_SAMPLE` (`0x23`), `FB_TILE_BLIT` (`0x24`, generic 1/2/4bpp planar tilemap + OAM sprites with `XFLIP`/`YFLIP`/`BG_PRI`/`SPR_PAL_B4` OBP1/8×16/`x_start`/`x_count`/`attr_off`), `FB_BLIT_BITMAP` (`0x25`, generic 1/2/4bpp raw VRAM blitter supporting `LINEAR`, `CELL8`, `APPLE_HGR` 7px/byte+artifact, and `SPEC_192`+attr).
  - **Packed 2bpp GUI Primitives (`COPROC_FB_FLAG_PACKED_2BPP` + `0 B` shadow FB)**:
    - `COPROC_FB_FLAG_PACKED_2BPP` (`1u << 5` on `FB_CONFIG`): stores 4 pixels/byte MSB-first (`width` divisible by 4, e.g. `288×216 = 15,552 B <= 16,384 B`) directly matching 2bpp SPI RAM byte order; tracks dirty scanlines in a 32-byte bitmask (`fb_dirty_rows[32]`, up to 256 rows, `0 B` shadow FB).
    - `COPROC_FB_PACK_DIRTY_RLE` (`0x05` on `FB_READ_LINES`): emits a `ceil(line_count/8)` dirty-row bitmask followed by `RLE`-compressed scanlines only for dirty rows in `[start_line, start_line + line_count)` and clears their dirty bits as they are read.
    - `COPROC_FB_OP_CLIP` (`0x0D`, `coproc_fb_op_clip_t`): sets scissor rect `(x, y, w, h)` for subsequent `FB_DRAW` ops (`w==0 || h==0` resets to full FB).
    - `COPROC_FB_OP_BLIT_COPY` (`0x0E`, `coproc_fb_op_blit_copy_t`): overlap-safe intra-framebuffer rectangle copy `(sx, sy) -> (dx, dy, w, h)` for window drags and scrolling.
    - `COPROC_FB_OP_GLYPH_RUN` (`0x0F`, `coproc_fb_op_glyph_run_t` + `count` byte IDs): renders a string of 1bpp glyphs or icons from an arena `font_slot` (`COPROC_GLYPH_FLAG_OPAQUE = 1<<0`, `COPROC_GLYPH_FLAG_COLMAJ = 1<<1` for column-major fonts like `5×7`, or row-major for `16×16` icons).
- **Execution Engines (mutually exclusive `exec` union)**:
  - Bytecode VM: `VM_CONFIG`/`VM_STEP`/`VM_FIBER_CTL`/`VM_FIBER_STEP` (`0x30–0x33`). Standard v1 ISA includes packed `Z/N/V/C` flags (`72 B` state, `0 B` overhead), `ADDI` (`OP_SYS` with `rd=1..15`), `SYS_FB_DRAW` (`SYS 0x02`: non-recursive `COPROC_FB_OP_*` display-list flush from `VM_DATA`, `r1=off`, `r2=len` → `r1=err`), `BR` unsigned/overflow conditions (`7..14`: `LO`/`HS`/`HI`/`LS`/`MI`/`PL`/`VS`/`VC`), `BIT` ops `9..15` (`MUL`/`SDIV`/`UDIV`/`SMOD`/`UMOD`/`SXTB`/`ZXTH`), and `CALL` extended ops `3..13` (2-word signed `int16_t` offset `LD8`/`LD16`/`LD32`/`ST8`/`ST16`/`ST32`/`LD8S`/`LD16U`, 3-word `LDI32`, 2-word `BR16`, and 2-word `CALL16`). No extra capability bit is used. `tools/vmcc/` compiles a C subset to it; see [tools/vmcc/README.md](tools/vmcc/README.md).
  - Guest CPUs: `CPU_CONFIG` (`0x40`, incl. `COPROC_CPU_CFG_SM83` for Z80), `CPU_STEP` (`0x41`), `CPU_IRQ` (`0x42`), `CPU_PAGER` (`0x43`, 4 KiB LRU `FLASH`/`HOST`), `CPU_PAGE_LOAD` (`0x44`), `CPU_MMIO` (`0x45`, 32 B mailbox), `CPU_BANK_MAP` (`0x46`, up to 4 declarative bank-switch rules w/ `ZERO_IS_1`/`SWALLOW_WR`), `CPU_MMIO_LOG` (`0x47`, lazy 64-entry trap ring w/ `PASS_THROUGH`/`DRAIN`/`TRAP_READS`/`Z80_IO` → `COPROC_RSP_MMIO_LOG` `0xC1`, or `COPROC_MMIO_LOG_COMPACT` when `log_hi - log_lo <= 255` → `COPROC_RSP_MMIO_LOG_COMPACT` `0xC2` with 2 B `{off, val}` entries).
  - Exact Z80 and SM83 `DAA` (`0x27`) supported.
  - Extended Z80 opcode coverage (with `sm83_mode` kept isolated): `RLCA`/`RRCA`/`RLA`/`RRA`, `EX (SP),HL`, `LD SP,HL`, `ED` (`ADC`/`SBC HL,rr`, `RLD`/`RRD`, `LDD`/`LDDR`, `CPI`/`CPIR`/`CPD`/`CPDR`, `INI`/`INIR`/`IND`/`INDR`, `OUTI`/`OTIR`/`OUTD`/`OTDR`), and `DD`/`FD` (`IX`/`IY+d` + full `DDCB`/`FDCB` bit/shift/rotate).
- **Flash Store (callback-backed)**: `FLASH_INFO`/`FLASH_WRITE`/`FLASH_LOAD` (`0x50–0x52`).
- **`UMX1` Bridge (callback-backed, `COPROC_CAP_UMX_BRIDGE`)**: `UMX_IO` (`0x60`) → `RSP_UMX_IO` (`0xE0`) — `POLL`/`OPEN`/`CLOSE`/`RESET`/`SEND`/`START`/`STOP` (`START` takes 42 B `coproc_umx_start_t`) with raw binary payloads up to `256 B` while standalone `AT+COPROC` fences AT text writes (backed by a lazy 4-slot event FIFO, `0 B` idle; verified live in headless `cuzebox-ex` ↔ `server/umx_helper.py` → `PASS 0x7F` at frame 91, incl. `borrow_net` and binary `0x00` byte echo).

## AVR Client & Verification
- Header-only zero-heap ATmega644 helper: `client/un_coproc_avr.h` (streaming `0xA5`/`0xA6` TX/RX, `NO_CRC`, optional `UCP_AVR_CRC8_FAST=1` 256 B `PROGMEM` CRC-8 LUT, `RLE`/`RUN4`/`DIRTY_XOR`/`BTC4` decoders, `895k`/`1.79M`/`3.58M` baud helpers, open-drain `PA7` pulse, constant-cycle `RXC0` poll, `MMIO_LOG` + compact `{off, val}` mixer dispatchers).
- Tests:
  - `tests/test_coproc.c` (21 suites: core, `0xA6` short frames, VM/fibers, 6502/Z80/68000/SM83/`DAA`, pager, bank mapper, `MMIO_LOG` + compact drain, planar tile blit, `DIRTY_XOR`/`BTC4`, Deflate stored/fixed/dynamic Huffman, RGB332 blend/rotozoom, extended Z80 `IX`/`IY+d`/`DDCB`/`ED` opcodes, packed 2bpp GUI FB, and `COPROC_CMD_UMX_IO` bridge).
  - `tests/test_coproc_client.c` (7 end-to-end `un_coproc_avr.h` ↔ `uzenet_coproc.c` loopback tests, incl. `0xA6`, compact `MMIO_LOG`, and `UCP_AVR_CRC8_FAST=1` LUT equivalence).
  - `tests/test_coproc_mesh.c` (flat and Z triangles against a per-pixel reference in every FB format, `COPROC_FB_OP_MESH` against `XFORM_PROJECT`, and its quads against triangle pairs).
  - `tests/test_coproc_run4.c` (`RUN4`/`DIRTY_RUN4` through every readback command, decoded with the AVR client code, against `RAW`).
  - `tests/avr_run4_smoke.c` (`cuzebox-ex --headless` ROM: 400 random lines through `client/un_run4_avr.h` into SPI RAM and back, `PASS` at SRAM `0x0500`).
  - `tests/avr_coproc_probe.c` (`2,420 B` default / `2,750 B` w/ `PROGMEM` CRC-8 LUT, `768 B` BSS).
  - `tests/avr_coproc_smoke.c` (`6,512 B` text / `100 B` data / `399 B` bss, 14-stage live `cuzebox-ex --headless` ROM verifying `AT+COPROC`, `PING`, `DIRTY_XOR`, `1.79M`/`3.58M` `UBRR0=0` UART, `PA7` `TX_ARM` + `IRQ_OUT`, `SM83` + `MMIO_LOG`, `FB_TILE_BLIT` + `BTC4`, simulated latency via `Timer1`, `0xA6` short frames + compact 2 B `MMIO_LOG`, and clean `EXIT` → `PASS 0xFF 0x3F`).

## Build & Sync Scripts
- Sync to CUEX: `python3 custom-firmware/tools/sync_emulator.py <path-to-cuzebox-ex>` (excludes the 5 ESP-only `.c` files).
- 1 MiB firmware build (requires pinned ESP-AT checkout): `python3 custom-firmware/tools/build_firmware.py --single-slot-1m --coproc --output <dir>`.
- `cuzebox-ex` uses a rough emulator-only 160 MHz cycle model in `cu_esp_coproc.inc` (deferred reply queue, `IRQ_OUT` held busy while pending, pipelined replies chained cumulatively). Calibrate constants against real ESP8266 hardware once flashed.
