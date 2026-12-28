# Bootloader 6 (`BL6 v6.0`) High-Baud (`1.79 Mbps`) Hardware Audit & Fixes

This document records the cycle-exact ATmega644 ↔ ESP8266 (`ESP-12F`) audit and live-hardware qualification of **Bootloader 6 (`BL6-RPC v1`)** running alongside the clean-room `CONFIG_UN_UART0_FAST=y` IRAM UART0 driver (`custom-firmware/firmware/un_uart0_fast.S`).

---

## 1. AVR `thin-fit.elf` (`4,096 / 4,096 B`) Cycle-Exact Ceiling

Inspection of `client-programs/Bootloader6/bl6_thin_boot.s`, `bl6_rpc.s`, `sdlib.s`, `kernel/uzeboxVideoEngineCore.s`, `kernel/soundMixerSaw.s`, and `kernel/videoMode0/videoMode0_thin.s` establishes the hard ATmega644 @ `28.636363 MHz` limits:

| Path | Worst-Case AVR Cycles/Byte | `1.79 Mbps` (`160 cy/B`) | `3.58 Mbps` (`80 cy/B`) |
|---|---:|---|---|
| `op_sd_read` TX (`AVR → ESP`, `512 B + CRC16`) | `114 cy/B` (`SD_CRC16_Byte` + loop) | **100% gapless** (`2.87 ms`) | Under-runs TX (safe, not gapless) |
| `op_flash_page` / `op_sd_write` RX (`ESP → AVR`, `rpc_rx_buf_crc`) | `140 cy/B` (`96 cy` CRC + `44 cy` loop) | **Safe** (`140 < 160`) | **Overruns `DOR0`** (`140 > 80`) |
| `op_mem_write` / `op_mem_rle` RX (VBlank) | `~32 cy/B` | **Safe** (with HSYNC margin) | Safe only outside HSYNC |

Therefore **`1,789,772` baud (`cfg = 0`, `UBRR0 = 0, U2X0 = 0`, ESP `CLKDIV = 45 / -0.67%`)** is the exact hardware ceiling for the 4 KiB Bootloader 6 AVR binary without exceeding flash capacity.

### Exact Bootloader 6 NTSC Raster Timing (`262` lines = `16.6515 ms`)

`bl6_rpc.s` releases `PA7` open-drain HIGH (`cbi DDRA, PA7`, PAUSE) only at the top of `BL6_RPC_Loop` (after `OP_END_FRAME`) and holds `PA7` LOW (READY) from `TICK` completion until the next `OP_END_FRAME`. `videoMode0_thin.s` never toggles `PA7`.

| Window from `frame_end` (`WaitVsync` return) | Duration | `bl6_rx_poll` Cadence | `PA7` State | `1.79M` Hazard (`2 B UDR0 = 11.2 µs`) |
|---|---:|---|---|---|
| `0.00 .. 0.40 ms` | `0.40 ms` | `soundMixerSaw.s:79` every `63.55 µs` | **HIGH (PAUSE)** | AVR in `ReadJoypad32` + `8 B TICK` TX |
| `0.40 .. 1.59 ms` (Pre-VSYNC VBlank, 25 lines) | `1.19 ms` | Continuous (`7.26 µs` HSYNC: `1.95 µs` pre + `5.30 µs` post `bl6_rx_poll`) | **LOW** | Gapless `5.6 µs/B` leaves only `~2–3 µs` slack on HSYNC + ring pop; `>= 12 µs/B` gives `24 µs` (`> 3×` HSYNC) |
| `1.59 .. 2.16 ms` (`sync_vsync_transfer`) | `0.57 ms` | `58.5 µs` blind entry (`1,675 cy`) + `18 × 31.8 µs` polls | **STILL LOW** | **Overruns `DOR0`** on gapless `1.79M` |
| `2.16 .. 4.45 ms` (Post-VSYNC VBlank, 36 lines) | `2.29 ms` | Continuous (`7.26 µs` HSYNC) | **STILL LOW** | Safe with `>= 12 µs/B` spacing |
| `4.45 .. 16.65 ms` (`sub_video_mode0` Active Video, 192 lines) | `12.20 ms` | Once per scanline (`63.55 µs`) into `128 B` `bl6_rx_ring` (`127 B` usable) | **STILL LOW** | **Overruns `DOR0`** (`> 1 B/63.55 µs`) and overflows `127 B` ring (`> 1 B/100 µs`) |
| `BL6_VFLAG_BLANK_PROG` (`Thin_Progress_Bar`, 8 lines) | `0.51 ms` | `49.1 µs` blind at `t = 14.36 .. 14.87 ms` (plus VSYNC) | **STILL LOW** | **Overruns `DOR0`** on gapless `1.79M` |

