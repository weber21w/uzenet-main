# `libnet80211.a` — IEEE 802.11 MAC State Machine, Scanning, Auth & Wi-Fi API

- **Archive path**: `esp-idf/components/esp8266/lib/libnet80211.a` (debug companion: `libnet80211_dbg.a`, +246 unique strings)
- **Linked objects**: **25**
- **Total linked size**: `46 B` `.iram`, `73,223 B` `.text`, `4,754 B` `.rodata`, `142 B` `.data`, `1,374 B` `.bss`
- **Functions**: **395** exported, **441** with static ones. Every one has been read
- **ASFLAGS**: `--text-section-literals --longcalls`

**Looking up one function?** See [libnet80211_functions.md](libnet80211_functions.md): all 441, with callers and known bugs.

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
| `src/libnet80211/ieee80211_nvs.S` | 2,544 | 2,074 | 4 / **1,037** | 21 | 0 / 0 / 0 | Persistent Wi-Fi NVS config (`wifi_nvs_load/set/get`, 39-entry settings table, largest `.bss` in `libnet80211`) |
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
   - `g_ic + 0x08`: Pointer to active STA context (`sta_ctx`), where `*(uint32_t*)(sta_ctx + 120)` is STA state (`5` = RUN), `*(void**)(sta_ctx + 192)` is the associated BSS node (`node[6] & 0x04` = associated, `*(uint16_t*)(node + 28)` = beacon interval; a value outside `100..60,000` TU is replaced by `100`, `node[148]` = AP channel), `sta_ctx[116]` is the missed-beacon probe retry counter, `sta_ctx + 32` is the `os_timer_t` inactivity timer, and `*(uint16_t*)(sta_ctx + 0x192)` is the configured inactivity timeout in seconds (`3` or more; `un_link_liveness.inc` itself only acts on `3..60`). This exact layout is used by UzeNet's `un_link_liveness.inc` to re-arm the beacon timer from decrypted router data on Multiple-BSSID APs (preventing reason `200` `BEACON_TIMEOUT` drops).
   - `g_ic + 0x134`: Deferred TX queue tail pointer (`ieee80211_output.S:584`, updated under `vPortEnterCritical()` when `chm_check_same_channel()` returns `0`).
   - `g_ic + 0x178`: Wi-Fi init state flag; **`g_ic + 0x179`** (`0x100 + 121`): `wifi_storage_t` flag (`0` = `WIFI_STORAGE_FLASH`, `1` = `WIFI_STORAGE_RAM`).
   - `g_ic + 0x193`: SoftAP MAC (6 B); `g_ic + 0x199`: STA MAC (6 B).
3. **Complete `vTaskSuspendAll` (`__wifi_task_suspend_all`) & Lockout Catalog**:
   - Only 7 functions across all 25 objects call `__wifi_task_suspend_all`: `ieee80211_output_pbuf` (`ieee80211_output.S:94..591`, wrapping the entire 1,458 B 802.11 TX encap + crypto + `ppTxPkt()` path — measured `<= 313 µs` live on silicon), `ieee80211_sta_new_state`, `wifi_station_stop`, `hostap_handle_timer`, `wifi_softap_stop`, `chm_set_current_channel`, and `cnx_sta_associated`.
   - `wl_chm.S :: chm_set_current_channel` computes center frequency (`2407 + 5*ch` for ch 1..13, `2484` for ch 14), calls `phy_change_channel()` *outside* `vPortETSIntrLock()` (inside `__wifi_task_suspend_all()` only if `pm_rf_is_closed()`), and masks `vPortETSIntrLock()` only to store the channel number. **Its callers can still have interrupts masked:** scan hops, `esp_wifi_connect` and `esp_wifi_set_channel` hold `rsil 3` around the whole channel change (section 11).
   - Zero `ets_delay_us()` calls anywhere in `libnet80211.a`.
4. **Hidden flash writes**:
   - Flash is written by `wifi_nvs_set()`, not by `wifi_nvs_commit()`. It writes only if `g_wifi_menuconfig[20] != 0` (saving compiled in) **and** the caller passes "save", which every caller sets when `g_ic[0x179] == 0` (`WIFI_STORAGE_FLASH`). Flash writes stop the SPI flash cache, which stalls code running from flash and can overflow the UART0 FIFO.
   - Callers: `esp_wifi_set_mode`, `esp_wifi_set_auto_connect`, `esp_wifi_set_country`, `esp_wifi_set_max_tx_power`, `esp_wifi_set_protocol`, `esp_wifi_set_config`, `wifi_station_set_config_local_2`, `esp_wifi_sta_update_ap_info_internal`, two start-up checks, and on every connection `cnx_auth_done` and `wifi_station_save_ap_channel`. Unchanged values are skipped by the SDK.
   - `AT+SYSSTORE=0` (`esp_wifi_set_storage(WIFI_STORAGE_RAM)`) sets `g_ic[0x179] = 1` and stops all of these.

