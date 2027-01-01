# High-Baud UART0 Audit (1.79–3.58 Mbaud) — Blob Lockouts, NMI & Driver Interaction

Complete instruction-level audit of every closed-source blob mechanism (and its interaction with the ESP8266 UART0 driver / FreeRTOS port) that can cause RX FIFO overruns, ringbuffer drops, framing errors, or latency spikes at **1,789,772 baud** and **3,579,545 baud** on `weber21w/uzenet-main`.

---

## 1. The Real Headroom Budget (Why Drops Happen Much Faster Than 128 Bytes)

The ESP8266 UART0 hardware RX FIFO is **128 bytes**, **but** the actual blind window before `UART_FIFO_OVF` is far smaller:

- `main/interface/uart/at_uart_task.c:304` configures **`.rxfifo_full_thresh = 100`** (and `.rx_timeout_thresh = 10`).
- Up to **99 bytes** sit in the hardware RX FIFO before the UART0 RX interrupt even asserts.
- Therefore, if an interrupt lockout or NMI hits right as byte #99 arrives, you only have **`128 - 99 = 29` bytes** (effectively **28 bytes** before overflow)!

| Baud Rate (8N1) | µs / Byte | Full 128 B FIFO | **Actual Margin @ `thresh = 100` (28 B)** | FreeRTOS `rx_ring_buf` Fill (`1024 B` / `2048 B`) |
|---|---:|---:|---:|---:|
| `1,789,772` | 5.59 µs | 715 µs | **156 µs** | 5.72 ms / 11.4 ms |
| `3,579,545` | 2.79 µs | 357 µs | **78 µs** | 2.86 ms / 5.72 ms |

### Four Open-Source Driver Facts That Amplify Blob Stalls
Verified directly against the linked `esp-at.elf` and `esp-idf/components/esp8266/driver/uart.c` + `freertos/port/esp8266/port.c`:

1. **`uart_rx_intr_handler_default` lives in SPI Flash (`0x402778c4`), NOT IRAM!**
   - Any Wi-Fi / LwIP flash-cache eviction forces SPI flash fetches *inside* the UART0 RX ISR.
   - Any `spi_flash_read` (`__spi_flash_read`) disables flash cache and enters `vPortEnterCritical()`.
2. **`TXFIFO_EMPTY` is checked BEFORE `RXFIFO_FULL`** (`uart.c:538` vs `uart.c:636`):
   - It's an `if / else if` inside `while (uart_intr_status != 0)`. Under full-duplex streaming, draining TX ringbuffer items and refilling the TX FIFO delays servicing a simultaneous `RXFIFO_FULL` event.
3. **ESP8266 Interrupt Priority Hierarchy**:
   - **Highest — NMI (Level 3)**: `wDev_ProcessFiq` (`0x40103718` IRAM). **Cannot be preempted by UART0 IRQ 5!**
   - **Masked by `vPortEnterCritical()` / `vPortETSIntrLock()` / `rsil 3`**: `port.c:242–331` executes `rsil XCHAL_EXCM_LEVEL` (masking **all** Level-1 IRQs, including UART0 IRQ 5!), and `vPortETSIntrLock()` additionally spins on `INT_ENA_WDEV = WDEV_TSF0_REACH_INT`.
   - **Level 1**: UART0 IRQ 5 (`uart_rx_intr_handler_default`), FRC2 IRQ 10 (`ets_timer_handler_dsr`).
   - **Scheduler-masked (`vTaskSuspendAll`)**: UART0 ISR still fires, **but `at_uart_task` cannot run** to drain `rx_ring_buf` → triggers `UART_BUFFER_FULL` (which disables UART0 RX interrupts in `uart.c:657`!).
4. **Integer-Truncation Baud Error in `uart_set_baudrate()` (`uart.c:185`)**:
   - ESP8266 `UART_CLKDIV` is integer-only (`80 MHz / div`), and `uart.c:185` truncates (`80000000 / baud_rate`) instead of rounding:
     - `1,789,772`: `80e6 / 1789772 = 44.698` → truncates to `div = 44` (**`1,818,182` baud = +1.59% error**; rounding to `div = 45` gives `1,777,778` baud = **-0.67% error**, >2× tighter stop-bit margin!).
     - `3,579,545`: `80e6 / 3579545 = 22.349` → `div = 22` (**`3,636,364` baud = +1.59% error**).
   - Good news: `uzenet-main`'s `un_uart_switch_baud()` calls `uart_set_baudrate()` (no FIFO reset pulse, unlike `libcore/uart.S :: uart_div_modify`), and waits `ets_delay_us(250)` after `uart_wait_tx_done()` for the shift register to flush.

---

## 2. All Six Blob Stalls That Can Break High-Baud UART0 (Instruction-Verified)

### Stall #1 — `wDev_ProcessFiq` (4.5 KiB IRAM NMI Handler)
- **Location**: `src/libpp/wdev.S` (`L1372–3151`, `0x40103718` IRAM, `4,495 B`).
- **Why it hits UART0**: Runs at **NMI priority** (`NMIIrqIsOn++`). UART0 IRQ 5 is completely blocked until `wDev_ProcessFiq` returns!
- **What happens inside NMI**:
  - Multi-packet hardware RX loops (`L1873..2290`, `L2302..3083`, `L1959..3142`) drain queued RX descriptors in a single NMI entry.
  - Calls **`heap_caps_get_dram_free_size()`**, **`_heap_caps_malloc()`**, **`memcpy()`** (copying full 802.11 frames!), **`esf_rx_buf_alloc()`**, **`lmacRxDone()`**, **`lmacProcessTxSuccess()`** (which calls `rcUpdateTxDone`, then `ppProcessTxQ` → `lmacTxFrame` to start the next frame!), **`pp_post()`**, and **`_heap_caps_free()`** — all in IRAM (`11,843 B` of blob code sits in IRAM specifically to support this NMI!).
- **Note on `0x60000000` at L1363/L2652**: Verified to be the arithmetic constant `-0xA0000000` (`add.n a12, a12, a2` testing `(a7 & 0xA0000000) == 0xA0000000`), **not** a `UART0_FIFO` access.

### Stall #2 — Periodic Calibration Triggered by TX Power Correction, Even in `WIFI_PS_NONE`
- **Call chain**:
  1. `src/libpp/pp.S` (`ppTask` Event 4 TX-done, `L2378–2395`): After 5 accumulated **retries** (1 in soft-AP mode; counter `.L_s115_0`; frames sent first time do not count), calls **`tx_pwctrl_background(1, 0)`**.
  2. `src/libphy/phy_chip_v6_cal.S` (`tx_pwctrl_background`, `L2128–2198`): Runs `get_phy_target_power()`, `tx_pwctrl_cal()` (`844 B`), `tx_pwctrl_bg_init()`, then takes the absolute value of `chip6_sleep_params[94]`, the TX gain corrections added up since the last trigger. **At 8 (2 dB)** it calls **`periodic_cal_top(0)`**. Despite the name `rom_abs_temp`, no temperature is read.
  - `src/libphy/phy_chip_v6.S` (`periodic_cal_top`, `L4036–4076`): Alternates on `periodic_cal_flag` (runs every 2nd trigger), then calls:
     - `pm_set_sleep_mode(4)`
     - **`bbpll_cal(1)`** → drops `DPORT_CTL` to 80 MHz, toggles `ANA_I2C_BBPLL_CTL` (`0x60000d40`), calls **`ets_delay_us(1000)`** (`1 ms`!), then restores 160 MHz.
     - **`periodic_cal(0)`** → `init_cal_dcoffset()` + `rtc_mem_backup()`
     - **`pm_wakeup_init(4, 0)`** *(note: deeper audit of `phy_sleep.S` + live Iteration 4 testing confirmed that `mode = 4` skips `phy_wakeup_rf()` — only `mode = 8`, used by `phy_open_rf` and `lmac_check_ac`, calls `phy_wakeup_rf()`, which holds `vPortETSIntrLock()` for 138 assembly lines / `233.89 µs`)*.
- **Why this matters for UzeNet**: `WIFI_PS_NONE` does not prevent it. On a link with retries, the calibration stops Wi-Fi for about 1 ms, or up to about 11 ms if the MAC stays busy *(derived)*. It never reaches `phy_wakeup_rf`, so UART0 interrupts are not locked out.
- **Built-in kill switches discovered in assembly**:
  - `chip6_phy_init_ctrl[67]` bit 0 (`tx_pwctrl_background` L2136–2137): bypasses all background TX power tracking.
  - `chip6_phy_init_ctrl[67]` bit 1 (`periodic_cal_top` L4051–4053): bypasses the work in `periodic_cal_top`. This is byte 99 of the PHY init data, so it can be set without a patch.
  - Global bytes `phy_set_most_tpw_disbg` (`L2140`) and `tout_dis_txpwr_track` (`L2143`): either non-zero bypasses `tx_pwctrl_background`.

### Stall #3 — `pp_noise_test` 100 ms Periodic Timer Freezes the FreeRTOS Scheduler!
- **Location**: `src/libpp/pp.S` (`.L_s52_60`, `L491–587`; `NoiseTimerInterval = 100` ms at `L3211`).
- **Behavior**: Fires every **100 ms** via `ets_timer` → `ppTask` event `16`:
  1. Calls **`__wifi_task_suspend_all()`** (`vTaskSuspendAll()`) — **freezes `at_uart_task` and all other FreeRTOS tasks**!
  2. Runs `noise_check_loop(1, 1)` (calls `ram_start_noisefloor` / `ram_get_noisefloor` / `ram_set_noise_floor`), `RxNodeNum()` (takes `vPortETSIntrLock`), `TxNodeNum()`, `read_hw_noisefloor()`.
  3. Every **2,100 ms** (when the tick count passes `0x7D0 / 100 = 20`): calls **`lmac_check_ac()`** while all other tasks are STILL suspended!
  4. Re-arms `os_timer_arm(..., 100 ms)` (`rsil 3`) and calls `__wifi_task_resume_all()`.

