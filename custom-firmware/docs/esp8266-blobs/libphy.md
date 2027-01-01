# `libphy.a` — RF Frontend, Baseband PHY, Calibration, BBPLL & Sleep

- **Archive path**: `esp-idf/components/esp8266/lib/libphy.a`
- **Linked objects**: **10**
- **Total linked size**: `0 B` `.iram`, `54,415 B` `.text`, `2,296 B` `.rodata`, `47 B` `.data`, `57 B` `.bss`
- **Functions**: **271**, static ones included. Every one has been read
- **ASFLAGS**: `--text-section-literals --longcalls`

**Looking up one function?** See [libphy_functions.md](libphy_functions.md): all 271, with callers, the PHY init bytes, and known bugs.

`libphy.a` drives the ESP8266 RF transceiver, baseband DSP, internal analog I2C bus (`0x60000D00+`), PBUS analog interface, BBPLL 160 MHz clock synthesizer, SAR ADC / VDD33 / temperature sensor, and deep/light sleep hardware sequencer.

---

## 1. Object Inventory & Hotspots (10 Objects)

| Object | `.text` (B) | `.rodata` | `.data`/`.bss` | Funcs | `etsLock` / `crit` | `delay_us` | MMIOs | Role |
|---|---:|---:|---:|---:|---|---:|---:|---|
| `src/libphy/phy.S` | 372 | 0 | 0 / 4 | 13 | 0 / 0 | 0 | 1 | `esp_phyops` vtable dispatcher (`rf_init`, `phy_change_channel`, `RFChannelSel`, `phy_enable/disable_agc`, `bb_init`, `phy_set_sense`) + `phy_get_mactime()` (`0x3FF20C00`) |
| `src/libphy/rtc_clock.S` | 754 | 0 | 0 / 0 | 4 | 0 / 0 | 1 | 11 | BBPLL 160 MHz retuning (`change_bbpll160_sleep`, `change_bbpll160`, `set_crystal_uart`, `rtc_set_cpu_80m`) |
| `src/libphy/phy_sleep.S` | 4,607 | 24 | 4 / 5 | 30 | 0 / 0 | **6** | 58 | RTC sleep/wake sequencer (`pm_usec2rtc[_64]`, `pm_rtc2usec`, `pm_set_sleep_cycles`, `pm_sleep_opt`, `pm_wakeup_init`, `pm_check_mac_idle`, `pm_rtc_clock_cali`, `get_chip_version`) |
| `src/libphy/phy_chip_v6.S` | 19,319 | 785 | 38 / 30 | 86 | 1 / 0 | **10** | **96** | Main ESP8266EX (chip v6) PHY bringup, channel/spur config, `bbpll_cal`, `phy_wakeup_rf`, `do_noisefloor`, `sdt_on_noise_start`, `uart_wait_idle`, `rtc_mem_backup/recovery` |
| `src/libphy/phy_chip_v6_ana.S` | 7,387 | 229 | 0 / 6 | 29 | 0 / 0 | **8** | 26 | Chip v6 analog controls: `chip_v6_rf_init`, `chip_60_set_channel`, `wait_rfpll_cal_end`, `tsen_meas`, `readvdd33`, `test_tout`, `phy_adc_read_fast`, `ram_pbus_*` |
| `src/libphy/phy_chip_v6_cal.S` | 10,247 | 536 | 1 / 11 | 38 | 0 / 1 | **4** | 24 | TX/RX IQ, DC-offset, TX power-control, and RC calibration (`rc_cal`, `ram_cal_tos_v60`, `ram_rfcal_pwrctrl`, `ram_get_fm_sar_dout`, `init_cal_dcoffset`) |
| `src/libphy/phy_chip_v6_unused.S` | 8 | 0 | 0 / 0 | 3 | 0 / 0 | 0 | 0 | Stub no-ops (`chip_v6_unset_chanfreq`, `chip_v6_get_sense`, `chip_v6_set_sense`) |
| `src/libphy/phy_chip_v5_ana_romfunc.S` | 4,264 | 212 | 0 / 1 | 27 | **2** / 0 | 3 | 7 | **Strong overrides of ROM `rom_i2c_readReg`, `rom_i2c_writeReg`, `rom_i2c_writeReg_Mask`** + PBUS & RFPLL helpers |
| `src/libphy/phy_chip_v5_cal_romfunc.S` | 4,709 | 214 | 0 / 0 | 12 | 0 / 0 | 3 | 5 | Calibration routines shared via `g_phyFuns` (`rom_rfcal_txiq`, `rom_rfcal_rxiq`, `rom_rfcal_txcap`, `rom_rfcal_pwrctrl`, `rom_pbus_dco___SA2`) |
| `src/libphy/phy_chip_v5_romfunc.S` | 2,748 | 296 | 4 / 0 | 29 | 0 / 0 | 1 | 23 | Defines **`g_phyFuns`** pointer & 70-entry **`g_phyFuns_instance`** vtable + CCA/tone/IQ-estimation helpers |

