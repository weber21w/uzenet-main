# `libpp.a` — Wi-Fi Packet Processing, LMAC, Power Manager & WDEV MAC

- **Archive path**: `esp-idf/components/esp8266/lib/libpp.a` (debug companion: `libpp_dbg.a`, +74 unique strings)
- **Linked objects**: **8** (`esf_buf.o`, `if_hwctrl.o`, `lmac.o`, `pm.o`, `pp.o`, `rate_control.o`, `trc.o`, `wdev.o`)
- **Total linked size**: `0 B` `.iram`, `43,041 B` `.text`, `2,974 B` `.rodata`, `387 B` `.data`, `3,073 B` `.bss`
- **Functions**: **200** exported + **26** static = **226**, all read instruction by instruction
- **ASFLAGS**: `--text-section-literals --longcalls`

**Looking up one function?** See [libpp_functions.md](libpp_functions.md): all 226, with callers and known bugs.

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
  - RX processing (event 5): `sta_input`, `hostap_input`, `ieee80211_recv_action`, `ppRecycleRxPkt`
  - Sniffer packets (event 9): `ppProcessRxPktHdr`, which calls the promiscuous callback and frees the packet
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

---

## How `libpp` Behaves

Everything below was read from the release library. Registers are in [WDEV_REGISTERS.md](WDEV_REGISTERS.md). Items marked *(derived)* follow from the code but have not been measured on a console.

### 6. What matters for games