### Stall #4 — `lmac_check_ac` TX Stall Recovery (Nested Lockout + RF Wakeup + 34 µs Delay)
- **Location**: `src/libpp/lmac.S` (`L1979–2135`).
- On RX hang (`"E:RX %x\n"`): calls `wdev_hw_mac_reset()` inside `vPortETSIntrLock()` (`L2005–2020`).
- On TX AC hang (`"E:AC %d, %d, %d\n"`): enters **`vPortETSIntrLock()`** (`L2065`) and—while UART0 IRQ 5 is masked—calls `phy_open_rf()` → `pm_wakeup_init(8, 0)` → `phy_wakeup_rf()`, a **second** `pm_wakeup_init(8, 0)`, AND **`ets_delay_us(34)`** (`L2103`) before unlocking at `L2135`!

### Stall #5 — `wDev_recycle_hw_rx_buf` & `wdev_hw_mac_reset`
- **Location**: `src/libpp/wdev.S`:
  - `wDev_recycle_hw_rx_buf` (`L937–1020`): holds `vPortETSIntrLock()` across `_heap_caps_free()`, `wDev_Set_hwrxdescbit()`, and `wDev_Check_And_Move_hwbuf()`.
  - `wdev_hw_mac_reset` (`L4704–4830`): holds `vPortETSIntrLock()` across 126 lines (5× `wdev_reg_store`, hardware reset, 5× `wdev_reg_restore`).

### Stall #6 — `rom_i2c_readReg` / `rom_i2c_writeReg` (IRAM ROM Overrides)
- **Location**: `src/libphy/phy_chip_v5_ana_romfunc.S` (`L1609–1633`, `L1720–1746`; IRAM `0x40105278` / `0x4010534c`).
- Whenever `wakeup_rf_flag == 0`, every internal analog I2C register access (`0x60000D00 + host_id*4`) executes `vPortETSIntrLock()`, spins `while (*reg & 0x02000000)`, then calls `vPortETSIntrUnlock()`.

---

## 3. Complete `ppTask` Event Dispatch Table (`src/libpp/pp.S`, L2278–2686)

| Event ID | Handler in `ppTask` | Lockouts / Calls |
|---:|---|---|
| `0, 1, 2, 3` | `.L_s103_140` | Clears flag under `vPortETSIntrLock` → **`ppProcessTxQ(ac)`** |
| `4` | `.L_s103_164` | Drains TX-done list (`pTxRx->+168`) under `vPortETSIntrLock` + `vPortEnterCritical`, invokes TX callbacks, calls **`tx_pwctrl_background()`**, `esf_buf_recycle()`, `pm_reset_keepalive_time()`, `ppCheckTxIdle()` |
| `5` | `.L_s103_2f8` | Drains RX queue (`pTxRx->+176`) under `vPortETSIntrLock` + `vPortEnterCritical` → `sta_input()`, `hostap_input()`, `ieee80211_recv_action()`, `ppRecycleRxPkt()` |
| `8` | `.L_s103_4c8` | Calls `.L_s93_38` (TX wait-queue / aggregation processor, uses `vPortETSIntrLock` + `vPortEnterCritical`) |
| `9` | `.L_s103_4e9` | `ppProcessRxPktHdr(par)` |
| `10` | `.L_s103_4ad` | Clears pending flag under `vPortETSIntrLock` only (no-op event) |
| `11` | `.L_s103_4f4` | Invokes callback `g_ic->+0x148->+4()` if non-NULL |
| `12` | `.L_s103_48c` | **`lmacProcessTxTimeout()`** (posted by `wDev_ProcessFiq` on WDEV int bit 29; has 2 `vPortETSIntrLock` blocks + `ets_delay_us(34)`) |
| `16` | `.L_s103_520` | **`ets_timer_proc()`** (posted by FRC2 IRQ 10 ISR `ets_timer_handler_dsr`; runs `pp_noise_test` every 100 ms!) |

---

## 4. Assembly-Only Lab Probe Recipes (ATmega644 `PA7/GPIO0` + Oscilloscope)

All experiments below keep `src/` 100% 1:1 untouched and edit only `lab/<archive>/<stem>.S`.

> **Probing caution on `GPIO0` (`PA7`) with `two-m-20261210`**: `GPIO0` is wired to `UN_ENTRY_GPIO` (`PA7`), which `un_gpio_sample()` polls every 5–10 ms to trigger binary UzeNet entry (`un_enter()`). Continuous high-rate NMI pulsing on `GPIO0` can occasionally be sampled LOW by `un_gpio_sample()` and trigger spurious session entry (silencing AT mode). For live Wi-Fi / UzeNet profiling, use the **CCOUNT (`6.25 ns`) + `WDEV_NOW` (`1 µs`) IRAM profiler** (Section 5–6, zero GPIO pin contention), or disable `un_gpio_sample()` when taking `GPIO0` oscilloscope / `ESP_PROBE.uze` captures. (If probing a free pin like `GPIO2`, push-pull `LAB_GPIO_HIGH_SAFE GPIO2_BIT` / `LAB_GPIO_LOW_SAFE GPIO2_BIT` has no `UN_ENTRY_GPIO` conflict.)

### Setup: Ensure `GPIO0` IO_MUX Is `FUNC_GPIO0` at Boot
```bash
python3 tools/lab_probe.py init libcore/app_main.S
```
In `lab/libcore/app_main.S`, clear bits `[8, 5:4]` (`& 0xFFFFFECF`) on `PERIPHS_IO_MUX_GPIO0_U (0x60000834)` inside `base_gpio_init:` while leaving `GPIO0` released (high-Z / pull-up HIGH).

### Probe 1 — Measure Exact `wDev_ProcessFiq` (NMI) Width Under Live Wi-Fi + 3.58 Mbaud
```bash
python3 tools/lab_probe.py init libpp/wdev.S
```
In `lab/libpp/wdev.S`:
- At `wDev_ProcessFiq:` (right after `s32i a14, a1, 96`): `LAB_GPIO_OD_LOW_SAFE GPIO0_BIT`
- On the **outer** NMI exit path (right before `j .L_s103_13eb` after `NMIIrqIsOn` decrements back to `0` — nesting-safe!): `LAB_GPIO_OD_RELEASE_SAFE GPIO0_BIT`
- **What to measure**: Run `ESP_PROBE.uze` on the ATmega644 (`ACT-LO` polarity, press `A` for 1 s burst or `B` for auto-sample, optionally enable `1.79M`/`3.58M` UART stress with `UP`/`DOWN`). Watch the `78-156` and `156-357` µs histogram buckets directly!

### Probe 2 — Catch `phy_wakeup_rf` & `periodic_cal_top` Stalls During `WIFI_PS_NONE`
```bash
python3 tools/lab_probe.py init libphy/phy_chip_v6.S
```
- **Measure**: Bracket `phy_wakeup_rf:` (`vPortETSIntrLock` → `vPortETSIntrUnlock`) and/or `periodic_cal_top:` with `LAB_GPIO_OD_LOW_SAFE GPIO0_BIT` / `LAB_GPIO_OD_RELEASE_SAFE GPIO0_BIT`.
- **Assembly A/B test (1-instruction skip)**: Inside `lab/libphy/phy_chip_v6.S :: periodic_cal_top:`, jump straight to `.L_s167_78` (or in `lab/libphy/phy_chip_v6_cal.S :: tx_pwctrl_background:`, jump straight to `.L_s85_f4`) and compare UART0 overrun count over a 10-minute warm-up run on your ATmega644!

### Probe 3 — Measure `pp_noise_test` 100 ms Scheduler Freeze (`vTaskSuspendAll`)
```bash
python3 tools/lab_probe.py init libpp/pp.S
```
- Bracket `.L_s52_60:` (right after `call0 __wifi_task_suspend_all` → right before `call0 __wifi_task_resume_all`) with `LAB_GPIO_OD_LOW_SAFE GPIO0_BIT` / `LAB_GPIO_OD_RELEASE_SAFE GPIO0_BIT`.
- **What to measure**: Exact duration `at_uart_task` is frozen every 100 ms (and the taller spike every 2,000 ms when `lmac_check_ac()` runs!). Check whether `UART_BUFFER_FULL` correlates with that 2 s spike.

### Probe 4 — Measure `rom_i2c_writeReg` / `rom_i2c_readReg` Lockout Widths
```bash
python3 tools/lab_probe.py init libphy/phy_chip_v5_ana_romfunc.S
```
- Bracket `vPortETSIntrLock` → `vPortETSIntrUnlock` in `rom_i2c_writeReg` / `rom_i2c_readReg` with `LAB_GPIO_OD_LOW_SAFE GPIO0_BIT` / `LAB_GPIO_OD_RELEASE_SAFE GPIO0_BIT` to measure exact analog I2C bus busy-poll time on silicon.

### Build & Compare
```bash
python3 tools/lab_probe.py diff
make lab                                 # -> build/lab/esp-at-lab.bin
# Compare on bench vs 1:1 baseline: build/relink/esp-at-relink.bin
python3 tools/lab_probe.py reset         # clean slate for next experiment
```

---

## 5. Iteration 1 Real-Silicon Measurements (160 MHz `6.25 ns` `CCOUNT` + `1 µs` `WDEV_NOW`)

Measured directly on a hardware Uzebox ESP-12F (BergMicro 4 MiB flash `0x1640E0`, `160 MHz` CPU, `WIFI_PS_NONE`, `AT+RFPOWER=78`, connected to Wi-Fi ch 1 `-54 dBm` + live UzeNet Room TLS tunnel) using a pure-assembly IRAM profiler (`lab/extra/lab_ccount_profiler.S` + `lab/libpp/wdev.S`) read back over UART0 via `AT+SYSREG=0,<addr>` and flashed over LAN HTTP `AT+USEROTA`:

