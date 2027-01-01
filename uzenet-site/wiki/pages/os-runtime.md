# Minimal ATmega644 OS Runtime Contract (Fixed UzeNet Firmware)

Design goal: keep the **entire OS** (window manager, scheduler policy, input, file/app ABI, desktop UI) on the **ATmega644 ROM + SD/SPI-RAM**, treating the ESP8266 firmware (`AT+COPROC`, `AT+UNMUX`, `AT+UNROOM`) as a **fixed, rarely changing compute/RAM/network substrate** with 1:1 parity in `cuzebox-ex`.

- **Zero firmware changes per OS release** — no ESP8266 reflashing, no `cuzebox-ex` updates.
- **Zero static coprocessor/mux/room DRAM while idle** — everything allocates lazily and frees on exit.
- **Zero ESP8266 flash writes** — persistent state stays on SD card, SPI RAM, or server-side `UMX_SVC_SWAP`.

---

## 1. Responsibility Split

| Layer | Lives Where | Owns |
| :--- | :--- | :--- |
| **OS kernel & UI** | ATmega644 `.UZE` ROM | Video kernel, audio mixer, controller/mouse/keyboard, window list, focus, SD filesystem, app launcher, task cadence |
| **App payload / state** | SD card (or `UMX_SVC_SWAP`) → coprocessor arena | Bytecode VM fibers, Z80/6502/68000 guest app, sprite/tile sheets, 2D framebuffer, compressed assets |
| **Compute & rasterizer** | Fixed ESP8266 firmware (`AT+COPROC`) | Lazy arena (`1–32 KiB`), FB + blend/rotozoom + `BTC4`/`DIRTY_XOR`, VM fibers, guest CPUs + pager + bank mapper + `MMIO_LOG`, Deflate/LZ4, pathfinding |
| **Networking** | Fixed ESP8266 firmware (`AT+UNMUX` / `AT+UNROOM`) | Single-socket authenticated `UMX1` UDP tunnel (`1,384 B` lazy ctx) after TLS login closes (`~24–30 KiB` heap freed), or SoftAP local LAN room |

---

## 2. Memory & Mode Matrix (ESP8266)

| Mode | Active Firmware State | Usable Coproc Arena | Notes |
| :--- | :--- | ---: | :--- |
| **Offline / local app** | `AT+COPROC=1,<baud>,<arena>,1` | `~7.2 KiB` borrowed `un_client` (zero heap) — or up to `32 KiB` heap (`borrow_net=0`) | `un_client` (`7,360 B`) is reset cleanly via `uc_reset()` on `COPROC_CMD_EXIT` |
| **Online TLS (stock UzeNet)** | Default auto-connect + PA7 session | `8 KiB` ESP / `16 KiB` CUEX (`0xA5`/`0xA6` mux at idle `0x7E` boundaries) | `mbedTLS` keeps `~24–32 KiB` heap busy; stock games stay untouched |
| **Online OS (`UMX1` UDP-only)** | TLS login → `AT+UNMUX=1,...` → close TLS | Up to `32 KiB` arena cap (`~45–54 KiB` total free DRAM w/ `borrow_net`) | Frees `mbedTLS` heap while keeping up to 16 logical streams (`TCP`, `HTTP`, `SWAP`, `RPC`, `AUDIO`) |

