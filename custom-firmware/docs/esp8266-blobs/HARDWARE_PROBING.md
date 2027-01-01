# Hardware Probing Guide — Oscilloscope, Logic Analyzer & ATmega644 A/B Testing

This guide explains how to iteratively understand and verify ESP8266 binary-blob behavior on live hardware using:
- **1:1 baseline images** (`build/relink/esp-at-relink.bin`, bit-identical to stock),
- **Instrumented lab images** (`build/lab/esp-at-lab.bin` via `tools/lab_probe.py`),
- **GPIO2 hardware trigger pulses** (`include/lab_gpio_probe.inc`), and
- **Custom ATmega644 Uzebox test harnesses** paired with an oscilloscope or logic analyzer.

> **Golden Rule**: `src/` stays **100% 1:1 verified** at all times (comments only!). Every probe pulse or surgical assembly modification goes into `lab/<archive>/<stem>.S` so you keep exact instruction-level control, can always diff cleanly against 1:1, compare A vs B on the bench, and reset cleanly.

---

## 1. Recommended Bench Hookup (ESP-01 / ESP-12 + Uzebox ATmega644)

| Scope / Logic Analyzer Channel | Signal | Notes |
|---|---|---|
| **CH0** | **ESP8266 TX0** (`GPIO1`, Uzebox RXD0) | ESP8266 → ATmega644 UART stream |
| **CH1** | **ESP8266 RX0** (`GPIO3`, Uzebox TXD0) | ATmega644 → ESP8266 UART stream (115.2k up to 3.58 Mbaud) |
| **CH2** | **ESP8266 GPIO0** (`BIT0`, `0x01`, **Uzebox Expansion / PA7**) — *or* **GPIO2** (`BIT2`, `0x04`) | **Easiest on soldered ESP-12F UzeNet boards**: GPIO0 is broken out on the Uzebox expansion header (shared with ATmega644 PA7). Use the **open-drain active-LOW** macros (`LAB_GPIO_OD_LOW_SAFE` / `LAB_GPIO_OD_RELEASE_SAFE`) so there is zero electrical contention with PA7, idle stays HIGH for boot strapping, and pulses still work even after `un_platform_init()` configures GPIO0 as `GPIO_MODE_INPUT`. If GPIO2 is accessible, push-pull `LAB_GPIO_HIGH_SAFE` / `LAB_GPIO_LOW_SAFE` works too. |
| **CH3** | Spare Uzebox ATmega644 pin | Uzebox-side test-burst framing / overrun error marker (leaves UART0 and PA7 untouched). |

### Why Atomic W1TS/W1TC (and Open-Drain Active-LOW on GPIO0)?
`include/lab_gpio_probe.inc` uses single atomic 32-bit stores to `GPIO_OUT_W1TS` / `GPIO_OUT_W1TC` / `GPIO_ENABLE_W1TS` / `GPIO_ENABLE_W1TC` (`0x60000304..0x60000314`), so inserting a probe inside an NMI, ISR, or `vPortETSIntrLock` section **never races** with other GPIO pins. On **GPIO0 (PA7)**, using **open-drain active-LOW** (`LAB_GPIO_OD_LOW_SAFE` / `LAB_GPIO_OD_RELEASE_SAFE`) guarantees:
- **Zero 5V/3.3V bus contention** even if the ATmega644 pulls PA7 low (both sides are open-drain),
- **Safe flash boot & PA7 coexistence** (idles HIGH via the 3.3 V pull-up; **however**, on `two-m-20261210` where `un_gpio_sample()` polls `UN_ENTRY_GPIO = GPIO0` every 5–10 ms, high-frequency continuous pulsing inside `wDev_ProcessFiq` can occasionally be sampled LOW across consecutive ticks and false-trigger `un_enter()`. Prefer the CCOUNT/`WDEV_NOW` profiler in Section 5 for live UzeNet sessions, or temporarily disable `un_gpio_sample()` when taking continuous `GPIO0` scope/644 traces), and
- **Survives `un_platform_init()`** setting GPIO0 to `GPIO_MODE_INPUT` (because `LAB_GPIO_OD_LOW_SAFE` asserts `GPIO_ENABLE_W1TS` on every pulse).

