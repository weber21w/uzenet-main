# Uzebox + UzeNet ESP8266 Real-Silicon Timing Reference (UART, SPI, Firmware & Hardware)

This document consolidates every cycle-accurate timing rule, hardware hazard, and silicon-verified fix discovered while bringing up **Bootloader 6 (`BL6 v6.0`)**, **UzenetOS (`UNOS`)**, and **`CONFIG_UN_UART0_FAST=y`** on physical **ATmega644 (`28.636363 MHz`) + 512 KiB SPI RAM + ESP-12F (`160 MHz`)** hardware.

---

## 1. ATmega644 Master SPI (`F_CPU/2`, `14.32 MHz`) Timing & `WCOL` Window

Physical ATmega644 silicon enforces an asymmetric completion window between **`OUT SPDR → IN SPDR`** and **`OUT SPDR → OUT SPDR`** at `F_CPU/2` (`SPCR = SPE|MSTR`, `SPSR = SPI2X`, 16 CPU cycles per 8-bit shift):

| Sequence (`F_CPU/2`, `16` clocks/byte) | Gap Cycles Strictly Between Instructions | Write-to-Write / Write-to-Read Clocks | Real ATmega644 Silicon | `CUzeBoxEX` (Fixed) |
|---|---:|---:|---|---|
| `OUT SPDR` → `15` cycles → `IN SPDR` | `15` | `16` | **Stale** (old `SPDR`) | Stale |
| `OUT SPDR` → `16` cycles → `IN SPDR` | **`16`** | **`17`** | **VALID RX byte** | **VALID RX byte** |
| `OUT SPDR` → `15` cycles → `OUT SPDR` | `15` | `16` | **FAILS (`WCOL` set, byte dropped)** | **FAILS (`WCOL` + `DIAG_SPI_COLLISION`)** |
| `OUT SPDR` → `16` cycles → `OUT SPDR` | **`16`** | **`17`** | **FAILS (`WCOL` set, byte dropped)** | **FAILS (`WCOL` + `DIAG_SPI_COLLISION`)** |
| `OUT SPDR` → `17` cycles → `OUT SPDR` | **`17`** | **`18`** | **PASS (0 `WCOL`)** | **PASS (0 `WCOL`)** |
| `OUT SPDR` → `16` cycles → `IN SPDR` → `OUT SPDR` | `16` to `IN`, `17` to `OUT` | `17` / `18` | **PASS** (`spiram.s`, `soundMixerUOSBuffered.s`, `videoModeUzeOS.s`) | **PASS** |

### Why `-Wl,--relax` Broke `UNOS` on Real Silicon (and How It Was Fixed)
- In `client-programs/UNOS/kernel/spiram.s`, `SpiRamReadU8`, `SpiRamWriteU8`, `SpiRamReadInto`, and `SpiRamWriteFrom` execute `out SPDR, r25` followed by `call spiram_address` (`4` cycles) + `13` internal cycles before `out SPDR, r24` (`A23:A16`) = **`17` gap cycles (`18` clocks write-to-write)**.
- When linked with `-Wl,--relax`, `avr-ld` silently relaxed `call spiram_address` (`4` cy) → `rcall spiram_address` (`3` cy), shrinking the gap to **`16` cycles (`17` clocks)**!
- On physical ATmega644 silicon, `out SPDR, r24` collided with `WCOL` on **every** SPI RAM access, dropping the high address byte so `SpiRamInitGetSize()` returned `0` (black screen + blinking `PD4` error LED on a known-good 512 KiB SPI RAM board).
- **AVR Fix**: Added `#ifdef SPIRAM_RELAX_GUARD` (`nop` at `spiram_address:`) in `client-programs/UNOS/kernel/spiram.s` and `-DSPIRAM_RELAX_GUARD=1` in `client-programs/UNOS/default/Makefile`.
- **`CUzeBoxEX` Fix (`cu_avr_spi.h`, `cu_avr.c`)**: Previously, `CUzeBoxEX` ran `UPDATE_HARDWARE_IT` before `cu_avr_write_io(SPDR)` and cleared `spi_tran` at `spi_end = cycle + 16`, so BOTH 15-gap and 16-gap `OUT→OUT` silently succeeded. Adding a 2-cycle post-`spi_end` `WCOL` release window (`CU_SPI_WCOL_TAIL` in unused bit 8 of `cpu_state.spi_clear`, preserving `cu_state_cpu_t` savestate ABI) reproduces the exact silicon failure at `spiram.s:927` (`DIAG_SPI_COLLISION` + `WCOL` + byte drop) while preserving 16-gap `OUT→IN` and 17-gap `OUT→OUT`.