### Live Register Verification (`AT+SYSREG=0`)
- `DPORT_CTL` (`0x3ff00014`) = `0x1` (**160 MHz CPU**, `6.25 ns`/`CCOUNT` tick; note FreeRTOS 1 kHz tick resets `CCOUNT` every `1 ms`, so unmasked task timings use monotonic `1 µs` `WDEV_NOW` @ `0x3ff20c00`).
- `UART0_CONF1` (`0x60000024`) = `0x8a000a64` (**confirms live `rxfifo_full_thresh = 0x64 = 100`**, `rx_tout_thrhd = 10`, `txfifo_empty_thrhd = 10`).
- `UART0_INT_ENA` (`0x6000000c`) = `0x11d` (`RXFIFO_FULL | PARITY_ERR | FRM_ERR | RXFIFO_OVF | RXFIFO_TOUT`).
- `NoiseTimerInterval` (`0x3ffe865c`) = `0x0064` (`100 ms`); `chip6_phy_init_ctrl[67]` (`0x3ffed529`) = `0x00` (background TX power control / periodic calibration active even in `WIFI_PS_NONE`).

### Measured Latency & Lockout Table Across Workloads

| Metric / Function | Boot + Assoc + Room TLS (Cumul.) | Idle Wi-Fi + Room Beacons (5 s) | `AT+CWLAP` Active Scan (14 APs) | Passive LAN TCP Flood (`49 KB`) + Pings (3 s) | High-Baud Verdict (`78 µs` @ 3.58M / `156 µs` @ 1.79M) |
|---|---|---|---|---|---|
| **`UART0` ISR (`uart_intr_service` + `uart_rx_intr_handler_default`, SPI Flash)** | `avg 123.19 µs`, **`max 178.38 µs`** (`601` ISRs) | `avg 127.87 µs`, **`max 180.37 µs`** | `avg 125.29 µs`, **`max 249.41 µs`** | `avg 125.23 µs`, **`max 151.34 µs`** | **#1 KILLER — exceeds BOTH 78 µs & 156 µs cliffs on routine ISRs!** |
| **`vPortETSIntrLock` (outermost IRQ+NMI mask)** | `54,873` calls, `avg 1.71 µs`, **`max 233.89 µs`** (`2` spikes: `231.91` & `233.89 µs` @ **`phy_wakeup_rf+0x2a`**) | `3,286` calls, `avg 2.96 µs`, `max 14.18 µs` (`ppTxPkt+0x1b1`) | `2,772` calls, `avg 2.58 µs`, `max 14.68 µs` (`ppTxPkt+0x1b1`) | `1,320` calls, `avg 1.90 µs`, `max 14.10 µs` (`ppTxPkt+0x1b1`) | **#2 KILLER — `phy_wakeup_rf+0x2a` (`234 µs`) blows past BOTH cliffs; all other 54,871 calls `< 25 µs`!** |
| **`wDev_ProcessFiq` (Wi-Fi NMI Level 3, IRAM)** | `1,552` NMIs, `avg 8.64 µs`, **`max 13.00 µs`** (`WDEV_INT=0x80000`) | `386` NMIs, `avg 8.50 µs`, **`max 12.78 µs`** | `275` NMIs, `avg 8.20 µs`, **`max 10.90 µs`** | `199` NMIs, `avg 8.82 µs`, **`max 16.60 µs`** (`WDEV_INT=0x100`) | **SAFE (< 17 µs!)** — ~5× below `3.58M` cliff; NOT the primary overrun source! |
| `phy_wakeup_rf` (total, `WDEV_NOW`) | `2` calls, `avg 241.5 µs`, **`max 243 µs`** | `0` calls | `0` calls | `0` calls | Fires when the radio is switched on, not in `periodic_cal_top` |
| `tx_pwctrl_background` (total task time) | `48` calls, `avg 141.9 µs`, `max 264 µs` | `10` calls, `avg 139 µs`, `max 144 µs` | `3` calls, `avg 138.7 µs`, `max 140 µs` | `1` call, `143 µs` | Non-blocking unless 2 dB of TX correction triggers `periodic_cal_top` |
| `lmac_check_ac` | `32` calls, `avg 18.6 µs`, `max 24 µs` | `6` calls, `max 19 µs` | `6` calls, `max 19 µs` | `6` calls, `max 19 µs` | Clean unless TX AC hangs |
| `rom_i2c_readReg` / `writeReg` | `858` R / `963` W, `avg 4.7/4.5 µs`, `max 11 µs` | `0` / `0` | `295` R / `480` W, `avg 4.8 µs`, `max 15/14 µs` | `0` / `0` | Small per-call (`<= 15 µs`), high count during channel hops |
| `wDev_recycle_hw_rx_buf` | `345` calls, `avg 4.4 µs`, `max 11 µs` | `112` calls, `max 6 µs` | `43` calls, `max 11 µs` | `47` calls, `max 8 µs` | Safe (`<= 11 µs`) |
| `__wifi_task_suspend_all` | `1,017` calls, `avg 4.1 µs`, `max 9 µs` | `185` calls, `max 9 µs` | `121` calls, `max 9 µs` | `130` calls, `max 9 µs` | Fast entry call (`vTaskSuspendAll`); watch total suspend-to-resume span |

### Two Additional Live High-Baud Firmware Bugs Caught on Hardware
1. **Permanent UART0 RX Deadlock at `921,600` Baud Full-Duplex (`UART_BUFFER_FULL`):**
   - Under `921,600`-baud `un_uart_direct()` transparent TCP streaming (`208,896 B` UART TX into ESP @ `69.6 KB/s` + `82,600 B` concurrent TCP downlink → `42,086 B` UART RX), `rx_ring_buf` saturated and `uart_rx_intr_handler_default` (`uart.c:657`) disabled `UART_RXFIFO_TOUT_INT_ENA | UART_RXFIFO_FULL_INT_ENA` (`rx_buffer_full_flg = true`).
   - UART0 became permanently silent at all bauds (ignoring `+++` and `AT`), while the ESP8266 Wi-Fi/LwIP stack remained 100% alive (`ping` = `7.88 ms`, `0%` loss). Also note `uart_flush_input()` (`uart.c:915–934`) clears `rx_buffer_full_flg` without calling `uart_enable_rx_intr()`.
2. **AT-Mode 1-Byte-Per-Event Stall Outside `9200..10000` Baud (`un_coproc.inc:814`):**
   - Outside `9200..10000` baud, `un_boot6_eligible()` (`un_boot6.inc:734`) becomes `false`, so `un_uart_notify()` bypasses `un_boot6_service()` and wakes `esp-at` directly.
   - `ucp_probe_service()` (`un_coproc.inc:814`) loops `while (... && ucp_pass_len == ucp_pass_pos)` — stopping immediately after pushing **1 byte**, stranding remaining bytes in the UART ring buffer until the next UART RX event (only bypassed in transparent mode where `un_uart_direct()` is true).

### Priority-Reordered Optimization Roadmap (Driven by Real-Silicon Data)
1. **Priority #1 — IRAM RX-First + TX-Second `UART0` ISR Fast-Path + Lower `rxfifo_full_thresh` (`100` → `32`):**
   - Move both RX FIFO draining and TX FIFO refilling into IRAM (cutting RX ISR latency from **`125–249 µs` → `14–39 µs`** and eliminating the **`1,020 µs`** Flash `TXFIFO_EMPTY` stall), service `RXFIFO_FULL/TOUT` *before* `TXFIFO_EMPTY`, lower `rxfifo_full_thresh` from `100` to `32` (expanding margin from **28 B → 96 B** = `536 µs` @ 1.79M / `268 µs` @ 3.58M), round `UART0_CLKDIV`, and prevent `UART_BUFFER_FULL` from permanently killing RX IRQs.
2. **Priority #2 — Eliminate the `234 µs` `phy_wakeup_rf+0x2a` `vPortETSIntrLock()` Cliff:**
   - Narrow `phy_wakeup_rf`'s lock in pure assembly so it masks Wi-Fi NMI and all non-UART Level-1 IRQs while keeping **only UART0 IRQ 5 (`0x20`) unmasked**, allowing IRAM RX FIFO draining straight through RF wakeup without touching RF/Wi-Fi concurrency guarantees.
3. **Priority #3 — Fix Transparent-Mode Data Integrity & High-Baud Sniffer Bugs:**
   - Fix `libesp8266_at_core` (`at_port.c.obj` + `at_ipCmd.c.obj`) single-buffer overwrite race and `1460 > 1440` MSS mismatch using 2-slot ping-pong inside the already-allocated `2,920 B` buffer.
   - Fix `two-m-20261210` `un_coproc.inc` (`ucp_probe_eligible()` missing `&& !un_transparent` and 1-byte `ucp_probe_service()` throttle) and `un_esp.inc` (`internal_pending` missing `ucp_at_available()` permanent 9600-baud deadlock).

---

## 6. Iterations 2 & 3 Real-Silicon Results (Pure Xtensa Assembly Fixes)

All blob and driver fixes were implemented in **pure Xtensa LX106 assembly** under `lab/` (zero C rewrites, keeping all `65/65` `src/` objects 100% 1:1 byte-and-reloc identical and `bootloader.bin` bit-identical `+0 B`), OTA-flashed to the same 160 MHz hardware Uzebox ESP-12F (`192.168.0.11`, `WIFI_PS_NONE`), and verified live across every workload.

### Side-by-Side Real-Silicon Latency & Stability Comparison (Iter 1 → Iter 2 → Iter 3.4)