### Available Probe Macros (`include/lab_gpio_probe.inc`)

```asm
.include "esp8266_mmio.inc"
.include "lab_gpio_probe.inc"

/* Recommended on soldered ESP-12F UzeNet boards: GPIO0 (Uzebox expansion / PA7),
 * open-drain active-LOW (trigger scope on FALLING edge, measure LOW width): */
LAB_GPIO_OD_LOW_SAFE     GPIO0_BIT    /* falling edge = enter (pulls LOW) */
/* ... blob code under test ... */
LAB_GPIO_OD_RELEASE_SAFE GPIO0_BIT    /* rising edge  = exit  (high-Z -> pull-up HIGH) */

/* Push-pull option when probing a free pin like GPIO2: */
LAB_GPIO_ENABLE_OUT GPIO2_BIT, a14, a15
LAB_GPIO_HIGH_SAFE  GPIO2_BIT    /* rising edge  = enter */
LAB_GPIO_LOW_SAFE   GPIO2_BIT    /* falling edge = exit  */
LAB_GPIO_PULSE_SAFE GPIO2_BIT    /* ~80-150 ns marker pulse */
```

> **Literal-pool caveat**: `movi r, 0x60000304` uses `l32r` under `--text-section-literals`. Make sure the function's `.section` already has `.literal_position` before the function (all `inline_literals` files in `libcore`/`libpp`/`libphy`/`librtc` already do!). If you probe `libhal` (`no_literals`), add `.literal_position` at the top of the section and pass `--text-section-literals`.

---

## 2. Lab Workflow (`tools/lab_probe.py`)

```bash
# 1. Copy one or more 1:1 verified files into lab/
python3 tools/lab_probe.py init libcore/uart.S
python3 tools/lab_probe.py init libcore/app_main.S

# 2. Edit lab/libcore/app_main.S (enable GPIO2 output in base_gpio_init)
#    and lab/libcore/uart.S (bracket uart_div_modify with HIGH_SAFE / LOW_SAFE)

# 3. Inspect exact delta against 1:1 baseline
python3 tools/lab_probe.py status
python3 tools/lab_probe.py diff

# 4. Build build/lab/esp-at-lab.bin and build/lab/bootloader-lab.bin
make lab

# 5. Flash build/lab/esp-at-lab.bin using your normal UzeNet/esptool command,
#    capture scope/LA traces, and compare against build/relink/esp-at-relink.bin!

# 6. Clear all experiments when done
python3 tools/lab_probe.py reset
```

---

## 3. Five High-Value Bench Experiments for UzeNet

### Experiment A — Measure `uart_div_modify` FIFO Reset Window (`UN_SET_BAUD`)
- **Hypothesis**: Disassembly of `libcore/uart.S` shows `uart_div_modify()` pulses `UART_CONF0[18:17]` (`TXFIFO_RST | RXFIFO_RST`) immediately after changing `UART_CLKDIV`.
- **Probe**: `init libcore/uart.S` → insert `LAB_GPIO_HIGH_SAFE GPIO2_BIT` at `uart_div_modify:` entry and `LAB_GPIO_LOW_SAFE GPIO2_BIT` right before `ret.n`.
- **ATmega644 test**: Send baud-change command, capture CH0 (ESP TX0), CH1 (ESP RX0), CH2 (GPIO2). Verify whether the last ACK byte finishes shifting out of TX0 *before* GPIO2 rises, and how much guard delay the 644 needs before transmitting at 1.79 / 3.58 Mbaud.

