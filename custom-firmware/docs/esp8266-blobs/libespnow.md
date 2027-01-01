# `libespnow.a` — ESP-NOW & Manatick Peer Messaging

- **Archive path**: `esp-idf/components/esp8266/lib/libespnow.a` (debug companion: `libespnow_dbg.a`)
- **Linked objects**: **2** (`espnow.o`, `manatick.o`)
- **Total linked size**: `0 B` `.iram`, `4,988 B` `.text`, `505 B` `.rodata`, `4 B` `.data`, `0 B` `.bss`
- **Functions**: **33** exported, **40** with static ones. Every one has been read
- **ASFLAGS**: `--text-section-literals --longcalls`

**Looking up one function?** See [libespnow_functions.md](libespnow_functions.md): all 40, with callers, error codes and known bugs.

Even if an application doesn't actively use ESP-NOW, `libnet80211 :: esp_wifi_stop()` calls `esp_now_deinit()`, which pulls `espnow.o` and `manatick.o` into the firmware image. The linker keeps only 3 of the 40 functions, about 400 bytes of code.

---

## Object Inventory

| Object | `.text` (B) | `.rodata` | `.data`/`.bss` | Funcs | `rsil 3` | MMIOs | Role |
|---|---:|---:|---:|---:|---:|---:|---|
| `src/libespnow/espnow.S` | 1,346 | 49 | 0 / 0 | 17 | **17** | 0 | Public ESP-NOW API wrappers (`esp_now_init`, `esp_now_deinit`, `esp_now_register_*_cb`, `esp_now_send`, `esp_now_add/del/mod/get_peer`, `esp_now_is_peer_exist`, `esp_now_get_peer_num`, `esp_now_set_pmk`, `esp_now_get_version`) |
| `src/libespnow/manatick.S` | 3,642 | 456 | 4 / 0 | 23 | 0 | 1 | Underlying peer-table & vendor-action frame engine (`mt_init`, `mt_deinit`, `mt_send`, `mt_add/del/mod/get_peer`, etc.) |

---

## Key Observations

- **Interrupt masking**: Every one of the 17 public entry points in `espnow.S` uses `rsil aX, 3` / `wsr.ps aX` around calls into `manatick.S` peer/state tables. None use `ets_delay_us()`.
- **Hardware MAC filter MMIO (`manatick.S :: mt_init` / `mt_deinit`)**: The single MMIO register touched by `libespnow.a` is **`0x3FF2006C`** (`WDEV + 0x6C`, Wi-Fi MAC RX filter control). `mt_init()` clears bits `2` (`0x4`) and `10` (`0x400`) so ESP-NOW vendor-action frames pass hardware MAC filtering, registers vendor-action RX/key callbacks (`register_ieee80211_action_vendor_spec_cb`, `register_ieee80211_action_vendor_get_key_cb`, `ppRegisterTxCallback`), and wakes RF via `pm_goto_rf_on_set_old_state()`; `mt_deinit()` sets both bits again, frees the peer linked list, unregisters callbacks, and calls `pm_goto_rf_old_state()`.
- **Wi-Fi integration**: Built atop `libnet80211 :: ieee80211_action_vendor.o` (`ieee80211_send_action_vendor_spec`, `ieee80211_recv_action_vendor_spec`) and `libnet80211 :: ieee80211_crypto_ccmp.o` (`ieee80211_decrypt_espnow_pkt`).
- **UzeNet impact**: Zero background overhead when idle; only `esp_now_deinit()` runs during `esp_wifi_stop()` (which returns immediately if not initialized).

---

## How `libespnow` Behaves

Read from the release library. Items marked *(derived)* follow from the code but have not been measured on a console. Our firmware does not use ESP-NOW today.

### 1. What matters for games

ESP-NOW sends small packets straight from one console to another, with no access point.

| Finding | Effect |
|---|---|
| Up to **250 bytes** per packet, always sent at **1 Mbps** | A full packet takes about 2.5 ms of air time *(derived)*. Fine for controller input, slow for bulk data |
| It sends on whatever channel the radio is on | Both consoles must share a channel. A console joined to an access point cannot choose its own |
| Up to **20 peers**, at most **6** of them encrypted | Enough for a LAN room |
| Every call masks interrupts from start to end | Normally short, but encrypted peers and sending to everyone take longer. Not measured |

### 2. Sending

`esp_now_send()` copies the packet into a driver buffer, so the caller's memory is free when it returns. The send callback later says whether the packet was acknowledged. Broadcasts are never acknowledged, so for them "success" only means sent.

- **To one address:** it must have been added as a peer first, the broadcast address included. If the peer has a fixed channel, it must be the current one; otherwise the call returns "bad argument" (`0x3066`).
- **To everyone** (address `NULL`): one packet per peer, skipping broadcast and multicast peers. It stops at the first failure and returns `0x306A`, so later peers get nothing.
- **Out of buffers:** the call returns **1**, not `ESP_ERR_ESPNOW_NO_MEM`. Treat any non-zero result as "not sent".

### 3. Receiving

- **Any sender is accepted,** not only peers. Check the address in the callback.
- **Unencrypted packets are accepted from encrypted peers too.** The library decrypts packets marked as encrypted and passes the rest on. Encryption hides what we send; it does not prove who sent what we receive.
- **Repeats** are dropped by comparing one random number with the *last* packet from anyone. With several consoles sending, a repeat can get through *(derived)*. Number the packets in the game.
- **Callback:** it runs in the Wi-Fi task and the data is only valid until it returns. Copy it and leave.

### 4. Keys and lifetime

- The default master key is a fixed, known pattern. Encryption means little unless both sides call `esp_now_set_pmk()` first.
- If memory runs out while a peer is added, the call can report success with an **all-zero key** ([how to check](libespnow_functions.md#bugs-and-surprises)).
- The key used on air is the peer's key encrypted with the master key (AES-128). Changing the master key later does not update existing peers.
- Encrypted peers use the same 25 hardware key slots as Wi-Fi, taken from the top down.
- Memory: 24 bytes per peer, plus 184 for an encrypted one.
- `esp_now_init()` needs Wi-Fi running and switches the radio on. `esp_wifi_stop()` ends ESP-NOW and removes all peers; add them again after a restart. The callbacks are gone too and the master key is back to its default, so set those first.
