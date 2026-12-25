# `libcore.a` — Core SoC, UART, Timer & Reboot Primitives (Complete Documentation)

- **Archive path**: `esp-idf/components/esp8266/lib/libcore.a`
- **Linked objects**: **7** (`app_main.o`, `ets_timer.o`, `misc.o`, `misc_nvs.o`, `phy.o`, `uart.o`, `user_interface.o`)
  - Linked into `bootloader.elf`: `phy.o`, `uart.o`
  - Linked into `esp-at.elf`: `app_main.o`, `ets_timer.o`, `misc.o`, `misc_nvs.o`, `uart.o`, `user_interface.o`
- **Total linked size**: `208 B` `.iram1`, `3,728 B` `.text`, `228 B` `.rodata`, `0 B` `.data`, `12 B` `.bss`
- **Functions**: **45** (all 7 `.S` files are fully documented inline in `src/libcore/`)
- **ASFLAGS**: `--text-section-literals --longcalls`

---

## 1. `src/libcore/uart.S` (`uart.o` — 84 B `.text`, linked into BOTH bootloader & app)

| Symbol | Size | Behavior |
|---|---:|---|
| `uart_buff_switch` | 2 B | No-op (`ret.n`). |
| `Uart_Init` | 2 B | No-op (`ret.n`). Called by `libphy :: set_crystal_uart()`. |
| `uart_div_modify(uart_no, div)` | 80 B | Updates `UART_CLKDIV` **and resets both TX and RX hardware FIFOs**. |

### Reconstructed `uart_div_modify` (Critical for UzeNet `UN_SET_BAUD`!)
```c
void uart_div_modify(uint8_t uart_no, uint32_t div) {
    uint32_t off = (uint32_t)uart_no * 0xF00u;           // UART0=0x60000000, UART1=0x60000F00
    REG_WRITE(0x60000014u + off, div & 0xFFFFu);         // UART_CLKDIV = 80 MHz / baud
    REG_WRITE(0x60000020u + off, REG_READ(0x60000020u + off) |  0x00060000u); // TX+RX FIFO_RST=1
    REG_WRITE(0x60000020u + off, REG_READ(0x60000020u + off) & ~0x00060000u); // TX+RX FIFO_RST=0
}
```
> **UzeNet Bench Caveat**: Because `uart_div_modify()` unconditionally pulses `UART_CONF0[18:17]` (`RXFIFO_RST | TXFIFO_RST`), calling it before the last byte has physically shifted out of the UART0 TX shift register—or while the ATmega644 has already started sending bytes at the new baud—will silently drop bytes. Always drain TX (`user_uart_wait_tx_fifo_empty` + ≥ 1 byte-time for the shift register) before switching baud.

---

## 2. `src/libcore/phy.S` (`phy.o` — 54 B `.text`, bootloader ONLY)

```c
void phy_reg_default(void) {
    uint32_t efuse2 = REG_READ(0x3FF00058u);             // EFUSE_DATA2_REG
    uint32_t val = (((efuse2 >> 12) & 0xAu) == 0xAu) ? 0xE690A568u : 0xEAB4D027u;
    REG_WRITE(0x60009D74u, val);                         // Early RF/PHY silicon-rev default
}
```

---

## 3. `src/libcore/app_main.S` (`app_main.o` — 449 B `.text`)

| Symbol | Size | Reconstructed Behavior |
|---|---:|---|
| `user_uart_wait_tx_fifo_empty(uart_no, timeout_us)` | 93 B | Polls `UART_STATUS (+0x1C) & 0x00FF0000` (`TXFIFO_CNT`) using `esp_get_time()` until `0` or elapsed > `timeout_us`. Note: checks FIFO count, **not** shift-register idle! |
| `flash_data_check(const uint8_t *buf)` | 196 B | Copies 128 B little-endian into stack `uint32_t w[32]`, replaces `w[24]` with `((EFUSE2 & 0xF000)<<16) \| (EFUSE1 & 0x0FFFFFFF)` and `w[25]` with `(EFUSE0 & 0xFF000000) \| (EFUSE3 & 0x00FFFFFF)`, returns `0` iff `w[26] == ~sum(w[0..25])`, else `1`. Binds RF cal flash sector to chip EFUSE! |
| `rtc_init(void)` | 25 B | Calls `sleep_reset_analog_rtcreg_8266()`, returns `0`. |
| `mac_init(void)` | 53 B | `esp_read_mac(g_ic + 0x199, 0)` (STA) and `esp_read_mac(g_ic + 0x193, 1)` (SoftAP); returns `0`. |
| `base_gpio_init(void)` | 47 B | Clears bit 8 (`~0x100`) of `PERIPHS_IO_MUX_GPIO0_U (0x60000834)` and `GPIO2_U (0x60000838)`; returns `0`. |
| `wifi_timer_init(void)` | 35 B | Calls `ets_timer_init()` then `pp_noise_test()`; returns `0`. |