---

## 2. ATmega644 ↔ ESP8266 UART0 High-Baud Timing (`1.79 Mbps` & `3.58 Mbps`)

| Baud Target | AVR (`28.636363 MHz`) | ESP8266 (`80 MHz` APB) | Error | Hardware Status |
|---|---|---|---|---|
| `115,469 bps` (`BL6` fallback) | `UBRR0=15, U2X0=0` (`111,861` / `U2X0=1` `UBRR0=30`) | `CLKDIV=693` | `< 0.2%` | 100% reliable |
| `357,955 bps` (`UNOS` initial) | `UBRR0=4, U2X0=0` (`U2X0=1` `UBRR0=9`) | `CLKDIV=223` (`358,744`) | `+0.22%` | 100% reliable |
| **`1,789,772 bps`** (`BL6` / `UNOS` fast) | `UBRR0=0, U2X0=0` (or `UBRR0=1, U2X0=1`) | `CLKDIV=45` (`1,777,778`) | `-0.67%` | **Silicon-proven bit-exact (`0` FE, `0` DOR)** |
| **`3,579,545 bps`** (`ESP_PROBE` / bulk DL) | `UBRR0=0, U2X0=1` | `CLKDIV=22` (`3,636,364`) | `+1.58%` | **Silicon-proven `275.45 KB/s` bit-exact DL** |

### Real-Silicon ESP8266 Interrupt Lockout & IRAM UART0 Ceilings (`160 MHz`)
- **Wi-Fi/PHY NMI & Lockout Fixes** (pure assembly in `esp8266-blob-disasm`, documented in [HIGH_BAUD_AUDIT.md](HIGH_BAUD_AUDIT.md)):
  - `phy_wakeup_rf`, `lmac_check_ac`, `wdev_hw_mac_reset` lockouts narrowed from **`234 µs` → `<= 40.4 µs` boot / `<= 16.0 µs` steady-state**.
  - `wDev_ProcessFiq` NMI measured `<= 17.9 µs` (`1.79M` 128-byte FIFO holds `715 µs`, `3.58M` holds `357 µs` — `> 20×` margin).
  - Clean-room IRAM RX-first + TX-second UART0 ISR (`custom-firmware/firmware/un_uart0_fast.S`): `<= 39 µs` RX / `<= 38 µs` TX, zero `UART_BUFFER_FULL` deadlock, `custom_owned` flag (`un_uart0_fast_state + 0x64`) cleanly arbitrates against `AT+SAVETRANSLINK` transparent mode.
- **CPU Frequency Preservation**: `un_turbo_release()` in `un_esp.inc` must capture `un_turbo_was_160` on acquire instead of blindly downclocking to `80 MHz` when `CONFIG_ESP8266_DEFAULT_CPU_FREQ_160=y`.
- **Spurious `UART_BRK_DET` Lockup Filter (`un_esp.inc`, `un_boot6.inc`)**: At `1.79M`/`3.58M`, isolated framing/0x00 glitches can latch `UART_BRK_DET_INT_RAW` for `2.8–100 µs`. `un_check_uart_break()` qualifies genuine `>= 15 ms` AVR soft-reset breaks by requiring `UART_RXD` continuously LOW for `>= 1,200 µs` on monotonic `1 MHz` `WDEV_COUNT_REG` (`50 ms` safety ceiling), counts rejected glitches (`un_brk_false_cnt` / `"bf"`), and clears `UART_BRK_DET_INT_CLR | UART_FRM_ERR_INT_CLR` on every baud switch. `un_boot6_io_tx()` aborts its PA7 wait loop after `500 µs` continuous `RXD == LOW` so real resets are never missed.