---

## 2. Critical Discovery: `rom_i2c_writeReg` / `rom_i2c_readReg` Override & IRQ Locking

Even though `esp8266.rom.ld` provides `rom_i2c_writeReg = 0x400072d8`, `phy_chip_v5_ana_romfunc.S` defines a strong replacement that **overrides the Mask ROM** at link time:

- **Both routines** start one transfer on the internal analog bus (`0x60000D00` + 4 × host number) and wait until busy bit 25 clears. That wait has no time limit.
- **Ordinary interrupts are masked** for the whole transfer, except inside `phy_wakeup_rf`, which already masks them once for its full length.
- **`INTP_ERR 0`** is printed when one transfer interrupts another. It is only a report: nothing is retried.

> **UzeNet Scope Target**: Every analog RF/BBPLL/SAR I2C transaction called outside RF wakeup runs with **all ETS interrupts (including UART0) masked** until bit 25 clears. Probing `rom_i2c_writeReg` and `rom_i2c_readReg` in `lab/libphy/phy_chip_v5_ana_romfunc.S` lets you measure the exact microsecond cost of each analog bus access!

---

## 3. Decoded `g_phyFuns` Vtable (`phy_chip_v5_romfunc.S`, L1382–1453)

`g_phyFuns` points to `g_phyFuns_instance` (280 B = 70 function pointers). Notable slots invoked indirectly via `l32i aX, aY, <offset>; callx0 aX` across `librtc` and `libphy`:

| Byte Offset | Index | Target Function | Seen In |
|---:|---:|---|---|
| `+0x00` (0) | 0 | `rom_abs_temp` | Plain absolute value. It has nothing to do with temperature |
| `+0x24` (36) | 9 | `ram_get_fm_sar_dout` | SAR calibration |
| `+0x28` (40) | 10 | `ram_get_noisefloor` | Noise floor |
| `+0x74` (116) | 29 | `ram_tx_mac_disable` | Empty function: it does not stop the transmitter |
| `+0x78` (120) | 30 | `ram_tx_mac_enable` | Empty function |
| `+0x7C` (124) | 31 | `ram_ana_inf_gating_en` | `rtc_clock :: change_bbpll160_sleep` |
| `+0x80` (128) | 32 | `rom_set_channel_freq` | Not used. Live tuning calls `ram_set_channel_freq` directly |
| `+0x88` (136) | 34 | `ram_chip_v6_rx_init` | RX init |
| `+0x90` (144) | 36 | `rom_i2c_readReg` | Analog I2C read (IRQ-locked) |
| `+0x94` (148) | 37 | `rom_i2c_readReg_Mask` | Analog I2C masked read |
| `+0x98` (152) | 38 | `rom_i2c_writeReg` | `librtc :: rtc_light_sleep_start`, `rtc_clock :: change_bbpll160_sleep` |
| `+0x9C` (156) | 39 | `rom_i2c_writeReg_Mask` | `rtc_clock :: change_bbpll160_sleep` |
| `+0xA0` (160) | 40 | `ram_pbus_debugmode` | PBUS test/cal |
| `+0xD8` (216) | 54 | `ram_restart_cal` | `ram_set_channel_freq`, `phy_wakeup_rf` |
| `+0xE8` (232) | 58 | `ram_cal_tos_v60` | DC offset cal |
| `+0xF0` (240) | 60 | `rom_rfcal_pwrctrl` | Not used. Live calibration calls `ram_rfcal_pwrctrl` directly |

67 of the 70 slots are filled; 5, 23 and 24 are empty. The table sits in flash and nothing in the library changes it at run time. `rom_` in a name does not mean the code is in mask ROM.

### `esp_phyops` Vtable (`phy.S`, `.bss.esp_phyops`)
| Byte Offset | Function |
|---:|---|
| `+0x00` | `rf_init(int8_t opt, void *param)` |
| `+0x04` | `phy_change_channel(uint16_t ch)` |
| `+0x08` | `RFChannelSel(int8_t ch)` |
| `+0x0C` | `phy_delete_channel(void)` |
| `+0x10` | `phy_enable_agc(void)`: really turns carrier sense on |
| `+0x14` | `phy_disable_agc(void)`: really turns carrier sense off |
| `+0x18` | `bb_init` / `phy_initialize_bb(void *param)` |
| `+0x1C` | `phy_set_sense(uint8_t sense)` |

