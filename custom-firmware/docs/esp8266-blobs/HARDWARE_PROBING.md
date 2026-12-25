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
| **CH2** | **ESP8266 GPIO2** (`BIT2`, `0x04`) | **Dedicated blob probe pin!** Free on ESP-01/ESP-12 (note: keep external pull-up > 4.7 kΩ or floating-high at boot so GPIO2 stays HIGH during reset strapping). |
| **CH3** | **ATmega644 PA7 / ESP GPIO0** (or spare Uzebox pin) | Uzebox-side test-burst framing / trigger marker (leaves UART0 untouched). |

### Why `GPIO_OUT_W1TS` / `GPIO_OUT_W1TC`?
`include/lab_gpio_probe.inc` drives GPIO2 using single atomic 32-bit stores to `GPIO_OUT_W1TS (0x60000304)` and `GPIO_OUT_W1TC (0x60000308)` instead of read-modify-write on `GPIO_OUT`. That means inserting a trigger pulse inside an ISR, `ppTask`, or `vPortETSIntrLock` section **cannot race** with any other GPIO output bit!

### Available Probe Macros (`include/lab_gpio_probe.inc`)

```asm
.include "esp8266_mmio.inc"
.include "lab_gpio_probe.inc"

/* Call once at init (e.g., end of base_gpio_init in lab/libcore/app_main.S),
 * or configure GPIO2 as output in your C startup code. */
LAB_GPIO_ENABLE_OUT GPIO2_BIT, a14, a15

/* Bracket any critical section or blob function to measure EXACT duration on a scope!
 * Safe anywhere: spills/restores a14 & a15 on 16 B stack frame. */
LAB_GPIO_HIGH_SAFE  GPIO2_BIT    /* rising edge  = enter */
/* ... blob code under test ... */
LAB_GPIO_LOW_SAFE   GPIO2_BIT    /* falling edge = exit  */

/* Crisp ~80-150 ns marker pulse (visible on >= 24 MHz logic analyzers) */
LAB_GPIO_PULSE_SAFE GPIO2_BIT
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
- **Hypothesis**: Disassembly of `src/libcore/uart.S` shows `uart_div_modify()` pulses `UART_CONF0[18:17]` (`TXFIFO_RST | RXFIFO_RST`) immediately after changing `UART_CLKDIV`.
- **Probe**: `init libcore/uart.S` → insert `LAB_GPIO_HIGH_SAFE GPIO2_BIT` at `uart_div_modify:` entry and `LAB_GPIO_LOW_SAFE GPIO2_BIT` right before `ret.n`.
- **ATmega644 test**: Send baud-change command, capture CH0 (ESP TX0), CH1 (ESP RX0), CH2 (GPIO2). Verify whether the last ACK byte finishes shifting out of TX0 *before* GPIO2 rises, and how much guard delay the 644 needs before transmitting at 1.79 / 3.58 Mbaud.

### Experiment B — Measure Real-World `ppTask` / `lmac_check_ac` / `rom_i2c_writeReg` IRQ Lockouts
- **Hypothesis**: At 3.58 Mbaud, a 128-byte UART0 RX FIFO overflows in **357 µs**. Disassembly flags `ppTask`, `lmac_check_ac` (`vPortETSIntrLock` wrapping `phy_open_rf` + `ets_delay_us(34)`), and `rom_i2c_writeReg` (`vPortETSIntrLock` during internal analog I2C polls) as top lockout candidates.
- **Probe**: Bracket `vPortETSIntrLock` → `vPortETSIntrUnlock` pairs in `lab/libpp/lmac.S` (`lmac_check_ac`) or `lab/libphy/phy_chip_v5_ana_romfunc.S` (`rom_i2c_writeReg`) with `LAB_GPIO_HIGH_SAFE` / `LAB_GPIO_LOW_SAFE`.
- **ATmega644 test**: Stream continuous incrementing-counter frames (`0x00..0xFF` + CRC8) at 1.79 Mbaud and 3.58 Mbaud while Wi-Fi is active vs after `esp_wifi_stop()`. Set scope pulse-width trigger on CH2 > 100 µs (or trigger on a Uzebox-detected dropped byte on CH3) to catch the exact offending blob lockout!

### Experiment C — Measure `ets_timer` Guard-Band Stretch (`+256–269 µs`)
- **Hypothesis**: Disassembly of `src/libcore/ets_timer.S` shows `ets_timer_intr_set` adds `0x500`–`0x540` FRC2 ticks (+256 to +268.8 µs) whenever the deadline is within 256 µs of `FRC2_COUNT`, and IRQ 10 defers execution through `ppTask` (event 16).
- **Probe**: Pulse GPIO2 inside `ets_timer_handler_dsr` (`.L_s20_4`, IRQ 10 entry) and at `ets_timer_proc:` (`ppTask` entry).
- **Measurement**: Δt between first pulse and second pulse = exact `ppTask` scheduling jitter under Wi-Fi load!

### Experiment D — Verify `esp_set_cpu_freq` (80 ↔ 160 MHz) Zero-Glitch on UART0
- **Hypothesis**: Disassembly of `src/libcore/user_interface.S` confirms `esp_set_cpu_freq` only flips `DPORT_CTL_REG` bit 0 under `rsil 3` without touching APB/UART0 clocks.
- **Probe**: Bracket `esp_set_cpu_freq` with GPIO2 HIGH/LOW while the ATmega644 blasts 3.58 Mbaud data and checks for framing/parity errors (`UART_FRM_ERR_INT_ENA_M`, already hooked in `apply_overlay.py`). Confirm lockout duration (< 2 µs) and zero bit-time distortion on CH0/CH1.

### Experiment E — Validate `ets_delay_us` 16-Bit Wrap & Scaling Behavior
- **Hypothesis**: `src/libcore/misc.S` masks `us` with `extui a12, a2, 0, 16` (`uint16_t`).
- **Probe**: Bracket a test call or toggle GPIO2 around `os_delay_us` at both 80 MHz and 160 MHz to measure actual per-µs accuracy and loop overhead (~0.2–0.4 µs).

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
