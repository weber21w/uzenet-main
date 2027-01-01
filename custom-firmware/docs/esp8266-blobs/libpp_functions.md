# `libpp.a`: every function

One line for each of the 226 functions, static ones included. How the parts work together is in [libpp.md](libpp.md); this page is for looking up a name you met in a crash dump, a map file or a call.

- **†** means the function is not in our firmware: nothing we build uses it, so the linker leaves it out. 167 of the 226 are in the image.
- *Names in italics* are static functions with no name in the library; the names are ours.
- "Called by" covers the eight closed libraries and the open SDK. "nothing" means no caller in either.

## Bugs and surprises

None of these affects our firmware today, because we call none of the functions involved. Read this before you start using one.

| Function | Problem | What to do |
|---|---|---|
| `esp_wifi_set_pm_config`, `esp_wifi_get_pm_config` | The library uses 8 bytes; `esp_pm_config_t` in the SDK header has 7. Byte 6 is really the number of missed beacons to accept (0-3, default 2), and byte 7 is "receive broadcast". So `recv_bdata = true` sets the missed-beacon limit to 1, the broadcast setting comes from whatever follows the struct, and `get` writes one byte past its end | Pass an 8-byte buffer laid out as described |
| same | The smallest values are 3 ms (early) and 13 ms (timeout), not 2 and 12 as the header says | |
| `esp_wifi_internal_set_tx_param` | The fifth argument should set the RTS retry limit, but the fourth is stored instead | Give both the same value, or use `lmacSetRetryLimit` |
| `esp_wifi_get_promiscuous_len_filter` | Returns the minimum for both the minimum and the maximum | Remember what you set |
| `esp_wifi_get_tsf_time` (in `libnet80211`, uses `wdev_get_tsf_time`) | Returns only the low 32 bits, sign-extended: it turns negative after 35 min 47 s. For a station, the difference to the access point's clock is updated **only while power save is on**, in station-only mode. With `WIFI_PS_NONE`, with a soft-AP running or after `esp_wifi_ps_lock()` it is not corrected | Do not use it as a clock shared by two consoles |
| `wdev_print_mac` | Allocates 361 bytes and writes 1,444, so it damages the heap. It prints nothing | Never call it; use `wdev_dbg_reg` |
| `lmacClrAc` | Frames it throws away are reported as sent | |

### Hidden frame dump

The global `app_optimize_and_debug_mac` can print Wi-Fi frames in hex. It works with the release library: declare it `extern uint32_t` and set the bits. The text goes to `printf`, so use it only on the bench. *(Read from the code, not tried.)*

| Bit | Effect |
|---:|---|
| 0 | Keep the radio awake (this is what `esp_wifi_ps_lock` sets) |
| 27 | Print frames we send |
| 26 | ... including beacons and probe responses |
| 31 | Print frames the station receives |
| 30 | ... including beacons and probe responses |
| 29 | Stop each dump at 96 bytes |

## `ppTask` events

| Event | Meaning |
|---:|---|
| 0-3 | Send the next frame of that hardware queue |
| 4 | Frames finished: run the "sent" callbacks, adjust transmit power, free the buffers |
| 5 | Frames received |
| 8 | A queue became free: serve the wait lists |
| 9 | Sniffed frame |
| 11 | Call a hook in the shared Wi-Fi state, if one is set |
| 12 | A transmit queue is stuck |
| 16 | Run the software timers |
| 6, 7, 10, 13-15 | Nothing |

## Transmit result codes

Stored in the frame when it is finished; the "sent" callbacks read them.

| Code | Meaning |
|---:|---|
| 1 | Sent (ACK received, or none needed) |
| 2 | Retry limit reached |
| 3 | RTS retry limit reached |
| 7 | Too old (1.04 s) |
| 8 | Dropped by the driver |
| 9 | Hardware error |

## Packet buffers (`esf_buf.o`)

Buffer types: 1 data to send, 4 heap, 5 small management frame, 7 received frame.

| Function | What it does | Called by |
|---|---|---|
| `esf_buf_setup` | Allocates the descriptors and headers once and fills the free lists. They are never freed. | `pp_attach` |
| `esf_buf_alloc` | Takes a transmit buffer. Type 1 points at the caller's data (no copy; needs 36 spare bytes before it), type 4 allocates `len` bytes, type 5 is one of 8 fixed 64-byte buffers. Any other type crashes on purpose. Returns 0 if none is free. | `ieee80211_getmgtframe`, `ieee80211_output_pbuf` |
| `esf_rx_buf_alloc` | Takes a receive header. Only type 7 works. | `wDev_ProcessFiq` |
| `esf_buf_recycle` | Returns a buffer to its pool. For type 1 it first calls the buffer's own callback with a summary: both retry counts, result code and rate. | `esf_buf_setup`, `ieee80211_hostap_send_beacon`, `ieee80211_output_pbuf` and 6 more |
| `esp_wifi_set_rx_pbuf_mem_type` | Chooses where received data is copied to: 0 IRAM, 1 DRAM. Other values are ignored. | SDK `esp_wifi.c` |
| `esp_wifi_get_rx_pbuf_mem_type` | Returns that choice. | `ieee80211_deliver_data` |

