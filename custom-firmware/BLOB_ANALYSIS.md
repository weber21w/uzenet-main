# ESP8266 Binary Blob Analysis (Pinned SDK v3.4 / ESP-AT v2.3.0.0)

Disassembly and symbol-level audit of the pinned ESP8266 closed-source archives
(`esp-at` commit `795c42d8`, `ESP8266_RTOS_SDK` commit `c965e03d`, verified in
`upstream.lock.json` and `tools/apply_overlay.py`).

## 1. Archive Footprint Summary

| Archive | `.iram` | `.text` | `.rodata` | `.data` | `.bss` | Top DRAM Objects |
|---|---:|---:|---:|---:|---:|---|
| `libpp.a` | 0 | 43,041 | 2,974 | 387 | 3,073 | `trc.o` (1003 B), `esf_buf.o` (645 B), `pm.o` (595 B), `pp.o` (581 B) |
| `libnet80211.a` | 46 | 73,223 | 4,826 | 70 | 1,374 | `ieee80211_nvs.o` (1041 B), `wl_chm.o` (96 B) |
| `libphy.a` | 0 | 54,415 | 2,296 | 47 | 57 | `phy_chip_v6.o` (68 B), `phy_chip_v6_cal.o` (12 B) |
| `libcore.a` | 208 | 3,728 | 228 | 0 | 12 | `user_interface.o` (208 B IRAM) |
| `libhal.a` | 0 | 4,217 | 742 | 372 | 0 | `interrupts--vpri.o` (372 B) |
| `libclk.a` | 0 | 403 | 0 | 0 | 0 | `rtc_opensource.o` |
| `librtc.a` | 0 | 429 | 0 | 0 | 0 | `rtc_sleep.o` |

Linked 2 MiB app IRAM budget (`build/fast-connect-20261222/two-m-pkg/image-info.txt`):
- `0x40100000` vectors + `.iram1`: `0x80 + 0x5ab0 = 23,344 B` / `32,768 B`
- **Free IRAM headroom: ~9,424 B** (usable for `IRAM_ATTR` hot loops or `MALLOC_CAP_32BIT` 32-bit tables).

## 2. CPU Frequency Switching (`libcore.a :: esp_set_cpu_freq`)

Disassembly of `esp_set_cpu_freq(esp_cpu_freq_t)` confirms:
- Internally **refcounted** (16-bit counter) under `rsil a12, 3`.
- `ESP_CPU_FREQ_160M` (`2`): on `0 -> 1`, sets bit 0 of `DPORT_CTL_REG` (`0x3FF00014`), calls `ets_update_cpu_frequency(160)`, increments refcount.
- `ESP_CPU_FREQ_80M` (`1`): decrements refcount; on `1 -> 0`, clears bit 0 of `DPORT_CTL_REG`, calls `ets_update_cpu_frequency(80)`.
- **UART0 baud safety**: ESP8266 UART0 is clocked by the fixed 80 MHz APB bus, not CPU clock. Toggling 80 MHz <-> 160 MHz in `COPROC` mode does **not** disturb 99.4k–3.58M baud framing.

## 3. Wi-Fi Heap Pools & `esp_wifi_stop` / `esp_wifi_deinit` (`libpp.a`, `libnet80211.a`)

- `esf_buf_setup()` in `libpp.a` allocates 3 permanent heap pools via `_heap_caps_zalloc(..., MALLOC_CAP_8BIT)` guarded by non-NULL static pointers:
  1. `(rx_buf_num + 8) * 28` bytes
  2. `(tx_buf_num + 1) * 8` bytes
  3. `(tx_buf_num + rx_buf_num + 9) * 68` bytes
