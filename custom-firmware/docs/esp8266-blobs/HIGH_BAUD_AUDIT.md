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
  - Calls **`heap_caps_get_dram_free_size()`**, **`_heap_caps_malloc()`**, **`memcpy()`** (copying full 802.11 frames!), **`esf_rx_buf_alloc()`**, **`lmacRxDone()`**, **`lmacProcessTxSuccess()`** (which calls `rcUpdateTxDone` / `rcGetSched` / `lmacTxFrame`!), **`pp_post()`**, and **`_heap_caps_free()`** — all in IRAM (`11,843 B` of blob code sits in IRAM specifically to support this NMI!).
- **Note on `0x60000000` at L1363/L2652**: Verified to be the arithmetic constant `-0xA0000000` (`add.n a12, a12, a2` testing `(a7 & 0xA0000000) == 0xA0000000`), **not** a `UART0_FIFO` access.

### Stall #2 — Silent Temperature-Triggered Periodic Calibration Even in `WIFI_PS_NONE`!
- **Call chain**:
  1. `src/libpp/pp.S` (`ppTask` Event 4 TX-done, `L2378–2395`): Every N TX frames (counter `.L_s115_0`), calls **`tx_pwctrl_background(rate, 0)`**.
  2. `src/libphy/phy_chip_v6_cal.S` (`tx_pwctrl_background`, `L2128–2198`): Runs `get_phy_target_power()`, `tx_pwctrl_cal()` (`844 B`), `tx_pwctrl_bg_init()`, then calls `g_phyFuns[0]` = `rom_abs_temp(chip6_sleep_params[94])`. **When temperature drift `>= 8`**, calls **`periodic_cal_top(0)`**!
  3. `src/libphy/phy_chip_v6.S` (`periodic_cal_top`, `L4036–4076`): Alternates on `periodic_cal_flag` (runs every 2nd trigger), then calls:
     - `pm_set_sleep_mode(4)`
     - **`bbpll_cal(1)`** → calls **`ets_delay_us(1000)`** (`1 ms`!) + `ets_update_cpu_frequency(80)`
     - **`periodic_cal(0)`** → `init_cal_dcoffset()` + `rtc_mem_backup()`
     - **`pm_wakeup_init(4, 0)`** → **`phy_wakeup_rf()`** (`L7653–7816`): **Holds `vPortETSIntrLock()` for 138 assembly lines** across `rf_i2c_init()`, **7×** `rom_i2c_writeReg` (`g_phyFuns+152`), `rom_rfpll_reset` (`+220`), `rom_write_rfpll_sdm` (`+224`), `ram_restart_cal` (`+216`), `set_txcap_reg()`, `tx_cont_dis()`, and **`sleep_set_rxpbus(1)`** (`ets_delay_us(1)`).
- **Why this is huge for UzeNet**: Even though `uzenet-main` forces `WIFI_PS_NONE` to disable DTIM modem sleep, **`tx_pwctrl_background` → `periodic_cal_top` → `phy_wakeup_rf` STILL FIRES** whenever the chip warms up during active TX!
- **Built-in kill switches discovered in assembly**:
  - `chip6_phy_init_ctrl[67]` bit 0 (`tx_pwctrl_background` L2136–2137): bypasses all background TX power tracking.
  - `chip6_phy_init_ctrl[67]` bit 1 (`periodic_cal_top` L4051–4053): bypasses `periodic_cal_top` (`bbpll_cal` + `phy_wakeup_rf`).
  - Global bytes `phy_set_most_tpw_disbg` (`L2140`) and `tout_dis_txpwr_track` (`L2143`): either non-zero bypasses `tx_pwctrl_background`.

### Stall #3 — `pp_noise_test` 100 ms Periodic Timer Freezes the FreeRTOS Scheduler!
- **Location**: `src/libpp/pp.S` (`.L_s52_60`, `L491–587`; `NoiseTimerInterval = 100` ms at `L3211`).
- **Behavior**: Fires every **100 ms** via `ets_timer` → `ppTask` event `16`:
  1. Calls **`__wifi_task_suspend_all()`** (`vTaskSuspendAll()`) — **freezes `at_uart_task` and all other FreeRTOS tasks**!
  2. Runs `noise_check_loop(1, 1)` (calls `ram_start_noisefloor` / `ram_get_noisefloor` / `ram_set_noise_floor`), `RxNodeNum()` (takes `vPortETSIntrLock`), `TxNodeNum()`, `read_hw_noisefloor()`.
  3. Every **2,000 ms** (`0x7D0 / 100 = 20` ticks): calls **`lmac_check_ac()`** while all other tasks are STILL suspended!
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

> **Recommended probe pin on soldered ESP-12F UzeNet boards: `GPIO0` (ATmega644 `PA7`, broken out on Uzebox expansion header)** using the open-drain active-LOW macros (`LAB_GPIO_OD_LOW_SAFE GPIO0_BIT` / `LAB_GPIO_OD_RELEASE_SAFE GPIO0_BIT`). They survive `un_platform_init()`'s `gpio_config(GPIO0, INPUT)`, have zero electrical contention with PA7, idle HIGH for safe boot, and can be profiled continuously at **0.28 µs** resolution with the included ATmega644 `ESP_PROBE.uze` ROM (`tools/avr_probe/`) — no probe clips needed until you want USB scope waveform checks! (If probing a free pin like `GPIO2`, substitute push-pull `LAB_GPIO_HIGH_SAFE GPIO2_BIT` / `LAB_GPIO_LOW_SAFE GPIO2_BIT`.)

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
