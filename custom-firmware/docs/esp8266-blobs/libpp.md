# `libpp.a` — Wi-Fi Packet Processing, LMAC, Power Manager & WDEV MAC

- **Archive path**: `esp-idf/components/esp8266/lib/libpp.a` (debug companion: `libpp_dbg.a`, +74 unique strings)
- **Linked objects**: **8** (`esf_buf.o`, `if_hwctrl.o`, `lmac.o`, `pm.o`, `pp.o`, `rate_control.o`, `trc.o`, `wdev.o`)
- **Total linked size**: `0 B` `.iram`, `43,041 B` `.text`, `2,974 B` `.rodata`, `387 B` `.data`, `3,073 B` `.bss`
- **Functions**: **200**
- **ASFLAGS**: `--text-section-literals --longcalls`

`libpp.a` is the real-time heart of the ESP8266 Wi-Fi driver: it owns `ppTask`, the hardware MAC (`0x3FF20000` WDEV registers), TX/RX DMA descriptor pools (`esf_buf`), EDCA/AC queues (`lmac`), rate control (`trc` + `rate_control`), and modem/light sleep state machine (`pm`).

---

## Object Inventory & Hotspots

| Object | `.text` (B) | `.rodata` | `.data`/`.bss` | Funcs | `vPortETSIntrLock` | `vPortEnterCritical` | `delay_us` | Distinct MMIOs | Primary Role |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| `src/libpp/esf_buf.S` | 1,510 | 57 | 0 / 645 | 6 | 6 | 0 | 0 | 0 | Permanent TX/RX descriptor & packet buffer pools (`esf_buf_setup`, `alloc`, `recycle`) |
| `src/libpp/if_hwctrl.S` | 1,131 | 0 | 0 / 0 | 19 | 2 | 0 | 0 | 1 | Interface/opmode/key-alg/STA hardware control (`ic_*`) |
| `src/libpp/lmac.S` | 5,947 | 500 | 0 / 310 | 24 | 5 | 0 | **2** | 15 | Lower MAC AC/EDCA queues, TX timeout, `lmac_check_ac` stall recovery |
| `src/libpp/pm.S` | 7,943 | 684 | 8 / 587 | 43 | 0 | 0 | 0 | 3 | Power-save state machine (`esp_wifi_set_pm_config`, `pm_rtc_clock_cali_proc`, `pm_get_sleep_cycles_64`, `esp_wifi_ps_lock/unlock`) |
| `src/libpp/pp.S` | 8,016 | 77 | 7 / 574 | 26 | **22** | **12** | 0 | 2 | **`ppTask`** event loop, `pp_post` / `pp_post_from_isr`, `ppTxPkt`, `ppProcessTxQ`, `pp_noise_test` |
| `src/libpp/rate_control.S` | 887 | 64 | 0 / 256 | 6 | 0 | 0 | 0 | 0 | ACK/RTS/CTS/BlockAck airtime & basic-rate lookup tables (`RC_*`) |
| `src/libpp/trc.S` | 3,991 | 79 | 348 / 655 | 24 | 0 | 0 | 0 | 1 | Dynamic TX rate control (`rcUpdateTxDone`, `rcUpdateRxDone`, `rcGetRate`, `rcReachRetryLimit`) |
| `src/libpp/wdev.S` | 13,616 | 1,513 | 24 / 46 | 52 | 7 | 0 | **1** | **124** | Raw Wi-Fi MAC MMIO (`0x3FF20xxx`), MAC timers (`wDev_MacTim*Arm`), `wdev_hw_mac_reset`, sniffer (`wdev_go_sniffer`) |

---

## Verified Key Findings

### 1. `ppTask` & `ets_timer` Linkage (`pp.S`)
- `pp_post_from_isr(uint32_t sig, uint32_t par)` packs `{sig, par}` onto the stack and calls `__wifi_queue_send_from_isr`, yielding if a higher-priority task woke up.
- `libcore :: ets_timer_handler_dsr` (FRC2 IRQ 10 ISR) calls `pp_post_from_isr(16, 0)`.
- Inside `ppTask`, `__wifi_queue_recv()` pulls events and dispatches:
  - TX processing: `ppProcessTxQ`, `tx_pwctrl_background`, `esf_buf_recycle`, `pm_reset_keepalive_time`, `ppCheckTxIdle`, `lmacProcessTxTimeout`
  - RX processing: `ppProcessRxPktHdr`, `sta_input`, `hostap_input`, `ieee80211_recv_action`, `ppRecycleRxPkt`
  - **Event 16**: `ets_timer_proc()` — meaning every `ets_timer` callback executes serially on `ppTask`!
- `ppTask` contains **9** `vPortETSIntrLock` blocks and nests `vPortEnterCritical()` twice inside them (`pp.S` L2452–2472 and L2613–2632).

