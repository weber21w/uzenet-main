# ESP8266 Binary Blob Architecture & Timing Hotspot Map

Master reference for all **8 closed-source archives** (**65 linked objects**, **1,115 functions**, **258,546 bytes** of code + inline literals) linked into `weber21w/uzenet-main`'s pinned `esp-at` / `ESP8266_RTOS_SDK` v3.4 firmware.

---

## 1. Master Archive Footprint (Linked Objects Only)

| Archive | Linked Objs | Funcs | `.iram` (B) | `.text` (B) | `.rodata` (B) | `.data` (B) | `.bss` (B) | Literal Mode | Status |
|---|---:|---:|---:|---:|---:|---:|---:|---|---|
| [`libhal.a`](libhal.md) | 2 | 4 | 0 | 37 | 0 | 0 | 0 | `no_literals` | Fully documented inline |
| [`librtc.a`](librtc.md) | 1 | 6 | 0 | 429 | 0 | 0 | 0 | `inline_literals` | Fully documented inline |
| [`libcore.a`](libcore.md) | 7 | 45 | 208 | 3,728 | 228 | 0 | 12 | `inline_literals` | Fully documented inline |
| [`libespnow.a`](libespnow.md) | 2 | 33 | 0 | 4,988 | 505 | 4 | 0 | `inline_literals` | Every function read; behaviour documented |
| [`libpp.a`](libpp.md) | 8 | 200 | 0 | 43,041 | 2,974 | 387 | 3,073 | `inline_literals` | Every function read; behaviour documented |
| [`libphy.a`](libphy.md) | 10 | 271 | 0 | 54,415 | 2,296 | 47 | 57 | `inline_literals` | Every function read; behaviour documented |
| [`libnet80211.a`](libnet80211.md) | 25 | 395 | 46 | 73,223 | 4,754 | 142 | 1,374 | `inline_literals` | Every function read; behaviour documented |
| [`libesp8266_at_core.a`](libesp8266_at_core.md) | 10 | 161 | 190 | 78,241 | 7,908 | 81 | 3,075 | `separate_literals` | Every function read; behaviour documented |
| **Total** | **65** | **1,115** | **444** | **258,102** | **18,665** | **661** | **7,591** | — | **65 / 65 1:1 Verified** |

- **Bootloader (`bootloader.elf`)** links only **2** blob objects: `libcore.a :: phy.o` and `libcore.a :: uart.o`.
- **App (`esp-at.elf`)** links **64** blob objects (all 65 except `libcore/phy.o`).

---

## 2. Important Linker / ROM Override Caveats

Several symbols appear in `esp8266.rom.ld` as `PROVIDE(...)` entries, meaning the Mask ROM address is only a fallback and is **overridden at link time** by strong definitions inside these closed-source archives:

| Symbol(s) | Mask ROM Fallback (`PROVIDE`) | Actual Linked Definition | Why It Matters |
|---|---|---|---|
| `ets_delay_us` / `os_delay_us` | `0x40002668` | `libcore :: misc.o` | Uses `g_esp_ticks_per_us` + `xthal_get_ccount()`; masks argument to **16 bits (`0..65535 µs`)**! |
| `ets_timer_init`, `setfn`, `arm*`, `disarm`, `done` | `0x40002c94..2f84` | `libcore :: ets_timer.o` | Uses **FRC2 @ 5 MHz (IRQ 10)** and dispatches callbacks inside **`ppTask` (event 16)** rather than ROM task loop. |
| `rom_i2c_readReg`, `rom_i2c_writeReg`, `rom_i2c_writeReg_Mask` | `0x40007268..730c` | `libphy :: phy_chip_v5_ana_romfunc.o` | RAM/flash overrides wrap every internal analog I2C transaction (`0x60000D00+`) in **`vPortETSIntrLock()` / `vPortETSIntrUnlock()`**! |

*(Note: Automatic comments in `src/**/*.S` tag calls to these names with `ROM @ 0x4000xxxx` from `esp8266.rom.ld`; always check the table above to know whether the final linked ELF calls flash/IRAM instead of Mask ROM.)*

---

## 3. Interrupt-Lockout & Busy-Wait Hotspots (UzeNet UART0 Overrun Analysis)

The ESP8266 UART0 hardware RX FIFO holds **128 bytes** (at 8N1 = 10 bits/byte):
- At **1,789,772 baud**: 128 B fills in **~715 µs**
- At **3,579,545 baud**: 128 B fills in **~357 µs**

Any code that masks Xtensa interrupts via `vPortETSIntrLock()`, `rsil aX, 3`, or `vPortEnterCritical()` (which masks up to level 3 — **every** maskable interrupt on LX106, including UART0 IRQ 5) for longer than the FIFO fill time will trigger `UART_FIFO_OVF`!