### `UNOS` `1.79 Mbps` Coprocessor Baud-Switch Race & VSYNC Blind Window
- **Symptom on Real Hardware**: `UNOS` showed diagnostic bars `Row 1=6, Row 2=1, Row 3=0` (first `358k` ping OK, `1.79M` switch failed, `FB_CONFIG` timed out).
- **Root Cause #1 (Switch Settle Too Short)**: `coproc_switch_baud(1789772ul, 0u, 40u)` only waited `40` iterations (`~2.2 ms`) after sending `COPROC_CMD_CONFIG` before switching AVR `UBRR0` and pinging at `1.79M`. On physical ESP-12F, `COPROC_CMD_CONFIG` ACKs at `358k`, drains TX FIFO, and executes `uart_set_baudrate(1789772)` across ~5–15 ms — so the AVR pinged while ESP was still at `358k`!
- **Root Cause #2 (One-Sided Fallback Stranding)**: When the early `1.79M` ping timed out, AVR switched itself back to `358k` **without** sending a recovery `COPROC_CMD_CONFIG(357955)` at `1.79M`, leaving the ESP permanently stranded at `1.79M` while AVR spoke `358k`.
- **Root Cause #3 (VSYNC Blind Window)**: Early boot coprocessor commands could collide with `sync_phase == 1..2` (`~0.57 ms` NTSC VSYNC where AVR cannot drain `UDR0` at `1.79M`).
- **Fix (`client-programs/UNOS/main.c`)**: Increased settle wait `40u → 560u` (`~31 ms`), added explicit ESP+AVR mutual fallback back to `357,955` bps on probe failure, and gated `!uos_coproc_ready` transactions to post-VSYNC (`sync_phase == 3u && sync_pulse >= 60u`). Verified booting straight to the live 288×216 `1.79M` desktop on hardware!

### ATmega644 `1.79 Mbps` `336`-Clock Hardware `DOR0` Limit vs Video/VSync ISRs (`UNOS`)
- Per ATmega644 datasheet §18.7.2 (modeled cycle-accurately in `CUzeBoxEX` `cu_uart.c`), UART0 has a **2-byte RX FIFO + 1-byte shift register**. At `1,789,772 bps` (`160` AVR clocks/byte, `16` clocks/bit), if `UDR0` is not read for **`>= 336` AVR clocks** (`2` full bytes + `1` start bit of the 4th byte), `DOR0` latches and the 3rd byte is permanently dropped.
- **Three hidden `> 336`-clock interrupt blind spots found & eliminated in `UNOS`**:
  1. **Blank-line `do_hsync` (`scanlineMixer/soundMixerUOSBuffered.s`)**: `TIMER1_COMPA_vect` entry + 167-clock `update_sound` + `do_hsync` epilogue held `I = 0` for **`~370` clocks** (`> 336`!) on every blank scanline (both during boot with video off and during VBlank on the live desktop). Fixed at **zero NTSC HSync shift** by placing two exact `21`-clock `.Luzos_blank_uart_drain` calls (`21 + 28 + 21 = 70` clocks exact) inside the existing `70`-clock blank pre-arm pad (`90:`), draining up to 2 bytes into `uzos_uart_rx_ring[]` at `TCNT1 ≈ 174` and `223`.
  2. **VSync serration EQ (`do_eq`, `kernel/uzeboxVideoEngineCore.s`)**: Previously drained twice back-to-back at the top of `do_eq` and then ran **`636` clocks** of `do_eq_delay` with `I = 0` (safe at `358k` = `1,680`-clock FIFO, guaranteed `DOR0` at `1.79M`!). Fixed by spacing **5 × `21`-clock local `.Leq_uart_drain_21` calls** `<= 177` clocks apart across the exact `676`-clock delay (`push(8) + ldi(1) + 4*(21+129+3)-1 + pad(27) + 21 + pop(8) = 676` clocks exact, immune to `-Wl,--relax`).
  3. **Active-video entry (`render:` `push_loop`, `kernel/uzeboxVideoEngineCore.s`)**: `do_hsync` tail + `push_loop` (`203` clocks saving `r1..r29`) + `sub_video_mode_uzos` prologue pushed the gap to `~361` clocks (`> 336`). Fixed with 1 pre-`push_loop` `.Leq_uart_drain_21` call (max gap `<= 258` clocks).
  4. **Fast `uart_rx_get()` + `TCNT1` pre-ISR guard (`UNOS/main.c`)**: Caching `volatile sync_phase`/`sync_pulse` and returning `int16_t` instead of passing stack pointers `&b`/`&rerr` cut `coproc_recv_reply()` loop latency from `~120` → `~55` clocks/byte, tightened the ISR race guard to `45` clocks (`TCNT1 < 1775u`, `< 860u` on the 910-clock `sync_pulse == 253` transition line), kept worst-case pre-drain gap at `~272` clocks (`64` clocks under `336`), **dropped boot+desktop `DOR0` to `0` in `CUzeBoxEX`**, and **saved `150` bytes of AVR flash**.