> [!TIP]
> **Concurrent standalone `AT+COPROC` + `UMX1` is supported via `COPROC_CMD_UMX_IO` (`0x60`)**:
> While standalone `ucp_active == true`, both ESP8266 ([un_esp.inc](file:///home/datastream/dev/uzenet-main/custom-firmware/firmware/un_esp.inc#L665-L671)) and `cuzebox-ex` ([cu_esp_uzenet.c](file:///home/datastream/dev/cuzebox-ex/cu_esp_uzenet.c#L147-L157)) keep ticking `un_mux_tick()` / `cu_uzenet_unmux_tick()` and queue incoming `UMX1` events in a lazy 4-slot FIFO (`0 B` idle, drained back to AT if `AT+COPROC` exits) instead of writing AT text onto the binary UART. The 644 drives streams directly over `0xA5`/`0xA6` via `COPROC_CMD_UMX_IO` (`POLL`/`OPEN`/`CLOSE`/`RESET`/`SEND`, raw binary payloads up to `256 B`, incl. NUL bytes) → `COPROC_RSP_UMX_IO` (`0xE0`).

---

## 3. Startup & Teardown Lifecycle (644 Side)

### A. Offline / Single-Task OS Session
1. Query `AT+COPROC?` → expect `+COPROC:1,1`.
2. Enter standalone mode:
   - Zero-heap borrow: `AT+COPROC=1,0,0,1` (borrows `un_client`, `7,360 B`), or
   - Larger heap arena: `AT+COPROC=1,0,16384,0` (up to `32,768 B`).
3. Wait for `\r\nOK\r\n`, then optionally raise UART rate with `COPROC_CMD_SET_BAUD` + `COPROC_FLAG_NO_ACK` (`894,886` safe, `1,789,772` at `UBRR0=0, U2X0=0`, or `3,579,545` at `UBRR0=0, U2X0=1` for `PA7`-gated blanking bursts).
4. Configure arena slots (`ARENA_LOAD`), optional `FB_CONFIG`, optional `CPU_CONFIG` / `CPU_BANK_MAP` / `CPU_MMIO_LOG` (compact 2 B `{off, val}` mode when range ≤ 255) or `VM_CONFIG` / `VM_FIBER_CTL`.
5. Each frame:
   - Send short `0xA6` step/blit/read commands (saves 4 B/frame vs CRC-enabled `0xA5`).
   - Decode `DIRTY_XOR` or `BTC4` deltas directly into Uzebox VRAM during blanking.
   - Drain compact `MMIO_LOG` entries straight into the 4-channel Uzebox mixer.
6. On exit to AT mode (or before launching a different ROM): send `COPROC_CMD_EXIT` (restores baud, releases `PA7`, resets borrowed `un_client`, frees all heap).

### B. Online OS Session (TLS Login → `UMX1`)
1. Authenticate once over normal UzeNet TLS and obtain `{ sid_hex8, key_hex64, udp_ip, udp_port }`.
2. Open tunnel: `AT+UNMUX=1,<sid_hex8>,<key_hex64>,<ip>,<port>`; wait for `+UNMUXE:129,0,...` (`UMX_HELLO_OK`).
3. Close TLS socket (reclaims `~24–30 KiB` DRAM).
4. Open only the streams the OS needs:
   - `UMX_SVC_SWAP` (`0x03`) for paging app/data pages on demand
   - `UMX_SVC_RPC` (`0x04`) for lobby/messages/OS services
   - `UMX_SVC_TCP` (`0x01`) for outbound TCP/TLS proxied by server helper
   - `UMX_SVC_AUDIO` (`0x05`, `UMX_FLAG_UNRELIABLE`) for streaming ADPCM/PCM
5. On shutdown: `AT+UNMUX=0` (zeros key, closes UDP socket, frees `1,384 B`).

---

## 4. App Packaging & Runtime ABI (Lives Entirely on 644 / SD)

Recommended minimal app model for the 644 OS:
- **Native 644 UI shell** draws window chrome, task bar, menus, and handles input (stays responsive even if an app stalls).
- **One active coprocessor payload at a time** (mutually exclusive `exec` union in `coproc_ctx_t`):
  - **Lightweight background applets**: bytecode VM fibers (`VM_FIBER_CTL`/`VM_FIBER_STEP`).
  - **Rich single app / emulator**: Z80 (now incl. `IX`/`IY+d`, `DDCB`/`FDCB`, `ADC`/`SBC HL`, `LDDR`, `CPIR`, `RLD`/`RRD`, `EX (SP),HL`), 6502, or 68000 with 4 KiB LRU pager (`CPU_PAGER`) backed by SD or `UMX_SVC_SWAP`.
- **Cooperative audio/data handoff**: keep `CPU_MMIO_LOG` in compact 2 B mode (`COPROC_MMIO_LOG_COMPACT`) so draining sound register writes costs minimal UART bandwidth per frame.
- **Dirty-rect / scanline budget**: pair `FB_READ_LINES` with `DIRTY_XOR` for mostly-static desktop UIs and `BTC4` for video/3D viewports.
- **Header-only client**: reuse [client/un_coproc_avr.h](file:///home/datastream/dev/uzenet-main/custom-firmware/client/un_coproc_avr.h) (`~2.4 KiB` text, `0 B` heap; optional `UCP_AVR_CRC8_FAST=1` 256 B `PROGMEM` LUT).

---

## 5. Companion Docs
- Coprocessor protocol & measured flash footprint: [COPROC.md](file:///home/datastream/dev/uzenet-main/custom-firmware/COPROC.md)
- `UMX1` wire format & server helper: [UDP_MUX.md](file:///home/datastream/dev/uzenet-main/custom-firmware/UDP_MUX.md)