| Finding | Effect | Can we change it? |
|---|---|---|
| With `CONFIG_ESP8266_WIFI_QOS_ENABLED` off (all our profiles), every data frame uses **queue 0**, the highest-priority one | Shortest wait for the air; also the only queue the hang detector watches | Keep QoS off. Turning it on moves normal traffic to queue 2 on access points that support it |
| A frame that gets no ACK is retried up to **32 times** or for **1.04 s**, and nothing behind it in that queue moves | A bad moment on the air becomes one long stall, not one lost packet | Yes: `lmacSetRetryLimit(5..20)`. Nothing calls it today. `esp_wifi_internal_set_tx_param()` also works, but sets the RTS limit wrongly ([details](libpp_functions.md#bugs-and-surprises)) |
| From the 8th try (the 5th on slower steps), retries go out at 5.5 Mbps or slower | Retries of long frames use much more air time | Shorter packets, or the retry limit |
| Data frames are dropped when fewer than **5** receive buffers in a row are free | Limits us to 3 full-size packets in hand with 14 buffers *(derived)* | `CONFIG_ESP8266_WIFI_RX_BUFFER_NUM`, or read the socket sooner |
| Background transmit-power calibration runs after **5 retries**, not after N frames | It runs more on a bad link, exactly when timing is already poor | `chip6_phy_init_ctrl[67]` bit 0 or 1, see [HIGH_BAUD_AUDIT.md](HIGH_BAUD_AUDIT.md) |
| Power save is a full sleep/wake handshake with the access point | First packet after sleep waits for the radio plus a round trip | Already avoided: we use `WIFI_PS_NONE` |

### 7. Transmit path

1. `ppTxPkt` (caller's task) picks the rate set, computes air time, stamps the frame with the time, links it into its queue and posts event 0-3.
2. `ppTask` calls `ppProcessTxQ`, which hands one frame to `lmacTxFrame` if that queue is idle.
3. `lmacTxFrame` writes the registers and picks a random backoff: `random & (2^cw - 1)`, times 3.87. Soft-AP broadcast data always uses 125.
4. The Wi-Fi NMI reports the outcome. On success it starts the next frame **from inside the interrupt**, so a busy queue does not wait for `ppTask`.
5. Event 4 runs the "sent" callbacks and returns the buffer.

If event 0-3 or 4 is already pending, `pp_post` drops the new one: handlers always drain or re-check their queue. Events 0-3 go straight to the 75-entry task queue. Events 4-12 pass through a 32-entry ring and a software interrupt first; if the ring is full, the event is lost. Timer event 16 is posted directly from its interrupt.

| Queue | Priority values (TID) | `aifs` | Backoff exponent, min to max | Burst limit |
|---:|---|---:|---|---:|
| 0 | 6, 7; all data without QoS; management frames | 2 | 2 to 3 | 1,504 µs |
| 1 | 4, 5 | 2 | 3 to 4 | 3,008 µs |
| 2 | 0, 3 | 3 | 4 to 10 | none |
| 3 | 1, 2 | 7 | 4 to 10 | none |

These are the start-up values; an access point can replace them. `aifs` is passed to `wDev_EnableTransmit`, which ignores it.

**Retries.** Two counters, both limited to 32: frames sent with RTS and frames sent without. The backoff exponent grows by one per failure up to the queue's maximum, so queue 0 never waits long. After 3 failed tries of a normal data frame, the driver turns on RTS/CTS for the rest and keeps the exponent within one of its minimum. Probe responses give up after 5. `lmacAdjustTimestamp` guarantees a frame at least 512 x 1,024 µs of life once it leaves the queue, however long it waited there.

**Quirk:** the counter that picks the retry rate is only 4 bits. Tries 17 to 32 start again from the fastest rate in the set.

**Hang detection** (`lmac_check_ac`, about every 2.1 s, scheduler suspended):
- Transmit: only queue 0. If the same frame, state and counters are seen twice, it wakes the radio and aborts the frame.
- Receive: if `WDEVRX_END_CNT` has not moved, it saves 361 MAC registers, resets the MAC and restores them. A silent channel looks the same as a hang *(derived)*.

Other queues rely on the hardware timeout (event 12).

### 8. Rate control (`trc.o`)

Each peer has a 72-byte record; there are 9. A "step" is one row below: which rate each try uses (Mbps, or 11n MCS), and the share of tries that must succeed to stay there.

| Step | 802.11n: tries 1-2, 3-4, 5-7, 8+ | Needs | 802.11g: tries 1-2, 3-4, 5-7, 8+ | Needs | 802.11b | Needs |
|---:|---|---:|---|---:|---|---:|
| 0 | MCS7 short GI, MCS6, 6, 5.5 | 89% | 54, 48, 6, 5.5 | 89% | 11, 5.5, 5.5, 5.5 | 50% |
| 1 | MCS7, MCS5, 6, 5.5 | 89% | 48, 36, 6, 5.5 | 79% | 5.5, 5.5, 5.5, 5.5 | 45% |
| 2 | MCS6, MCS4, 6, 5.5 | 89% | 36, 24, 6, 5.5 | 72% | 2, 1, 1, 1 | 45% |
| 3 | MCS5, MCS3, 6, 5.5 | 75% | 24, 18, 6, 5.5 | 69% | 1, 1, 1, 1 | n/a |
| 4 | MCS4, MCS2, 6, 5.5 | 66% | 18, 12, 6, 5.5 | 64% | | |
| 5 | MCS3, MCS2, 6, 5.5 | 59% | 12, 6, 5.5, 5.5 | 59% | | |
| 6 | MCS2, MCS1, 6, 5.5 | 50% | 9, 6, 5.5, 5.5 | 44% | | |
| 7 | MCS1, 6, 5.5, 5.5 | 46% | 6, 5.5, 5.5, 5.5 | 50% | | |
| 8 | MCS0, 6, 5.5, 5.5 | 39% | 5.5, 5.5, 5.5, 5.5 | 45% | | |
| 9 | 5.5, 5.5, 5.5, 5.5 | 45% | 2, 1, 1, 1 | 45% | | |
| 10 | 2, 1, 1, 1 | 45% | 1, 1, 1, 1 | n/a | | |
| 11 | 1, 1, 1, 1 | n/a | | | | |

- **Start:** `CONFIG_WIFI_TX_RATE_SEQUENCE_FROM_HIGH` is on in our profiles, so an 802.11n link starts at step 2 (MCS6) and an 802.11g link at step 0 (54 Mbps). With it off, both would start at 1 Mbps.
- **Review:** after 100 frames or 100 ms, whichever is first. Success is averaged half-and-half with the previous value. A strong signal lowers the bar.
- **Up:** one step, at most every 500 ms.
- **Quirk:** when a faster step fails, the driver doubles that wait (up to 8 s), but stepping back down resets it to 500 ms straight away. So a link at its limit tries the failing rate again about twice a second, at the cost of extra retries.
- **Down:** one step, at most every 100 ms. Outside a trial, only every 4th review can step down.
- **Bad streak:** 11 frames that each needed 6 or more retries, with no good frame (under 3) between them, drop a step at once.
- **Floor:** above about -71 dBm, never below MCS0 (11n) or 6 Mbps (11g). Weaker links may fall to 1 Mbps.
- **Fixed rates:** broadcast frames use 1 Mbps. Management frames use 6 Mbps on 11g/n links and 1 Mbps on 11b.
- **Pinning:** `wifi_set_user_rate_limit(mode, interface, fastest, slowest)` limits the steps used. Nothing calls it today.

`trc_NeedRTS` and `rcUpdateDataRxDone` are never used.

### 9. Receive path

1. The hardware fills a ring of 524-byte buffers (`CONFIG_ESP8266_WIFI_RX_BUFFER_NUM`). A full-size packet takes three.
2. The NMI walks finished frames, stamps each with time and channel, and queues it with event 5.
3. It drops the frame if there is no free packet header (`CONFIG_ESP8266_WIFI_RX_PKT_NUM` + 1 of them), or if fewer than 5 consecutive buffers are free. In that second case, frames needed to stay connected and WPA key frames still get through.
4. `ppTask` reassembles fragments (one at a time, 512 x 1,024 µs limit) and passes data to lwIP.

**Zero-copy or copy:** `ieee80211_deliver_data` (in `libnet80211`) compares the free run with `CONFIG_ESP8266_WIFI_LEFT_CONTINUOUS_RX_BUFFER_NUM`:
- **More free than that:** lwIP gets the Wi-Fi buffer itself and holds it until the data is read.
- **Otherwise:** it copies into the heap and frees the Wi-Fi buffer at once. If the heap has less than 6 KiB free, the packet is dropped.

So our setting of `0` means almost always zero-copy: no heap use per packet, but unread data occupies the receive ring. With 14 buffers, three unread full-size packets leave too few for a fourth *(derived)*. That is 4,320 bytes, which is the TCP window we had already settled on by experiment.

### 10. Power save (`pm.o`)

Not used in matches (`WIFI_PS_NONE`), but it explains what the setting avoids.

| State | Meaning |
|---:|---|
| 0 | Radio on, no power save |
| 1 | Radio off |
| 2 | Connected, awake |
| 3 | Told the access point "going to sleep", waiting for its ACK |
| 4 | Radio on, waiting for a beacon |
| 5 | Told the access point "awake", waiting for its ACK |
| 6 | Asleep between beacons |
| 7 | Scanning |

- **To sleep:** by default 40 ms after sending or after broadcast, 80 ms after receiving (2, 2 and 4 checks of 20 ms). It only sleeps if the next beacon is 5 ms to 1.2 s away.
- **To send while asleep:** `pm_allow_tx` refuses, the frame goes to the wait queue, the radio starts, and the frame leaves after the access point acknowledges "awake".
- **Wake-up time** is learned: from 100 beacon arrivals it takes the window that covers about 5% to 95%.
- **With power save off** the driver still sends an empty frame if nothing was sent for 10 s, so the access point does not forget us.
- `esp_wifi_ps_lock()` keeps the radio awake without changing the mode. The SDK's `tcpip_adapter` holds it while DHCP is running.

### 11. Assertions

A failed check prints a file name and line number, then loops forever. Inside the NMI nothing else can run, so the console sees a frozen ESP8266 until the watchdog resets it.
