# `libespnow.a`: every function

One line for each of the 40 functions, static ones included. How ESP-NOW behaves as a whole is in [libespnow.md](libespnow.md); this page is for looking up a name you met in a crash dump, a map file or a call.

- **†** means the function is not in our firmware. We do not use ESP-NOW, so the linker keeps only the 3 functions that `esp_wifi_stop()` needs.
- "Called by" covers the eight closed libraries, the open SDK, ESP-AT and our own firmware. "nothing" means no caller in any of them. A function that is only passed on as a callback also shows "nothing"; the description then says what runs it.
- "Peer" means an entry in the list of consoles to send to.

## Bugs and surprises

All read from the release library, none tried on a console. They matter only once we use ESP-NOW.

| Function | Problem | What to do |
|---|---|---|
| `mt_set_lmk` † (behind `esp_now_add_peer`, `esp_now_mod_peer`) | If memory runs out while it prepares the key, it carries on and **reports success**. A peer that had no key then uses an **all-zero key**; one that had a key keeps the old one | Clear a peer structure, read the peer back with `esp_now_get_peer()` and compare the key |
| `esp_now_mod_peer` † | Does not check the channel, the interface number, or that an encrypted peer is not a multicast address; `esp_now_add_peer` does. An encrypted peer with an interface number above 1 **overwrites other Wi-Fi data** | Pass only values that `esp_now_add_peer` would accept |
| `esp_now_init` † | Starts with the default master key and no callbacks, also after an earlier `esp_now_deinit()` or `esp_wifi_stop()` | Set the master key and both callbacks after every init, before adding peers |
| `esp_now_get_peer` †, `esp_now_fetch_peer` † | Never fill in `priv`, although it can be set. Nothing in the library reads the stored value | Keep your own table, by address |
| `esp_now_fetch_peer` † | Skips broadcast and multicast peers, but `esp_now_get_peer_num()` counts them | Stop at `0x3069`, not at the count |
| `esp_now_send` † with address `NULL` | Uses the same list position as `esp_now_fetch_peer()` and moves it | Do not send to everyone while walking the list |
| `esp_now_encrypt_key` † | Needs a function that is in none of the libraries, so a program that calls it **does not link**. It is not in the header either | Do not use it |
| `mt_add_peer` †, `mt_deinit` | If the peer list and its counters disagree, they print a line number and **loop forever** with interrupts masked | Only possible after memory damage. A hang with `mt_deinit: ` on the serial port means this |

## Error codes

| Code | Meaning |
|---:|---|
| `1` | From `esp_now_send` only, and not in the header. Usually there was no buffer and nothing was sent. Rarely the Wi-Fi task's event queue was full, and the packet may still go out |
| `0x3002` | From `esp_now_init` only: Wi-Fi is not started. Not in the header |
| `0x3005` | From `esp_now_init` only: the Wi-Fi mode is "none". Not in the header |
| `0x3065` | ESP-NOW is not switched on |
| `0x3066` | Bad argument, or the peer's channel is not the current one |
| `0x3067` | Out of memory |
| `0x3068` | Peer list full (20), or too many encrypted peers (6) |
| `0x3069` | No such peer |
| `0x306A` | Internal error. Also: a null callback, or sending to everyone stopped at a failure |
| `0x306B` | Peer already exists |
| `0x306C` | The peer's interface (station or soft-AP) is not running |

## Public API (`espnow.o`)

Each one masks interrupts, returns `0x3065` if ESP-NOW is off, and passes the work to an `mt_` function below. Exceptions are noted.

| Function | What it does | Called by |
|---|---|---|
| `esp_now_init` † | Switches ESP-NOW on. Wi-Fi must be started. Returns 0 without doing anything if it is on already. **Has a trap**, see above. | nothing |
| `esp_now_deinit` | Switches it off and removes all peers. Always returns 0. `esp_wifi_stop()` runs it too. | `esp_wifi_stop` |
| `esp_now_register_recv_cb` † | Sets the function that gets received packets. | nothing |
| `esp_now_unregister_recv_cb` † | Removes it. | nothing |
| `esp_now_register_send_cb` † | Sets the function that hears whether a packet arrived. | nothing |
| `esp_now_unregister_send_cb` † | Removes it. | nothing |
| `esp_now_send` † | Sends to one peer. With address `NULL`, sends to every peer except broadcast and multicast ones, stops at the first failure and returns `0x306A`; `0x3069` if there is none. That needs 36 bytes of heap for a moment and moves the list position, see above. | nothing |
| `esp_now_add_peer` † | Adds a peer. | nothing |
| `esp_now_del_peer` † | Removes one. | nothing |
| `esp_now_mod_peer` † | Changes one. **Has a bug**, see above. | nothing |
| `esp_now_get_peer` † | Reads one by address, without `priv`, see above. | nothing |
| `esp_now_fetch_peer` † | Reads the first or the next one. **Has traps**, see above. | nothing |
| `esp_now_is_peer_exist` † | 1 if the address is in the list. 0 if not, and also if ESP-NOW is off. | nothing |
| `esp_now_get_peer_num` † | Number of peers, and how many of them are encrypted. | nothing |
| `esp_now_get_version` † | ESP-NOW version: 1. Works before `esp_now_init()`. | nothing |
| `esp_now_set_pmk` † | Sets the master key, 16 bytes. Peers that were added before keep the key they have. | nothing |
| `esp_now_encrypt_key` † | **Cannot be used**, see above. | nothing |