| Workload / Metric | Iteration 1 (Stock 1:1 Baseline) | Iteration 2.0 / 2.1 (IRAM RX + PHY Lock) | **Iteration 3.4 (Full-Duplex IRAM RX/TX + Bypass + Ping-Pong MSS)** | Net Improvement |
|---|---|---|---|---|
| **Boot `vPortETSIntrLock` max** (`phy_wakeup_rf`) | **`233.89 µs`** (`2` spikes `>= 50 µs` @ `phy_wakeup_rf+0x2a`) | **`30.33 µs`** (`0` spikes `>= 50 µs`) | **`40.31 µs`** across `50,688` boot calls (`0` spikes `>= 50 µs`, `phy_wakeup_rf` max `246 µs` protected cleanly) | **5.8×–7.7× lower; `0` cliffs** |
| **Idle 5 s** (`UART0` ISR / `ETS` max / `NMI` max) | `127.87 / 180.37 µs` / `14.18 µs` / `12.78 µs` | `24.5 / 35.5 µs` / `15.47 µs` / `12.8 µs` | **`24.18 / 31.24 µs`** / **`9.23 µs`** / **`10.28 µs`** (`ovf=0`, `drops=0`) | **5.8× lower UART0 max** |
| **`AT+CWLAP` Scan** (`UART0` ISR / `ETS` max / `NMI` max) | `125.29 / 249.41 µs` / `14.68 µs` / `10.90 µs` | `24.1 / 33.1 µs` / `11.26 µs` / `10.8 µs` | **`23.91 / 33.33 µs`** / **`9.74 µs`** / **`9.94 µs`** (`tx_iram` max **`9.65 µs`**, `ovf=0`) | **7.5× lower UART0 max** |
| **Wi-Fi TCP Flood + Active Ping (3.0 s)** (`UART0` / `ETS` / `NMI`) | `125.23 / 151.34 µs` / `14.10 µs` / `16.60 µs` | `24.5 / 35.4 µs` / `15.61 µs` / `15.4 µs` | **`24.42 / 35.59 µs`** / **`14.19 µs`** / **`16.27 µs`** (`max_rxfifo=32/128`, `ovf=0`) | **4.3× lower UART0 max** |
| **`921,600` Full-Duplex 3.0 s Stress (`lab_ota_bench.py` Scenario 4)** | **PERMANENT UART0 DEADLOCK** (`UART_BUFFER_FULL` killed RX IRQs) | Survived `208,896 B` (`ovf=0`, `max_rxfifo=33/128`), **but** exposed **`1,020.19 µs`** Flash `TXFIFO_EMPTY` stall & `ucp_probe` `~3.8 KB/s` cap | **SURVIVED `211,968 B` + `60,200 B` TCP DL** cleanly! `rx_fast` **`14.76 / 38.70 µs`**, **`tx_iram` max `37.66 µs`**, `max_rxfifo=34/128`, `ovf=0`, `NMI max=16.70 µs`, `ETS max=14.16 µs`, clean return to `9600` AT | **Deadlock eliminated; TX ISR max 27× faster (`1,020 µs` → `37.7 µs`)** |
| **Free Heap (`AT+SYSRAM?`)** | Stock baseline (`1024 B` RX + `2048 B` TX stock ringbufs) | Min free dipped to `788 B` before shrinking unused stock rings | **`30,396 B` free / `2,804 B` min free** (shrinking unused stock rings `1024/2048 → 132/132 B` offsets the `2 KB RX + 2 KB TX` DRAM SPSC rings!) | **Healthy heap margin** |

### Iteration 3.4 Bit-for-Bit Data Integrity Verification (`diag_921k.py`, Ascending Non-`+++` Pattern)

| Test Case (Transparent TCP `AT+CIPMODE=1`) | Verified Payload & Throughput | Integrity Verdict | `max_rxfifo` / `ovf` / `ferr` / `drops` | ISR & Lockout Maxima (`rx_fast` / `tx_iram` / `NMI` / `ETS`) |
|---|---|---|---|---|
| **`115,200` Uplink (`16,384 B`)** | `16,384 / 16,384 B` (`10.7 KB/s`) | **100% BIT-PERFECT (`0` mismatches)** | `32/128` / `0` / `0` / `0` | `21.69 / 37.14 µs` / `—` / `10.96 µs` / `14.21 µs` |
| **`921,600` Uplink (`32,768 B`)** | `32,768 / 32,768 B` (`56.5 KB/s`) | **100% BIT-PERFECT (`0` mismatches)** | `33/128` / `0` / `0` / `0` (`max_used=1856/2047`) | `14.96 / 37.16 µs` / `—` / `17.90 µs` / `14.14 µs` |
| **`921,600` Downlink (`65,536 B`)** | `65,536 / 65,536 B` (`62.7 KB/s`) | **100% BIT-PERFECT (`0` mismatches)** | `32/128` / `0` / `0` / `0` | `—` / **`22.64 µs`** (`471` ISRs) / `16.46 µs` / `14.19 µs` |
| **`921,600` Full-Duplex (`32,768 B` up + `65,536 B` down)** | DL: `65,536 / 65,536 B` (`110.0 KB/s`); UL: `27,135` TCP + `5,633` unpaced ring drops = `32,768` exact | **Downlink 100% BIT-PERFECT (`0` mismatches)**; **ZERO `1,460 B` buffer overwrites!** (`at_port`/`at_ipCmd` race fixed!) | `34/128` / `0` / `15`\* / `5,633`\*\* | `13.74 / 38.89 µs` / `51.94 µs` / `16.70 µs` / `14.11 µs` |

- \* **`ferr = 15` (full-duplex jumper crosstalk)**: Under simultaneous `921,600`-baud TX+RX on unshielded jumper wires, capacitive TX→RX crosstalk causes occasional single-bit flips (e.g. `0xa8 → 0x28`), whereas isolated `921,600` uplink (`32 KB`) and downlink (`64 KB`) both show **`ferr = 0`** and 100% bit-perfect integrity.
- \*\* **Unpaced uplink drops (`PC_rx + drops == 32,768` exact)**: Without UART flow control (`CTS`/`RTS` or `PA7`), blasting unpaced `921,600`-baud uplink while simultaneously receiving `110 KB/s` Wi-Fi downlink transiently saturates half-duplex 802.11 airtime and fills the `2,048 B` RX ring cleanly (`ovf = 0`, zero corruption, exact byte accounting).

### Iteration 4 Real-Silicon Deep Audit: Scheduler-Freeze Span, Live `bbpll_cal(1)` & Live `phy_wakeup_rf()` Preemption

Iteration 4 (`esp-at-lab.bin = 899,120 B`, `7` pure-assembly overrides, `65/65` `src/` 1:1 verified) upgraded `lab_phy_nmi_lock_keep_uart0` / `lab_phy_nmi_unlock_keep_uart0` to be **nesting-safe** (`phy_in_progress` + `phy_fallback` depth counters, with `__wrap_vPortETSIntrLock`/`Unlock` treating calls while `phy_in_progress > 0` as no-ops so nested `rom_i2c_writeReg` inside `pm_wakeup_init` never prematurely re-enables WDEV NMI), extended it to **`libpp/lmac.S :: lmac_check_ac`** (`"E:RX"` & `"E:AC"` recovery) and **`libpp/wdev.S :: wdev_hw_mac_reset`**, and replaced the `vTaskSuspendAll` entry probe with the **true outermost `vTaskSuspendAll()` → `xTaskResumeAll()` span** (`sched_suspend_span` + worst caller PC) and a **`periodic_cal_top`** probe:

| Iteration 4 Live Silicon Experiment | Measured Result | High-Baud Verdict (`3.58 Mbaud` / `2,048 B` IRAM RX Ring) |
|---|---|---|
| **Outermost `vTaskSuspendAll` → `xTaskResumeAll` (`sched_suspend_span`)** | Boot: **`max 460 µs`** (`pm_goto_rf_on+0xb`, `avg 153.8 µs`); Idle 5 s (with `pp_noise_test` 100 ms & 2 s `lmac_check_ac`): **`max 313 µs`** (`ieee80211_output_pbuf+0x5c`); `AT+CWLAP` (15 APs): **`max 298 µs`**; `921,600` streaming: **`max 296–489 µs`** | **Stall #3 SAFE** — even a `489 µs` freeze accumulates only **`175 B`** @ `3.58 Mbaud` (`< 9%` of `lab_rx_ring`!). |
| **EXP 1: Forced `periodic_cal_top(0)` → `bbpll_cal(1)` Mid-Stream @ `921,600`** (`chip6_sleep_params[94]=20`, `periodic_cal_flag=1`, `bbpll_cal_flag=0`) | `periodic_cal_top`: `cnt=1`, **`max 1,035 µs`** (`tx_pwctrl_background` `1,181 µs`); `phy_wakeup_rf`: `cnt=0` (confirms `pm_wakeup_init(4,0)` skips RF wakeup); **`ferr=0`, `ovf=0`, `drops=0`**, `max_rxfifo=33/128`, `rx_max_used=193/2047`, `ETS max=14.10 µs`; **`32,768 / 32,768 B` BIT-PERFECT (`56.9 KB/s`)**! | **Zero UART0 clock glitch or framing error during `bbpll_cal(1)`** (`1,035 µs` = `370 B` @ `3.58 Mbaud`, `< 19%` of `lab_rx_ring`!). |
| **EXP 2: `periodic_cal_top` Gated via `chip6_phy_init_ctrl[67] |= 0x02`** (same forced trigger @ `921,600`) | `periodic_cal_top`: `cnt=1`, **`max 9 µs`** (`tx_pwctrl_background` `158 µs`); **`ferr=0`, `ovf=0`, `drops=0`**, **`32,768 / 32,768 B` BIT-PERFECT (`53.8 KB/s`)**! | **Built-in kill switch confirmed** (`1,035 µs` → `9 µs`). |
| **EXP 3: Live `phy_wakeup_rf()` Preemption Under Gapless `921,600` Stream (`AT+CWMODE=0` → `AT+CWMODE=1`)** | `phy_wakeup_rf`: `cnt=2`, `max 247 µs`; **`phy_lock: protected=1`, `uart0_preempts=1`**; **`ETS max = 38.29 µs`** (`ic_set_sta+0x35`, vs stock `233.89 µs`), `NMI max=12.14 µs`, `rx_fast_max=34.10 µs`; clean Wi-Fi reconnect (`192.168.0.11`)! *(Note: persistent `AT+CWMODE=1` NVS Flash write caused `1` `Cache_Read_Disable()` FIFO fill `ovf=1` — use `AT+SYSSTORE=0` or `_CUR` variants mid-stream.)* | **Live UART0 preemption through `phy_wakeup_rf` proven on silicon** with zero RF faults! |

### Iteration 5 Real-Silicon Verification: 100% Clean-Room Zero-Blob-Fork `--wrap=` Pure-Assembly Stack

