# `librtc.a` — RTC Clock & Light-Sleep Glue (Complete Documentation)

- **Archive path**: `esp-idf/components/esp8266/lib/librtc.a`
- **Linked objects**: **1** (`rtc_opensource.o`)
- **Total linked size**: `429 B` `.text`, `0 B` `.rodata`/`.data`/`.bss`
- **Functions**: **6** (all fully documented inline in `src/librtc/rtc_opensource.S`)
- **ASFLAGS**: `--text-section-literals --longcalls`

`rtc_opensource.o` is a thin hardware-control bridge between `libcore`, `libphy` (`phy_sleep.o`, `rtc_clock.o`, `phy_chip_v6.o`), and `libpp` (`pm.o`, `lmac.o`).

---

## Hardware Registers Touched

| Address | Name | Access in `rtc_opensource.S` | Purpose |
|---|---|---|---|
| `0x60000D40` | `ANA_I2C_BBPLL_CTL` | RMW `(v & ~0xC) \| 0x8` | Configures BBPLL analog control bits[3:2] = `0b10` prior to `change_bbpll160_sleep()`. |
| `0x3FF20C14` | `WDEV_INT_STATUS_REG` | Write `0x80000FFF` | Clears pending WDEV/Wi-Fi MAC wakeup interrupt status flags. |
| `0x3FF20C74` | `WDEV_MAC+0xC74` | RMW `v & 0xFF3FFFFF` | Clears bits[23:22] during MAC wakeup restoration. |
| `0x60000718` | `RTC_STATE2 / SCRATCH0` | RMW `(v & ~0x3F) \| wake_mask` | Programs light-sleep wakeup trigger mask bits[5:0]. |
| `0x600007A8` | `RTC_CTRL+0xA8` | RMW `(v & ~1) \| opt` | Programs light-sleep option bit 0. |

---

## Function-by-Function Reference (`rtc_opensource.S`)

### 1. `rtc_init_clk(const uint8_t *phy_init_data)` (`.text2.266`, 101 B)
Boot-time PHY/RTC clock bringup:
```c
void rtc_init_clk(const uint8_t *phy_init_data) {
    phy_get_romfunc_addr();                     // no-op ret.n on chip v6
    register_chipv6_phy_init_param(phy_init_data);
    sleep_reset_analog_rtcreg_8266();
    // chip6_phy_init_ctrl[0]: crystal frequency index (0 = 40 MHz, 1 = 26 MHz, 2 = 24 MHz)
    // chip6_phy_init_ctrl[76] bit 0: BBPLL clock-tuning flag
    if (chip6_phy_init_ctrl[0] != 0 || (chip6_phy_init_ctrl[76] & 1)) {
        REG_WRITE(0x60000D40, (REG_READ(0x60000D40) & ~0x0Cu) | 0x08u);
        change_bbpll160_sleep();
    }
}
```
> **Hardware probe note**: Almost all ESP-01 / ESP-12 modules use a **26 MHz crystal** (`chip6_phy_init_ctrl[0] == 1`), so `rtc_init_clk()` always executes `change_bbpll160_sleep()` at boot (which runs a 3-RTC-cycle micro-sleep + `ets_delay_us(5)` to retune the 160 MHz BBPLL).

### 2. `rtc_lightsleep_init(void)` (`.text2.267`, 34 B)
```c
void rtc_lightsleep_init(void) {
    pm_set_sleep_mode(2);          // 2 = LIGHT_SLEEP
    pm_rtc_clock_cali_proc();      // measure internal RC slow clock against XTAL
}
```

### 3. `rtc_set_sleep_time(uint32_t rtc_cycles)` (`.text2.268`, 23 B)
```c
void rtc_set_sleep_time(uint32_t rtc_cycles) {
    pm_set_sleep_cycles(rtc_cycles);
}
```

### 4. `rtc_wakeup_init(void)` (`.text2.269`, 137 B)
Restores BBPLL (if sleep actually occurred and wasn't rejected by SW/HW), clears WDEV interrupt flags, and brings BTCO/MAC back online:
```c
void rtc_wakeup_init(void) {
    if (sleep_wake_bbpll && !software_slp_reject && !hardware_reject) {
        change_bbpll160();
        sleep_wake_bbpll = 0;
    }
    REG_WRITE(0x3FF20C14, 0x80000FFFu);
    REG_WRITE(0x3FF20C74, REG_READ(0x3FF20C74) & 0xFF3FFFFFu);
    pm_set_wakeup_btco();
    pm_set_wakeup_mac();
}
```

### 5. `phy_open_rf(void)` (`.text2.270`, 27 B)
```c
void phy_open_rf(void) {
    pm_wakeup_init(8, 0);
}
```
> **UzeNet timing relevance**: `libpp :: lmac_check_ac()` calls `phy_open_rf()` **inside `vPortETSIntrLock()`** when recovering from a Wi-Fi TX AC stall (`E:AC`), and `pm_wakeup_init()` itself invokes `ets_delay_us()`. This is a prime oscilloscope trigger target when hunting rare UART0 RX FIFO drops!

### 6. `rtc_light_sleep_start(uint32_t wake_mask, uint32_t opt)` (`.text.rtc_light_sleep_start`, 107 B)
```c
int rtc_light_sleep_start(uint32_t wake_mask, uint32_t opt) {
    REG_WRITE(0x60000718, (REG_READ(0x60000718) & ~0x3Fu) | wake_mask);
    REG_WRITE(0x600007A8, (REG_READ(0x600007A8) & ~0x01u) | opt);
    int ret = pm_goto_sleep(2);
    // g_phyFuns[152 / 4] == rom_i2c_writeReg
    g_phyFuns->i2c_writeReg(98, 1, 3, 1);
    return ret;
}
```