### Experiment B — Measure Real-World `ppTask` / `lmac_check_ac` / `rom_i2c_writeReg` IRQ Lockouts
- **Hypothesis**: At 3.58 Mbaud, a 128-byte UART0 RX FIFO overflows in **357 µs**. Disassembly flags `ppTask`, `lmac_check_ac` (`vPortETSIntrLock` wrapping `phy_open_rf` + `ets_delay_us(34)`), and `rom_i2c_writeReg` (`vPortETSIntrLock` during internal analog I2C polls) as top lockout candidates.
- **Probe**: Bracket `vPortETSIntrLock` → `vPortETSIntrUnlock` pairs in `lab/libpp/lmac.S` (`lmac_check_ac`) or `lab/libphy/phy_chip_v5_ana_romfunc.S` (`rom_i2c_writeReg`) with `LAB_GPIO_HIGH_SAFE` / `LAB_GPIO_LOW_SAFE`.
- **ATmega644 test**: Stream continuous incrementing-counter frames (`0x00..0xFF` + CRC8) at 1.79 Mbaud and 3.58 Mbaud while Wi-Fi is active vs after `esp_wifi_stop()`. Set scope pulse-width trigger on CH2 > 100 µs (or trigger on a Uzebox-detected dropped byte on CH3) to catch the exact offending blob lockout!

### Experiment C — Measure `ets_timer` Guard-Band Stretch (`+256–269 µs`)
- **Hypothesis**: Disassembly of `libcore/ets_timer.S` shows `ets_timer_intr_set` adds `0x500`–`0x540` FRC2 ticks (+256 to +268.8 µs) whenever the deadline is within 256 µs of `FRC2_COUNT`, and IRQ 10 defers execution through `ppTask` (event 16).
- **Probe**: Pulse GPIO2 inside `ets_timer_handler_dsr` (`.L_s20_4`, IRQ 10 entry) and at `ets_timer_proc:` (`ppTask` entry).
- **Measurement**: Δt between first pulse and second pulse = exact `ppTask` scheduling jitter under Wi-Fi load!

### Experiment D — Verify `esp_set_cpu_freq` (80 ↔ 160 MHz) Zero-Glitch on UART0
- **Hypothesis**: Disassembly of `libcore/user_interface.S` confirms `esp_set_cpu_freq` only flips `DPORT_CTL_REG` bit 0 under `rsil 3` without touching APB/UART0 clocks.
- **Probe**: Bracket `esp_set_cpu_freq` with GPIO2 HIGH/LOW while the ATmega644 blasts 3.58 Mbaud data and checks for framing/parity errors (`UART_FRM_ERR_INT_ENA_M`, already hooked in `apply_overlay.py`). Confirm lockout duration (< 2 µs) and zero bit-time distortion on CH0/CH1.

### Experiment E — Validate `ets_delay_us` 16-Bit Wrap & Scaling Behavior
- **Hypothesis**: `libcore/misc.S` masks `us` with `extui a12, a2, 0, 16` (`uint16_t`).
- **Probe**: Bracket a test call or toggle GPIO0/GPIO2 around `os_delay_us` at both 80 MHz and 160 MHz to measure actual per-µs accuracy and loop overhead (~0.2–0.4 µs).

---

## 3.5. Zero-Clip Profiling with the Custom ATmega644 Uzebox Probe (`ESP_PROBE.uze`)

Because soldered ESP-12F castellated pins are hard to clip onto, you can measure every `GPIO0` (`PA7`) blob pulse continuously on the Uzebox itself using `tools/avr_probe/` (`esp_probe.c` + `pa7_capture.S`):