Iteration 5 (`esp-at-lab.bin = 899,744 B`, `bootloader-lab.bin = 8,448 B (+0 B)`, `65/65` `src/` objects 100% 1:1 identical, **`0 / 65` Espressif `.S` files modified**) refactored **every single verified production fix and the live NMI profiler** into two 100% clean-room, original pure Xtensa LX106 assembly modules (`lab/extra/lab_uart0_fast.S` + `lab/extra/lab_ccount_profiler.S`) using pure GNU `ld -Wl,--wrap=` link-time hooks against public/global symbols — eliminating all 5 Espressif `.S` forks (`phy_chip_v6.S`, `lmac.S`, `wdev.S`, `at_port.S`, `at_ipCmd.S`):

- **Zero-fork PHY/MAC lock narrowing**: `--wrap=phy_wakeup_rf`, `--wrap=lmac_check_ac`, and `--wrap=wdev_hw_mac_reset` maintain an atomic `uart0_keep_depth` counter (`lab_uart0_state+76`); `__wrap_vPortETSIntrLock` / `__wrap_vPortETSIntrUnlock` transparently tail-call `lab_phy_nmi_lock_keep_uart0` / `lab_phy_nmi_unlock_keep_uart0` whenever `uart0_keep_depth > 0` or `phy_in_progress > 0`.
- **Zero-fork transparent TCP 2-slot ping-pong**: `--wrap=at_transparent_transmit_preprocess` + `--wrap=at_transparent_transmit` capture Espressif's already-allocated `2,920 B` (`2 × 1,460 B`) buffer base pointer on call #1 of each transparent session (resetting on `lab_status_cb` and draining `tx_in_flight == 0` before `"+++"` frees it), alternate `+0` / `+1,460` slots with 2-credit backpressure (`tx_in_flight < 2`), and wake `at_recv_task` in `< 10 µs` via a lazily created binary semaphore (`tx_done_sem`).
- **Zero-fork NMI profiler**: `--wrap=wDev_ProcessFiq` intercepts FreeRTOS `_xt_nmi`'s cross-object `call0 wDev_ProcessFiq` directly from IRAM.

| Iteration 5 Live Silicon Test (`0 / 65` Espressif `.S` Forks) | Measured Result | Verdict |
|---|---|---|
| **Boot (`63,320` ETS calls, `3` `phy_wakeup_rf` calls)** | `phy_wakeup_rf`: `cnt=3`, `max=245 µs`; `phy_lock: protected=1`; **`ETS max = 40.38 µs`** (`0` spikes `>= 50 µs`); `NMI max = 15.31 µs` (`2,194` NMIs); `AT+SYSRAM? = 29,976 B` free | **Matches/beats Iter 4 with 0 blob forks** |
| **Idle 5 s / `AT+CWLAP` (10 APs) / TCP Flood + Ping (3.0 s)** | Idle: `NMI 9.22 µs`, `ETS 11.83 µs`, `UART0 29.09 µs`; CWLAP: `NMI 9.49 µs`, `ETS 12.37 µs`, `UART0 31.20 µs`, `tx_iram 9.65 µs`; TCP Flood: `NMI 13.82 µs`, `ETS 14.24 µs`, `UART0 33.00 µs`, `sched_suspend 301 µs` (`ovf=0`, `ferr=0`, `drops=0` across all 3) | **100% clean, `0` spikes `>= 50 µs`** |
| **Scenario 4 (`lab_ota_bench.py`, `921,600` Full-Duplex 3.0 s)** | Survived **`214,016 B` (`71.3 KB/s`) UART TX + `42,960 B` UART RX**; `rx_fast` **`11.57 / 34.80 µs`**, **`tx_iram max = 33.76 µs`**, `max_rxfifo = 33/128`, `ovf = 0`, `NMI max = 22.28 µs`, `ETS max = 14.28 µs`, `sched_suspend max = 309 µs` | **Faster RX & TX ISRs than Iter 3.4** |
| **Transparent TCP Bit-Exact (`115.2k` UL / `921.6k` UL / `921.6k` DL)** | `115.2k` UL: **`16,384/16,384 B` BIT-PERFECT** (`10.8 KB/s`, `ovf=0`, `ferr=0`, `drops=0`); `921.6k` UL: **`32,768/32,768 B` BIT-PERFECT** (`54.4 KB/s`, `max_used=256/2047`, `ovf=0`, `ferr=0`, `drops=0`); `921.6k` DL: **`65,536/65,536 B` BIT-PERFECT** (`57.5 KB/s`, `tx_iram max=22.85 µs`, `ovf=0`, `ferr=0`) | **100% bit-perfect, 0 buffer overwrites** |
| **Transparent TCP Full-Duplex (`921.6k`, `32 KB` UL + `64 KB` DL, decoupled host send/recv)** | DL: **`65,536 / 65,536 B` BIT-PERFECT (`0` mismatches)**; UL: `27,899` TCP + `4,869` unpaced ring drops = **`32,768` exact**; `tx_iram max = 37.79 µs`, `ovf = 0`, clean `+++` exit | **Beats Iter 3.4 (`+764 B` UL, `-14 µs` TX ISR)** |
| **Live `phy_wakeup_rf()` Preemption (`AT+SYSSTORE=0`, `AT+CWMODE=0 → 1`, gapless `16 KB` @ `921.6k`)** | `phy_wakeup_rf`: `cnt=2`, `max=247 µs`; **`phy_lock: protected=1`, `uart0_preempts=1`**; **`max_rxfifo = 34/128 B`, `ovf = 0`, `ferr = 0`**; **`ETS max = 40.38 µs`** (`0` spikes `>= 50 µs`); `NMI max = 15.74 µs`; `UART0 ISR = 14.95 / 32.99 µs`; clean Wi-Fi reconnect (`192.168.0.11`)! | **`0` HW FIFO overflows through live RF wakeup!** |

### Native ATmega644 `1,789,772` (`1.79M`) & `3,579,545` (`3.58M`) Baud Hardware Qualification (Production `CONFIG_UN_UART0_FAST` / PR #43)