## Interface control (`if_hwctrl.o`)

One 16-byte record per interface: MAC address, mode, pairwise and group cipher. Interface 0 is the station, 1 the soft-AP.

| Function | What it does | Called by |
|---|---|---|
| `ic_set_vif` | Turns an interface on (sets its MAC address and starts the receiver if it is the first), off (stops the receiver if it was the last), or only changes its mode. | `esp_wifi_disconnect`, `wifi_softap_start`, `wifi_softap_stop` and 1 more |
| `ic_enable_interface` | Stores address and mode, marks the interface active. Returns how many are active. | `ic_set_vif` |
| `ic_disable_interface` | Marks it inactive and drops its rate-control records. Returns how many are still active. | `ic_set_vif` |
| `ic_interface_enabled` † | 1 if the interface is active. | nothing |
| `ic_get_addr` | Pointer to the interface's MAC address. | `pm_send_nullfunc` |
| `ic_set_opmode` † | Stores the mode. | nothing |
| `ic_is_pure_sta` | 1 unless the stored mode is 1. | *receive bookkeeping* |
| `ic_bss_info_update` | Sets the BSSID filter to one access point, or calls the next function when leaving it. | `ieee80211_hostap_attach`, `sta_input`, `wifi_softap_stop` |
| *forget BSS* | Forgets the network: clears both ciphers and disables decryption (unless ESP-NOW is running), then opens the BSSID filter. | `ic_bss_info_update`, `ic_set_vif` |
| `ic_set_sta` | Adds or removes a peer: creates or drops its rate-control record and picks its starting rate. On the soft-AP it also counts clients. | `cnx_node_join`, `cnx_node_leave`, `cnx_sta_associated` and 1 more |
| `ic_set_key` | Stores the cipher, writes the key to a hardware slot and enables decryption. | `esp_wifi_set_ap_key_internal`, `mt_set_lmk`, `ppInstallKey` |
| `ic_get_key` | Reads a key back from its hardware slot. | `esp_wifi_get_sta_key_internal` |
| `ic_remove_key` | Clears a hardware key slot. | `esp_wifi_set_ap_key_internal`, `mt_clear_lmk` |
| `ic_get_ptk_alg` | Pairwise cipher of the interface. | *receive bookkeeping*, *reassembly*, `cnx_auth_done` and 1 more |
| `ic_get_gtk_alg` | Group cipher of the interface. | *receive bookkeeping* |
| `ic_set_ptk_alg` † | Stores the pairwise cipher. | nothing |
| `ic_set_gtk_alg` † | Stores the group cipher. | nothing |
| `ic_set_ac_param` | Passes new queue settings to `lmacSetAcParam`. | `ieee80211_wme_updateparams` |
| `ic_get_rssi` † | Average received signal of a peer in dBm, or 31 if the peer is unknown. | nothing |
| `ic_register_tx_cb` | Passes a "frame sent" callback to `ppRegisterTxCallback`. | `esp_wifi_register_tx_cb_internal` |

## Lower MAC: sending one frame (`lmac.o`)

Each queue has a 36-byte record. Its state: 0 idle, 1 sent to hardware, 2 result arrived, 3 about to retry, 5 succeeded, 6 failed. Most functions here run inside the Wi-Fi NMI.