---

## 3. ESP8266 Heap Fragmentation, TLS Catalog Sync & `sdkconfig` Tuning

During live Bootloader 6 `[NET]` HTTPS catalog sync (`https://uzenet.us/api/roms`), `mbedTLS` requires a contiguous ~14–16 KiB heap block during P-256 ECDHE handshake; fragmentation caused `MBEDTLS_ERR_SSL_ALLOC_FAILED` (`E=7F00`, `API -2`).

**Silicon-proven production settings (`custom-firmware/firmware/sdkconfig.un.defaults`)**:
- `CONFIG_LWIP_TCP_WND_DEFAULT=4320` (reduces per-socket TCP receive window pressure vs 5744+)
- `CONFIG_ESP8266_WIFI_LEFT_CONTINUOUS_RX_BUFFER_NUM=0` (lwIP uses the Wi-Fi buffers directly instead of a heap copy per packet, so receiving does not fragment DRAM; unread data then occupies the receive ring, see [libpp.md §9](libpp.md))
- `CONFIG_MBEDTLS_ECP_NIST_OPTIM=y` and `# CONFIG_MBEDTLS_ECP_FIXED_POINT_OPTIM is not set` (saves RAM & avoids heap spike while keeping P-256 fast)
- `CONFIG_UN_UART0_FAST=y` (clean-room IRAM UART0 ISR for `1.79M`/`3.58M`)
- **Firmware stack & socket hygiene**: `UN_WORKER_STACK=4096` (when `BL6`/`COPROC` enabled), static `un_boot6_http_req[224]` off stack, top-of-heap stack cushioning (`un_boot6_tls_req`), and draining peer `FIN` (`100–120 ms` `SO_RCVTIMEO` + `Connection: close`) in both `un_boot6_lan_finish_cli()` (`:6060`) and `un_b6_tls_close()` so remote peers take `TIME_WAIT` instead of pinning `120 s` `216 B` lwIP `tcp_pcb` islands in ESP8266 DRAM (verified `0 B` heap drop across 10 rapid `:6060` polls and clean `20,480 B` contiguous free after `[NET]` catalog sync + HTTPS `X:SAVE` to SD — eliminates `DL PIN 7F00`).
- **1 MiB Dual-Slot OTA Cap (`0xE0000` = `917,504 B`) & Optional 68K Core**: `CONFIG_UN_COPROC_CPU_68K` (`COPROC_ENABLE_68K`) defaults to `n` on ESP8266 (`y` on ESP32-C3 / host tests, `--with-68k` in `build_firmware.py`), reclaiming `6,768 B` of Flash (`esp-at.bin = 910,736 B`, `+6,768 B` below the `0xE0000` OTA partition cap). Note `un_voice_core.c` (phone/DTMF/SIP) is already unlinked (`0 B`) on ESP8266.

---

## 4. Hardware Hazards, Bootloader 6 SD/Progress Timing & UNOS Runtime Notes

### `PD6` (`SD_CS`) AVRISP mkII `RESET` Hazard
- On the Uzebox schematic, `PD6` (`SD_CS`) connects through a `3.3k` resistor divider. When an **AVRISP mkII** holds `RESET` LOW during ISP flashing, all ATmega644 I/O pins tri-state — `PD6` can float LOW, selecting the SD card onto the shared SPI bus (`PB5`/`PB6`/`PB7`) while ISP clocks programming bytes.
- **Mitigation**: **Always physically remove the SD card before ISP flashing** with an AVRISP mkII. Prefer Bootloader 6 **LAN Push (`:6060`)** and **`AT+USEROTA`** for day-to-day ROM and ESP8266 firmware updates!