---

## 2. Five Live-Silicon Bugs Found & Fixed

All five bugs were reproduced on real hardware (ATmega644 @ `28.636363 MHz` ↔ ESP-12F @ `160 MHz` running the full `--coproc --boot6 --lan-room --unmux --uart0-fast` build) and verified fixed:

1. **`un_uart0_fast.S` + `SAVETRANSLINK` Transparent-Mode Deadlock (Critical)**:
   - *Symptom*: When ESP-AT boots into `AT+SAVETRANSLINK` transparent mode (`is_transparent == 1`, standard on UzeNet), `1B 'B' 'L' '6'` @ `9600` (`CLKDIV = 8333 >= 4000`) succeeds and replies `1B 'U' 'N' 0x11`, switching UART0 to `99.4k` (`CLKDIV = 805 < 4000`). Immediately, `__wrap_uart_get_buffered_data_len` and `__wrap_uart_read_bytes` see `is_transparent == 1 && CLKDIV < 4000` and return `0`, blinding `un_boot6_service()` (and `ucp_service()` / `un_session`) while `un_fast_at_read()` forwards BL6 `TICK` bytes to the TCP socket.
   - *Fix*: Added `custom_owned` at reserved `un_uart0_fast_state + 100` (`0x64`) + `un_uart0_fast_set_owned(uint32_t owned)` in `un_uart0_fast.S` / `un_uart0_fast.h`, synced via `un_fast_sync_owned()` across BL6, Coprocessor, PA7 session, LAN terminal, and `un_check_uart_break()`. When `custom_owned != 0`, the transparent direct path stands down so the custom worker reads the 2,048 B IRAM RX ring directly while AT stays fenced.
2. **`un_worker` Stack Watchpoint Crash During BL6 HTTP Catalog Sync (Critical)**:
   - *Symptom*: Immediately after `OP_EEPROM_RW` #2 (`un_boot6_sync_online()` / `sync_live_http()`), `un_boot6_esp_http_open_at()` (`432 B` stack frame including `char req[256]`) + `snprintf` + lwIP + ISR frames exceeded `UN_WORKER_STACK` (`3,072 B`) under `CONFIG_FREERTOS_WATCHPOINT_END_OF_STACK=y`, triggering an immediate panic reboot (`s_reset_reason == 0x7 / ESP_RST_WDT`).
   - *Fix*: Raised `UN_WORKER_STACK` to `4,096 B` when `CONFIG_UN_BOOT6_HOST` or `CONFIG_UN_COPROC` is enabled (`un_esp.inc`), moved `un_boot6_http_req[224]` off the stack into static storage (`un_boot6.inc`, single-threaded under `un_rx_lock + un_tx_lock`), and trimmed `un_http_read_resp_hdrs()` line buffer `160 → 128 B`.
3. **NTSC VSYNC / Active-Video / HSYNC `DOR0` Overruns at `1.79M` (Critical)**:
   - *Symptom*: Reproducing exact Bootloader 6 NTSC timing on live silicon hit `DOR_active = 1` on the very first `OP_SD_READ` following an `18 ms` `OP_SD_INIT` (while `PA7` stayed LOW in active video), and `DOR_vblank = 5` on Frame 2's gapless `1.79M` burst colliding with `7.26 µs` VBlank HSYNC + `bl6_rx_ring` pops.
   - *Fix*: Added NTSC VBlank-phase + VSYNC-guard + scanline-safe TX pacing in `un_boot6.inc :: un_boot6_io_tx()` (for `un_boot6_pa7_gate == true`):
     - Anchors `un_boot6_vblank_t0` on `TICK` receipt / `PA7` HIGH → LOW edge (`t = 0.40 ms`).
     - In known VBlank (`[0..650 µs)` and `[1900..3250 µs)`), drains across `572 µs` VSYNC (`[650..1900 µs)`) and spaces bytes at `12 µs` (`ets_delay_us(12)`, `~83 KB/s`, giving `24 µs` 2-byte `UDR0` headroom `> 3×` the `7.26 µs` HSYNC) while `AVR → ESP` `OP_SD_READ` remains full gapless `1.79 Mbps`.
     - Outside VBlank or after multi-frame SD/HTTP ops (unknown phase), uses pure hardware-`CCOUNT` `ets_delay_us(110)` (`72 µs` in `BL6_VFLAG_BLANK_PROG`) — immune to `esp_timer_get_time()` tick-boundary rollovers, guaranteed `< 1 B / 63.55 µs` (`0 DOR0`) and `<= 110 B / 12.2 ms` (`< 127 B` `bl6_rx_ring`, `0 ring_ovf`).
