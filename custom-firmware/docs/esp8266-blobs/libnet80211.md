# `libnet80211.a` — IEEE 802.11 MAC State Machine, Scanning, Auth & Wi-Fi API

- **Archive path**: `esp-idf/components/esp8266/lib/libnet80211.a` (debug companion: `libnet80211_dbg.a`, +246 unique strings)
- **Linked objects**: **25**
- **Total linked size**: `46 B` `.iram`, `73,223 B` `.text`, `4,754 B` `.rodata`, `142 B` `.data`, `1,374 B` `.bss`
- **Functions**: **395**
- **ASFLAGS**: `--text-section-literals --longcalls`

---

## Object Inventory (25 Objects)

| Object | `.text`/`.iram` (B) | `.rodata` | `.data`/`.bss` | Funcs | `etsLock` / `rsil3` / `crit` | Subsystem Role |
|---|---:|---:|---:|---:|---|---|
| `src/libnet80211/ieee80211_api.S` | 14,303 | 107 | 4 / 14 | 96 | 1 / **34** / 1 | Public `esp_wifi_*` & legacy `wifi_*` APIs (`esp_wifi_init_internal`, `esp_wifi_deinit_internal`, `esp_wifi_start/stop`, `set/get_config`, `set_channel`, `wifi_station_scan`) |
| `src/libnet80211/ieee80211_output.S` | 9,092 | 61 | 0 / 5 | 21 | 0 / 0 / 4 | 802.11 TX frame encapsulation (`ieee80211_output_pbuf`, `ieee80211_send_nulldata`, IE builders) |
| `src/libnet80211/wl_cnx.S` | 8,451 | 448 | 1 / 32 | 32 | 3 / 0 / 0 | Connection manager (`cnx_sta_connect_cmd`, `cnx_sta_scan_cmd`, `cnx_csa_fn`, auth/assoc/handshake timeouts, BSSID blacklist) |
| `src/libnet80211/ieee80211_sta.S` | 7,092 | 203 | 0 / 41 | 11 | 0 / 0 / 0 | Station state machine (`sta_input`, `sta_rx_eapol`, `wifi_station_start/stop`, `ieee80211_sta_new_state`) |
| `src/libnet80211/ieee80211_hostap.S` | 6,043 | 116 | 1 / 41 | 6 | 1 / 0 / 1 | SoftAP state machine (`hostap_input`, `wifi_softap_start/stop`, `hostap_handle_timer`) |
| `src/libnet80211/ieee80211_scan.S` | 5,157 | 110 | 14 / 43 | 20 | 1 / 1 / 3 | Active/passive channel scanning (`scan_start`, `scan_cancel`, dwell durations, BSSID list) |
| `src/libnet80211/ieee80211_input.S` | 4,522 | 120 | 0 / 0 | 17 | 0 / 0 / 0 | RX frame decap & dispatch (`ieee80211_deliver_data`, `esp_wifi_internal_reg_rxcb`, `esp_wifi_internal_free_rx_buffer`, beacon/WPA IE parsers) |
| `src/libnet80211/ieee80211_supplicant.S` | 3,293 | 23 | 2 / 49 | 64 | 2 / 0 / 0 | Internal hooks bridging WPA/WPA2 supplicant (`esp_wifi_*_internal`, `wifi_init_key`) |
| `src/libnet80211/ieee80211_ht.S` | 2,905 | 333 | 0 / 0 | 14 | 0 / 0 / 0 | 802.11n HT capabilities, MCS rates, HT info IEs |
| `src/libnet80211/ieee80211_nvs.S` | 2,544 | 2,074 | 4 / **1,037** | 21 | 0 / 0 / 0 | Persistent Wi-Fi NVS config (`wifi_nvs_sta/ap_restore`, `wifi_nvs_commit/set/get`, largest `.bss` in `libnet80211`) |
| `src/libnet80211/ieee80211_power.S` | 1,416 | 0 | 0 / 0 | 13 | 0 / 0 / 2 | SoftAP client power-save queues (`ieee80211_psq_*`, TIM bitmap) |
| `src/libnet80211/ieee80211_crypto_ccmp.S` | 1,235 | 365 | 24 / 0 | 3 | 0 / 0 / 0 | AES-CCMP encrypt/decrypt + `ieee80211_decrypt_espnow_pkt` |
| `src/libnet80211/ieee80211_action_vendor.S` | 1,148 | 75 | 0 / 16 | 10 | 0 / 0 / 0 | Espressif vendor-specific action frames (used by ESP-NOW) |
| `src/libnet80211/ieee80211.S` | 1,101 | 26 | 0 / 0 | 7 | 0 / 0 / 0 | Core attach, `wifi_mode_set`, raw 802.11 freedom TX (`ieee80211_freedom_*`) |
| `src/libnet80211/ieee80211_crypto.S` | 961 | 202 | 0 / 0 | 7 | 0 / 0 / 0 | Crypto dispatch + AES-128-CMAC |
| `src/libnet80211/wl_chm.S` | 886 + **46 IRAM** | 0 | 0 / 96 | 10 | 2 / 0 / 0 | Channel manager (`chm_set_current_channel`, `chm_return_home_channel`, channel locks) |
| `src/libnet80211/ieee80211_regdomain.S` | 676 | 0 | 0 / 0 | 11 | 0 / 0 / 0 | Country code / regulatory channel limits |
| `src/libnet80211/ieee80211_action.S` | 525 | 0 | 44 / 0 | 6 | 0 / 0 / 0 | Generic 802.11 action frame send/recv dispatch |
| `src/libnet80211/ieee80211_ie_vendor.S` | 472 | 4 | 0 / 0 | 6 | 0 / 0 / 0 | Espressif vendor IE builders |
| `src/libnet80211/ieee80211_crypto_tkip.S` | 377 | 35 | 24 / 0 | 0* | 0 / 0 / 0 | TKIP cipher callbacks (local static functions registered via `.data` vtable) |
| `src/libnet80211/ieee80211_proto.S` | 353 | 28 | 0 / 0 | 6 | 0 / 0 / 0 | Protocol helpers (`ieee80211_wme_*`, `ieee80211_mlme_connect_bss`) |
| `src/libnet80211/ieee80211_rfid.S` | 301 | 0 | 0 / 0 | 10 | 0 / 4 / 0 | RFID/LOCP vendor callback hooks (`rsil 3`) |
| `src/libnet80211/ieee80211_phy.S` | 177 | 424 | 0 / 0 | 3 | 0 / 0 / 0 | Rate table setup (`ieee80211_setup_ratetable`) |
| `src/libnet80211/ieee80211_crypto_wep.S` | 120 | 0 | 24 / 0 | 0* | 0 / 0 / 0 | WEP cipher callbacks (local static functions registered via `.data` vtable) |
| `src/libnet80211/ieee80211_ets.S` | 73 | 0 | 0 / 0 | 1 | 0 / 0 / 0 | `ieee80211_getmgtframe` |

