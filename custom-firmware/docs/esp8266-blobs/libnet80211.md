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
2. **Global state structure `g_ic`**:
   - Referenced throughout `libcore`, `libpp`, and `libnet80211` (e.g., `g_ic + 0x199` = STA MAC, `g_ic + 0x193` = SoftAP MAC, `g_ic + 0x178` = Wi-Fi init state).
3. **Zero `ets_delay_us()` calls**: Unlike `libphy` and `libpp`, `libnet80211` never busy-waits with `ets_delay_us`; its timing uses `ets_timer` and FreeRTOS queues.
