# `libhal.a` — Xtensa LX106 Core HAL (Complete Documentation)

- **Archive path**: `esp-idf/components/esp8266/lib/libhal.a`
- **Linked objects**: **2** (`clock.o`, `int_asm--set_intset.o`)
- **Total linked size**: `37 B` `.text`, `0 B` `.rodata`/`.data`/`.bss`
- **Functions**: **4** (all fully documented inline in `src/libhal/`)
- **ASFLAGS**: `--longcalls` (no literal pools)

> Note: `libhal.a` contains many generic Xtensa HAL objects (`interrupts--vpri.o`, etc.), but only these **2 objects** are pulled in by the linker for `esp-at.elf` (and `0` for `bootloader.elf`).

---

## 1. `src/libhal/clock.S` (`clock.o` — 32 B `.text`)

Provides access to the Xtensa LX106 internal 32-bit cycle counter (`CCOUNT`, SR 234) and the single internal comparator (`CCOMPARE0`, SR 240, wired to Xtensa IRQ 6 for the FreeRTOS tick timer).

Because ESP8266's LX106 core is configured with `XCHAL_NUM_TIMERS == 1`, any `timer_id != 0` is silently ignored on write and returns `0` on read.

### Reconstructed C / Inline-Asm Equivalents

```c
uint32_t xthal_get_ccount(void) {
    uint32_t ccount;
    __asm__ volatile ("rsr.ccount %0" : "=a"(ccount));
    return ccount;
}

void xthal_set_ccompare(int timer_id, uint32_t val) {
    if (timer_id == 0) {
        __asm__ volatile ("wsr.ccompare0 %0; isync" :: "a"(val));
    }
}

uint32_t xthal_get_ccompare(int timer_id) {
    if (timer_id != 0) {
        return 0;
    }
    uint32_t val;
    __asm__ volatile ("rsr.ccompare0 %0" : "=a"(val));
    return val;
}
```

### Hardware Timing Notes
- At **80 MHz**, `CCOUNT` advances every **12.5 ns** and wraps every **53.687 s**.
- At **160 MHz**, `CCOUNT` advances every **6.25 ns** and wraps every **26.843 s**.
- `libcore :: os_delay_us` / `ets_delay_us` calls `xthal_get_ccount()` in a tight loop (`while ((uint32_t)(ccount - start) < us * g_esp_ticks_per_us)`).
- Writing `CCOMPARE0` automatically clears pending Timer 0 interrupt; the trailing `isync` guarantees the interrupt state updates before returning.

---

## 2. `src/libhal/int_asm--set_intset.S` (`int_asm--set_intset.o` — 5 B `.text`)

Triggers Xtensa software interrupts by writing `INTSET` (SR 226).

### Reconstructed C / Inline-Asm Equivalent

```c
void xthal_set_intset(uint32_t mask) {
    __asm__ volatile ("wsr.intset %0" :: "a"(mask));
}
```

### Hardware Notes
- Used by FreeRTOS (`portYIELD()` / software interrupt trigger on IRQ 7 = `1 << 7`).
- Notice there is **no `esync`/`isync`** before `ret.n` — the caller relies on pipeline completion or subsequent synchronization.
- Easy first clean-room C replacement candidate in `lab/libhal/` once you begin graduating blobs to C.