### 2. Permanent Heap Pools in `esf_buf.S`
- `esf_buf_setup()` allocates 3 permanent `MALLOC_CAP_8BIT` DRAM pools guarded by non-NULL static pointers (and **never freed** by `esp_wifi_deinit_internal()`):
  1. `(tx_buf_num + 8) * 28 B` (`g_wifi_menuconfig[17]`, hardware TX descriptors, `tdesc m f`; asserts `end <= 0x40000000` so Wi-Fi DMA always targets DRAM)
  2. `(rx_buf_num + 1) * 8 B` (`g_wifi_menuconfig[3]`, hardware RX descriptor links, `rdesc m f`)
  3. `(tx_buf_num + rx_buf_num + 9) * 68 B` (`esf_buf` headers, `eb s m f`), recycled into Pool `1` (`tx_buf_num` data TX frames), Pool `5` (`8` static `76 B` BSS mgmt/ctrl TX buffers with `64 B` payload), and Pool `7` (`rx_buf_num + 1` RX DMA frames — the pool monitored by UzeNet's `un_beacon_trace.inc`)
- `esf_rx_buf_alloc` (pool type `7`), `esf_buf_alloc` (types `1`, `4`, `5`), and `esf_buf_recycle` pop/push singly-linked free lists under `vPortETSIntrLock()`. Type `4` dynamically allocates via `_heap_caps_malloc`; any unsupported type deliberately dereferences `NULL` and executes `break 1, 15`.

### 3. Major Interrupt-Lockout & Busy-Wait Hazards (`lmac.S`, `wdev.S`)
- **`lmac.S :: lmac_check_ac`** (L1979–2105): When the TX AC queue appears stuck (`"E:AC %d, %d, %d\n"` + `"CONF:%x, PLCP:%x, rf:%x, rx:%x,%x, tx:%x\n"`), it enters `vPortETSIntrLock()` and—**while interrupts remain masked**—calls `phy_open_rf()` (if `RTC_CTRL+0x10 != 0xFE000000`), `pm_wakeup_init(8, 0)`, AND **`ets_delay_us(34)`**!
- **`lmac.S :: lmacProcessTxTimeout`**: Calls `ets_delay_us(34)` right after `vPortETSIntrUnlock()`.
- **`wdev.S :: wdev_go_sniffer`** (L4262): Calls **`ets_delay_us(15000)`** (`0x3A98` = **15 ms busy-wait**!).

### 4. Debug Strings from `libpp_dbg.a`
Notable extra diagnostics present in `libpp_dbg.a` (helpful when tracing `pm.S` and `pp.S`):
- `"PM %s -> %s, line: %d"`, `"Set open rf timer:%u"`, `"RF_OFF"`, `"Bcn no TIM"`, `"ALL CNT: "`, `"air: %u, recv: %u"`, `"[%d - %d], ear: %u, to: %u"`.

### 5. Real-Silicon NMI & Lockout Verdict (160 MHz ESP-12F)
Direct `6.25 ns` CCOUNT profiling across boot, idle, `AT+CWLAP`, Wi-Fi TCP flood, and `921,600`-baud full-duplex streaming (`HIGH_BAUD_AUDIT.md` Sections 5–6) proved:
- **`wDev_ProcessFiq` (Wi-Fi NMI Level 3, IRAM) is NOT the high-baud bottleneck**: `avg 8.0–9.0 µs`, **`max 10.3–17.9 µs`** across thousands of live NMIs (**0 spikes `>= 50 µs`**, leaving ~15× headroom below `3.58 Mbaud`'s `268 µs` cliff once `rxfifo_full_thresh` is lowered to `32`).
- **`ppTxPkt+0x1b1` (`vPortETSIntrLock`)**: `avg 1.1–3.0 µs`, **`max 9.2–16.0 µs`**.
- **`wDev_recycle_hw_rx_buf`**: `max 5–24 µs`; **`lmac_check_ac`** (nominal): `max 13–24 µs`; **outermost `vTaskSuspendAll` → `xTaskResumeAll` scheduler freeze**: `max 460 µs` (boot, `pm_goto_rf_on+0xb`), `max 298–339 µs` (idle/`AT+CWLAP`, `ieee80211_output_pbuf+0x5c`), `max 296–489 µs` (`921,600` streaming) — proving `pp_noise_test` 100 ms freezes accumulate `<= 175 B` (`< 9%` of a `2 KB` IRAM-fed RX ring) even at `3.58 Mbaud`.
- **Nesting-safe lock narrowing (`lmac_check_ac` & `wdev_hw_mac_reset`)**: Both `"E:RX"` / `"E:AC"` recovery locks in `lmac_check_ac` and the 126-line MAC reset lock in `wdev_hw_mac_reset` can use `lab_phy_nmi_lock_keep_uart0` / `lab_phy_nmi_unlock_keep_uart0` to keep UART0 IRQ 5 unmasked even across TX/RX MAC hang recovery.
