# ESP8266 Binary Blob Architecture, High-Baud Audit & Hardware Probing Docs

Clean-room technical documentation of the **8 closed-source Espressif archives** (`65` linked object files, `1,115` functions, `258,546 B` code + inline literals) linked into the pinned `weber21w/uzenet-main` ESP8266 firmware (`esp-at` commit `795c42d8`, `ESP8266_RTOS_SDK` v3.4 commit `c965e03d`), plus **real-silicon 160 MHz ESP-12F measurements** and **verified pure-assembly bug fixes & upstream overlay findings**.

> **Clean-room notice**: Proprietary Espressif disassembly (`.S` sources and extracted `.o` objects) is intentionally kept **out** of this public repository in a separate local 1:1 reassembly workspace (`65/65` byte-and-relocation-identical objects, bit-identical `bootloader.bin` and `esp-at.bin` SHA-256 verification). This directory contains only clean-room behavioral documentation, MMIO register findings, interrupt-lockout/timing audits, real-silicon before/after benchmarks, and oscilloscope/logic-analyzer/ATmega644 bench-probing guides.

---

## Start Here

| Document | Focus |
|---|---|
| [HARDWARE_TIMING_REFERENCE.md](HARDWARE_TIMING_REFERENCE.md) | **Master real-silicon timing & hardware-hazard reference (ATmega644 + ESP-12F)**: `F_CPU/2` SPI `16`-gap `OUT→IN` vs `17`-gap `OUT→OUT` `WCOL` & `-Wl,--relax` (`SPIRAM_RELAX_GUARD` + `CUzeBoxEX` fix), `1.79M`/`3.58M` UART0 + `UNOS` baud-switch race & VSYNC guard, ESP8266 TLS heap/fragmentation `sdkconfig` fixes, `PD6`/`SD_CS` ISP hazard, BL6 fast 8-line SD bar + `'B','S'` mailbox, zero-ISP LAN OTA, and `UNOS` UMX1/SD blanking behavior |
| [BL6_HIGH_BAUD_AUDIT.md](BL6_HIGH_BAUD_AUDIT.md) | **Bootloader 6 (`BL6 v6.0`) `1.79 Mbps` cycle-exact NTSC raster audit, live-hardware bug catalog & Builds #5–#27 progression** (PA7 blind windows, `SAVETRANSLINK` `custom_owned`, `UN_WORKER_STACK`, SD hot-plug, fast 8-line SD flasher) |
| [HIGH_BAUD_AUDIT.md](HIGH_BAUD_AUDIT.md) | **Complete high-baud UART0 audit, Iteration 1 → 5 real-silicon benchmarks, native ATmega644 `1.79M` / `3.58M` qualification (`275.45 KB/s` bit-exact DL!) & 7-bug fix catalog**: `phy_wakeup_rf` / `lmac_check_ac` / `wdev_hw_mac_reset` lock narrowing (`234 µs → <= 40.4 µs` boot / `<= 16.0 µs` steady-state), IRAM RX-first + TX-second UART0 ISR (`249 µs` RX / `1,020 µs` TX → `<= 39 µs` / `<= 38 µs`, zero `UART_BUFFER_FULL` deadlock), `libesp8266_at_core` (`at_port` + `at_ipCmd`) 2-slot transparent ping-pong fix (`CONFIG_UN_UART0_FAST`, PR #43), `esp_at_transmit_terminal` post-`CLOSED` `+++` deadlock, and `un_coproc.inc` / `un_esp.inc` deadlock & sniffer fixes (PR #42) |
| [ARCHITECTURE.md](ARCHITECTURE.md) | Master 8-archive footprint map, Mask ROM `PROVIDE` override table, cross-archive IRQ-lockout & `ets_delay_us` hotspot rankings, real-silicon verification summary, and `lib*_dbg.a` string index |
| [`avr_probe/`](avr_probe/esp_probe.c) | **ATmega644 Uzebox PA7/GPIO0 timing & high-baud UART0 stress probe (`ESP_PROBE.uze`)**: `Timer1` `/8` (`0.28 µs`/tick) live histogram + simultaneous 115.5k / 1.79M / 3.58M UART0 stress with zero scope clips |
| [HARDWARE_PROBING.md](HARDWARE_PROBING.md) | Assembly-first bench probing workflow (`lab/*.S`), hands-free LAN HTTP `AT+USEROTA` + `AT+SYSREG` CCOUNT/`WDEV_NOW` profiling, `GPIO0`/`UN_ENTRY_GPIO` and Bootloader-5 `PD1` caveats, `4 ms` `TIOCSBRK` recovery, and ATmega644 A/B test experiments |

---

## Per-Archive Technical Reference

| Archive | Linked Objs | Funcs | Code + Lit (B) | Audit Depth | Reference |
|---|---:|---:|---:|---|---|
| `libhal.a` | 2 | 4 | 37 | Fully instruction-audited | [libhal.md](libhal.md) |
| `librtc.a` | 1 | 6 | 429 | Fully instruction-audited | [librtc.md](librtc.md) |
| `libcore.a` | 7 | 45 | 3,936 | Fully instruction-audited | [libcore.md](libcore.md) |
| `libpp.a` | 8 | 200 | 43,041 | Every function read + key paths silicon-verified (`wDev_ProcessFiq <= 17.9 µs`) | [libpp.md](libpp.md), [libpp_functions.md](libpp_functions.md) (every function), [WDEV_REGISTERS.md](WDEV_REGISTERS.md) |
| `libphy.a` | 10 | 271 | 54,415 | Every function read; behaviour documented. `phy_wakeup_rf` lockout fixed | [libphy.md](libphy.md), [libphy_functions.md](libphy_functions.md) (every function) |
| `libespnow.a` | 2 | 33 | 4,988 | Every function read; behaviour documented | [libespnow.md](libespnow.md), [libespnow_functions.md](libespnow_functions.md) (every function) |
| `libnet80211.a` | 25 | 395 | 73,269 | Every function read; behaviour documented | [libnet80211.md](libnet80211.md), [libnet80211_functions.md](libnet80211_functions.md) (every function) |
| `libesp8266_at_core.a` | 10 | 161 | 78,431 | Every function read; behaviour documented. Overlay hooks, bugs and ping-pong fix | [libesp8266_at_core.md](libesp8266_at_core.md), [libesp8266_at_core_functions.md](libesp8266_at_core_functions.md) (every function) |

## Reproducing the Facts

`custom-firmware/tools/blob_facts.py LIBDIR` reads the pinned `.a` files and prints, per function, its size, callers, callees, registers, interrupt locks and delays. It never prints instructions, so its output is safe to commit. It needs `xtensa-lx106-elf-objdump` on `PATH`. Function counts include static functions, so they are higher than the exported counts above.