Following Iteration 5, the clean-room zero-blob-fork driver was packaged as a standalone opt-in Kconfig/CMake `--wrap=` module (`custom-firmware/firmware/un_uart0_fast.S`, **PR #43**: `esp-at-uart0fast.bin = 898,544 B`, `+3,120 B` vs stock, `IRAM = 1,027 B`, `Flash = 2,651 B`, `BSS = 4,248 B`, `0 / 65` Espressif blob forks, `AT+SYSRAM? = 31,992 B` free / `4,220 B` min free), OTA-flashed onto the live Uzebox ESP-12F (`192.168.0.11`), and qualified end-to-end **natively from the Uzebox ATmega644 @ `28.636363 MHz`** (with the USB-UART adapter physically disconnected to eliminate bus contention/crosstalk):

- **ATmega644 Bench (`tools/avr_probe/pa7_capture.S` + `esp_probe.c`)**:
  - `avr_uart0_tx_burst` (`11` AVR cycles/byte in `cli()`, 100% gapless TX at `3.58 Mbaud` = `80` cycles/byte)
  - `avr_uart0_rx_collect` (bounded `cli()` AT reply capture with Timer1 preservation, eliminating NTSC HSYNC `DOR0` overruns at `1.79M`/`3.58M`)
  - `avr_uart0_rx_verify` (`24` AVR cycles/byte = `0.838 µs/byte` = **`3.33×` faster than `3.58 Mbaud`**, syncing on `0xFE 0xFF 0xFD 0xFC`, verifying `32,768 B` of `i % 251` byte-by-byte, tallying `FE0`/`DOR0`, and timing via Timer1 `/8`)
- **Production `un_uart0_fast.S` Live Verification (Pre-AVR, `921,600` baud via CP2102)**:
  - Live `phy_wakeup_rf()` preemption (`AT+SYSSTORE=0`, `AT+CWMODE=0 → 1` + `16 KB` @ `921.6k`): `phy_lock_cnt = 1`, `phy_preempt_cnt = 1`, `hw_rxfifo_max = 33/128`, `hw_ovf_cnt = 0`, `hw_ferr_cnt = 0`.
  - Transparent TCP bit-exact: UL `32,768/32,768 B` (`57.5 KB/s`, `ring_max = 321/2,047`, `drops = 0`, `ovf = 0`, `ferr = 0`), DL `65,536/65,536 B` (`ovf = 0`, `ferr = 0`), FD `65,536/65,536 B` DL + `24,826 + 7,942 = 32,768` UL (`ovf = 0`).

| Metric / Sub-Test (ATmega644 `U2X0=1` ↔ ESP-12F `un_uart0_fast.S` ↔ LAN TCP) | **`1,789,772` Baud (`UBRR0 = 1`)** | **`3,579,545` Baud (`UBRR0 = 0`, Max AVR Rate!)** |
|---|---|---|
| **Measured HW `UART0_CLKDIV` (`0x60000014`)** | **`45` (`0x2d`)** → ESP `1,777,777.8` vs AVR `1,789,772.7` (**`-0.67%`**) | **`22` (`0x16`)** → ESP `3,636,363.6` vs AVR `3,579,545.4` (**`+1.59%`**) |
| **Control Path (`AT`, `AT+SYSREG`, `AT+CIPSEND`, `+++`, `115.2k` return)** | **ALL PASS** (`tcp=1, at=1, cipsend=1, exit=1, ret115=1`; AVR `FE0=0, DOR0=0`) | **ALL PASS** (`tcp=1, at=1, cipsend=1, exit=1, ret115=1`; AVR `FE0=0, DOR0=0`) |
| **`U1`: `1,024 B` Gapless Wire-Rate Uplink Burst** | **`1,024 / 1,024 B` BIT-EXACT** (`0` mismatches; `5.72 ms` wire burst) | **`1,024 / 1,024 B` BIT-EXACT** (`0` mismatches; `2.86 ms` wire burst) |
| **`U2`: `32,768 B` Sustained Uplink (`32 × 1,024 B` gapless bursts)** | **`32,768 / 32,768 B` BIT-EXACT** (`0` mismatches) | **`32,768 / 32,768 B` BIT-EXACT** (`0` mismatches) |
| **`D1`: `32,768 B` Continuous TCP → ESP → AVR Downlink (AVR Asm Verified)** | **`32,768 / 32,768 B` BIT-EXACT** (`mm=0`, `FE0=0`, `DOR0=0`, **`123.49 KB/s`** in `0.259 s`) | **`32,768 / 32,768 B` BIT-EXACT** (`mm=0`, `FE0=0`, `DOR0=0`, **`275.45 KB/s`** in `0.116 s` — **`77%`** of theoretical `357.95 KB/s` wire ceiling end-to-end over Wi-Fi + TCP!) |
| **`S1`: `4,096 B` Completely Unpaced Gapless Wire-Rate Burst** | **`4,096 / 4,096 B` BIT-EXACT** (`0` mismatches; `22.9 ms` wire blast; `124.81 KB/s` TCP arrival) | **`4,096 / 4,096 B` BIT-EXACT** (`0` mismatches; `11.4 ms` wire blast; `54.71 KB/s` TCP arrival) |
| **ESP8266 `un_uart0_fast_stats` (`UFA1` @ `0x3ffe8750`)** | `rx_bytes = 38,533`, **`hw_rxfifo_max = 34 / 128`**, **`rx_ring_max = 332 / 2,047`**, **`drops = 0`**, **`hw_ovf = 0`**, **`hw_ferr = 0`** (`rx_isr=1,717`, `tx_isr=230`) | `rx_bytes = 38,533`, **`hw_rxfifo_max = 38 / 128`**, **`rx_ring_max = 598 / 2,047`**, **`drops = 0`**, **`hw_ovf = 0`**, **`hw_ferr = 0`** (`rx_isr=1,656`, `tx_isr=258`) |

### Live Merged-`main` Full-Feature Qualification (`--coproc --boot6 --lan-room --unmux --uart0-fast`, `902,080 B`)

After squash-merging PR #41, PR #42, and PR #43 onto `weber21w/uzenet-main` `main` (`e28c2842`), the **full unified image** (`--coproc --boot6 --lan-room --unmux --uart0-fast`, combining Bootloader 6 v6.0, Coprocessor, LAN Room, Relay, Compact WPA crypto, PR #42, PR #43, and the `CONFIG_LWIP_NETIF_LOOPBACK=y` fix in Bug #8 below) was built (`902,080 B` flash = `15,424 B` free in `917,504 B` OTA slot, `1,236 B` IRAM free, `un_uart0_fast_stats @ 0x3ffec134`), OTA-flashed to the same live Uzebox ESP-12F, and qualified natively from the ATmega644 (`build/avr_merged_main_results_20261225.jsonl`):

| Merged-`main` Full-Feature Metric | Measured Result on Hardware Uzebox ATmega644 ↔ ESP-12F |
|---|---|
| **Heap (`AT+SYSRAM?`)** | **`29,724 B` free / `3,564–3,572 B` min free** (`UFA1 = 0x55464131` active) |
| **PR #42 (`9600`-baud `8 × 35 B` unpaced `AT+SYSREG=1`)** | **Zero UART0 deadlock** (`7/8` OK with zero BREAK recovery; command #1 overlapped boot `WIFI GOT IP` banner, commands 2–8 = `7/7` OK — pre-PR #42 deadlocked permanently on command #1) |
| **`1,789,772` Baud (`UBRR0=1`, `CLKDIV=45/-0.67%`)** | Control **ALL PASS** (`FE=0, DOR=0`), `U1` `1,024/1,024 B`, `U2` **`32,768/32,768 B` BIT-EXACT (`42.20–50.95 KB/s` in `0.628–0.758 s`)**, `D1` **`32,768/32,768 B` BIT-EXACT (`128.50–173.62 KB/s` in `0.184–0.249 s`, up to `97%` of wire ceiling!)**, `S1` **`4,096/4,096 B` BIT-EXACT (`139.41–140.31 KB/s`)**; ESP `UFA1`: `hw_rxfifo_max=35–36/128`, `ring_max=398–529/2,047`, **`drops=0, ovf=0, ferr=0`** |
| **`3,579,545` Baud (`UBRR0=0`, `CLKDIV=22/+1.59%`)** | Control **ALL PASS** (`FE=0, DOR=0`), `U1` `1,024/1,024 B`, `U2` **`32,768/32,768 B` BIT-EXACT (`52.94 KB/s` in `0.604 s`, `0` drops)**, `D1` **`32,768/32,768 B` BIT-EXACT (`278.40 KB/s` in `0.115 s` = `77.8%` of `357.95 KB/s` wire ceiling over Wi-Fi TCP!)**, `S1` **`4,096/4,096 B` BIT-EXACT (`146.09 KB/s` in `0.027 s`)**; ESP `UFA1`: `hw_rxfifo_max=42/128`, `ring_max=884/2,047`, **`drops=0, ovf=0, ferr=0`** |
| **Live `AT+CWMODE=0 → 1` under `3.58M` Firehose (`12 KB` `'X'`)** | `phy_lock = 1`, `hw_ferr = 0`, `hw_ovf = 2` (`hw_fifo_max = 128`) — confirms `un_phy_nmi_lock_keep_uart0` engaged, while `esp_wifi_start()`'s SPI-Flash reads (`Cache_Read_Disable()` → `rsil 3`, `> 357 µs`) still mask UART0 IRQ 5; avoid Wi-Fi mode restarts / NVS Flash writes during unpaced `3.58M` bursts |

### Headline Verdict: `1.79 Mbaud` & `3.58 Mbaud` Hardware-Proven on Live Uzebox Silicon
With `CONFIG_UN_UART0_FAST` (`rxfifo_full_thresh = 32` → `96 B` HW FIFO headroom = **`268 µs`** @ `3.58 Mbaud` / **`536 µs`** @ `1.79 Mbaud`, rounded `UART0_CLKDIV`, `2,048 B` IRAM RX & TX SPSC rings, UART0-preserving PHY/MAC locks, and 2-slot transparent TCP ping-pong), **both `1,789,772` baud (`UBRR0=1`) and `3,579,545` baud (`UBRR0=0`) are now proven 100% bit-exact end-to-end on real ATmega644 ↔ ESP-12F hardware** with massive headroom to spare:
- **Live `3.58 Mbaud` HW FIFO peak**: **`38 / 128 B`** (`90 B` untouched margin!) with **`0` overflows, `0` framing errors, `0` ring drops**, and **`275.45 KB/s`** sustained bit-exact Wi-Fi TCP → ATmega644 downlink (`32,768 B` in `116 ms`).
- **Live `3.58 Mbaud` IRAM ring peak**: **`598 / 2,047 B`** (`71%` free even during a `4,096 B` completely unpaced `11.4 ms` wire-rate blast!).
- `wDev_ProcessFiq` (Wi-Fi NMI Level 3): **`<= 17.90 µs`** (**15× margin** @ `3.58 Mbaud`)
- `vPortETSIntrLock` (after `phy_wakeup_rf` + `lmac_check_ac` + `wdev_hw_mac_reset` fix): **`<= 16.05 µs`** steady-state / **`<= 40.38 µs`** boot (**6.6×–16.7× margin**)
- `UART0` IRAM RX ISR: **`<= 38.9 µs`** (`avg 11.6–24.4 µs`, `0` overflows); IRAM TX ISR: **`<= 37.8 µs`** full-duplex / **`<= 22.9 µs`** downlink (**down from `1,020.19 µs`**)
- `vTaskSuspendAll` → `xTaskResumeAll` scheduler freeze: **`<= 489 µs`** (`<= 175 B` @ `3.58 Mbaud` = `< 9%` of `2,048 B` RX ring)
- `periodic_cal_top` (`bbpll_cal(1)`): **`1,035 µs`**, **`0` framing errors** (`<= 370 B` @ `3.58 Mbaud`, or **`9 µs`** when gated via `chip6_phy_init_ctrl[67] bit 1`)

---

## 7. Complete Catalog of Verified Blob Bugs, Firmware Bugs & Assembly Fixes

All bugs below were discovered via 1:1 disassembly audit and live hardware testing, and verified before/after on real silicon.

### Bug #1 (Closed-Source Blobs) — `libphy/phy_chip_v6.o :: phy_wakeup_rf` (`234 µs`), `libpp/lmac.o :: lmac_check_ac` (`E:RX` / `E:AC`), and `libpp/wdev.o :: wdev_hw_mac_reset` Interrupt Lockouts
- **Root cause**: `phy_wakeup_rf` wraps 138 instructions of pure RF/analog I2C/RFPLL MMIO initialization (`rf_i2c_init`, 7× `rom_i2c_writeReg`, `rom_rfpll_reset`, `rom_write_rfpll_sdm`, `ram_restart_cal`, `sleep_set_rxpbus(1)`) in `vPortETSIntrLock()` / `vPortETSIntrUnlock()`, masking all Level-1 IRQs — including UART0 IRQ 5 — for **`233.89 µs`** (`~244–247 µs` total). Likewise, `lmac_check_ac` (`"E:RX"` & `"E:AC"` recovery) holds `vPortETSIntrLock()` across `wdev_hw_mac_reset()` and across `phy_open_rf()` → `pm_wakeup_init(8, 0)` → `phy_wakeup_rf()` + `ets_delay_us(34)` (`> 280 µs`), and `wdev_hw_mac_reset` holds it across 126 lines of MAC register save/reset/restore.
- **Pure-assembly fix (Iteration 4 → Iteration 5 clean-room `--wrap=`, `lab/extra/lab_uart0_fast.S` + `lab/extra/lab_ccount_profiler.S`)**:
  - Initially verified via direct `.S` overrides in Iteration 4, then refactored in **Iteration 5 to 100% clean-room GNU `ld --wrap=` with ZERO modified Espressif `.S` files**: `--wrap=phy_wakeup_rf`, `--wrap=lmac_check_ac`, and `--wrap=wdev_hw_mac_reset` increment a nesting counter `uart0_keep_depth` (`lab_uart0_state+76`), causing `__wrap_vPortETSIntrLock` / `__wrap_vPortETSIntrUnlock` to transparently tail-call the nesting-safe IRAM helpers `lab_phy_nmi_lock_keep_uart0` / `lab_phy_nmi_unlock_keep_uart0` (refcounted `phy_in_progress` + `phy_fallback` depth counters).
  - On outermost entry at `PS.INTLEVEL == 0`, the helper masks Wi-Fi WDEV NMI (`WDEV_INT_ENA = 0x08000000` gated via `DPORT_NMI_GATE`) and masks all bits in Xtensa `INTENABLE` **except bit 5 (`0x20 = ETS_UART_INUM`)**, restoring `PS.INTLEVEL = 0` so **only** the pure-IRAM UART0 ISR can preempt RF/MAC recovery.
  - While `phy_in_progress > 0`, `__wrap_vPortETSIntrLock` / `__wrap_vPortETSIntrUnlock` act as no-ops (preventing nested `rom_i2c_writeReg` calls inside `pm_wakeup_init` from prematurely restoring `WDEV_INT_ENA`), and `lab_uart0_isr_shim` drains HW RX FIFO into DRAM `lab_rx_ring` without touching SPI Flash or FreeRTOS APIs (`phy_rx_deferred = 1`), posting the deferred `UART_DATA` wakeup on outermost unlock.
  - Calls entered with `PS.INTLEVEL > 0` (e.g. cold `esp_wifi_start()` under `rsil 3`) fall back cleanly via refcounted `phy_fallback` to stock `vPortETSIntrLock` / `vPortETSIntrUnlock`.
- **Verified result**: Worst-case `vPortETSIntrLock` dropped **`233.89 µs` → `30.33–40.31 µs` (boot) / `9.23–16.05 µs` (steady-state)** with **0 spikes `>= 50 µs`**, and live gapless `921,600`-baud `AT+CWMODE=1` testing proved **`uart0_preempts = 1`** right inside `phy_wakeup_rf` (`247 µs`) with clean Wi-Fi reconnect and zero RF faults.

### Bug #2 (ESP8266 RTOS SDK UART Driver) — SPI-Flash ISR Stalls (`249 µs` RX / `1,020 µs` TX), `UART_BUFFER_FULL` Deadlock & Baud Truncation
- **Root causes**:
  1. `uart_intr_service` and `uart_rx_intr_handler_default` execute from SPI Flash (`0x402778c4`), stalling `125–249 µs` on RX and up to **`1,020.19 µs`** (`1.02 ms`) on `TXFIFO_EMPTY` cache misses.
  2. `TXFIFO_EMPTY` is serviced *before* `RXFIFO_FULL`, delaying RX draining under full-duplex load.
  3. On `rx_ring_buf` saturation, `uart_rx_intr_handler_default` disables `RXFIFO_FULL | RXFIFO_TOUT` (`rx_buffer_full_flg = true`), permanently deadlocking UART0 at `921,600` baud (and `uart_flush_input()` clears the flag without re-enabling RX IRQs).
  4. Default `rxfifo_full_thresh = 100` leaves only `28 B` HW FIFO margin, and `uart_set_baudrate()` truncates `80,000,000 / baud` instead of rounding (`+0.94%` error @ `921,600`; `+1.59%` @ `1,789,772`).
- **Pure-assembly fix (`lab/extra/lab_uart0_fast.S`, link-time `--wrap` hooks)**:
  - **IRAM RX-first + TX-second ISR (`__wrap__xt_isr_attach` → `lab_uart0_isr_shim`)**: Drains all HW RX FIFO bytes first into a lock-free `2,048 B` DRAM SPSC ring (`lab_rx_ring`, `22.2 ms` headroom @ `921,600` baud), never disables RX interrupts, clears all pending non-TX flags in `UART0_INT_ST`, and coalesces `UART_DATA` queue posts by checking live DRAM `q->uxMessagesWaiting` (`+56`) directly (zero latch state, eliminating missed-wakeup races).
  - **IRAM TX refill**: Refills HW TX FIFO from a lock-free `2,048 B` DRAM SPSC ring (`lab_tx_ring`) inside the same IRAM ISR, paired with `__wrap_uart_write_bytes`, `__wrap_uart_tx_chars` (with `tx_busy` lock guard), `__wrap_uart_wait_tx_done` (exact `(UART0_CLKDIV >> 3) + 2 µs` shift-register drain delay), and `__wrap_un_uart_tx_headroom`.
  - **Spurious-IRQ guard (`.L_u_uart1_only`)**: Never delegates to Flash `uart_intr_service` unless `UART1_INT_ST != 0`, preventing stock `uart_rx_intr_handler_default` from ever draining UART0 bytes into the shrunk `132 B` unused stock ringbuf.
  - **Heap-neutral sizing (`__wrap_uart_driver_install`)**: Shrinks unused stock `rx/tx` ringbufs from `1024 / 2048 B` → `132 / 132 B` (saving `2,808 B` heap; `AT+SYSRAM? = 30,396 B` free / `2,804 B` min free).
  - **Tighter HW thresholds (`__wrap_uart_intr_config`)**: Programs `rxfifo_full_thresh = 32`, `rx_timeout_thresh = 4`, and explicitly sets `txfifo_empty_thrhd = 16` in `UART0_CONF1` (`0x84001020`, expanding HW RX margin from `28 B → 96 B`).
  - **Rounded baud divider (`__wrap_uart_set_baudrate`)**: Computes `(80,000,000 + baud/2) / baud` (`div = 87` = `-0.22%` @ `921,600`; `div = 45` = `-0.67%` @ `1,789,772`).
- **Verified result**: RX ISR dropped `125–249 µs` → `13.7–38.9 µs`; TX ISR dropped `1,020.19 µs` → `22.64–51.94 µs`; `max_rxfifo <= 34/128 B`; `ovf = 0`; zero `UART_BUFFER_FULL` deadlocks.

### Bug #3 (Closed-Source Blob) — `libesp8266_at_core` (`at_port.c.obj` + `at_ipCmd.c.obj`) Single-Buffer Overwrite Race & `1460 > 1440` MSS Mismatch
- **Root causes**:
  1. **Silent segment overwrite race**: In `at_port.c.obj :: at_recv_task` (transparent mode state `4`), the threshold-flush branch calls `at_transparent_transmit_preprocess()` (which copies into the single shared transmit buffer pointer `*(.L_s697_0)` and posts a message to `at_process_queue`) **without checking the `tx_ready` flow-control flag (`*(a1+0x184)`)** — even though Espressif implemented the `tx_ready` check on both the 20 ms timeout branch and the msg-12 completion resume branch! Under `921,600` full-duplex load, while `at_process_task` was blocked in `lwip_send()` for Segment `N`, `at_recv_task` silently overwrote `*(.L_s697_0)` with Segment `N+1` (observed deterministically as a `1,460`-byte jump at byte `2,920` in Iteration 3.1!).
  2. **Unused 2nd half + `1460 > 1440` MSS / `SND_BUF` mismatch**: `at_ipCmd.c.obj :: at_transparent_transmit_set_func` already allocates **`2,920 B` (`0x0b68 = 2 × 1,460 B`)** for `*(.L_s697_0)`, wasting the upper `1,460 B` (`+0x5b4`). Meanwhile `sdkconfig` sets `CONFIG_LWIP_TCP_MSS = 1440` and `CONFIG_LWIP_TCP_SND_BUF_DEFAULT = 2880` (`2 × 1,440 B`). Flushing `1,460 B` chunks forced LwIP to split every chunk into `1,440 B + 20 B` runt TCP segments and prevented 2 segments from coexisting in `SND_BUF` (triggering 40 ms TCP Delayed-ACK stalls when serialized to 1-in-flight in Iteration 3.2!).
  3. **Read-skip starvation**: When `free_space < esp_at_port_get_data_length()` in `at_recv_task`, stock code skipped reading altogether instead of clamping the read to `free_space`.
- **Pure-assembly fix (Iteration 3.4 → Iteration 5 clean-room `--wrap=` in `lab/extra/lab_uart0_fast.S`, zero extra heap, zero Espressif `.S` forks)**:
  - Initially verified with `at_port.S` / `at_ipCmd.S` overrides in Iteration 3.4 (`1,440 B` MSS + 2-credit counter), then refactored in **Iteration 5 to 100% clean-room `--wrap=at_transparent_transmit_preprocess` + `--wrap=at_transparent_transmit` with ZERO modified Espressif `.S` files**: captures Espressif's already-allocated `2,920 B` (`2 × 1,460 B`) buffer base pointer on call #1 of each session (reset on `lab_status_cb` and drained to `tx_in_flight == 0` before `"+++"` frees it), alternates `+0` / `+1,460` slots, and enforces 2-credit backpressure (`tx_in_flight < 2`) with `< 10 µs` binary-semaphore wakeup (`tx_done_sem`). With `GET_LEN_CAP = 512`, stock `at_recv_task` always has `free_space >= 589 > 512`, so read-skip starvation never triggers.
- **Verified result**: `921,600` uplink achieved **`32,768 / 32,768 B` BIT-PERFECT (`0` drops, `max_used = 256/2047`, `54.4–56.5 KB/s`)** and `921,600` full-duplex achieved **ZERO `1,460 B` overwrites** (`PC_rx + drops == 32,768` exact, `65,536/65,536 B` bit-perfect downlink).

### Bug #4 (Closed-Source Blob) — `libesp8266_at_core/at_ipCmd.c.obj :: esp_at_transmit_terminal` Post-`CLOSED` `+++` Deadlock
- **Root cause**: In transparent TCP mode (`AT+CIPMODE=1`), if the remote peer closes the TCP connection first (`fd < 0`, printing `CLOSED\r\n`), subsequently sending `+++` appears to hang. Reading the library found no endless loop: `esp_at_transmit_terminal` waits for the socket lock, and that lock is held during each automatic reconnect (name lookup plus connect). Reconnects repeat every 100 ms, so `+++` nearly always meets one. The wait is short if the peer refuses and about 9.5 s if it is silent *(derived)*. Why the bench run never recovered is not proven; a full UART receive ring during that wait (Bug #2) is a likely cause.
- **Operational fix / rule**: Always exit transparent mode (`1 s` guard + `+++` + `1 s` guard) **while the TCP connection is still open**, and close the TCP socket only after returning to AT command mode.

### Bug #5 (UzeNet Open-Source Overlay) — `un_coproc.inc :: ucp_probe_eligible()` Missing `!un_transparent` & 1-Byte Throttle
- **Location in `weber21w/uzenet-main`**: `custom-firmware/firmware/un_coproc.inc` (`ucp_probe_eligible()` and `ucp_probe_service()`).
- **Root cause**:
  1. `ucp_probe_eligible()` checks `!un_session.active && !ucp_active && !un_capture && !un_boot_owned() && !un_boot6_owned()`, **omitting `&& !un_transparent`**. When `CONFIG_UN_UART_DIRECT` is unset (the default), high-baud transparent TCP traffic is forced through `ucp_probe_service()`, whose `while (... && ucp_pass_len == ucp_pass_pos)` loop processes **1 byte per event** (capping throughput at `~3.8 KB/s`) and sniffs `0xA5` (`COPROC_SYNC_MAGIC`) inside binary TCP payloads.
  2. Even if `esp_at_device_ops` is bypassed, `un_worker`'s 5 ms timer still calls `ucp_probe_service()` → `uart_read_bytes(0, &b, 1, ...)`, silently stealing 1 byte into `ucp_pass_buf` (observed directly in Iteration 3.0 as an exact 1-byte drop at byte 512: `16,383 / 16,384 B`).
- **Pure-assembly lab workaround (`lab/extra/lab_uart0_fast.S`)**: Wraps `esp_at_custom_ops_regist` (tracking `ESP_AT_STATUS_TRANSMIT == 1`) and `esp_at_device_ops_regist`, routing `read/write/avail` directly to `lab_uart0_read_direct` / `__wrap_uart_write_bytes` AND hiding `lab_rx_ring` from `uart_get_buffered_data_len` / `uart_read_bytes` whenever `is_transparent == 1 && UART0_CLKDIV < 4000` (baud `> 20,000`), leaving 9600-baud UzeNet/BL6/Coproc 100% stock.
- **Upstream C fix (`weber21w/uzenet-main` PR #42 — `custom-firmware/firmware/un_coproc.inc`, `un_esp.h`, `un_net.inc`)**:
  - Added `&& !un_transparent` to `ucp_probe_eligible()` (ensuring `un_transparent` / `un_at_status()` are defined whenever `CONFIG_UN_COPROC` is enabled, even without `CONFIG_UN_RELAY`).
  - Expanded `ucp_pass_buf` from `20` → `64 B` (`+44 B` BSS) and updated `ucp_probe_service()` to drain up to `sizeof(ucp_pass_buf) - sizeof(ucp_probe_buf)` (`48 B`) per pass, guaranteeing full `16 B` headroom for any trailing failed `0xA5` probe flush while eliminating the 1-byte throttle.

### Bug #6 (UzeNet Open-Source Overlay) — `un_esp.inc :: un_service()` Omits `ucp_at_available()` from `internal_pending` → Permanent 9600-Baud UART0 Deadlock (Plus 9600-Baud Sniffer Race / FIFO Reordering)
- **Location in `weber21w/uzenet-main`**: `custom-firmware/firmware/un_esp.inc` (`un_service()`, `un_at_read()`, `un_at_available()`) and `un_coproc.inc` (`ucp_probe_service()`).
- **Root cause (forensically proved on live silicon!)**:
  - At `9600` baud (`un_boot6_eligible() == true`), `un_uart_notify()` routes all UART RX wakeups exclusively to `un_worker` (`xTaskNotifyGive(un_task_handle)`) instead of calling `esp_at_port_recv_data_notify()`.
  - Inside `un_service()`, `un_boot6_service()` runs first and feeds every non-BL6 byte through `un_boot6_probe_byte()` → `ucp_probe_byte()` → `un_boot_up[1024]`, then `ucp_probe_service()` runs immediately afterward.
  - If **any** byte arrives in the short window between `un_boot6_service()` exiting and `ucp_probe_service()` starting — **or** if a `0xA5` (`COPROC_SYNC_MAGIC`) byte is flushed by `ucp_probe_byte()` / the 40 ms timeout into `ucp_pass_buf` — `ucp_at_available()` becomes non-zero.
  - At the end of `un_service()`, `internal_pending` summed `un_inject_count + un_boot_up_count + un_boot6_at_available()`, **omitting `ucp_at_available()`!** When `un_boot_up_count == 0`, `internal_pending == 0`, so `un_worker` **never called `esp_at_port_recv_data_notify()`** → permanent UART0 deadlock (`ucp_pass_buf[0]` @ `0x3ffea57e` forensically read back as `0x30` = `'0'`, the exact 33rd byte of `AT+SYSREG=1,0x3ffe8804,0x00000000\r\n`, with `134 B` queued behind it in `lab_rx_ring` while Wi-Fi `ping` stayed 100% alive).
  - Additionally, because `ucp_probe_service()` also read raw UART at 9600 baud and `un_at_read()` previously drained `ucp_at_available()` outside `un_rx_lock` *before* `un_boot6_pass` and `un_boot_up`, bytes could race `0x1B` BL6 probes or be delivered ahead of older `un_boot_up` bytes.
  - Sending a short **4 ms** UART BREAK triggers `un_check_uart_break()`, which clears `ucp_pass_pos = ucp_pass_len = 0` and immediately revives UART0. (Note: lowering `rxfifo_full_thresh` from `100` to `32` exposed this latent stock race much more often on 35-byte `AT+SYSREG` commands because byte 33 always arrives 1 ms after the 32-byte `RXFIFO_FULL` burst!)
- **Upstream C fix (`weber21w/uzenet-main` PR #42 — `custom-firmware/firmware/un_esp.inc`, `un_coproc.inc`, + `tests/test_coproc_bridge.c`)**:
  - Added `#ifdef CONFIG_UN_COPROC` `internal_pending += ucp_at_available();` `#endif` in `un_service()`.
  - Guarded `ucp_probe_service()`'s raw UART loop with `if (un_boot6_eligible()) return;` (keeping the 40 ms `ucp_probe_pos` timeout flush), and moved `un_boot6_at_available()` / `un_boot_up_count` / `ucp_at_available()` draining inside `un_rx_lock` in exact FIFO order.
  - Verified with host regression suite `test_coproc_bridge.c` across 3 config matrices (`-Wall -Wextra -Werror`) plus real `xtensa-lx106-elf-gcc` cross-compilation of `at_uart_task.c`.

### Finding #7 (Assembly / Bench Hardening) — `rsil 3` Preservation & `GPIO0` (`UN_ENTRY_GPIO`) Collision
- **`rsil a9, 1` hazard**: Any link-time wrapper (`__wrap_*`) that can be called while the caller holds `vPortEnterCritical()` (`PS.INTLEVEL = 3`) must use **`rsil a9, 3`** (never `rsil a9, 1`, which *lowers* `PS.INTLEVEL` from `3 → 1` and temporarily unmasks critical sections!). Hardened across `lab_ccount_profiler.S` and `lab_uart0_fast.S`.
- **`GPIO0` / `UN_ENTRY_GPIO` collision**: Pulsing `GPIO0` inside `wDev_ProcessFiq` collides with `un_gpio_sample()` (5–10 ms FreeRTOS timer sampling `UN_ENTRY_GPIO = GPIO0`), occasionally false-triggering binary UzeNet entry (`un_enter()`). Keeping `lab/libpp/wdev.S` CCOUNT-only eliminates all spurious entry events.

### Bug #8 (Build Script vs Closed-Source Blob Dependency) — `build_firmware.py --coproc` Disabled `CONFIG_LWIP_NETIF_LOOPBACK`, Silently Breaking All `AT+CIP*` Socket Commands
- **Location in `weber21w/uzenet-main`**: `custom-firmware/tools/build_firmware.py` (`coproc_trim` tuple & `# CONFIG_LWIP_NETIF_LOOPBACK is not set`).
- **Root cause (proven from 1:1 disassembly of `src/libesp8266_at_core/at_ipCmd.S`)**:
  - `at_create_local_socket()` (`at_ipCmd.S:6109`) creates and binds an internal UDP wakeup socket to **`127.0.0.1:334` (`0x14e`)**, and `at_socket_client_trigger_event()` (`at_ipCmd.S:1299`) calls `lwip_sendto("127.0.0.1:334")` on every `AT+CIPSTART`, `AT+CIPCLOSE`, `AT+CIPSERVER`, and `AT+CIPSEND` command to wake `at_socket_task`'s `select()` loop.
  - Because `build_firmware.py` stripped `CONFIG_LWIP_NETIF_LOOPBACK` under `--coproc` to save `768 B` of flash, `lwip_sendto("127.0.0.1:334")` failed with `-1`, silently breaking all ESP-AT `AT+CIP*` socket commands on `--coproc` images while leaving `AT+USEROTA` and internal LwIP sockets functional! (Note: `at_plink_setsockopt()` at `at_ipCmd.S:1643` also calls `lwip_setsockopt(..., SO_LINGER)` and logs `"LINGER FAIL\r"` non-fatally when `CONFIG_LWIP_SO_LINGER` is disabled.)
- **Upstream fix (`weber21w/uzenet-main` PR #44)**:
  - Removed `CONFIG_LWIP_NETIF_LOOPBACK` from `coproc_trim` in `custom-firmware/tools/build_firmware.py` (`+768 B` flash: `902,080 B` total with `--coproc --boot6 --lan-room --unmux --uart0-fast`, leaving `15,424 B` free in the `917,504 B` OTA slot).
  - Added `'LWIP_NETIF_LOOPBACK'` to `REQUIRED` in `custom-firmware/tools/nano_profile.py` and added a regression test in `custom-firmware/tests/test_nano_profile.py` asserting `build_firmware.py` never disables `CONFIG_LWIP_NETIF_LOOPBACK`.