*\*Note: `ieee80211_crypto_tkip.o` and `ieee80211_crypto_wep.o` expose only static functions referenced from their `.data` cipher structs, so `.type @function` global count is 0.*

---

## Verified Key Findings for UzeNet

1. **`esp_wifi_stop()` vs `esp_wifi_deinit_internal()` (`ieee80211_api.S`)**:
   - `esp_wifi_stop()` executes `esp_now_deinit()`, `wifi_station_stop()`, and `wifi_softap_stop()` under `rsil 3`, cleanly halting STA/AP/supplicant traffic and silencing background `ppTask` / `libphy` interrupt lockouts during offline high-baud `COPROC` mode.
   - `esp_wifi_deinit_internal()` only calls `wifi_nvs_deinit()` and clears `s_wifi_init_flag` + `g_ic[0x178]` — it **does not** free the `esf_buf` pools or `ppTask` stack!
2. **Global state structure `g_ic` (`0x1b0` = `432 B` BSS) & STA Beacon Supervision (`ieee80211_sta.S`)**:
   - `g_ic + 0x08`: Pointer to active STA context (`sta_ctx`), where `*(uint32_t*)(sta_ctx + 120)` is STA state (`5` = RUN), `*(void**)(sta_ctx + 192)` is the associated BSS node (`node[6] & 0x04` = associated, `*(uint16_t*)(node + 28)` = beacon interval clamped to `100..60,000` TU, `node[148]` = AP channel), `sta_ctx[116]` is the missed-beacon probe retry counter, `sta_ctx + 32` is the `os_timer_t` inactivity timer, and `*(uint16_t*)(sta_ctx + 0x192)` is the configured inactivity timeout in seconds (`3..60`, multiplied by `1000` via `(((x*32 - x)*4) + x)*8` in `ieee80211_sta.S:1593–1602`). This exact layout is used by UzeNet's `un_link_liveness.inc` to re-arm the beacon timer from decrypted router data on Multiple-BSSID APs (preventing reason `200` `BEACON_TIMEOUT` drops).
   - `g_ic + 0x134`: Deferred TX queue tail pointer (`ieee80211_output.S:584`, updated under `vPortEnterCritical()` when `chm_check_same_channel()` returns `0`).
   - `g_ic + 0x178`: Wi-Fi init state flag; **`g_ic + 0x179`** (`0x100 + 121`): `wifi_storage_t` flag (`0` = `WIFI_STORAGE_FLASH`, `1` = `WIFI_STORAGE_RAM`).
   - `g_ic + 0x193`: SoftAP MAC (6 B); `g_ic + 0x199`: STA MAC (6 B).