### Bootloader 6 (`BL6 v6.0`) SD Hot-Plug, Fast 8-Line Flasher & `'B','S'` Mailbox
- **Hyperkin SNES Mouse vs SD Auto-Retry**: A connected SNES mouse keeps `BL6_MOUSE_SIG_BIT` (`0x8000`) constantly set; gating SD retry on `!(joy_cur & BL6_MOUSE_SIG_BIT)` blocked SD auto-mount indefinitely. Fixed in `un_boot6_host.c` to defer only during active mouse motion (`(ext_cur & 0x7F7Fu) != 0u`), plus BL5-parity double `SD_Init` retry and ~2 s idle LBA 0 presence polling.
- **Fast 8-Line Blank Progress Bar (`BL6_VFLAG_BLANK_PROG`)**: Flashing 60 KiB from SD with full 192-line active video takes ~6–7 s (AVR spends ~73% of every frame rendering). Using `ui_ctrl[4] = BL6_VFLAG_BLANK_PROG` (`GPIOR0.7 = 1`, 8-scanline `Thin_Progress_Bar`) frees ~97% of CPU time (~2.2–2.5 s, ~2.5–3× faster) for `[SD]` and offline launches, **while preserving the one-shot `'B','S'` SPI RAM custom-loader mailbox (`0x1FF00` / `0x1F400`)** — whenever a game arms `'B','S'` before `Bootld_Request()`, `prog_check_spiram_bar` clears `ui_ctrl[4] = 0` and displays the full 38×24 custom loading screen.