---

## 4. `src/libcore/misc.S` (`misc.o` — 274 B `.text`)

| Symbol | Size | Reconstructed Behavior |
|---|---:|---|
| `os_delay_us` / `ets_delay_us(uint16_t us)` | 63 B | **Exact symbol alias!** Masks `us` to **16 bits** (`us & 0xFFFF`, max 65,535 µs!), multiplies by `g_esp_ticks_per_us`, busy-polls `xthal_get_ccount()`. **Overrides ROM `ets_delay_us` (`0x40002668`) at link time!** |
| `esp_get_cpu_frequency(void)` | 11 B | Returns `g_esp_ticks_per_us` (`80` or `160`). |
| `os_install_putc1(fn)` / `os_putc(c)` | 11 / 27 B | Sets / calls global `_putc1` function pointer (`extui c, c, 0, 8`). |
| `gpio_output_set(set, clr, ena, dis)` | 50 B | Atomic stores to `0x60000304` (`W1TS`), `0x60000308` (`W1TC`), `0x60000310` (`ENABLE_W1TS`), `0x60000314` (`ENABLE_W1TC`). |
| `rtc_get_reset_reason(void)` | 89 B | Reads `RTC_RST_REASON (0x60000714) & 0xF`; if `5`, inspects `(RTC_STATE2 (0x60000718) >> 8) & 0x3F` (`1` → returns `6`, `8` → keeps `5`, else `0`). Clears bit 21 of `RTC_SLP_VAL (0x60000708)`. |
| `bit_popcount(uint32_t x)` | 23 B | Simple shift-and-add loop counting set bits (returns `uint8_t`). |

---

## 5. `src/libcore/misc_nvs.S` (`misc_nvs.o` — 316 B `.text`)

Manages the 36-byte `g_misc_nvs` DRAM block and `"misc"` NVS namespace (confirmed via `libcore_dbg.a` strings `"open misc nvs name=%s ok, handle=%p"`, `"g_misc_nvs=%p"`, `"wifi wifi_nvs_open fail ret=%d"`):

- `misc_nvs_load(uint8_t restore_only)`: when `restore_only == 0`, allocates 36 B via `_heap_caps_malloc(36, MALLOC_CAP_8BIT=2, "misc_nvs.c", 46)`, zeroes it, and if `g_wifi_menuconfig[20] != 0`, opens NVS `"misc"` (`NVS_READWRITE=1`) into `*(uint32_t *)(g_misc_nvs + 32)`. Always clears `*(uint32_t *)(g_misc_nvs + 8) = 0`. Returns `0` (`ESP_OK`), `0x101` (`ESP_ERR_NO_MEM`), or the `nvs_open` error code.
- `misc_nvs_deinit()`: closes handle at `+32` (if enabled and non-zero), frees `g_misc_nvs`, clears `g_misc_nvs` and static `g_misc_nvs_init`.
- `misc_nvs_init()`: idempotent wrapper calling `misc_nvs_load(0)` (and `misc_nvs_deinit()` on error).
- `misc_nvs_restore()`: calls `misc_nvs_load(1)`.

---

## 6. `src/libcore/ets_timer.S` (`ets_timer.o` — 1,035 B `.text`, 130 B `.rodata`)

Complete software timer subsystem backed by hardware **FRC2** (`0x60000620..0x60000630`) — **overrides Mask ROM `ets_timer_*` symbols at link time**.

### Hardware Configuration (`ets_timer_init`)
- `FRC2_CTRL (0x60000628) = 0x84` (`ENABLE | PRESCALE_DIV_16`) → `80 MHz / 16 = 5 MHz` (**0.2 µs / tick**, wraps every **858.993 s**).
- `FRC2_LOAD = 0`, `FRC2_ALARM = 0`.
- `DPORT_INT_ENABLE_REG (0x3FF00004) |= 4` (enables FRC2 interrupt routing).
- Attaches `ets_timer_handler_dsr` to **Xtensa IRQ 10** and unmasks `0x400`.