---

## 4. `ets_delay_us` Busy-Wait Audit in `libphy.a`

`libphy.a` accounts for **36 of the 41** total `ets_delay_us`/`os_delay_us` call sites across all 8 blobs:
- **1,000 µs** (restart and periodic calibration) or **100 µs** (every channel change), + 2× 1 µs: `phy_chip_v6 :: bbpll_cal`
- **200 µs**: `phy_chip_v6_ana :: tsen_meas`
- **100 µs**: `phy_chip_v6 :: uart_wait_idle`, `phy_chip_v6_cal :: rc_cal`
- **30 µs**: `phy_chip_v6 :: chip_v6_set_chan_misc`
- **25 µs**: `phy_chip_v6_ana :: readvdd33`, `phy_chip_v6_cal :: ram_get_fm_sar_dout`, `phy_chip_v5_romfunc :: rom_get_fm_sar_dout`
- **20 µs (looped)**: `phy_chip_v6_ana :: wait_rfpll_cal_end`, `phy_sleep :: pm_check_mac_idle` (one 20 µs wait, then up to 5,001 × 2 µs, about 10 ms)
- **10 µs**: `phy_sleep :: pm_rtc_clock_cali` (once, then a wait with no time limit)
- **5 µs**: `rtc_clock :: change_bbpll160_sleep`, `phy_chip_v6 :: phy_after_init_enrx` (×2), `phy_chip_v6_ana :: chip_60_set_channel` (only with frequency correction, off by default), `ram_pbus_debugmode`
- **1–2 µs**: `phy_chip_v6_ana :: test_tout`, `phy_adc_read_fast`, `chip_v6_rf_init`, `phy_chip_v6_cal :: ram_cal_tos_v60`, `ram_rfcal_pwrctrl`, `phy_chip_v6 :: sleep_set_rxpbus`, `phy_sleep :: pm_sleep_opt`, `pm_wakeup_init` (2 × 2 µs)

---

## 5. How `libphy` Behaves

All 271 functions were read. *(derived)* marks a value worked out from the code. Nothing here was measured except where section 6 says so.

### Periodic calibration (the 1 ms stall)

It is driven by **retries and TX power correction**, not by time or temperature.

1. After 5 retries (1 in soft-AP mode), `ppTask` compares the measured TX power with the target and corrects the gain.
2. When the corrections since the last trigger add up to 2 dB (8 steps of 1/4 dB), `periodic_cal_top` is called.
3. Every second call does the work. The other only sets a flag.

| Step of the work | Time |
|---|---|
| Stop the receiver and wait for the MAC to go idle | 20 µs, up to about 10 ms if it stays busy *(derived)* |
| Retune the CPU clock source, with the CPU at 80 MHz | 1,002 µs |
| Repeat the TX offset calibration | At least 96 µs *(derived)* |
| Start the receiver again | 4 µs |

- **Interrupts stay on.** Only the short analog bus accesses mask them, so UART0 keeps working on a slower CPU.
- **No Wi-Fi during it.** Nothing is sent or received, for about 11 ms at worst *(derived)*.
- **Time slips.** Time based on the CPU cycle counter loses about 0.5 ms each time *(derived)*. That includes `esp_timer_get_time`.
- **Off switch:** byte 99 of the PHY init data becomes `chip6_phy_init_ctrl[67]`. Bit 1 stops only this calibration; bit 0 stops all power tracking. No patch is needed. The cost is TX power that drifts.
- **Side effect of low power:** with default data, a maximum TX power below about 14 dBm also stops the tracking *(derived)*.

### Changing channel

| Step | Time |
|---|---|
| Stop the receiver, wait for the MAC | 20 µs, up to about 10 ms |
| Tune and wait for lock | 20 µs per look, at most 100 looks = 2 ms |
| Set power, gain and noise limit for the channel | 30 µs |
| Retune the clock source, CPU at 80 MHz | 102 µs |
| Start the receiver again | 14 µs |

- **At least 186 µs, about 12 ms at most** *(derived)*. Every step of a scan pays this.
- **A failed lock is ignored.** It prints `error: pll_cal exceeds 2ms!!!` and carries on as if tuned.
- **Changing channel while the radio sleeps does nothing** except print a message. The caller is told it worked.
- Channel 14 is 2,484 MHz. There is no automatic frequency tracking.

### Noise measurement