| Function | What it does | Called by |
|---|---|---|
| `lmacInit` | Sets lifetime (1,024 units of 1,024 µs), both retry limits (32), the queue defaults and the basic rates, then starts rate control. | `esp_wifi_init_internal` |
| `lmacInitAc` | Fills one queue record. | `lmacInit` |
| `lmacSetAcParam` | Changes a queue's wait time, backoff range and burst limit; keeps the current backoff inside the new range. | `ic_set_ac_param` |
| `GetAccess` | Pointer to a queue record. | `ppGetTxframe` |
| `lmacIsIdle` | 1 if the queue has no frame in flight. | `ppCheckTxIdle`, `ppProcessTxQ` |
| `lmacTxFrame` | Starts a frame: decides on RTS, writes the registers, picks the random backoff and starts the transmitter. Calling it on a busy queue halts. | `lmacEndFrameExchangeSequence`, `ppProcessTxQ` |
| `lmacSetTxFrame` | Writes one frame's descriptor, length, rate, key, duration and remaining lifetime to the queue's registers. Works out how much of a burst still fits. | `lmacEndFrameExchangeSequence`, `lmacTxFrame` |
| `lmac_set_status` | Marks "result arrived" and counts it as a success or a failure. `lmac_check_ac` watches these counts. | `wDev_ProcessFiq` |
| `lmacProcessTxSuccess` | ACK received: resets backoff and retry counters, saves the ACK's signal strength, finishes the frame. | `wDev_ProcessFiq` |
| `lmacProcessAckTimeout` | No ACK. Frames sent with RTS use the RTS retry counter; others go to `lmacProcessShortRetryFail`. | `lmacProcessTxError`, `wDev_ProcessFiq` |
| `lmacProcessCtsTimeout` | No CTS after our RTS: counts as a normal failed try. | `lmacProcessTxRtsError`, `wDev_ProcessFiq` |
| `lmacProcessShortRetryFail` | Counts a failed try, widens the backoff, sets the frame's "retry" bit, then retries or gives up. | `lmacProcessAckTimeout`, `lmacProcessCtsTimeout` |
| `lmacProcessTxRtsError` | Hardware error during RTS. Codes 1 and 3 count as "no CTS", 16, 17 and 192 fail the frame, anything else halts. | `wDev_ProcessFiq` |
| `lmacProcessTxError` | Hardware error during the frame. Codes 1 and 3 count as "no ACK", 16, 17, 192 and 193 fail the frame, anything else halts. | `wDev_ProcessFiq` |
| `lmacEndFrameExchangeSequence` | Finishes a try: reports success, sends again at the next rate, or gives up and records why (see the result codes below). | `lmacProcessAckTimeout`, `lmacProcessShortRetryFail`, `lmacProcessTxError` and 2 more |
| `lmacDiscardFrameExchangeSequence` | Drops a failed frame with result 8. Used after timeouts and hang recovery. | `lmacProcessTxTimeout`, `lmac_check_ac` |
| `lmacRecycleMPDU` | Finishes a frame with result 1 (sent). | `lmacClrAc`, `lmacEndFrameExchangeSequence` |
| `lmacTxDone` | Queues the finished frame for `ppTask`, updates rate control, and starts the next frame if the queue is idle. | `lmacDiscardFrameExchangeSequence`, `lmacEndFrameExchangeSequence`, `lmacRecycleMPDU` |
| `lmacMSDUAged` | 1 if the frame is older than 1.04 s. | `lmacEndFrameExchangeSequence`, `lmacProcessAckTimeout`, `lmacProcessShortRetryFail` |
| `lmacAdjustTimestamp` | Called when a frame leaves its queue: makes sure at least 512 x 1,024 µs of lifetime remain. | `ppGetTxframe` |
| `lmacProcessTxTimeout` | The hardware reported a stuck queue: stops all queues for 34 µs, aborts the frame and drops it. | `ppTask` |
| `lmac_check_ac` | Looks for a hung receiver or a hung queue 0 and restarts it. | *periodic check* |
| `lmacRxDone` | Queues a received frame and posts event 5. | `wDev_ProcessFiq` |
| `lmacSetRetryLimit` † | Sets both retry limits, held to 5-20. | nothing |
| `esp_wifi_internal_set_tx_param` † | Sets lifetimes and retry limits; 0 leaves a value alone. **Has a bug**, see above. | nothing |
| `esp_wifi_set_11b_tx_plcp` † | Forces long or short preambles on 802.11b frames. 1 Mbps is always long. | ESP-AT factory command |
| `lmacClrAc` † | Empties queues 0 and 2, up to 51 frames each. **Reports them as sent.** | nothing |
| `dbg_lmac_show` † | Prints every queue and list, then calls `dbg_display_acs`. | nothing |
| `dbg_display_acs` † | Prints the eight queue records. | `dbg_lmac_show` |

## Power management (`pm.o`)