### Reconstructed `ETSTimer` Struct Layout (Verified from Assembly Offsets)
```c
typedef struct _ETSTIMER_ {
    struct _ETSTIMER_ *timer_next;    // +0x00 : (ETSTimer *)-1 when disarmed!
    uint32_t           _pad_04;       // +0x04
    uint32_t           timer_expire;  // +0x08 : target FRC2 count (5 MHz ticks)
    uint32_t           timer_period;  // +0x0C : repeat interval in FRC2 ticks (0 = one-shot)
    void             (*timer_func)(void *arg); // +0x10
    uint32_t           _pad_14;       // +0x14
    void              *timer_arg;     // +0x18
} ETSTimer;
```

### Critical Execution & Timing Details
1. **ISR Deferral to `ppTask`**: `ets_timer_handler_dsr` (IRQ 10 ISR) does **not** run timer callbacks in interrupt context — it calls `pp_post_from_isr(16, 0)` (`libpp/pp.S`). Inside `ppTask`, event `16` invokes `ets_timer_proc()`. **Implication**: Every `ets_timer` callback runs inside `ppTask` and is subject to `ppTask` queue latency!
2. **Guard-Band Margin (`ets_timer_intr_set`)**:
   - If `expire <= FRC2_COUNT`, programs `FRC2_ALARM = FRC2_COUNT + 0x500` (**+256 µs** floor).
   - If `0 < expire - FRC2_COUNT <= 0x500` (256 µs), adds `0x540` (**+268.8 µs**)!
   - In `ets_rtc_timer_arm()`, if the target already passed, clamps to `FRC2_COUNT + 100` (**+20 µs**).
   - **Implication for short microsecond timers**: Short `ets_timer_arm_us` intervals (< 256 µs) can experience a **~256–269 µs** hardware guard-band stretch!
3. **Max Duration Limits (`ets_timer_arm_ms_us`)**:
   - Millisecond mode (`is_ms = 1`): max `0x000689D0` ms (**428,496 ms** ≈ 7.14 min); prints `"err1,exceed max time value,max val is %08X"` if exceeded.
   - Microsecond mode (`is_ms = 0`): max `0x198A5759` µs (**428,496,729 µs**); prints `"err2,exceed max time value,..."`.
4. **Hard Assert Hangs**: Passing `NULL` or creating a self-loop in `timer_insert()`, or calling `ets_timer_done()` on an armed timer (`timer_next != -1`), prints `"tim %u\n"` (line 162, 198, or 307) and enters an **infinite loop** (`j .`) until WDT reset.
5. **IRQ Lockout**: `ets_timer_setfn`, `ets_timer_disarm`, and `ets_timer_arm_ms_us` all mask interrupts via `rsil aX, 3` (masks all maskable LX106 IRQs, including UART0).

---

## 7. `src/libcore/user_interface.S` (`user_interface.o` — 208 B `.iram1`, 1,516 B `.text`, 82 B `.rodata`)

### ADC & VDD33 Scaling
- `system_adc_read()`: calls `test_tout(0)`; if `!= 0xFFFF`, returns `min((raw * 12) / 11, 1024)`.
- `system_adc_read_fast(buf, len, clk_div)`: calls `phy_adc_read_fast()`, then scales each non-`0xFFFF` element by `min((v * 12) / 11, 1024)`.
- `system_get_vdd33()`: calls `phy_get_vdd33()`; if `!= 0xFFFF`, returns `(raw * 12) / 11` (unclamped, 1/1024 V units).