### Zero-ISP Wi-Fi OTA Pipeline (`LAN PUSH :6060` + `AT+USEROTA`)
- With `LAN PUSH: ON (:6060)` enabled in BL6 `[SET]`:
  - `POST http://<esp-ip>:6060/p` flashes any `<= 60 KiB` `.uze` ROM into ATmega644 flash in ~2 s and boots it immediately (`?f=NAME.UZE` writes to SD root too).
  - Opt-in remote inspection & automation endpoints (`custom-firmware/tools/bl6_ctl.py`): `GET /s` (JSON state + heap/UART counters + active `wnd`/`nbp`/`otams`), `GET /buf[?p=0..3&w=1440..8640&t=5000..60000]` (runtime `TCP_WND` & OTA timeout tuning), `GET /scr` (zero-heap binary `BL6S` snapshot rendered to PNG/text host-side), `GET /log[?clr=1]` (lazy `512 B` circular log freed on deep TLS reclaim), and `GET /in` (joypad/mouse/PS2 injection while `lan_push=1`).
  - **Runtime 644-Controllable `TCP_WND`, Dynamic RX Ceiling & Hardened `AT+USEROTA`**:
    - `custom-firmware/tools/tcp_wnd_overlay.py` patches lwIP `tcp.c`/`tcp_in.c` with a weak `un_lwip_tcp_wnd_override()` hook and a 16-entry per-PCB cap table using `u32_t cap` (zero `struct tcp_pcb` ABI change, IRAM `.iram0.bss` 32-bit aligned so zero `s16i`/`l16ui` `LoadStoreError` traps, and RFC-safe mid-connection grow/shrink without window-edge retraction or spurious close RSTs).
    - The ATmega644 can switch network profiles on the fly with **zero Wi-Fi disconnect** via `COPROC_SYS_NET_BUF_CTL` (`op=22`, `coproc_sys_net_buf_t`), or over LAN via `bl6_ctl.py buf [default|heap|fast|<bytes>] [--ota-ms N]`:
      - `DEFAULT` (`0`, `4320 B` = 3 MSS): automatically applies `2880 B` (`2 MSS`) during BL6 TLS handshakes/downloads and `:6060` SD writes (preventing 5-MSS bursts from starving `CONFIG_ESP8266_WIFI_RX_PKT_NUM=6` while blocked on `~100 ms` SD sector writes), and keeps `4320 B` (`3 MSS`) for direct `:6060` flash pushes when not manually pinned.
      - `HEAP_SAVER` (`1`, `2880 B` = 2 MSS): tightest lwIP RX footprint for peak contiguous heap (`mbedTLS` / large VM apps).
      - `FAST_DL` (`2`, `7200 B` = 5 MSS): wide receive window for fast RAM/HTTP/UMX1 streaming when the receiver drains continuously.
      - `CUSTOM` (`3`, clamped `1440..8640 B`, 1–6 MSS) + configurable `AT+USEROTA` read timeout (`5000..60000 ms`, default **`20000 ms`**).
    - Verified bit-exact on physical ESP-12F silicon (`Build #48/#49`, `917,328 B <= 0xE0000` with `CONFIG_UN_VOICE=y`, `CONFIG_UN_DEFERRED_LINK=y`, `CONFIG_ESP8266_WIFI_RX_PKT_NUM=6`, `CONFIG_MBEDTLS_ECP_NIST_OPTIM=y`, `CONFIG_UN_NO_IPV6=y`, `CONFIG_UN_COPROC_CPU_68K=n`, and dead Espressif cloud `AT+CIUPDATE` elided on `--coproc` builds via `user_ota_overlay.py` saving `~4.9 KiB` Flash): Linux kernel `TCP_INFO` (`tcpi_snd_wnd`) confirmed exact wire SYN-ACK advertised windows of `1440`, `2880`, `4320`, `7200`, and `8640 B` across switches with zero Wi-Fi drop.
  - **BL6 Background Transparent-Link Teardown (`+10.1 KiB` Heap / `+14.9 KiB` Contiguous Recovery)**: When a saved ESP-AT transparent SSL link (`AT+SAVETRANSLINK` or `un_link`) connects before `1B 'B' 'L' '6'` arrives, it holds `~11.7 KiB` across IRAM (`2,928 B` `at_transparent_transmit_set_func`) and DRAM (`1,948 B` `esp_tls_init` + `3,672 B` `mbedtls` + `3,168 B` unread lwIP RX pbufs), spilling BL6's host/ROM/online tables into DRAM and collapsing the largest contiguous block to `8.8 KiB` (`TLS E=7F00`). Espressif's `at_socket_client_cleanup_all_task()` only closes TCP sockets (`class == 1`) and skips SSL (`class == 3`). Deferring BL6 allocation to `un_boot6_prelock_service()` on `un_worker` (holding zero locks) runs `esp_at_transmit_terminal()`, invokes the registered `+CIPCLOSE` execute handler via `esp_at_get_cmd_list()` (synchronously calling `esp_tls_conn_delete()` + `close()`), and resets `un_link_state = UNSL_HELD` in RAM only (never modifying NVS), restoring **`27,456 B` free heap / `23,744 B` contiguous** on real silicon.
  - **Fast Cold `P-384` HTTPS Handshake (`CONFIG_MBEDTLS_ECP_NIST_OPTIM=y` + `tskIDLE_PRIORITY`)**: `uzenet.us` serves a `secp384r1` (`P-384`) ECDSA certificate. Without `CONFIG_MBEDTLS_ECP_NIST_OPTIM=y`, generic `mbedtls_mpi_mod_mpi` division took `26.5 s` of continuous CPU inside `b6-cat` (priority `3`), starving FreeRTOS `IDLE` (`> 15 s` `ESP_TASK_WDT` reboot!). Enabling `CONFIG_MBEDTLS_ECP_NIST_OPTIM=y` (`+2.65 KiB` Flash) and running `b6-cat`/`b6-tls` at `tskIDLE_PRIORITY` (`0`) cuts cold `P-384` TLS handshake to **`7.95 s`**, full 157 KiB / 48-ROM HTTPS catalog sync to **`15.47 s`** (`ovf=0`, `h=27,216 B`, `l=23,744 B`), and `X:SAVE` (`UzeNetWhiteBoard`, `20.6 KiB`) to **`3.28 s`** with zero WDT starvation. Reclaiming `:6060` sockets during TLS (`un_boot6_reclaim_tls_heap`) preserves `>= 20 KiB` contiguous heap so `X:SAVE` always succeeds.
  - **Active-Video-Safe `BL6_VFLAG_BLANK_PROG` Transition & Idle Watchdog Guard**: `enter_blank_prog_frame()`, `send_boot_sd()`, and `render_flash_modal()` keep `h->ui_ctrl[BL6_CTRL_VIDEO_FLAGS]` at `0` while transmitting `ctrl_tx` + `OP_END_FRAME`/`OP_BOOT_SD` so `un_boot6_io_tx()` uses Active-Video-safe `110 µs/B` pacing until AVR actually latches `GPIOR0.7 = 1` at VSYNC (eliminating intermittent `52 µs/B` Active-Video `DOR0` overruns and `POST /p` `avr timeout`). Refreshing `un_boot6_last_rx_ms` after `un_boot6_feed()` returns ensures blocking LAN/HTTP reads can never trip the `15 s` `UN_BOOT6_IDLE_TIMEOUT_MS` release watchdog.
  - **Zero-Retransmit Wi-Fi OTA Pacing (`27.09 s`)**: `esp_https_ota()` executes `esp_ota_begin()` (erasing the full `917 KiB` OTA partition for `~10 s`) *after* reading HTTP headers and *before* `esp_http_client_read()` (stock `DEFAULT_TIMEOUT_MS = 5000`, now raised to **`20000 ms`** via `user_ota_overlay.py` alongside an automatic **`2880 B`** `TCP_WND` guard and dynamic `CONFIG_ESP8266_WIFI_RX_PKT_NUM=6`). Unpaced 16 KiB HTTP bursts into a 4-packet RX ring caused 41 TCP retransmits (`57 s` RTO backoff > `5 s` read timeout → `CLOSE-WAIT` abort). With `WIFI_RX_PKT_NUM=6`, priming `2 KiB` after headers, pausing `7 s` during flash erase, and pacing `1 KiB` chunks via Linux `TCP_INFO` (`<= 1` unacked packet in flight) transfers `910 KiB` in **`27.09–27.35 s` with `0` retransmits** (`rto = 222 ms`, nearly 2× faster than Build #41's `48.7 s`). Give the AVR OTA updater ROM a **`65 s`** post-command countdown (and keep the HTTP server alive `>= 25 s` after completion) so ESP8266 finishes flashing, reboots, and rejoins Wi-Fi before BL6 auto-recovers `:6060` hands-free.

### Bootloader 6 `1.79M` PA7 Pacing (`<= 104 B/frame`), Audio & 60 Hz Cursor
- **Real-Time RLE BL6 UI Audio**: Flat-half-cycle 50%-duty pulse blips sent via `OP_MEM_RLE` deliver full real-time `268` samples/frame (`> 262` AVR `15.734 kHz` consumer, zero underruns) in only `69–76` wire bytes (`<< 104 B/frame` PA7 budget).
- **Remnant-Free Auto-Repeat**: D-pad scrolling waits `30` frames (`500 ms`) before repeating every `6` frames (`100 ms`), gated on `!vram_dirty` so rapid holding never leaves stale text remnants from longer filenames.
- **60 Hz Zero-Disappear Mouse Cursor**: Because AVR `cur_strip`'s `k_cur_ord` interleaves pixels `6..17`, full `8×10` cursor RLE exceeds `91 B` on `sub_x = 2..5`. BL6 RPC commits only `ui_ctrl[0..7]` (`13` wire bytes instead of `21 B`) and, whenever full `8×10` RLE exceeds 1 frame during active motion, atomically commits a crisp `5×7` outlined pointer on exact per-scanline `bg`/`hl_color` (`49–73 B` RLE + `13 B` `ui_ctrl` = `<= 86 B <= 104 B` in **1 single frame**). When motion pauses, full `8×10` + live underlying glyphs refine in-place over 2–3 frames without ever hiding `CUR_Y` or flashing old-position background.

### UNOS Runtime Behavior on Real Hardware vs `CUzeBoxEX`
- **Brief Black Frames on `.UAP` App Launch (`AI Agent`, etc.)**: Intentional by design (`UNOS/unos_uapp.inc :: uapp_stage_open_sd`). Because SD card and SPI RAM share the SPI bus, `sd_open_at()` calls `sd_vblank_pause(1u)` (`SetRenderingParameters(FIRST_RENDER_LINE, 0)`) to read the `.UAP` from `SD:/UNOS.UZE` into SPI RAM `0x4000` **and** keeps video blanked while streaming the 2–10 KiB `.UAP` to the ESP8266 coprocessor at full speed (~150–250 ms, `0 DOR0`). In `CUzeBoxEX`, SD seeks and coprocessor ACKs complete in sub-millisecond simulated time, so the blank lasts < 1–2 frames instead of ~10–15 frames.
- **UMX1 Hub Target (`ROM Store`, `Retro VM`, `Chat`, `Web`, `Radio`)**: `umx_connect_target(NULL)` (`UNOS/main.c`) initializes `st.ip = 0.0.0.0`, `st.port = 19991`. On Linux (`CUzeBoxEX`), `sendto(0.0.0.0:19991)` loops back to `127.0.0.1:19991` (a local `unos_radio_server.py`). On real ESP8266 (`lwIP`), `0.0.0.0` is unroutable and packets are dropped; real hardware requires pointing UNOS at a reachable UMX1 UDP hub (`connect <hub-ip>[:19991]` in UNOS Command Prompt, or running `python3 client-programs/UNOS/tools/unos_radio_server.py --host 0.0.0.0 --port 19991` on a LAN host).

---

## 5. Hyperkin Optical SNES Mouse Real-Hardware Timing & Interleaved Reading

The **Hyperkin Hyper Click Optical SNES Mouse** uses an internal microcontroller to emulate the 32-bit SNES shift register and suffers bit-slippage (manifesting as **ghost clicks and ghost X/Y jumps**) when polled with aggressive shift-register loops:

| Timing Parameter | Hyperkin / SNES Minimum | Old `UNOS/input/uos_input.c` (Ghosting!) | New `UNOS` Interleaved (`TCNT1>>4` / `CUzeBoxEX` measured) | `BL6` `ReadJoypad32` |
|---|---:|---:|---:|---:|
| `LATCH` HIGH pulse | `>= 12 µs` | **`3.1 µs`** | **`>= 12.9 µs`** (`24` ticks / **`27.1 µs`** meas.) | `27.1 µs` |
| `LATCH` LOW → 1st `CLK` | `>= 12 µs` | **`0.2 µs`** | **`>= 12.9 µs`** (`24` ticks / **`24.4 µs`** meas.) | `27.1 µs` |
| `CLK` LOW width (sample before rising edge) | `>= 4–6 µs` | **`0.35 µs`** (`10 cy`) | **`>= 4.5 µs`** (`8` ticks / **`8.1 µs`** min) | `8.1 µs` |
| Bit period (`CLK` LOW + HIGH) | `>= 7.92 µs` (SNES `12 µs`) | **`7.35 µs`** | **`>= 9.0 µs`** (`16` ticks / **`15.0 µs`** min) | `16.8 µs` |
| Byte 0 → Byte 1 (bit 8) | `>= 7.92 µs` | `7.0 µs` | **`>= 12.9 µs`** (`24` ticks / **`16.4 µs`** meas.) | `16.8 µs` |
| Word 0 → Word 1 (bit 16 → 17, motion prep) | **`>= 15.64 µs`** | **`8.4 µs`** | **`>= 24.0 µs`** (`44` ticks / **`26.8 µs`** meas.) | `27.1 µs` |
| Byte 2 (`dy`) → Byte 3 (`dx`, bit 24) | `>= 15.64 µs` | `7.0 µs` | **`>= 18.4 µs`** (`34` ticks / **`26.9 µs`** meas.) | `27.1 µs` |

### Zero-Waste Interleaving, 60 Hz Busy-Draw Cursor & Ghost-Click Guard (`UNOS/input/uos_input.c`, `UNOS/main.c`)
- **Lock-free `(TCNT1 >> 4)` stepper (`UosInputBegin` / `UosInputStep`)**: Armed at fresh VBlank start (`UosInputBegin()`), stepped opportunistically every 8 samples during `UosCoprocAudioRender()`, inside `coproc_tx_frame()` VBlank waits, and radio sync waits, then completed cleanly in `UosInputPoll()`. Reads `(TCNT1 >> 4)` (`16` AVR cycles = `0.559 µs`/tick, `0..113` per HSync line) in a lock-free `sync_pulse` retry loop (**zero `cli()`**, zero NTSC sync jitter). Total interleaved 32-bit span is **`~988 µs`** (including `~250 µs` of `UosAudioService()`, down from `1,742 µs` with coarse `TCNT1H` ticks — finishing before Top Border starts so `~1.9 ms` of VBlank stays free for `FB_DRAW` and `FB_READ`!).
- **60 Hz non-blocking cursor pump (`busy_cursor_pump`)**: Called inside `coproc_tx_frame()` whenever `uos_audio_frame_counter` advances during a multi-frame `composite_dirty_on_coproc()` or streaming draw, keeping the mouse cursor moving every frame instead of freezing while preserving any click edges (`busy_pressed`) for `handle_pointer()`. Does not re-arm `UosInputBegin()` at the tail of VBlank so `CLK`/`LATCH` never straddle `13.8 ms` of active video.
- **Known-mouse-port glitch filter**: Once a port reports a valid `0x8000`/`0xC000` mouse signature, up to 3 isolated malformed non-mouse frames are discarded rather than fed into `add_joypad()` (where bit 8 `0x0100` would alias `BTN_A` = ghost left-click); 4 consecutive non-mouse frames cleanly demote the port back to joypad for hot-swapping.
