# `libespnow.a` — ESP-NOW & Manatick Peer Messaging

- **Archive path**: `esp-idf/components/esp8266/lib/libespnow.a` (debug companion: `libespnow_dbg.a`)
- **Linked objects**: **2** (`espnow.o`, `manatick.o`)
- **Total linked size**: `0 B` `.iram`, `4,988 B` `.text`, `505 B` `.rodata`, `4 B` `.data`, `0 B` `.bss`
- **Functions**: **33**
- **ASFLAGS**: `--text-section-literals --longcalls`

Even if an application doesn't actively use ESP-NOW, `libnet80211 :: esp_wifi_stop()` calls `esp_now_deinit()`, which pulls `espnow.o` and `manatick.o` into the firmware image.

---

## Object Inventory

| Object | `.text` (B) | `.rodata` | `.data`/`.bss` | Funcs | `rsil 3` | MMIOs | Role |
|---|---:|---:|---:|---:|---:|---:|---|
| `src/libespnow/espnow.S` | 1,346 | 49 | 0 / 0 | 17 | **17** | 0 | Public ESP-NOW API wrappers (`esp_now_init`, `esp_now_deinit`, `esp_now_register_*_cb`, `esp_now_send`, `esp_now_add/del/mod/get_peer`, `esp_now_is_peer_exist`, `esp_now_get_peer_num`, `esp_now_set_pmk`, `esp_now_get_version`) |
| `src/libespnow/manatick.S` | 3,642 | 456 | 4 / 0 | 16 | 0 | 1 | Underlying peer-table & vendor-action frame engine (`mt_init`, `mt_deinit`, `mt_send`, `mt_add/del/mod/get_peer`, etc.) |

---

## Key Observations

- **Interrupt masking**: Every one of the 17 public entry points in `espnow.S` uses `rsil aX, 3` / `wsr.ps aX` around calls into `manatick.S` peer/state tables. None use `ets_delay_us()`.
- **Hardware MAC filter MMIO (`manatick.S :: mt_init` / `mt_deinit`)**: The single MMIO register touched by `libespnow.a` is **`0x3FF2006C`** (`WDEV + 0x6C`, Wi-Fi MAC RX filter control). `mt_init()` clears bits `2` (`~0x4`) and `10` (`~0x400`) so ESP-NOW vendor-action frames pass hardware MAC filtering, registers vendor-action RX/key callbacks (`register_ieee80211_action_vendor_spec_cb`, `register_ieee80211_action_vendor_get_key_cb`, `ppRegisterTxCallback`), and wakes RF via `pm_goto_rf_on_set_old_state()`; `mt_deinit()` restores `0x3FF2006C`, frees the peer linked list, unregisters callbacks, and calls `pm_goto_rf_old_state()`.
- **Wi-Fi integration**: Built atop `libnet80211 :: ieee80211_action_vendor.o` (`ieee80211_send_action_vendor_spec`, `ieee80211_recv_action_vendor_spec`) and `libnet80211 :: ieee80211_crypto_ccmp.o` (`ieee80211_decrypt_espnow_pkt`).
- **UzeNet impact**: Zero background overhead when idle; only `esp_now_deinit()` runs during `esp_wifi_stop()` (which returns immediately if not initialized).