4. **`un_turbo_release()` Permanent `160 MHz → 80 MHz` Downclock Bug (`un_esp.inc`)**:
   - *Symptom*: `un_turbo_release()` unconditionally called `esp_set_cpu_freq(ESP_CPU_FREQ_80M)` on `1 → 0` refcount even when `CONFIG_ESP8266_DEFAULT_CPU_FREQ_160=y`, halving CPU speed for the launched game until power cycle.
   - *Fix*: Captures `un_turbo_was_160 = (esp_clk_cpu_freq() >= 160000000u)` on `0 → 1` acquire and only restores `80 MHz` if the chip started at `80 MHz`.
5. **`un_uart_tx_bytes()` Unreachable PA7 Yield & Sluggish FIFO Poll (`un_esp.inc`)**:
   - *Symptom*: `wait_us += 50u; if ((wait_us & 2047u) == 0u) vTaskDelay(1);` was unreachable (`lcm(50, 2048) = 51,200 > 40,000`), and `20 µs` TX FIFO polling starved high-baud bursts; `un_strncaseeq` also triggered `-Werror=unused-function` in host bridge tests.
   - *Fix*: Polls `PA7` in `16 µs` steps with a single yield at `wait_us >= 20,000 µs` (never sleeping past a `4.5 ms` VBlank during normal `12.2 ms` active video), polls `txfifo_cnt > 4u` in `5 µs` steps, and scopes `un_strncaseeq` to the HTTP guard.

---

## 3. Live Hardware Verification Results (`2026-12-25`)

- **DUT**: Hardware Uzebox ATmega644 (`28.636363 MHz`, Bootloader 5 preserved at `0xF000`) ↔ ESP-12F (`160 MHz`, `902,960 B` binary — `14,544 B` under `917,504 B` OTA slot, `25,584 B` IRAM, `+0 B` IRAM delta).
- **Test Harness**: Dual-session ATmega644 bench (`Session A`: pure wire straight out of OTA reboot over active `SAVETRANSLINK` with **zero `+++` escape**; `Session B`: cycle-exact Bootloader 6 NTSC raster + VSYNC + `128 B` `bl6_rx_ring` + `soundMixerSaw.s:79` `bl6_rx_poll`).

| Metric | Before Fixes (Baseline `main`) | After Fixes — Session A (`SAVETRANSLINK`, zero `+++`) | After Fixes — Session B (Exact BL6 NTSC Timing) |
|---|---|---|---|
| Entry without `+++` over `SAVETRANSLINK` | **FAIL** (`0 B` after `1B UN 11`) | **PASS** (`probe=1`, `cfg 17 → 0` = `1.79M`) | **PASS** (`probe=1`, `cfg 17 → 0` = `1.79M`) |
| Post-`OP_EEPROM_RW` #2 HTTP Sync Stability | **PANIC REBOOT** (`ESP_RST_WDT`) | **PASS** (0 panics) | **PASS** (0 panics) |
| Frames Completed & Clean `OP_BOOT_APP` Exit | `1` (aborted) / `1` (hung) | **`14` frames, `boot_ok=1`, `post_9600=1`** | **`14` frames, `boot_ok=1`, `post_9600=1`** |
| SD Scan + Icon (`514 B` `OP_SD_READ` + CRC16) | `5` / `1` (`DOR_active=1`) | **`6 / 6` PASS (`3,227 B` TX @ `1.79M`)** | **`6 / 6` PASS** |
| Display Ops & Total RX Bytes (`ESP → AVR`) | `0` / `0` | `mem_wr=8, mem_rle=6`, **`1,635 B`** | `mem_wr=8, mem_rle=6`, **`1,635 B` (bit-exact!)** |
| AVR UART Errors (`DOR_vblank / vsync / active / ring_ovf / FE0`) | `DOR_active=1`, `rx_to=1` | **`0 / 0 / 0 / 0 / 0`** | **`0 / 0 / 0 / 0 / 0`** |
| ESP `UFA1` RX Stats (`hw_max`, `ring_max`, `ovf`, `ferr`, `drops`) | Zeroed by panic reboot | **`hw=22/128`, `ring=99/2047`, `0` ovf/ferr/drops** | **`0` errors** |
| Post-Exit CPU Clock (`DPORT_CTL` `0x3ff00014`) | Downclocked `80 MHz` on exit | **`0x00000001` (`160 MHz` preserved!)** | **`0x00000001` (`160 MHz` preserved!)** |
| Post-Exit UART0 Baud (`UART0_CLKDIV`) | — | **`0x208d` (`9,600.4` baud)** | **`0x208d` (`9,600.4` baud)** |