### Refcounted CPU Frequency Switching (`esp_set_cpu_freq`)
```c
static uint16_t s_cpu_speed_up_nest = 0; // .bss.s_cpu_speed_up_nest

void esp_set_cpu_freq(esp_cpu_freq_t freq) {
    uint32_t ps = xt_rsil(3);
    if (freq == 1 /* 80 MHz */) {
        if (s_cpu_speed_up_nest == 0) {
            ets_printf("CLK:switch SoC Frequency to 80MHz fail");
        } else if (--s_cpu_speed_up_nest == 0) {
            REG_WRITE(0x3FF00014u, REG_READ(0x3FF00014u) & ~1u); // DPORT_CTL_REG bit 0 = 0
            os_update_cpu_frequency(80);
        }
    } else if (freq == 2 /* 160 MHz */) {
        if (s_cpu_speed_up_nest == 0) {
            REG_WRITE(0x3FF00014u, REG_READ(0x3FF00014u) | 1u);  // DPORT_CTL_REG bit 0 = 1
            os_update_cpu_frequency(160);
        }
        s_cpu_speed_up_nest++;
    }
    xt_wsr_ps(ps);
}
```
> **UART0 Baud Invariance**: Only CPU core clock doubles (`80 → 160 MHz`); APB remains fixed at `80 MHz`, so UART0 baud divisors (`1.79` / `3.58 Mbaud`) do **not** glitch when switching CPU frequency. Note also that calling `esp_set_cpu_freq(80M)` without a prior `160M` call logs `"CLK:switch SoC Frequency to 80MHz fail"`!

### 1 µs Hardware Clock (`esp_get_time`)
```c
uint32_t esp_get_time(void) {
    return REG_READ(0x3FF20C00u) + WdevTimOffSet;  // WDEV_NOW_REG (1 us MAC TSF counter)
}
```

### Software Reboot (`esp_restart` + IRAM `__esp_soc_restart`)
1. Stops Wi-Fi STA (if `(g_wifi_nvs->mode & ~2) == 1`) and SoftAP (if `mode == 2 || mode == 3`), then delays **70 ms** via FreeRTOS ticks (`__wifi_task_delay`).
2. Sets `IO_MUX+0x04 |= 0x80`, enables RF (`pm_goto_rf_on()`), disables clockgate watchdog (`clockgate_watchdog(0)`), writes `0xFFFF00FF` to `DPORT+0x18`.
3. Drains UART0 & UART1 TX FIFOs (`user_uart_wait_tx_fifo_empty(0/1, 500000)` — up to 500 ms each!).
4. Calls `vPortETSIntrLock()`, clears bit 2 of `DPORT_CLOCK_GATE_REG (0x3FF00028)`, sets reset hint `3` (`SW_RESET`), writes `0xFE000000` to `RTC_CTRL+0x10`, calls `sleep_reset_analog_rtcreg_8266()`.
5. Resets BBPLL via `rom_i2c_writeReg(103, 4, 1, 8)` & `rom_i2c_writeReg(103, 4, 2, 129)` + `bbpll_cal(1)`, zeroes `CCOUNT`.
6. Calls IRAM-resident `__esp_soc_restart(0x40000080)`: pulses `DPORT+0x18` bits `0x7700` and `SAR_ADC_CTL (0x60000D48)` bit 1, disables SPI flash cache (`Cache_Read_Disable()`), clears `DPORT_CACHE_BASE_REG (0x3FF00024)` bits[4:3], and jumps to Mask ROM `0x40000080` (`rom_software_reboot`).

### Deep Sleep (`esp_deep_sleep`, `system_deep_sleep_instant`, IRAM `__esp_soc_deep_sleep`)
- `esp_deep_sleep(uint64_t us)`: calibrates RTC (`pm_rtc_clock_cali_proc()`), converts `us` via `pm_get_sleep_cycles_64()`, rejects `cycles > 0x7FFFFFFF` (`"deep sleep time too long\n"`), clamps non-zero `us` to at least 1 cycle, calls `esp_wifi_stop()`, delays **100 ms**, then calls `system_deep_sleep_instant(cycles)`.
- `system_deep_sleep_instant(cycles)`: sets `WDEV+0xDE0 = 0x3333`, `os_delay_us(20)`, drains UART0/1 TX FIFOs (500 ms), runs a 136-RTC-tick prep pulse + `os_delay_us(200)`, disables DPORT edge/level ints and masks IRQ 8 (`0x100`), programs `pm_set_sleep_cycles(cycles)`, locks ETS interrupts, sets reset hint `8` (`DEEPSLEEP`), and enters IRAM `__esp_soc_deep_sleep()`.
- `__esp_soc_deep_sleep()` (`.iram1.6`): calls `Cache_Read_Disable()`, sends `SPI0_CMD (0x60000200) = 0x00200000` (flash deep power-down) and polls until idle, then writes `0x00100000` to `RTC_SLP_VAL (0x60000708)`.

### Flash Size Map (`system_get_flash_size_map`)
Reads 8 bytes from SPI flash offset `0` and returns `byte[3] >> 4` (bits[31:28] of first word).