## Start, stop and callbacks (`manatick.o`)

| Function | What it does | Called by |
|---|---|---|
| `mt_init` † | Opens the receive filter for ESP-NOW packets, clears the state, sets the default master key, connects the three functions marked "run by" below and switches the radio on. | `esp_now_init` |
| `mt_deinit` | Undoes that: removes the callbacks, frees every peer and its key, lets the radio return to its earlier state and closes the filter. **Can hang**, see above. | `esp_now_deinit` |
| `mt_register_recv_cb` † | Stores the callback. `0x306A` if it is null. | `esp_now_register_recv_cb` |
| `mt_unregister_recv_cb` † | Clears it. | `esp_now_unregister_recv_cb` |
| `mt_register_send_cb` † | Stores the callback. `0x306A` if it is null. | `esp_now_register_send_cb` |
| `mt_unregister_send_cb` † | Clears it. | `esp_now_unregister_send_cb` |
| `mt_get_version` † | Copies the version number. `0x3066` for a null pointer. | `esp_now_get_version` |

## Peers (`manatick.o`)

| Function | What it does | Called by |
|---|---|---|
| `mt_add_peer` † | Checks, in this order: under 20 peers, no encryption for a multicast address, channel 0-14, interface 0 or 1, not in the list yet, under 6 encrypted peers. Then stores the peer at the end of the list. **Can hang**, see above. | `esp_now_add_peer` |
| `mt_del_peer` † | Takes a peer out of the list and frees it, with its key. If the walk through the list stood on it, the walk moves to the next one. | `esp_now_del_peer` |
| `mt_mod_peer` † | Changes channel, interface, encryption and key, without the checks above. A new interface gets a new key slot. `0x3068` if a seventh peer would be encrypted; channel and interface are changed by then. | `esp_now_mod_peer` |
| `mt_get_peer` † | Finds a peer by address and copies it. | `esp_now_get_peer` |
| `mt_fetch_peer` † | Copies the peer at the current list position and moves on; skips broadcast and multicast peers. `0x3069` at the end. | `esp_now_fetch_peer`, `esp_now_send` |
| `mt_copy_peer` † | Fills the caller's structure: address, channel, interface, encrypted or not, and the key, which it decrypts first. Leaves `priv` alone, and the key too if the peer has none or memory is out. | `mt_fetch_peer`, `mt_get_peer` |
| `mt_is_peer_exist` † | 1 if the address is in the list. | `esp_now_is_peer_exist`, `mt_add_peer` |
| `mt_get_peer_num` † | Copies the two counters. `0x3066` for a null pointer. | `esp_now_get_peer_num` |

## Keys (`manatick.o`)

| Function | What it does | Called by |
|---|---|---|
| `mt_set_pmk` † | Stores the 16-byte master key. `0x3066` for a null pointer. | `esp_now_set_pmk` |
| `mt_set_lmk` † | Encrypts a peer's key with the master key (AES-128) and writes the result to a hardware key slot. Takes a new slot unless it only replaces the key. **Has a bug**, see above. | `mt_add_peer`, `mt_mod_peer` |
| `mt_clear_lmk` | Clears that slot and marks it free. | `mt_deinit`, `mt_del_peer`, `mt_mod_peer` |
| `mt_get_key_idx` † | Highest key slot that ESP-NOW does not use yet, from 24 down. `0xFFFF` if there is none, which 6 peers cannot cause. | `mt_mod_peer`, `mt_set_lmk` |
| `mt_get_lmk` † | Key of a peer, or 0 if it has none. Run by the Wi-Fi library for every ESP-NOW packet it sends, and for every encrypted one it receives. | nothing |

## Sending and receiving (`manatick.o`)

| Function | What it does | Called by |
|---|---|---|
| `mt_send` † | Checks the packet (1-250 bytes; the header says less than 250, but 250 works), the peer, its channel and its interface, then sends. Turns some errors into ESP-NOW codes and passes on the rest. | `esp_now_send` |
| `mt_send_cb` † | Run by the Wi-Fi library when a packet has left. Calls the user's function with the receiver's address and 0 for success or 1 for failure. | nothing |
| `mt_recv_cb` † | Run by the Wi-Fi library when a packet arrives. Calls the user's function with sender, data and length. | nothing |