---

## 4. Live-TV Hardware Qualification (Builds #6 – #27, `2026-12-26`)

Extended live-TV testing on physical ATmega644 + 512 KiB SPI RAM + Hyperkin SNES mouse + ESP-12F uncovered and resolved six additional real-hardware issues (full cross-subsystem timing reference in [HARDWARE_TIMING_REFERENCE.md](HARDWARE_TIMING_REFERENCE.md)):

1. **TLS Heap Fragmentation (`E=7F00`, `API -2`) During `[NET]` Catalog Sync**: Resolved by top-of-heap stack cushioning (`un_boot6_tls_req`), server-`FIN` drain before close, and persisting `CONFIG_LWIP_TCP_WND_DEFAULT=4320`, `CONFIG_ESP8266_WIFI_LEFT_CONTINUOUS_RX_BUFFER_NUM=0`, and `CONFIG_MBEDTLS_ECP_NIST_OPTIM=y` (replacing `ECP_FIXED_POINT_OPTIM`) in `custom-firmware/firmware/sdkconfig.un.defaults`.
2. **Non-Blocking `[NET]` / `[LIVE]` UI & Music Removal**: Removed menu music (which stalled menu transitions and degraded mouse redraws below 60 Hz) and moved network catalog/live fetches off the input path so Hyperkin mouse movement stays 60 Hz smooth.
3. **Hyperkin SNES Mouse Blocking SD Auto-Retry + BL5 Hot-Plug Parity (Build #26)**: `!(joy_cur & BL6_MOUSE_SIG_BIT)` stayed false whenever a mouse was plugged in; narrowed deferral to active mouse motion `(ext_cur & 0x7F7Fu) != 0u`, added BL5-style double `SD_Init` retry and ~2 s idle LBA 0 card-presence polling (`BL6_PHASE_SD_POLL`).
4. **Zero-ISP Wi-Fi OTA Verified End-to-End**: Enabled `LAN PUSH: ON (:6060)` in `[SET]`, pushed a `10.5 KiB` TV-visible `AT+USEROTA` updater over `:6060`, flashed Build #26 (`917,408 / 917,504 B`) over Wi-Fi with zero ISP cable.
5. **Fast 8-Line Blank Progress Bar for `[SD]` Flashing (Build #27)**: Switched `Res_Prog_Uze_Nw` (`bl6_thin_boot.s`) and `send_boot_sd` (`un_boot6_host.c`) to `BL6_VFLAG_BLANK_PROG` (`Thin_Progress_Bar`, `progress_px` `0..255`, ~2.5–3× faster SD flashing, saving AVR and ESP flash), while preserving `prog_check_spiram_bar` (`0x1FF00` `'B','S'` SPI RAM custom-loader mailbox) so games using `uzenet_bar.h` still display full 38×24 custom loading screens.
6. **ATmega644 `F_CPU/2` SPI `WCOL` & `UNOS` `1.79M` Bring-Up**: See [HARDWARE_TIMING_REFERENCE.md](HARDWARE_TIMING_REFERENCE.md) for the exact `16`-gap `OUT→IN` vs `17`-gap `OUT→OUT` silicon proof (`-Wl,--relax` `SPIRAM_RELAX_GUARD`, `CUzeBoxEX` `CU_SPI_WCOL_TAIL` fix) and the `UNOS` `1.79M` baud-switch settle/fallback/VSYNC-gate fixes.