States are listed in [libpp.md](libpp.md#10-power-save-pmo). `pm_change_to_state` makes every change; the rest decide when.

| Function | What it does | Called by |
|---|---|---|
| `pm_attach` | Start-up defaults: modem sleep (type 1), the waiting times, three timers and two "frame sent" callbacks. | `esp_wifi_init_internal` |
| `pm_change_to_state` | The state machine. Checks that the change is allowed and nothing is waiting to be sent, switches the radio, tells the access point, and sets the wake-up timer. An impossible change is ignored or remembered for later. | *"sleeping" sent*, *"awake" sent*, `pm_allow_tx` and 12 more |
| `pm_set_sleep_type` | Body of `esp_wifi_set_ps()`. Resets the learned timing; type 0 also turns the radio on. | `esp_wifi_set_ps` |
| `pm_get_sleep_type` | Current type. | `esp_wifi_get_ps` |
| `pm_wifi_set_mode` | After a Wi-Fi mode change: goes to "connected", "on" or "off" as the new mode needs. | `wifi_mode_set` |
| `pm_wifi_connected` | After joining: stores the listen interval (at most 10 beacons) and enters "connected". | `cnx_sta_associated` |
| `pm_onBcnRx` | Runs for each beacon of our access point. Learns its timing, checks whether data is waiting for us, works out the next wake-up and goes back to sleep. With power save off it only sends keep-alives. | *receive bookkeeping* |
| `pm_allow_tx` | May a frame leave now? If the radio is asleep it starts waking up and returns 0. | `pm_onBcnRx`, `ppTxPkt` |
| `pm_wait_tx_rx_idle_fun` | Timer, every 20 ms: when sending and receiving have been quiet long enough, goes to sleep. | `pm_attach`, `pm_change_to_state`, `pm_onBcnRx` |
| `pm_open_rf_for_bcn_fun` | Timer: turns the radio on shortly before a beacon. | `pm_attach` |
| `pm_wait_bcn_fun` | Timer: the beacon did not come. Wakes 256 µs earlier and waits 512 µs longer next time; after 3 misses in a row it stays awake. | `pm_attach` |
| `pm_send_nullfunc` | Sends an empty frame: 1 "going to sleep", 0 "awake". | *"sleeping" sent*, *"awake" sent*, `pm_change_to_state` and 2 more |
| *"sleeping" sent* | Runs when "going to sleep" was sent. No ACK: sends it again, without limit. ACK: sleeps 10 ms later. | `pm_attach` |
| *"awake" sent* | Runs when "awake" was sent. No ACK: sends it again up to 16 times, then carries on as if it had been acknowledged. ACK: releases the waiting frames. | `pm_attach` |
| `pm_send_keepalive_pkt` | Sends an empty frame if nothing was sent for 10 s. | `pm_onBcnRx` |
| `pm_reset_keepalive_time` | Restarts that 10 s count. | `ppTask` |
| `pm_set_idle_timer` | Starts the 20 ms timer if it is not running. | `pm_allow_tx`, `pm_onBcnRx`, `pm_wait_tx_rx_idle_fun` |
| `pm_reset_param` | Forgets the learned beacon timing. | `pm_attach`, `pm_set_sleep_type`, `pm_wifi_connected` |
| `pm_goto_rf_on` | Radio on. | `cnx_connect_to_bss`, `esp_restart`, `esp_wifi_set_promiscuous` and 1 more |
| `pm_goto_rf_off` | Radio off; stops the beacon timers. | `cnx_do_handoff`, `esp_wifi_init_internal`, `esp_wifi_set_promiscuous` and 2 more |
| `pm_goto_rf_on_set_old_state` † | Radio on, remembering the state to return to. Used by ESP-NOW. | `mt_init` |
| `pm_goto_rf_old_state` | Returns to the remembered state. | `mt_deinit`, `pm_scan_stop` |
| `pm_scan_start` | Asks for the scanning state. 0 means "wait": the access point has not yet confirmed that we are asleep. | `scan_start` |
| `pm_scan_stop` | Leaves the scanning state. | `scan_done` |
| `pm_rf_is_closed` | 1 if the radio is off (states 1 and 6). | *periodic check*, `chm_set_current_channel` |
| `wifi_pm_open_rf` | Turns the radio on, notes the time, and runs a noise check that was put off. | `chm_set_current_channel`, `pm_change_to_state` |
| `wifi_pm_close_rf` | Turns the radio off, adds up its on-time, and lets the CPU sleep. | `chm_set_current_channel`, `pm_change_to_state` |
| `pm_set_the_time_of_phy_init` | Starts the on-time count at boot. | `esp_wifi_init_internal` |
| `pm_have_more_data_to_recv` | More data is coming: restarts the quiet counts. | *receive bookkeeping* |
| `pm_recv_all_data` | Last buffered broadcast frame arrived: sleep after two more quiet checks. | *receive bookkeeping* |
| `pm_reset_tdata` † | Marks sending as quiet. | nothing |
| `pm_add_aid` | Takes our client number from a successful association reply; beacons use it to say "data for you". | *receive bookkeeping* |
| `pm_set_addr` | Stores the access point's address. | *receive bookkeeping* |
| `pm_sleep_for` | 1 if an address is our access point. | *receive bookkeeping* |
| `esp_wifi_ps_lock` | Keeps the radio awake without changing the sleep type. | SDK `tcpip_adapter` |
| `esp_wifi_ps_unlock` | Releases that. | SDK `tcpip_adapter` |
| `esp_wifi_set_pm_config` † | Sets the waiting times, each held to a range. **Does not match the SDK header**, see above. | nothing |
| `esp_wifi_get_pm_config` † | Reads them back. Same mismatch. | nothing |
| `esp_wifi_set_pm_recv_multi_data` † | Wake for broadcast data (1) or not (0). | nothing |
| `esp_wifi_get_pm_recv_multi_data` | Returns that setting. | *receive bookkeeping* |
| `pm_rtc_clock_cali_proc` | Measures the slow sleep clock and returns its period. | `esp_deep_sleep`, `rtc_lightsleep_init` |
| `pm_get_sleep_cycles_64` | Converts µs to sleep-clock ticks. | `esp_deep_sleep` |
| `pm_set_sleep_time` † | Converts µs to ticks and programs the sleep length. | nothing |
| `esp_power_consumption_info` † | Prints time and share with the radio on, only the CPU on, and both off, plus an **estimated** energy. The estimate assumes 231, 46.2 and 2.97 mW. | nothing |
| `wdev_get_tsf_time` † | Access point clock: estimated for the station, read from hardware for the soft-AP. See the warning above. | `esp_wifi_get_tsf_time` |

## Packet processing (`pp.o`)

8 transmit queues feed 4 hardware queues. A frame that cannot be queued goes to its interface's wait list.

| Function | What it does | Called by |
|---|---|---|
| `pp_attach` | Clears the queues, sets up the buffers, creates the 75-entry event queue and `ppTask` (two below top priority), starts the 100 ms check. | `esp_wifi_init_internal` |
| `ppTask` | The Wi-Fi task. Handles the events listed below. | `pp_attach` |
| `pp_post` | Posts an event. Drops it if the same event is already waiting (except event 9). | *drain wait lists*, `lmacRxDone`, `lmacTxDone` and 3 more |
| `pp_post_from_isr` | Posts an event straight from an interrupt. | `ets_timer_handler_dsr` |
| `MacIsrSigPostDefHdl` | Moves events from the 32-entry ring to the task queue. Runs in the software interrupt. | SDK `port.c` |
| `ppTxPkt` | Entry point for every outgoing frame: picks rates, computes air time, stamps the time, queues it and posts its event. Goes to the wait list if the radio is asleep or no queue is free. | `hostap_input`, `ieee80211_freedom_output`, `ieee80211_hostap_send_beacon` and 11 more |
| `ppProcessTxQ` | Picks the next frame for one hardware queue, taking turns between peers, and starts it. Hardware queue 0 also serves the two queues for frames without a peer (broadcast, management). | `lmacTxDone`, `ppTask` |
| `ppProcessWaitQ` | Calls the next function. | *"awake" sent*, `pm_change_to_state`, `pm_wait_tx_rx_idle_fun` |
| *drain wait lists* | Moves frames from both interfaces' wait lists to transmit queues, changing which interface goes first. | `ppProcessWaitQ`, `ppTask`, `ppTxPkt` |
| `ppSearchTxQueue` | Finds the queue that already serves this peer and priority, or a free one near it. 8 means none. | *drain wait lists*, `ppTxPkt` |
| `ppEnableQueue` | Assigns a queue to a peer, interface and priority. | `ppSearchTxQueue`, `ppTxPkt` |
| `ppDisableQueue` | Frees an empty queue and posts event 8 so waiting frames can use it. | `ppCheckTxIdle`, `ppProcessTxQ` |
| `ppGetTxframe` | Takes the first frame from a queue and refreshes its lifetime. | `ppProcessTxQ` |
| `ppFetchTxQFirstAvail` † | Takes the first frame, unless the queue is stopped. | `lmacClrAc` |
| `ppDequeueTxQ` † | Takes the first frame. | nothing |
| `ppGetTxQFirstAvail_Locked` † | Looks at the first frame without taking it. | nothing |
| `ppRollBackTxQ` † | Puts a frame back at the front. | nothing |
| `ppCheckTxIdle` | **0 if idle**, 1 if anything is queued or in flight. Also frees empty queues. | `pm_change_to_state`, `pm_wait_tx_rx_idle_fun`, `ppTask` |
| `ppCalFrameTimes` | Computes a frame's air time and the ACK's. | `lmacEndFrameExchangeSequence`, `ppTxPkt` |
| `ppCalTxop` | Adds up queued frames until the burst limit is reached. | `lmacSetTxFrame` |
| `ppEnqueueTxDone` | Adds a sent frame to the "done" list. | `lmacTxDone` |
| `ppEnqueueRxq` | Adds a received frame to the receive list. | `lmacRxDone` |
| `ppRegisterTxCallback` | Sets the "sent" callback for one of 32 frame kinds. 1 if it is already taken. | `cnx_attach`, `ic_register_tx_cb`, `ieee80211_freedom_init` and 5 more |
| `ppUnregisterTxCallback` | Removes it. | `mt_deinit` |
| *receive bookkeeping* | Runs first for each received frame: updates noise and signal averages, feeds beacons to power save, passes probe requests to the callback set by the SDK, and learns our client number. | `ppTask` |
| *reassembly* | Joins fragments. Handles one frame at a time, drops it after 512 x 1,024 µs, and checks that addresses, order and encryption counters match. | `ppTask`, `pp_clr_frag_buf` |
| `pp_clr_frag_buf` | Drops a half-joined frame. Called when a key changes. | `ppInstallKey` |
| `ieee80211_hdrsize` | Header length: 24 or 30 bytes, plus 2 with QoS. | *receive bookkeeping*, *reassembly*, `ppTask` |
| `ppRecycleRxPkt` | Gives a received frame's buffers back. | *reassembly*, `esp_wifi_internal_free_rx_buffer`, `hostap_input` and 5 more |
| `ppProcessRxPktHdr` | Hands a sniffed frame to the promiscuous callback, then frees it. | `ppTask` |
| `pp_noise_test` | Calls the next function. | `pp_attach`, `wifi_timer_init` |
| *periodic check* | Every 100 ms: checks the noise floor, warns when transmit or receive buffers stay short for a second, and runs `lmac_check_ac` about every 2 s. | `pp_attach`, `pp_noise_test` |
| `reset_noise_timer` | Changes that interval. The SDK uses 3,000 ms when light sleep is on. | SDK `esp_sleep.c` |
| `pp_disable_noise_timer` † | Stops the check. | nothing |
| `TxNodeNum` | Free transmit descriptors for ACKs and other automatic replies. Always 5 while sniffing. | *periodic check* |

## Air time tables (`rate_control.o`)

| Function | What it does | Called by |
|---|---|---|
| `RC_SetBasicRate` | Builds a table for 32 rates: air time per bit and the rate used for ACK and RTS replies. | `lmacInit` |
| `RC_GetAckRate` † | ACK rate for a data rate. | nothing |
| `RC_GetRtsRate` † | RTS rate for a data rate. | nothing |
| `RC_GetAckTime` | Air time of the ACK. | `lmacSetTxFrame`, `ppCalFrameTimes` |
| `RC_GetCtsTime` | Despite its name: air time of a whole frame of a given length, plus the gap and reply. | `ppCalFrameTimes` |
| `RC_GetBlockAckTime` † | Air time of a block-ACK exchange. | nothing |

## Rate selection (`trc.o`)

Nine 72-byte peer records. The steps are listed in [libpp.md](libpp.md#8-rate-control-trco).

| Function | What it does | Called by |
|---|---|---|
| `rcAttach` | Clears the records and numbers the steps. | `lmacInit` |
| `rc_enable_trc` | Creates a peer's record. Fails if the slot belongs to another address. | `ic_set_sta` |
| `rc_disable_trc` | Drops one record. | `ic_set_sta` |
| `rc_disable_trc_by_interface` | Drops all records of an interface. | `ic_disable_interface` |
| `rc_get_trc` | Finds a record by address. | *receive bookkeeping*, *"awake" sent*, `ic_get_rssi` |
| `rc_get_trc_by_index` | Finds a record by number. | `esp_wifi_send_mgmt_frm_internal`, `ht_send_action_ba_addba`, `ieee80211_output_pbuf` and 6 more |
| `rc_get_sta_trc` † | The interface's record, if it has exactly one. | nothing |
| `rc_only_sta_trc` † | 0 if the only record is the station's, -1 if there is not exactly one record. | nothing |
| `rc_get_mask` † | Which records are in use. | nothing |
| `rcGetTrc` † | Start of the record table. | nothing |
| `rcUpdatePhyMode` | Picks the step table (b, g or n) and the first step from a signal value. | `ic_set_sta` |
| `phytype2mode` | Converts a link type to 0 (b), 1 (g) or 2 (n). | `rcGetSched`, `rcLowerSched`, `rcUpdatePhyMode` |
| `rcGetSched` | Picks the step for a new frame. Every 100 frames or 100 ms it reviews the success rate and moves up or down. | `ppTxPkt` |
| `rcGetRate` | Picks the rate for the next retry within a step. | `lmacEndFrameExchangeSequence` |
| `rcReachRetryLimit` | 1 if the frame has used up its tries. | `lmacEndFrameExchangeSequence`, `lmacProcessAckTimeout`, `lmacProcessShortRetryFail` |
| `rcLowerSched` | One step slower, but not below the floor for this signal strength. | `rcGetSched`, `rcTxUpdatePer` |
| `rcUpdateTxDone` | After each frame: smooths the ACK's signal strength (3/4 old value) and counts the tries. | `lmacTxDone` |
| `rcTxUpdatePer` | Counts tries. After 11 frames that each needed 6 or more retries, with no good frame between, drops a step at once. | `rcUpdateTxDone` |
| `rcUpdateRxDone` | Averages the received signal strength the same way. | *receive bookkeeping* |
| `rssi_margin` | How far a strong signal lowers the success needed: 3 points per 2 dB above the rate's own threshold, at most 32. | `rcGetSched` |
| `should_update_rate` | 1 if a rate is faster than the allowed maximum. | `ieee80211_parse_htcap`, `ieee80211_setup_rates`, `rcGetRate` and 1 more |
| `rc_set_rate_limit_id` † | Body of `wifi_set_user_rate_limit()`. 255 for both limits restores the default. Returns -1 for a bad range, -2 for a bad mode. | `wifi_set_user_rate_limit` |
| `rc11NRate2SchedIdx` | 802.11n rate to step number. | nothing (stored by `rcUpdatePhyMode`) |
| `rc11GRate2SchedIdx` | 802.11g rate to step number. | nothing (stored by `rcUpdatePhyMode`) |
| `rc11BRate2SchedIdx` | 802.11b rate to step number. | nothing (stored by `rcUpdatePhyMode`) |
| `trc_NeedRTS` † | Would decide on RTS from length and rate. | nothing |
| `trc_onScanStart` † | Pauses learning during a scan. | nothing |
| `trc_onScanDone` † | Resumes learning. | nothing |
| `trc_onDisconnect` † | Empty. | nothing |
| `rcUpdateDataRxDone` † | Empty. | nothing |

## Hardware registers (`wdev.o`)

Register addresses are in [WDEV_REGISTERS.md](WDEV_REGISTERS.md).

| Function | What it does | Called by |
|---|---|---|
| `wDev_Initialize` | Sets the MAC up: options, two broadcast key slots, receive ring, reply rates, filters, interrupts. Leaves the receiver off. | `esp_wifi_init_internal` |
| `wDev_Option_Init` | Writes the fixed MAC options. | `wDev_Initialize` |
| `wDev_ProcessFiq` | The Wi-Fi NMI. Handles received frames, transmit results and the MAC timers. | SDK NMI vector |
| `wDev_EnableTransmit` | Writes the backoff and starts a queue. Ignores its second argument. | `lmacEndFrameExchangeSequence`, `lmacTxFrame` |
| *build receive ring* | Allocates one block for all receive buffers and links them into rings. After a MAC reset it only writes the addresses again. | `wDev_Initialize`, `wdev_hw_mac_reset` |
| `wDev_recycle_hw_rx_buf` | Gives a frame's receive buffers back to the hardware. | `ppRecycleRxPkt` |
| `wDev_Set_hwrxdescbit` | Links one receive buffer into the ring and marks it free. | *build receive ring*, `wDev_ProcessFiq`, `wDev_recycle_hw_rx_buf` |
| `wDev_Clear_hwrxdescbit` | Unlinks one and marks it used. | `wDev_ProcessFiq` |
| `wDev_Check_And_Move_hwbuf` | If fewer than 3 buffers are free in a row at the current position, moves the hardware to the longest free run. | `wDev_ProcessFiq`, `wDev_recycle_hw_rx_buf` |
| `wDev_hwbuf_cnt` | Longest run of free receive buffers. | `ieee80211_deliver_data`, `wDev_ProcessFiq` |
| `RxNodeNum` | Number of free receive buffers. | *periodic check* |
| `wDev_tailbuf` | For a frame that wraps past the end of the ring: copies its tail into spare space so it is in one piece. | `wDev_ProcessFiq` |
| `wDev_SetMacAddress` | Sets our MAC address filter. | `esp_wifi_set_promiscuous`, `ic_set_vif`, `wdev_set_sniffer_addr` and 1 more |
| `wDev_SetBssid` | Sets the BSSID filter. | `wDev_SetRxPolicy` |
| `wDev_SetRxPolicy` | BSSID filter: 0 off, 1 broadcast address, 2 a given access point. | *forget BSS*, `cnx_sta_connect_cmd`, `cnx_sta_leave` and 5 more |
| *BSSID filter off* | Turns the BSSID filter off. | `wDev_Initialize`, `wDev_SetRxPolicy` |
| `wDev_Insert_KeyEntry` | Writes a key slot. | `ic_set_key`, `wDev_Initialize` |
| `wDev_Get_KeyEntry` | Reads a key slot, **including the key**. | `ic_get_key` |
| `wDev_remove_KeyEntry` | Clears a key slot. | `cnx_connect_op`, `cnx_node_remove`, `ic_remove_key` and 3 more |
| `wDev_remove_KeyEntry_all_cnx` | Clears an interface's key slots, except the ones ESP-NOW peers use. | `cnx_sta_leave`, `wifi_softap_stop` |
| `wDev_Crypto_Conf` | Turns decryption on for an interface. | `cnx_auth_done`, `ic_set_key`, `ieee80211_sta_new_state` |
| `wDev_Crypto_Disable` | Turns it off and disables that interface's keys. | *forget BSS* |
| `wDev_AddRXBA` | Starts a block-ACK receive session. | `addba_response_txcb` |
| `wDev_RemoveRXBA` | Ends one. | `cnx_sta_connect_cmd`, `cnx_sta_leave` |
| `wDev_Set_Beacon_Int` | Stores the soft-AP beacon interval in µs. | `esp_wifi_set_config` |
| `wDev_Reset_TBTT` | Restarts the soft-AP clock at 0. | `ieee80211_hostap_attach` |
| `wDev_Get_Next_TBTT` | µs until our next beacon. | `ieee80211_hostap_attach`, `ieee80211_hostap_send_beacon`, `ieee80211_hostapd_beacon_txcb` |
| `wDev_Enable_Beacon_Tsf` | Starts the soft-AP clock. | `wDev_Reset_TBTT` |
| `wDev_Disable_Beacon_Tsf` | Stops it. | `wDev_Reset_TBTT` |
| `wDev_MacTimSetFunc` | Sets the callback of MAC timer 0. **It runs inside the NMI.** | SDK `pwm.c`, `ir_tx.c`, `task_wdt.c` |
| `wDev_MacTimArm` † | Starts MAC timer 0, in µs. The SDK drivers write the registers themselves instead. | nothing |
| `wDev_MacTim1SetFunc` † | Same for MAC timer 1, which runs on the soft-AP clock. | nothing |
| `wDev_MacTim1Arm` † | Starts MAC timer 1. | nothing |
| `wDevForceAck6M` † | 1: send ACKs at 6 Mbps. 0: normal. | nothing |
| `wdev_go_sniffer` † | Turns sniffer mode on. Busy-waits 15 ms, then disables the transmitter. | `esp_wifi_set_promiscuous` |
| `wdev_exit_sniffer` † | Turns it off and restores the filters. | `esp_wifi_set_promiscuous` |
| `wDev_set_promiscuous_filter` † | Which frame kinds to sniff. Default: management and data. | `esp_wifi_set_promiscuous_filter` |
| `wDev_get_promiscuous_filter` † | Reads that. | `esp_wifi_get_promiscuous_filter` |
| `wDev_set_promiscuous_ctrl_filter` † | Which control frames to sniff. | `esp_wifi_set_promiscuous_ctrl_filter` |
| `wDev_get_promiscuous_ctrl_filter` † | Reads that. | `esp_wifi_get_promiscuous_ctrl_filter` |
| `esp_wifi_set_promiscuous_data_len` † | Bytes kept from each sniffed frame. Default 112, at most 1,500. | nothing |
| `esp_wifi_get_promiscuous_data_len` † | Reads that. | nothing |
| `esp_wifi_set_promiscuous_len_filter` † | Shortest and longest frame to sniff. Default 0-1,500. | nothing |
| `esp_wifi_get_promiscuous_len_filter` † | Reads them. **Has a bug**, see above. | nothing |
| `esp_wifi_set_recv_data_frame_payload` † | How sniffer mode opens the address filters: 0 filter on with an empty mask, 1 filter off. | nothing |
| `esp_wifi_get_recv_data_frame_payload` † | Reads that. | nothing |
| `wdev_set_sniffer_addr` † | Sets our address and three filter bits for sniffing. | nothing |
| `wdev_disable_unicast_pkt` † | Sets the station filters to the broadcast address only. | nothing |
| `wdev_hw_mac_reset` | Saves 361 registers, resets the MAC, restores them. Interrupts are off throughout. | `lmac_check_ac` |
| `wdev_reg_store` | Copies registers to memory. | `wdev_hw_mac_reset`, `wdev_print_mac` |
| `wdev_reg_restore` | Copies them back. | `wdev_hw_mac_reset` |
| `wdev_dbg_reg` † | Prints the receive counters and internal state registers. | nothing |
| `wdev_print_mac` † | Copies the MAC registers but prints nothing. **Never call it**, see above. | nothing |
| `wDev_debug_rx_buf` † | Prints the receive ring. | nothing |
| `print_rx_buff` † | Prints the receive ring, shorter. | nothing |