### Top `vPortETSIntrLock` & `rsil 3` Sites Across All 8 Archives

| Archive / Object | Function | `vPortETSIntrLock` | `rsil 3` | Notes / Risk |
|---|---|---:|---:|---|
| `libpp/pp.S` | `ppTask` | **9** | 0 | Main Wi-Fi RX/TX/timer task; also nests `vPortEnterCritical` (`12` total in `pp.S`). |
| `libpp/pp.S` | `ppTxPkt` | **3** | 0 | Packet TX queue enqueue. |
| `libpp/esf_buf.S` | `esf_buf_recycle` / `esf_buf_alloc` | **3 / 2** | 0 | Linked-list pop/push on TX/RX descriptor pools (short, O(1)). |
| `libpp/lmac.S` | `lmac_check_ac` | **2** | 0 | **HIGH RISK**: Inside `vPortETSIntrLock`, on TX AC stall (`E:AC`), calls `phy_open_rf()` → `pm_wakeup_init(8,0)` + **`ets_delay_us(34)`**! |
| `libpp/lmac.S` | `lmacProcessTxTimeout` | **2** | 0 | Calls `ets_delay_us(34)` after unlocking ETS IRQ. |
| `libpp/wdev.S` | `wdev_hw_mac_reset`, `wdev_go_sniffer`, `wdev_exit_sniffer`, `wDev_MacTim*Arm` | **1 each** | 0 | Direct WDEV MAC hardware reset/control (`124` distinct MMIO addresses in `wdev.S`). |
| `libphy/phy_chip_v5_ana_romfunc.S` | `rom_i2c_writeReg` / `rom_i2c_readReg` | **1 each** | 0 | Masks ETS IRQs during every internal analog/RF/BBPLL I2C poll loop (`0x60000D00+`) when `wakeup_rf_flag == 0`. |
| `libphy/phy_chip_v6.S` | `phy_wakeup_rf` | **1** | 0 | RF wakeup sequence. |
| `libcore/ets_timer.S` | `ets_timer_setfn`, `disarm`, `arm_ms_us` | 0 | **3** | Walks singly-linked `s_timer_list` under `rsil 3`. |
| `libcore/user_interface.S` | `esp_set_cpu_freq` | 0 | **1** | Short refcounted 80↔160 MHz toggle under `rsil 3`. |
| `libcore/user_interface.S` | `esp_restart`, `system_deep_sleep_instant` | **1 each** | 0 | Only when restarting or entering deep sleep. |
| `libespnow/espnow.S` | All 17 public `esp_now_*` functions | 0 | **17** | Wraps peer-table & TX operations under `rsil 3`. |
| `libnet80211/ieee80211_api.S` | `esp_wifi_*` / `wifi_*` APIs | **1** | **34** | Short state/config guards; `esp_wifi_stop()` runs `esp_now_deinit`, `wifi_station_stop`, `wifi_softap_stop` under `rsil 3`. |

### Longest `ets_delay_us` / `os_delay_us` Busy-Wait Sites

| Archive / Object | Function | Observed Delay | Context |
|---|---|---:|---|
| `libpp/wdev.S` | `wdev_go_sniffer` | **15,000 µs (`0x3A98`)** | Entering promiscuous sniffer mode. |
| `libphy/phy_chip_v6.S` | `bbpll_cal` | **1,000 µs (`0x3E8`)** or 100 µs + 2× 1 µs | 1,000 µs at restart and in periodic calibration; 100 µs on **every channel change**. CPU at 80 MHz meanwhile. |
| `libphy/phy_chip_v6_ana.S` | `tsen_meas` | **200 µs** | On-chip temperature sensor. Never called. |
| `libcore/user_interface.S` | `system_deep_sleep_instant` | **200 µs** + 20 µs | Deep sleep prep sequence. |
| `libphy/phy_chip_v6.S` | `uart_wait_idle` | **100 µs** | After `uart_tx_flush`. |
| `libphy/phy_chip_v6_cal.S` | `rc_cal` | **100 µs** | Internal RC calibration. |
| `libpp/lmac.S` | `lmac_check_ac` / `lmacProcessTxTimeout` | **34 µs** | MAC TX recovery (`lmac_check_ac` runs this **under `vPortETSIntrLock`**!). |
| `libphy/phy_chip_v6.S` | `chip_v6_set_chan_misc` | **30 µs** | Channel switch settling. |
| `libphy/phy_chip_v6_ana.S` | `readvdd33` / `wait_rfpll_cal_end` | **25 µs** / **20 µs loop** | VDD33 ADC / RFPLL calibration poll loop. |
| `libphy/phy_sleep.S` | `pm_check_mac_idle` | **20 µs** + 2 µs loop | Waiting for the MAC to go idle, at most about 10 ms. Used by channel changes, periodic calibration, ADC reads and radio off. |