3. **Complete `vTaskSuspendAll` (`__wifi_task_suspend_all`) & Lockout Catalog**:
   - Only 7 functions across all 25 objects call `__wifi_task_suspend_all`: `ieee80211_output_pbuf` (`ieee80211_output.S:94..591`, wrapping the entire 1,458 B 802.11 TX encap + crypto + `ppTxPkt()` path — measured `<= 313 µs` live on silicon), `ieee80211_sta_new_state`, `wifi_station_stop`, `hostap_handle_timer`, `wifi_softap_stop`, `chm_set_current_channel`, and `cnx_sta_associated`.
   - `wl_chm.S :: chm_set_current_channel` computes center frequency (`2407 + 5*ch` for ch 1..13, `2484` for ch 14), calls `phy_change_channel()` *outside* `vPortETSIntrLock()` (inside `__wifi_task_suspend_all()` only if `pm_rf_is_closed()`), and masks `vPortETSIntrLock()` for a single byte store (`s8i a13, a14, 92`).
   - Zero `ets_delay_us()` calls anywhere in `libnet80211.a`.
4. **Hidden `wifi_nvs_commit()` SPI-Flash (`Cache_Read_Disable()`) Triggers**:
   - `ieee80211_nvs.S :: wifi_nvs_commit` (L148–171) checks `g_wifi_menuconfig[20] != 0` (`nvs_enable`) **and `g_ic[0x179] == 0` (`WIFI_STORAGE_FLASH`)** before calling `nvs_commit()` (which disables SPI Flash cache during write/erase and can stall Flash-resident code or cause a UART0 FIFO overflow if triggered mid-stream).
   - Callers that trigger `wifi_nvs_commit()` when `WIFI_STORAGE_FLASH` is active: `esp_wifi_set_mode`, `esp_wifi_set_auto_connect`, `esp_wifi_set_country`, `esp_wifi_set_max_tx_power`, `esp_wifi_set_config`, `wifi_station_set_config_local_2`, `esp_wifi_sta_update_ap_info_internal`, `wifi_nvs_validate_sta_listen_interval`, and **`wl_cnx.S:3254 → wifi_station_save_ap_channel()`** (fired automatically on STA association whenever the AP's channel differs from NVS!). Calling `AT+SYSSTORE=0` (`esp_wifi_set_storage(WIFI_STORAGE_RAM)`) sets `g_ic[0x179] = 1`, short-circuiting `wifi_nvs_commit()` in 7 instructions with zero Flash writes.