- `esp_wifi_deinit_internal()` in `libnet80211.a` only calls `wifi_nvs_deinit()` and clears `s_wifi_init_flag` + `g_ic[0x178]`; **it never frees the `esf_buf` pools or `ppTask` stack**.
- `esp_wifi_stop()` (`libnet80211.a`) executes `esp_now_deinit()`, `wifi_station_stop()`, and `wifi_softap_stop()` under `rsil 3`.
- **Practical takeaway for offline Coprocessor mode**:
  - Calling `esp_wifi_stop()` frees STA/AP/supplicant dynamic buffers and—crucially—**halts all background `ppTask` / `libphy` interrupt lockouts** during 1.79–3.58 Mbaud UART streaming, while keeping fast `esp_wifi_start()` + `esp_wifi_connect()` recovery on `COPROC_CMD_EXIT`.
  - Combined with `CONFIG_UN_LAZY_CLIENT` (~7.4 KiB `UrClient` freed when idle) and closing mbedTLS (~24–32 KiB), offline `COPROC` mode safely scales up to **48 KiB arena** on 2/4 MiB ESP8266.

## 4. Interrupt-Lockout & High-Baud UART Overrun Sites (`libpp.a`, `libphy.a`, `spi_flash.c`)

ESP8266 UART0 RX hardware FIFO is 128 bytes:
- At `1,789,772` baud: fills in **~715 µs**.
- At `3,579,545` baud: fills in **~357 µs**.

Observed critical-section / busy-wait sites:
- **`libpp.a`**: `ppTask` (9 `vPortETSIntrLock` sites), `ppTxPkt` (3), `pp_post` (2), `ic_set_sta` (2), `ppProcessTxQ`, `ppCheckTxIdle`, `ppCalTxop`.
- **`libphy.a`**: `rom_i2c_readReg` / `rom_i2c_writeReg` (`vPortETSIntrLock`); `ets_delay_us` busy loops in `chip_60_set_channel`, `chip_v6_rf_init`, `tsen_meas`, `readvdd33`, `phy_adc_read_fast`, `wait_rfpll_cal_end`, `rom_rfcal_*`.
- **`spi_flash.c` (`__spi_flash_read`)**: Every call enters `vPortEnterCritical()`, calls `Cache_Read_Disable_2()`, executes SPI read, and calls `Cache_Read_Enable_2()`.
  - Reading 4 KiB in 64-byte chunks triggers **64 separate interrupt lockouts + cache flushes**.
  - Solution: align reads to a small RAM block cache (4 x 256 B = 1 KiB LRU) so sequential/repeated `FLASH_SLOT` & CPU page reads hit pure DRAM at 0 µs lockout, and misses issue one bounded 256 B aligned `spi_flash_read()` (~35 µs @ 40 MHz QIO).
- **`libesp8266_at_core.a` / `at_uart_task.c`**:
  - `at_port_read_data(buf, len)` wraps `uart_read_bytes()` (FreeRTOS ringbuffer lock per call).
  - Reading 1 byte per iteration in `ucp_tick()` incurred up to 256 FreeRTOS locks per tick; burst-draining up to 128–256 bytes per `at_port_read_data()` call + coalescing header/payload/CRC into one `ucp_send_raw()` write cuts driver lock overhead by ~100x.

## 5. Flash Slot Budget & mbedTLS Trim Opportunity

In `build/fast-connect-20261222/two-m-pkg/manifest.json`:
- App size without coproc: `804,160 B` / `917,504 B` (`113,344 B` free).
- `uzenet_coproc.c` + `uzenet_coproc_cpu.c`: `~145 KiB` `.text` (`-Os`).
- Stock ESP-AT enables unused mbedTLS suites: `PSK`, `DHE_PSK`, `ECDHE_PSK`, `RSA_PSK`, `DHE_RSA`, `ECDH_ECDSA`, `ECDH_RSA`, `TLS_SERVER`, `SERVER_SSL_SESSION_TICKETS`, `SSL_RENEGOTIATION`.
- Trimming those unused suites (while retaining TLS 1.2 client + mutual TLS `ECDHE_RSA` / `ECDHE_ECDSA` / `RSA` + AES-GCM/CBC + SHA-256 + P-256/P-384 + session tickets) reclaims flash so **one unified 2/4 MiB OTA image** fits `COPROC` + `BL6` + `UNMUX` + `UzeNet` cleanly.