---

## How `libnet80211` Behaves

Everything below was read from the release library. Items marked *(derived)* follow from the code but have not been measured on a console.

### 5. What matters for games

| Finding | Effect | Can we change it? |
|---|---|---|
| A dead access point is noticed after about **8.5 s** *(derived)*: 6 s without a beacon, then 5 probes 500 ms apart | A game sees silence, not an error, for that long | `esp_wifi_set_inactive_time()`, 3 s or more. Use a game-level timeout for anything faster |
| The library **never connects by itself**, neither at start nor after losing the access point. `esp_wifi_set_auto_connect()` only stores a value that nothing acts on | Something else must call `esp_wifi_connect()` | The AT layer does (`AT+CWRECONNCFG`); our room code calls it itself |
| A scan while connected leaves the channel for **120 ms at a time** (360 ms on channels 12-13), with 30 ms at home between | About 2.4 s of stutter for channels 1-13 *(derived)* | Do not scan during play, or scan one channel |
| Each scan hop changes channel **with interrupts masked** | UART bytes can be lost at high baud during a scan. Not measured | Do not stream during a scan |
| Setting a soft-AP password runs the full WPA2 key calculation (4,096 rounds) **with interrupts masked** | Nothing reads the UART until it ends. The LAN room host does this. Not measured | Keep the console quiet while a room is being created, or pass a ready-made 64-digit key |
| Settings calls write flash **with interrupts masked** when storage is `FLASH` | Same UART risk, plus flash wear | `esp_wifi_set_storage(WIFI_STORAGE_RAM)` or `AT+SYSSTORE=0` |
| The default protocol is **802.11b/g**, not 802.11n | 54 Mbps is the top rate unless `AT+CWSTAPROTO` or `esp_wifi_set_protocol()` turned 11n on | Yes, but the call restarts the station. Asked for 11n on an interface that is not there, it [leaves Wi-Fi stopped](libnet80211_functions.md#bugs-and-surprises) |

### 6. Connecting

`esp_wifi_connect()` starts a scan and returns; the result arrives as an event. It also returns `ESP_OK` without doing anything if a connection is already in progress or no network name is set.

| Step | Time limit | Reason sent if it runs out |
|---|---:|---:|
| Scan | see below | 201 |
| Authentication | 1 s (8 s for WPA3) | 2 |
| Association | 1 s | 4 |
| WPA key handshake | 10 s (30 s for WPA2-Enterprise, 40 s for WPS) | 204 |

- **Where it looks first:** the configured channel, else the channel saved for that network name, else the lowest channel. The rest follow. The list of saved networks holds 5.
- **How long it looks:** 120 ms per channel, or 360 ms on channels where it may only listen (12 and up, in automatic country mode). It sends one probe request per visit. A fast scan ends after the first channel where the network is found; an all-channel scan visits every one, about 2 s for 1-13 *(derived)*.
- **Which access point it picks:** up to 3 candidates, sorted by signal (with past success counted) or by security then signal. If the first fails, it tries the next one by itself.
- **After a failure** the access point is put on a list and skipped. The list is cleared by a successful connection, a new configuration, or stopping the station. Losing beacons does not add to it.
- **Fast reconnect:** fixing both BSSID and channel, as `un_wifi_fast` does, cuts the scan to one channel visit.

**Station state** is the word at `sta_ctx + 120`: 0 idle, 2 authenticating, 3 associating, 5 running.

### 7. Losing the connection

Each beacon from our access point restarts the timer. When it expires, the library sends 5 probe requests, 500 ms apart: the first 3 to the access point, the last 2 to everyone. Any answer counts as alive and gives it 30 beacon intervals (3 s) to send a beacon. No answer means reason 200.

The inactive time is 6 s for a station and 300 s for soft-AP clients. It is set when the interface is created, so switching to soft-AP-only mode and back **resets it to 6**. Any value from 3 s up is accepted (10 s for soft-AP).

| Reason | Meaning |
|---:|---|
| 2, 4 | Authentication or association got no answer in time (an access point can also send these) |
| 15 | No match because one side has a password and the other does not (an access point can also send this) |
| Other codes below 200 | Mostly the access point's own code from its goodbye frame |
| 200 | No beacons and no answer to probes |
| 201 | No matching access point found |
| 202, 203 | Authentication or association was refused |
| 204 | Key handshake timed out; usually a wrong password |
| 205 | The only matching access points had already failed |
| 207 | The access point needs a rate we do not support |

- **Goodbye frames are not checked** unless protected management frames (PMF) are in use, so anyone nearby can disconnect us. PMF is negotiated when `pmf_cfg.capable` is set and the access point offers it.
- **With PMF,** an unprotected goodbye makes the station ask the access point whether it is still connected. That can take 1 s, and every send fails meanwhile. A *signed* goodbye to everyone is always dropped, because the library's signature check is wrong; the lost access point is then noticed by its missing beacons.
- **Channel moves** announced by the access point are followed without disconnecting.
- When no candidates are left, the radio is switched off until the next `esp_wifi_connect()`.

### 8. Sending and receiving

**Sending** (`ieee80211_output_pbuf`) runs in the caller's task with the scheduler suspended. The packet is always copied into a driver buffer, so the caller's memory is free as soon as it returns.

| Return | Meaning |
|---:|---|
| 0 | Queued. Not proof of delivery |
| `0xF0` | Not connected |
| `0xF1` | Bad argument, or the packet is not in data RAM |
| `0xFF` | No free buffer, or a PMF check is running |

If the radio is on another channel, for example during a scan, frames wait in a list and leave when it returns home.

**Receiving:** repeats are dropped using the retry bit and sequence number, so repeats on the air do not reach the game. Unencrypted data is dropped once keys are set. Block-acknowledgement requests are refused while `CONFIG_ESP8266_WIFI_AMPDU_RX_ENABLED` is off, so the access point sends one frame at a time.

**Raw frames** (`esp_wifi_80211_tx`): 24 to 1,400 bytes, one at a time, only data, beacon, probe or action frames, and never marked as encrypted.

### 9. Soft-AP

- **Client-to-client traffic** never reaches our code. The library allocates the packet size plus 36 bytes, copies it and sends it out again. A LAN room message between two clients therefore uses the air twice, and is lost if the heap is short.
- **Broadcasts from a client** are sent on to the others *and* delivered to us.
- **Sleeping clients:** at most 16 packets are held across all clients. After that the oldest packet of the client with the longest queue is dropped, or one held broadcast is sent early.
- **Silent clients** are checked every 2 s and disconnected after 300 s.
- The configuration accepts at most 8 clients and a beacon interval of 100 to 60,000.

### 10. Saved settings

There are 39 settings, kept in RAM and loaded from flash at start. Out-of-range values fall back to the default. Useful defaults:

| Setting | Default |
|---|---|
| Protocol | 802.11b/g |
| Scan method | Fast |
| Soft-AP channel, clients, beacon interval | 1, 4, 100 |
| Country | CN, channels 1-13, automatic |
| Mode | Soft-AP (the AT layer sets its own) |

- **When flash is written:** at the moment a value is set, if storage is `FLASH` and saving is compiled in. `wifi_nvs_commit()` writes nothing in this SDK: `nvs_commit()` is a placeholder.
- **On every connection** the library saves the access point's address (unless one is fixed), its channel and the 700-byte saved-network list. The SDK skips values that have not changed, so joining the same access point writes nothing. Moving between access points of a mesh does write.
- `wifi_nvs_sta_restore` and `wifi_nvs_ap_restore` are empty. `esp_wifi_restore()` is the one that works, but only while Wi-Fi is started; otherwise it returns `0x3002` and changes nothing.
- `esp_wifi_set_bandwidth()` is empty too: this chip only has 20 MHz.
- **Station and soft-AP share one protocol setting.** Changing it for one changes both.

### 11. Interrupts masked by API calls

These calls hold `rsil 3` from start to end, including everything they call. The Wi-Fi NMI still runs; the UART interrupt does not. At 1.79 Mbaud the 128-byte UART FIFO fills in about 0.7 ms *(derived)*.

| Call | Slowest thing inside |
|---|---|
| `esp_wifi_set_config` (soft-AP) | WPA2 key calculation, flash writes, soft-AP restart |
| `esp_wifi_set_config` (station) | Flash writes |
| `esp_wifi_set_mode`, `esp_wifi_set_country`, `esp_wifi_set_protocol` | Flash writes, stopping and starting interfaces |
| `esp_wifi_start`, `esp_wifi_stop` | Starting or stopping interfaces |
| `esp_wifi_connect` | First channel change of the scan |
| `esp_wifi_set_channel` | Channel change |
| Scan hop (internal) | Channel change; on the last hop, the "scan done" handler |

Change Wi-Fi settings before streaming starts, not during it.
