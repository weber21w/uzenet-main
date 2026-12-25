# ESP8266 Binary Blob Architecture, High-Baud Audit & Hardware Probing Docs

Clean-room technical documentation of the **8 closed-source Espressif archives** (`65` linked object files, `1,115` functions, `258,546 B` code + inline literals) linked into the pinned `weber21w/uzenet-main` ESP8266 firmware (`esp-at` commit `795c42d8`, `ESP8266_RTOS_SDK` v3.4 commit `c965e03d`).

> **Clean-room notice**: Proprietary Espressif disassembly (`.S` sources and extracted `.o` objects) is intentionally kept **out** of this public repository in a separate local 1:1 reassembly workspace (`65/65` byte-and-relocation-identical objects, bit-identical `bootloader.bin` and `esp-at.bin` SHA-256 verification). This directory contains only clean-room behavioral documentation, MMIO register findings, interrupt-lockout/timing audits, and oscilloscope/logic-analyzer/ATmega644 bench-probing guides.

---

## Start Here

| Document | Focus |
|---|---|
| [HIGH_BAUD_AUDIT.md](HIGH_BAUD_AUDIT.md) | **1.79–3.58 Mbaud UART0 deep dive**: `rxfifo_full_thresh=100` (28 B = 78 µs margin @ 3.58 Mbaud), SPI-flash UART ISR, `wDev_ProcessFiq` NMI, silent `tx_pwctrl_background` → `periodic_cal_top` → `phy_wakeup_rf` lockouts even in `WIFI_PS_NONE`, `pp_noise_test` 100 ms `vTaskSuspendAll`, and ready-to-run GPIO2 scope probes |
| [ARCHITECTURE.md](ARCHITECTURE.md) | Master 8-archive footprint map, Mask ROM `PROVIDE` override table, cross-archive IRQ-lockout & `ets_delay_us` hotspot rankings, and `lib*_dbg.a` string index |
| [`avr_probe/`](avr_probe/esp_probe.c) | **ATmega644 Uzebox PA7/GPIO0 timing & high-baud UART0 stress probe (`ESP_PROBE.uze`)**: `Timer1` `/8` (`0.28 µs`/tick) live histogram + simultaneous 115.5k / 1.79M / 3.58M UART0 stress with zero scope clips |
| [HARDWARE_PROBING.md](HARDWARE_PROBING.md) | Assembly-first bench probing workflow (`lab/*.S`), atomic `GPIO_OUT_W1TS`/`W1TC` GPIO2 oscilloscope/logic-analyzer macros, and ATmega644 A/B test experiments |

---

## Per-Archive Technical Reference

| Archive | Linked Objs | Funcs | Code + Lit (B) | Audit Depth | Reference |
|---|---:|---:|---:|---|---|
| `libhal.a` | 2 | 4 | 37 | Fully instruction-audited | [libhal.md](libhal.md) |
| `librtc.a` | 1 | 6 | 429 | Fully instruction-audited | [librtc.md](librtc.md) |
| `libcore.a` | 7 | 45 | 3,936 | Fully instruction-audited | [libcore.md](libcore.md) |
| `libpp.a` | 8 | 200 | 43,041 | Key NMI/lockout/timer paths audited | [libpp.md](libpp.md) |
| `libphy.a` | 10 | 271 | 54,415 | Vtables, I2C overrides, cal/delay audited | [libphy.md](libphy.md) |
| `libespnow.a` | 2 | 33 | 4,988 | Mapped + `rsil 3` audited | [libespnow.md](libespnow.md) |
| `libnet80211.a` | 25 | 395 | 73,269 | Mapped + Wi-Fi API/state audited | [libnet80211.md](libnet80211.md) |
| `libesp8266_at_core.a` | 10 | 161 | 78,431 | Mapped + `apply_overlay.py` hooks | [libesp8266_at_core.md](libesp8266_at_core.md) |