`noise_check_loop` runs every 100 ms and **never waits**. If the last measurement is not ready it returns and looks again next time.

### Reading the ADC or supply voltage

| Call | Radio | Minimum wait |
|---|---|---|
| `system_adc_read` | Receiver off, then on | 26 µs *(derived)* |
| `system_get_vdd33` | Receiver off, then on | 49 µs *(derived)* |
| `phy_adc_read_fast` | Stays on, but TX power measurement stops | 1 µs per sample |

The first two can take about 10 ms more if the MAC stays busy. Do not call them during play.

### TX power

- Targets are in 1/4 dBm. The default limits are 20.5, 19.5, 18.5, 17, 16 and 14 dBm, picked by data rate.
- Supply voltage is taken into account once, at the first calibration. Below 3.3 V the targets are lowered.
- **Temperature is never used.** The sensor routine `tsen_meas` is only reached from a print function that nothing calls.

### Waits with no time limit

If the hardware never answers, these hang. The code has no recovery.

| Wait | Interrupts | During play? |
|---|---|---|
| Analog bus (`rom_i2c_readReg`, `rom_i2c_writeReg`) | **Masked** | Yes, often |
| Analog test bus and TX offset steps | On | Yes, in periodic calibration |
| ADC busy | On | Only when the ADC is read |
| RTC clock measurement, waking from sleep | On | No: boot, Wi-Fi start, light sleep |

### Settings that can break UART0

Two bytes of the PHY init data hand pins to Bluetooth coexistence. The defaults are 0 and safe.

| Init byte | Values | Effect |
|---|---|---|
| 51 | 1, 3, 4, 5 | Takes over the **UART0 receive pin** and GPIO0. At the first start also GPIO13 and GPIO14 |
| 53 | 2 | Takes over the **UART0 receive pin** |
| 53 | 3 | Takes over GPIO0 |

`libphy` touches no UART0 register and never changes a baud divider.

---

## 6. Real-Silicon Verification & Pure-Assembly Lockout Fix (160 MHz ESP-12F)

Hardware CCOUNT (`6.25 ns`) + `WDEV_NOW` (`1 µs`) profiling confirmed:
- **`phy_wakeup_rf` (`phy_chip_v6.o`) is the #1 closed-source IRQ lockout in the entire firmware**: holds `vPortETSIntrLock()` for **`233.89 µs`** (`~243–247 µs` total), exceeding both the `3.58 Mbaud` (`78 µs`) and `1.79 Mbaud` (`156 µs`) stock UART0 RX FIFO cliffs. Deeper audit + silicon verification of `pm_wakeup_init(mode, opt)` confirmed that `mode = 4` (`periodic_cal_top`, `chip_v6_set_chan`, `test_tout`, `phy_get_vdd33`) skips `phy_wakeup_rf()`, whereas `mode = 8` (`phy_open_rf` and `lmac_check_ac`) invokes it. Modes 1 and 2 would too, but nothing calls them.
- **`periodic_cal_top(0)` → `bbpll_cal(1)` live mid-stream proof**: Forcing `periodic_cal_top(0)` during a `921,600`-baud stream took **`1,035 µs`** (`tx_pwctrl_background` `1,181 µs`) with **zero UART0 clock glitch or framing error (`ferr = 0`, `ovf = 0`, `ETS max = 14.10 µs`, `32,768/32,768 B` bit-perfect)**, and setting `chip6_phy_init_ctrl[67] |= 0x02` cleanly gated it to **`9 µs`**!
- **`rom_i2c_readReg` / `rom_i2c_writeReg` (`phy_chip_v5_ana_romfunc.o`)**: measured **`4.5–4.9 µs` avg / `9–15 µs` max** across 1,800+ live analog I2C transactions (safe per-call).
- **Verified Pure-Assembly Fix** (see [`HIGH_BAUD_AUDIT.md`](HIGH_BAUD_AUDIT.md) Sections 6–7, Bug #1): Replacing `phy_wakeup_rf`'s `vPortETSIntrLock`/`Unlock` with a nesting-safe IRAM lock that masks WDEV NMI and all `INTENABLE` bits **except bit 5 (`0x20 = UART0 IRQ 5`)** lets the IRAM UART0 RX ISR preempt RF wakeup (`uart0_preempts = 1` proved live under gapless `921,600`-baud `AT+CWMODE=1`), cutting worst-case `vPortETSIntrLock` from **`233.89 µs` → `30.33–40.31 µs` (boot) / `9.23–16.05 µs` (steady-state)** with **0 spikes `>= 50 µs`**.