- **Accuracy**: Runs ATmega644 `Timer1` at `F_CPU / 8 = 3.579545 MHz` (`0.279 µs`/tick, `18.3 ms` max pulse without wrap) inside bounded `cli()` bursts (saving/restoring Uzebox HSYNC `Timer1` registers so NTSC video stays clean between bursts) → **±0.3 µs accuracy**, zero HSync blind spots!
- **Electrical safety**: Enforces `DDRA7 = 0, PORTA7 = 0` (high-Z input) — never drives 5 V onto ESP8266 3.3 V `GPIO0`.
- **Live on-screen histogram**: Buckets aligned to ESP8266 UART0 cliffs (`<10`, `10–25`, `25–50`, `50–78`, `78–156`, `156–357`, `357–1000`, `>1000 µs`), `min`/`max`/`avg` µs, last 8 spikes `>= 50 µs`, plus optional simultaneous line-rate UART0 TX/RX stress (`OFF`, `115.5k`, `1.79M`, `3.58M`) with `FE0`/`DOR0` error counters!
- **Joypad controls**: `A` = 1.0 s burst, `B` = auto-sample toggle, `UP`/`DOWN` = UART0 stress baud, `LEFT`/`RIGHT` = `ACT-LO`/`ACT-HI` polarity, `START` = reset counters, `Y` = send `AT\r\n` ping.
- **Later USB scope follow-up**: Clip CH2 to the exact same Uzebox expansion header `PA7`/`GPIO0` pin whenever you want analog waveform, RC rise-time, or baud bit-drift checks.

---

## 4. Assembly-First Modification Rules (Keeping A/B Comparisons Clean)

When modifying disassembled `.S` files in `lab/<archive>/<stem>.S` (rather than rewriting in C):

1. **Preserve callee-saved registers (`a12`–`a15`) and `a0` (return address)**: Xtensa LX106 uses the Call0 ABI (`a2`–`a7` args, `a2` return, `a1` stack pointer aligned to 16 bytes, `a12`–`a15` callee-saved). Use `LAB_GPIO_*_SAFE` when you haven't audited live scratch registers yet.
2. **Respect `.literal_position` range (`l32r` reaches -262,144 to -4 bytes)**: Keep new `.literal` entries or `movi` constants in sections that already have `.literal_position` at the top (for `inline_literals` archives) or add a `.literal` entry inside the matching `.literal.<fn>` section (for `libesp8266_at_core`).
3. **One surgical change per A/B capture**: Use `python3 tools/lab_probe.py diff` before every `make lab` build so each oscilloscope / logic-analyzer trace isolates one exact register write, delay value, or lock removal.
4. **Suggested bottom-up exploration order (assembly)**:
   1. `libcore/uart.S`, `libcore/ets_timer.S`, `libcore/user_interface.S`, `libcore/misc.S` (already 100% instruction-audited)
   2. `libpp/lmac.S` (`lmac_check_ac`), `libpp/pp.S` (`ppTask`), `libpp/esf_buf.S`, `libpp/wdev.S`
   3. `libphy/phy_chip_v5_ana_romfunc.S` (`rom_i2c_writeReg`/`readReg`), `libphy/phy_chip_v6*.S`, `libphy/phy_sleep.S`
   4. `libnet80211/*` and `libesp8266_at_core/*` (`at_port.S`, `at_ipCmd.S`) as needed for UzeNet framing/throughput tuning.

---

## 5. Automated UART0 + LAN HTTP `AT+USEROTA` Profiling Bench

When a 3.3 V USB-serial adapter (e.g. CP2102 on `/dev/ttyUSB0`, `GND`/`TX`/`RX` only — leave `VCC` disconnected) is attached alongside `ESP_PROBE.uze` (`UART: OFF` tri-states ATmega644 `PD1` so there is zero bus contention on `ESP RX`):