> **Why `COPROC` mode calls `esp_wifi_stop()`**: Halting Wi-Fi stops `ppTask` / `lmac` / `wdev` / `libphy` background activity so zero closed-source `vPortETSIntrLock` or `rom_i2c_writeReg` stalls can preempt UART0 RX during 1.79–3.58 Mbaud streaming!

### Real-Silicon Measurement & Fix Summary (160 MHz ESP-12F)
Live `6.25 ns` CCOUNT + `1 µs` `WDEV_NOW` profiling on a hardware Uzebox ESP-12F (`HIGH_BAUD_AUDIT.md` Sections 5–7) measured the exact bottlenecks and verified pure-assembly fixes:
- **#1 Real Bottleneck (SDK UART Driver, NOT Wi-Fi NMI)**: Stock SPI-Flash UART0 ISR took `125–249 µs` on RX and **`1,020 µs`** on `TXFIFO_EMPTY`, and permanently deadlocked on `UART_BUFFER_FULL` at `921,600` baud. Moving RX-first + TX-second handling to IRAM with `2 KB` SPSC rings and `rxfifo_full_thresh = 32` cut RX ISR to **`13.7–38.9 µs`** and TX ISR to **`22.6–51.9 µs`** (`ovf = 0`, bit-perfect `921,600` uplink & downlink).
- **#2 Real Bottleneck (`libphy/phy_chip_v6.o :: phy_wakeup_rf`, `libpp/lmac.o :: lmac_check_ac`, `libpp/wdev.o :: wdev_hw_mac_reset`)**: `phy_wakeup_rf` held `vPortETSIntrLock()` for **`233.89 µs`**. Nesting-safe lock narrowing (masking WDEV NMI + non-UART `INTENABLE` bits while keeping UART0 IRQ 5 unmasked across all three sites) cut worst-case `vPortETSIntrLock` to **`<= 40.3 µs`** boot / **`<= 16.0 µs`** steady-state (`0` spikes `>= 50 µs`), with live **`uart0_preempts = 1`** verified inside `phy_wakeup_rf` (`247 µs`) under gapless `921,600` streaming.
- **`libpp/wdev.o :: wDev_ProcessFiq` (Wi-Fi NMI) & `pp_noise_test` / `periodic_cal_top`**: Verified `wDev_ProcessFiq <= 17.9 µs`, outermost `vTaskSuspendAll → xTaskResumeAll <= 489 µs` (`<= 175 B` @ `3.58 Mbaud`), and live mid-stream `periodic_cal_top` (`bbpll_cal(1)` `1,035 µs`) produces **0** UART0 framing errors (`9 µs` when gated via `chip6_phy_init_ctrl[67] bit 1`).
- **`libesp8266_at_core` (`at_port.c.obj` + `at_ipCmd.c.obj`)**: Fixed closed-source transparent-mode single-buffer overwrite race + `1460 > 1440` MSS mismatch with zero extra heap via 2-slot `1,440 B` ping-pong inside the existing `2,920 B` allocation; documented post-`CLOSED` `+++` deadlock.
- **`uzenet-main` overlay (`un_coproc.inc` + `un_esp.inc`)**: Documented both `ucp_probe_eligible()` missing `!un_transparent` (`~3.8 KB/s` cap) and `un_service()` omitting `ucp_at_available()` from `internal_pending` (permanent 9600-baud UART0 deadlock, forensically proved on live silicon).

---

## 4. `lib*_dbg.a` Rosetta Stone Index

Espressif ships debug-string companions alongside 4 of the archives in `esp-idf/components/esp8266/lib/`:

| Release Archive | Debug Companion | Extra Unique Strings | Example Clues |
|---|---|---:|---|
| `libcore.a` | `libcore_dbg.a` (40.6 KiB) | +12 | `"open misc nvs name=%s ok, handle=%p"`, `"g_misc_nvs=%p"`, `"wifi wifi_nvs_open fail ret=%d"` |
| `libespnow.a` | `libespnow_dbg.a` (38.7 KiB) | +2 | Object headers only |
| `libpp.a` | `libpp_dbg.a` (268.1 KiB) | +74 | `"PM %s -> %s, line: %d"`, `"Set open rf timer:%u"`, `"Bcn no TIM"`, `"ALL CNT: "`, `"air: %u, recv: %u"` |
| `libnet80211.a` | `libnet80211_dbg.a` (544.3 KiB) | +246 | `"%s: unexpected state transition %s -> %s"`, `"%s: cannot get buf; size %u"`, `"%s: ignore queue, in %d state"` |

Use `tools/esp8266_symbols.py` or `xtensa-lx106-elf-objdump -d` on a `_dbg.a` member whenever you want extra printf/line-number clues for an unannotated `libpp` or `libnet80211` function.