- **Hands-free ~23 s OTA iteration (zero SD swaps):** With `CONFIG_OTA_ALLOW_HTTP=y` and dual `917,504 B` OTA slots (`ota_0` @ `0x010000`, `ota_1` @ `0x110000`) plus `AT+SYSROLLBACK`, serving `esp-at-lab.bin` from a temporary local LAN HTTP server and sending `AT+USEROTA=<url_len>` over UART0 flashes and reboots new assembly builds automatically.
- **Live `6.25 ns` / `1 µs` register & DRAM readback (`AT+SYSREG=0,<addr>`):**
  - Use Xtensa `CCOUNT` (`6.25 ns`/tick @ 160 MHz) inside masked contexts (`wDev_ProcessFiq` NMI and `vPortETSIntrLock`→`Unlock`, which cannot be preempted by FreeRTOS's 1 kHz `CCOUNT`-zeroing tick ISR).
  - Use monotonic hardware **`WDEV_NOW` (`0x3ff20c00`, `1.00 µs`/tick)** across unmasked task functions and inter-ISR gaps so FreeRTOS's `1 ms` `CCOUNT` reset never causes wrap artifacts.
- **Bootloader 5 `PD1` caveat after power-cycle:** Uzebox Bootloader 5 actively drives `PD1` (ATmega644 UART0 TX → `ESP RX0`) while sitting in the game menu, blocking a connected CP2102 from transmitting to the ESP8266. Always boot `ESP_PROB.UZE` (which defaults to `UART: OFF`, tri-stating `PD1` High-Z) after power-cycling before sending AT commands over `/dev/ttyUSB0`.
- **UART BREAK recovery timing (`4 ms` `TIOCSBRK` vs Linux `tcsendbreak`):** `un_check_uart_break()` in `un_esp.inc` polls for `UART_RXD` to return HIGH with a **25 ms** bound (`250 × 100 µs`). Linux `tcsendbreak()` / pySerial `ser.send_break()` holds TX LOW for `250–500 ms` and will time out `un_check_uart_break()` without resetting state! To trigger `un_check_uart_break()` cleanly from Linux/Python, toggle `ser.break_condition = True; time.sleep(0.004); ser.break_condition = False` (`4 ms` break).
- **Transparent mode teardown rule (`+++` before TCP close):** Never close the remote TCP socket before sending `+++` in `AT+CIPMODE=1` transparent mode — stock `libesp8266_at_core :: esp_at_transmit_terminal` can stall for many seconds if `+++` arrives after `CLOSED\r\n`, because it waits for the automatic reconnect. Always stop downlink traffic, wait `1.1 s`, send `+++`, wait `1.1 s`, return to `9600` baud, and only then close the TCP socket.
- **`921,600`-baud full-duplex jumper crosstalk & classic CP2102 ceiling:** Classic Silicon Labs CP2102 (`10c4:ea60`) supports clean symmetric UART up to `921,600` baud (at `1,000,000+` baud, classic CP2102 TX clock quantization corrupts outgoing characters; test `1.79M`/`3.58M` directly from the ATmega644 via `ESP_PROB.UZE` or use a CP2102N/FT232H). Unshielded parallel breadboard/jumper wires between the CP2102 and ESP-12F can also exhibit occasional single-bit TX→RX framing errors (`ferr`, e.g. `0xa8 → 0x28`) during simultaneous `921,600`-baud full-duplex traffic, whereas isolated `921,600` uplink (`32 KB`) and downlink (`64 KB`) run at `ferr = 0` with 100% bit-perfect integrity.
- **Avoid NVS Flash writes during high-baud streams:** Persistent AT commands (`AT+CWMODE=1`, `AT+UART_DEF=...`, etc.) invoke `spi_flash_write` → `Cache_Read_Disable()` + `vPortEnterCritical()` for milliseconds, which can fill the 128 B HW RX FIFO (`ovf = 1`) during continuous streaming; always use `_CUR` variants while streaming.
- **Important ISP note on 14.3 MHz SPI RAM Uzebox boards:** Unplug the 6-pin AVRISP mkII cable from the Uzebox ISP header (`PB5/PB6/PB7`) when running `UNTool` sub-tools (`INSTALL`, `DIAG`, etc.) — `UNTool` hands off actions via 14.3 MHz SPI RAM (`bank 1, 0xC000`), which can be corrupted by ISP ribbon loading even while 3.58 MHz SD card reads still work.
- See Sections 5–7 of [`HIGH_BAUD_AUDIT.md`](HIGH_BAUD_AUDIT.md) for the complete Iteration 1 → 5 real-silicon benchmark tables (including the Iteration 5 zero-blob-fork `--wrap=` stack, the standalone `CONFIG_UN_UART0_FAST` PR #43 module, the live native ATmega644 `1,789,772` & `3,579,545` baud bit-exact qualification @ `275.45 KB/s` downlink, and the verified bug-fix catalog).
