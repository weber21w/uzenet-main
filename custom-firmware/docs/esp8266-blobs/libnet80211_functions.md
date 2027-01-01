# `libnet80211.a`: every function

One line for each of the 441 functions, static ones included. How the parts work together is in [libnet80211.md](libnet80211.md); this page is for looking up a name you met in a crash dump, a map file or a call.

- **†** means the function is not in our firmware: nothing we build uses it, so the linker leaves it out. 327 of the 441 are in the image.
- "Called by" covers the eight closed libraries, the open SDK, ESP-AT and our own firmware. "nothing" means no caller in any of them. A function that is only passed on as a callback or placed in a table also shows "nothing"; the description then says what runs it.
- Channel, key and settings terms are explained in the topic page. "Off channel" means the radio is away from its home channel, for example during a scan.

## Bugs and surprises

All read from the release library, none tried on a console. **"In our image" does not mean we hit it**; the last column says what it means for us.

| Function | Problem | What to do |
|---|---|---|
| `ieee80211_crypto_aes_128_cmac_decrypt` | With protected management frames (PMF) in use, broadcast goodbyes carry an 8-byte signature. This compares 16 bytes, so even a correct signature counts as different, and **every signed broadcast goodbye is dropped, genuine or forged** | Nothing. We notice the lost access point by its missing beacons instead, in about 8.5 s. `AT+CWJAP` leaves PMF off unless asked |
| same | When it refuses a goodbye early (no signature, or an old number), it frees a pointer it never set. That is the caller's pointer to the received frame. Depending on the bytes in front of the frame, nothing happens or **the heap is damaged** *(derived)* | Only possible with PMF in use |
| `sta_send_sa_query_req`, `sta_send_sa_query_resp` | Write through a null pointer when no management buffer is free | Only possible with PMF in use |
| `esp_wifi_send_mgmt_frm_internal` † | Same | Not used by us |
| `ieee80211_setup_robust_mgmtframe` | If the key is missing, a frame that should be encrypted is sent in the clear, with no error | Only with PMF in use |
| `esp_wifi_get_channel` † | Never writes the second-channel argument, although it returns `ESP_OK`. Crashes on a null pointer, although the header promises an error | Set the second variable yourself first |
| `esp_wifi_restart` † | Only **stops** the interfaces | Use `esp_wifi_stop()` and `esp_wifi_start()` |
| `esp_wifi_restore` † | Stops Wi-Fi first and gives up if that fails, so it returns `0x3002` and restores nothing when Wi-Fi is not started | Call it while Wi-Fi is running |
| `esp_wifi_set_vendor_ie_cb` † | Refuses a null pointer, so a callback cannot be removed | Ignore the calls in your own callback |
| `esp_wifi_ap_deauth_internal` | Empty, but returns success. The open WPA code calls it to disconnect a soft-AP client whose key handshake timed out | That client stays until the 300 s silence check removes it |
| `esp_wifi_set_appie_internal` | Storing an element again loses the old copy (a small memory leak). Unknown types return success | Does not happen in our build: the only repeated caller needs `CONFIG_WPA_11KV_SUPPORT`, which is off |
| `ht_recv_action_ba_addba_request` | Asking twice for the same traffic class loses 40 bytes and one of 4 slots. With WPA3, or without memory, it refuses but still keeps the slot until we disconnect | Does not happen in our build: `CONFIG_ESP8266_WIFI_AMPDU_RX_ENABLED` is off |
| `ieee80211_regdomain_update` | Ignores a country element that lists two or more channel groups | We then stay on the default, channels 1-13 |
| `esp_wifi_scan_get_ap_records` | Frees the whole result list even if you asked for fewer. Uses only the low 8 bits of the number: 256 counts as 0 | Ask once, with a large enough array (255 at most) |
| `esp_wifi_get_protocol`, `esp_wifi_set_protocol` | Station and soft-AP share one setting; the interface argument is only checked | Expect both to change |
| `esp_wifi_set_protocol` | Asked for 802.11n on an interface that the current mode does not have, it saves the setting, **stops Wi-Fi, leaves it stopped** and returns `0x3004`. `esp_wifi_start()` then does nothing, because Wi-Fi still counts as started | Name an interface that exists. To recover: `esp_wifi_stop()`, then `esp_wifi_start()` |
| `ieee80211_freedom_output` † | Automatic numbering is one too low: a raw frame repeats the number of the normal frame before it. Several raw frames in a row still get different numbers | Harmless unless you also set the "retry" bit |
| `esp_wifi_80211_tx` † | Every failure except a missing interface (`0x3004`) becomes -1. The reason (list below) is lost | Wait for the "sent" callback before the next frame |
| `esp_wifi_set_auto_connect` † | Saves the setting, but nothing acts on it: the station never connects by itself | Call `esp_wifi_connect()` |
| `wifi_station_get_auto_connect` †, `wifi_station_set_auto_connect` †, `esp_wifi_clear_fast_connect` †, `esp_wifi_set_bandwidth` † | Do nothing | |

**Not a bug, although it looks like one:** the soft-AP key calculation sets the CPU to 160 MHz and then to 80. `esp_set_cpu_freq()` counts its callers, so a console that already runs at 160 MHz stays there.

## Error codes

| Code | Meaning |
|---:|---|
| `0x101` | Out of memory |
| `0x102` | Bad argument |
| `0x3001` | Wi-Fi not initialised |
| `0x3002` | Not started |
| `0x3003` | Not stopped |
| `0x3004` | Wrong interface |
| `0x3005` | Not allowed in this mode |
| `0x3006` | Busy, or wrong state |
| `0x3007` | Interface missing, or sniffer mode is on |
| `0x3008` | Settings problem |
| `0x3009` | Bad MAC address |
| `0x300C` | Timed out |
| `0x300F` | Not connected |

`ieee80211_freedom_output` has its own: -1 no buffer, -2 frame type not allowed or marked encrypted, -3 null pointer or not 24-1,400 bytes, -4 the previous frame has not left yet.

## API: start, stop, mode (`ieee80211_api.o`)

Unless noted, these return an error code from the list above. Most of them mask interrupts while they work; see section 11 of the topic page.

| Function | What it does | Called by |
|---|---|---|
| `esp_wifi_init_internal` | Body of `esp_wifi_init()`. Checks the configuration, loads the saved settings, attaches every part of the Wi-Fi libraries and calibrates the radio. | SDK `esp_wifi.c` |
| `wifi_menuconfig_init` | Checks and copies `wifi_init_config_t`. Wrong magic number or a buffer count out of range gives `0x102`. | `esp_wifi_init_internal` |
| `esp_wifi_deinit_internal` | Closes the saved settings and clears two flags. Frees nothing else. `0x3003` while Wi-Fi runs. | SDK `esp_wifi.c` |
| `esp_wifi_start` | Starts the interfaces of the current mode. | `at_setup_cmd_cwmode`; AT `at_web_server_cmd.c`, our `un_coproc.inc` and 1 more open files |
| `esp_wifi_stop` | Ends ESP-NOW, then stops station and soft-AP. `0x3002` if not started. | `at_nvm_restore`, `at_setup_cmd_cwmode` and 3 more; SDK `esp_fast_boot.c`, our `un_coproc.inc` |
| `esp_wifi_restart` † | **Only stops** the interfaces, see above. | nothing |
| `esp_wifi_restore` † | Stops Wi-Fi and puts the settings back to their defaults. **Has a trap**, see above. | nothing |
| `esp_wifi_set_mode` | Changes between station, soft-AP and both: creates or frees the interfaces and starts them again. | `at_nvm_init`, `at_setup_cmd_cwmode`; our `un_lan_room.inc`, our `un_sys_ctl.inc` and 2 more open files |
| `esp_wifi_get_mode` | Reads the mode. Does not check whether Wi-Fi is initialised. | `at_exe_cmd_Cwlif`, `at_exe_cmd_cifsr` and 20 more; AT `at_web_server_cmd.c`, SDK `esp_wifi.c` and 3 more open files |
| `esp_wifi_get_state` † | 0 none, 1 initialised, 2 started. | SDK `esp_sleep.c` |
| `esp_wifi_set_storage` | 0 saves settings to flash, 1 keeps them in RAM only. | `at_nvm_init`, `at_setup_cmd_sysstore`; our `un_at17_xtensa.S`, our `un_lan_room.inc` and 4 more open files |
| `esp_wifi_ipc_internal` | Would run a function in the Wi-Fi task. In this library it simply calls it in the caller's own task. | `esp_wifi_get_inactive_time`, `esp_wifi_internal_issue_disconnect` and 1 more; SDK `wpa_auth.c` |
| `esp_wifi_internal_set_log_level` | Stores the log level. | SDK `esp_wifi.c` |
| `esp_wifi_internal_set_log_mod` | Stores which modules log. | SDK `esp_wifi.c` |
| `esp_wifi_internal_get_log` † | Reads both. | nothing |
| `esp_wifi_get_event_mask` | Reads the event mask. | `hostap_input` |
| `esp_wifi_set_event_mask` † | Stores it. Only the soft-AP "probe request received" event looks at it. | nothing |

## API: station (`ieee80211_api.o`)

| Function | What it does | Called by |
|---|---|---|
| `esp_wifi_connect` | Starts the scan that leads to a connection. Returns before it is done. | `at_wifi_connect`, `esp_wifi_set_protocol` and 1 more; our `un_coproc.inc`, our `un_lan_room.inc` and 4 more open files |
| `esp_wifi_disconnect` | Cancels a scan, says goodbye, stops the station timers. `0x3007` in sniffer mode. | `at_wifi_disconnect`, `esp_wifi_set_promiscuous` and 2 more; our `un_lan_room.inc`, our `un_sys_ctl.inc` and 3 more open files |
| `esp_wifi_sta_get_ap_info` | Name, address, channel, signal, security and protocol of our access point. `0x300F` if not connected. | `at_query_cmd_cwjap`; our `un_diagnostics.inc`, our `un_lan_room.inc` and 3 more open files |
| `esp_wifi_get_ap_rssi` | Its averaged signal in dBm, or 0 if not connected. | SDK `esp_wifi.c` |
| `esp_wifi_set_auto_connect` † | Saves the setting. **Nothing acts on it**, see above. | nothing |
| `esp_wifi_get_auto_connect` † | Reads that. | nothing |
| `esp_wifi_send_deauth_local` | Passes a reason to `esp_wifi_deauthenticate_internal`. | `esp_wifi_internal_issue_disconnect` |
| `esp_wifi_internal_issue_disconnect` | Same, for the open WPA code. | SDK `wpa.c` |
| `wifi_station_set_config_local_2` | Second half of setting a station configuration: updates the list of 5 saved networks and writes everything that changed. | `esp_wifi_set_config` |
| `wifi_station_save_ap_channel` | Saves the channel we connected on, also in the saved-network list. | `cnx_auth_done` |
| `esp_wifi_set_sta_rx_probe_req` † | Callback for probe requests the station hears. | nothing |
| `esp_wifi_sta_wpa2_ent_enable_internal` † | Turns WPA2-Enterprise on. | SDK `esp_wpa2.c` |
| `esp_wifi_sta_wpa2_ent_disable_internal` † | Turns it off. | SDK `esp_wpa2.c` |
| `wifi_wpa2_is_started` | 1 if WPA2-Enterprise is on. | `cnx_do_handoff` |
| `esp_wifi_clear_fast_connect` † | Empty. | nothing |

## API: soft-AP (`ieee80211_api.o`)

| Function | What it does | Called by |
|---|---|---|
| `esp_wifi_deauth_sta` | Disconnects one client by number, or all with 0. Sends two goodbyes: disassociation (reason 4) and deauthentication (reason 2). | `at_exe_cmd_cwqif`, `at_setup_cmd_cwqif`, `scan_done` |
| `esp_wifi_ap_get_sta_list` | Address, signal and protocol of each client. | `at_exe_cmd_Cwlif`, `esp_at_wifi_event_handler`; AT `at_web_server_cmd.c` |
| `wifi_softap_deauth` † | Older version, by MAC address. A null pointer means everyone. | nothing |
| `wifi_softap_set_default_ssid` | If no name is set, uses `ESP_` and the last 3 bytes of the MAC address. | `esp_wifi_set_config` |

## API: scan (`ieee80211_api.o`)

| Function | What it does | Called by |
|---|---|---|
| `esp_wifi_scan_start` | Starts a scan. When asked to wait, checks every 100 ms and gives up with `0x300C` after the time from the next function. | `at_wifi_scan_start`; our `un_lan_room.inc`, SDK `manager.c` and 1 more open files |
| `get_total_scan_time` | Longest time a scan may take, in units of 100 ms: channel times, 30 ms per channel at home if we are connected or host, plus 200 ms, plus **500 ms per channel** of slack. | `esp_wifi_scan_start` |
| `esp_wifi_scan_stop` | Cancels a scan. | our `un_feature_policy.c` |
| `esp_wifi_scan_get_ap_num` | Number of networks found, capped by the SDK's limit (`CONFIG_SCAN_AP_MAX`). | `at_cwlap_response`; our `un_lan_room.inc`, SDK `manager.c` |
| `esp_wifi_scan_get_ap_records` | Sorts the results by signal, copies them out and frees them. Interrupts are masked throughout. | `at_cwlap_response`; AT `at_web_server_cmd.c`, our `un_lan_room.inc` and 2 more open files |
| `wifi_station_scan` | Marks the scan as asked for by the user and starts it. -1 without a station or in sniffer mode. | `esp_wifi_scan_start` |

## API: settings (`ieee80211_api.o`)

`esp_wifi_set_*` calls save to flash when storage is `FLASH`.

| Function | What it does | Called by |
|---|---|---|
| `esp_wifi_set_config` | Stores a station or soft-AP configuration. For a soft-AP it also calculates the WPA2 key and restarts it. | `at_conn_wpa2_enterprise`, `at_setup_cmd_cwjap` and 3 more; AT `at_web_server_cmd.c`, our `un_lan_room.inc` and 6 more open files |
| `esp_wifi_get_config` | Reads one. For a soft-AP, bad values come back corrected: default name, channel in range, at most 8 clients, beacon interval 100. | `at_exe_cmd_cwjap`, `at_query_cmd_cwjap` and 8 more; our `un_diagnostics.inc`, our `un_sys_ctl.inc` and 3 more open files |
| `esp_wifi_set_protocol` | 1 = 802.11b, 3 = b/g, 7 = b/g/n; nothing else is accepted. Restarts the interfaces and reconnects. **Has a trap**, see above. | `at_setup_cmd_cwapproto`, `at_setup_cmd_cwstaproto`; our `un_network_bench.inc`, SDK `manager.c` |
| `esp_wifi_get_protocol` | Reads it. | `at_query_cmd_cwapproto`, `at_query_cmd_cwstaproto`; our `un_diagnostics.inc`, our `un_network_bench.inc` |
| `esp_wifi_set_country` | Sets country, channel range and policy. Restarts the interfaces if their channel is no longer allowed. | `at_setup_cmd_cwcountry`; AT `at_default_config.c` |
| `esp_wifi_get_country` | Reads it. | `at_query_cmd_cwcountry` |
| `esp_wifi_set_mac` | Changes a MAC address and restarts that interface. Refuses multicast addresses, and the other interface's address. | `at_nvm_init`, `at_setup_cmd_cipapmac`, `at_setup_cmd_cipstamac` |
| `esp_wifi_get_mac` | Reads one. | `at_exe_cmd_cifsr`, `at_query_cmd_cipapmac` and 17 more; SDK `smartconfig_ack.c`, our `un_sys_ctl.inc` and 1 more open files |
| `esp_wifi_set_channel` † | Moves the radio. Returns -1 when the station is busy, a scan runs or the soft-AP has clients. | nothing |
| `esp_wifi_get_channel` † | Current channel. **Has a bug**, see above. | nothing |
| `esp_wifi_set_bandwidth` † | Empty; the chip only does 20 MHz. | our `un_network_bench.inc` |
| `esp_wifi_get_bandwidth` † | Always 20 MHz. | our `un_network_bench.inc` |
| `esp_wifi_set_max_tx_power` | Transmit power limit in units of 0.25 dBm. | `esp_at_wifi_cmd_regist`; AT `at_default_config.c` |
| `esp_wifi_get_max_tx_power` | Reads it. | `esp_at_wifi_cmd_regist`; AT `at_default_config.c`, SDK `esp_common.c` |
| `esp_wifi_set_ps` | Power save 0-3. | `at_modem_sleep`; our `un_net.inc` |
| `esp_wifi_get_ps` | Reads it. | `at_check_ps_mode_is_none`, `at_query_cmd_sleep`; our `un_diagnostics.inc`, our `un_net.inc` |
| `esp_wifi_set_inactive_time` † | Seconds of silence before a connection counts as lost. | our `un_network_bench.inc` |
| `esp_wifi_set_inactive_time_local` † | Its body: 3 or more for the station, 10 or more for the soft-AP. | `esp_wifi_set_inactive_time` |
| `esp_wifi_get_inactive_time` | Reads it. | our `un_diagnostics.inc` |
| `esp_wifi_get_inactive_time_local` | Its body. | `esp_wifi_get_inactive_time` |
| `esp_wifi_get_tsf_time` † | Low 32 bits of the Wi-Fi clock; see the bug list in [libpp_functions.md](libpp_functions.md). | SDK `esp_scan.c` |

## API: sniffer mode and raw frames (`ieee80211_api.o`)

| Function | What it does | Called by |
|---|---|---|
| `esp_wifi_set_promiscuous` † | Turns sniffer mode on or off. Station-only mode is required, and the station is disconnected first. | nothing |
| `esp_wifi_get_promiscuous` † | Reads that. | SDK `esp_wps.c` |
| `esp_wifi_set_promiscuous_rx_cb` † | Callback for sniffed frames. | nothing |
| `esp_wifi_set_promiscuous_filter` † | Which frame kinds to sniff. | nothing |
| `esp_wifi_get_promiscuous_filter` † | Reads that. | nothing |
| `esp_wifi_set_promiscuous_ctrl_filter` † | Which control frames to sniff. | nothing |
| `esp_wifi_get_promiscuous_ctrl_filter` † | Reads that. | nothing |
| `wifi_promiscuous_set_mac` † | Sniff only frames for this address. Works only while sniffing. | nothing |
| `esp_wifi_80211_tx` † | Sends a complete frame you built. `0x3004` without that interface, otherwise 0 or -1. | nothing |
| `wifi_register_send_pkt_freedom_cb` † | Callback when such a frame has left. | nothing |
| `wifi_unregister_send_pkt_freedom_cb` † | Removes it. | nothing |
| `esp_wifi_send_mgmt_frm_internal` † | Sends a management frame for the open WPA code. **Has a bug**, see above. | SDK `esp_common.c` |

## API: extra data in management frames (`ieee80211_api.o`)

| Function | What it does | Called by |
|---|---|---|
| `esp_wifi_set_vendor_ie` † | Adds or removes a vendor element: 5 frame types, 2 slots each. Remove the old one before setting a new one. | nothing |
| `esp_wifi_set_vendor_ie_cb` † | Callback for vendor elements we receive. **Cannot be removed**, see above. | nothing |
| `wifi_get_vnd_ie` † | Reads a slot. | nothing |
| `wifi_set_user_ie` † | Older version with Espressif's own element format. | nothing |
| `wifi_get_user_ie` † | Reads it. | nothing |
| `wifi_register_user_ie_manufacturer_recv_cb` † | Callback for that format. | nothing |
| `wifi_unregister_user_ie_manufacturer_recv_cb` † | Removes it. | nothing |

## API: older calls (`ieee80211_api.o`)

Kept from the non-RTOS SDK.

| Function | What it does | Called by |
|---|---|---|
| `wifi_set_user_fixed_rate` † | Fixes the transmit rate. Mode 0-3, rate up to 31; -1 for a bad rate, -2 for a bad mode. | nothing |
| `wifi_get_user_fixed_rate` † | Reads it. | nothing |
| `wifi_set_user_sup_rate` † | Slowest and fastest rate to announce: 0-3 for 802.11b, 0-11 otherwise. | nothing |
| `wifi_set_user_limit_rate_mask` † | Which interfaces the next call applies to, 0-3. Returns 1 if accepted. | nothing |
| `wifi_get_user_limit_rate_mask` † | Reads it. | nothing |
| `wifi_set_user_rate_limit` † | Limits the rates that rate control may pick. | nothing |
| `wifi_station_get_connect_status` † | Connection state in the old numbering; 255 without a station. | nothing |
| `wifi_station_get_ap_info` † | Copies the list of saved networks and returns how many. | nothing |
| `wifi_station_get_current_ap_id` † | Which of them is in use. | nothing |
| `wifi_station_ap_check` † | 1 if a saved-network number may be used. | `wifi_station_ap_change` |
| `wifi_station_ap_change` † | Switches to another saved network and reconnects. | nothing |
| `wifi_station_get_auto_connect` † | Always 0. | nothing |
| `wifi_station_set_auto_connect` † | Does nothing and returns 1. | nothing |
| `system_get_checksum` † | XOR of all bytes, starting from `0xEF`. | nothing |

## Links to the WPA code (`ieee80211_supplicant.o`)

Small functions that the open `wpa_supplicant` component calls. Most only read or store one value.

| Function | What it does | Called by |
|---|---|---|
| `esp_wifi_register_wpa_cb_internal` | Stores the table of WPA callbacks. | SDK `esp_wpa_main.c` |
| `esp_wifi_unregister_wpa_cb_internal` | Frees it. | `esp_wifi_register_wpa_cb_internal`; SDK `esp_wpa_main.c` |
| `esp_wifi_register_wpa2_cb_internal` † | Same for WPA2-Enterprise. | SDK `esp_wpa2.c` |
| `esp_wifi_unregister_wpa2_cb_internal` † | Frees it. | `esp_wifi_register_wpa2_cb_internal`; SDK `esp_wpa2.c` |
| `esp_wifi_set_wps_cb_internal` † | Same for WPS. | SDK `esp_wps.c` |
| `esp_wifi_register_tx_cb_internal` | Callback when a certain kind of frame has been sent. | SDK `esp_wpa_main.c` |
| `esp_wifi_register_frame_internal` † | Which received management frames to pass to the WPA code. | SDK `esp_common.c`, SDK `esp_scan.c` |
| `esp_wifi_auth_done_internal` | "Keys are set": finishes the connection (`cnx_auth_done`). | SDK `esp_wpa_main.c` |
| `esp_wifi_deauthenticate_internal` | Says goodbye to the access point with a reason and goes idle. | `esp_wifi_send_deauth_local`; SDK `esp_wpa_main.c` |
| `esp_wifi_sta_send_mgmt_internal` | Sends that goodbye. | `esp_wifi_deauthenticate_internal` |
| `esp_wifi_ap_deauth_internal` | **Empty**, see above. | SDK `wpa_auth.c` |
| `esp_wifi_wpa_ptk_init_done_internal` | Marks a soft-AP client as fully connected. | SDK `wpa_auth.c` |
| `esp_wifi_set_sta_key_internal` | Installs a station key. | SDK `esp_wpa_main.c` |
| `esp_wifi_get_sta_key_internal` | Reads one back. | SDK `esp_wpa_main.c` |
| `esp_wifi_set_ap_key_internal` | Installs or removes a soft-AP key. | SDK `wpa_auth.c` |
| `ppInstallKey` | Does the work for the station: allocates a 160-byte key record and writes the hardware slot. New group keys alternate between two slots. | `cnx_connect_op`, `esp_wifi_set_sta_key_internal` |
| `wifi_init_key` | Resets the 17 replay counters of a key. | `esp_wifi_set_ap_key_internal`, `ppInstallKey` |
| `esp_wifi_set_igtk_internal` | Stores the key that signs broadcast management frames (key 4 or 5). Station only. | SDK `wpa.c` |
| `ieee80211w_get_igtk_from_keyidx` | Finds that key by number. | `ieee80211_crypto_aes_128_cmac_decrypt`, `ieee80211_crypto_aes_128_cmac_encrypt` |
| `ieee80211w_get_active_igtk_key_id` | Number of the active one, `0xFFFF` if none. | `ieee80211_crypto_aes_128_cmac_encrypt`, `sta_input` |
| `esp_wifi_set_appie_internal` | Stores an element for our connection requests: 3 WPA, 4 RSN, 5 and 6 WPS, 11 radio measurement. **Can leak**, see above. | SDK `esp_common.c`, SDK `esp_hostap.c` and 2 more open files |
| `esp_wifi_get_appie_internal` † | Reads one of the first four. | SDK `esp_wps.c` |
| `esp_wifi_unset_appie_internal` | Frees one. | SDK `esp_hostap.c`, SDK `esp_wps.c` |
| `esp_wifi_get_macaddr_internal` | `esp_wifi_get_mac` with 0 or -1 as result. | SDK `esp_hostap.c`, SDK `esp_scan.c` and 4 more open files |
| `esp_wifi_get_assoc_bssid_internal` † | Address of our access point, or -1. | SDK `esp_common.c`, SDK `esp_wpa2.c` and 1 more open files |
| `esp_wifi_sta_is_running_internal` | 1 if connected. | SDK `wpa.c` |
| `esp_wifi_sta_prof_is_wpa_internal` | 1 if we joined with WPA. | SDK `esp_wpa_main.c` |
| `esp_wifi_sta_prof_is_wpa2_internal` | 1 for WPA2. | SDK `esp_wpa_main.c`, SDK `wpa.c` |
| `esp_wifi_sta_prof_is_wpa3_internal` | 1 for WPA3. | `ht_recv_action_ba_addba_request`; SDK `esp_wpa_main.c` |
| `esp_wifi_sta_pmf_enabled` | 1 if protected management frames are in use. | `mt_set_lmk`; SDK `wpa.c` |
| `esp_wifi_sta_get_prof_authmode_internal` | Security type of the connection. | SDK `esp_wpa_main.c`, SDK `wpa.c` |
| `esp_wifi_sta_get_prof_ssid_internal` | Network name. | SDK `bss.c`, SDK `esp_common.c` and 2 more open files |
| `esp_wifi_sta_get_prof_password_internal` | Password. | `cnx_bss_alloc`, `cnx_do_handoff`; SDK `esp_wpa3.c`, SDK `esp_wpa_main.c` and 1 more open files |
| `esp_wifi_sta_get_prof_pmk_internal` † | WPA key made from both. | nothing |
| `esp_wifi_sta_get_ap_info_prof_pmk_internal` | The same key, in the saved-network list. | SDK `wpa.c` |
| `esp_wifi_sta_update_ap_info_internal` | Saves that list. | SDK `wpa.c` |
| `esp_wifi_sta_get_reset_param_internal` | Reads the flag "key must be calculated again". | SDK `wpa.c` |
| `esp_wifi_sta_set_reset_param_internal` | Sets it. | SDK `wpa.c` |
| `esp_wifi_sta_get_pairwise_cipher_internal` | Cipher for traffic to us. | SDK `esp_wpa_main.c` |
| `esp_wifi_sta_get_group_cipher_internal` | Cipher for broadcasts. | SDK `esp_wpa_main.c` |
| `esp_wifi_sta_get_mgmt_group_cipher` | Cipher for signed broadcast management frames; 6 if used, else 0. | SDK `wpa.c` |
| `esp_wifi_sta_get_spp_enable` | Reads one flag of the access point (SPP A-MSDU, going by the name). | `ic_set_key` |
| `esp_wifi_sta_is_ap_notify_completed_rsne_internal` | 1 if the access point sent its full security element. | SDK `wpa.c` |
| `esp_wifi_enable_sta_privacy_internal` † | Marks the station as encrypted. | SDK `esp_wps.c` |
| `esp_wifi_disarm_sta_connection_timer_internal` † | Stops the connection timer, so WPS can take longer. | SDK `esp_wps.c` |
| `esp_wifi_ap_get_prof_ap_ssid_internal` | Soft-AP name. | SDK `esp_hostap.c` |
| `esp_wifi_ap_get_prof_password_internal` | Soft-AP password. | SDK `esp_hostap.c` |
| `esp_wifi_ap_get_prof_authmode_internal` | Soft-AP security type. | SDK `esp_hostap.c` |
| `esp_wifi_ap_get_prof_pmk_internal` † | Soft-AP key. | nothing |
| `esp_wifi_get_hostap_private_internal` | The WPA code's own data for the soft-AP. | SDK `wpa_auth.c`, SDK `esp_wpa_main.c` |
| `esp_wifi_get_user_init_flag_internal` † | 1 if Wi-Fi is started. | SDK `esp_wps.c` |
| `esp_wifi_get_ic_mode` † | Sniffer flag. | nothing |
| `esp_wifi_set_ic_mode` † | Sets the flag only. | nothing |
| `esp_wifi_promiscuous_scan_start` † | Starts the scan WPS uses. | SDK `esp_wps.c` |
| `esp_wifi_get_wps_type_internal` † | WPS type. | SDK `esp_wps.c` |
| `esp_wifi_set_wps_type_internal` † | Sets it. | SDK `esp_wps.c` |
| `esp_wifi_get_wps_status_internal` † | WPS state. | SDK `esp_wps.c` |
| `esp_wifi_set_wps_status_internal` † | Sets it. | SDK `esp_wps.c` |
| `esp_wifi_set_wps_start_flag_internal` † | Marks WPS as running. | SDK `esp_wps.c` |
| `wifi_wps_is_started` | Reads that. | `cnx_do_handoff` |
| `esp_wifi_set_wpa2_ent_state_internal` † | Stores the WPA2-Enterprise state. | SDK `esp_wpa2.c` |
| `esp_wifi_is_rm_enabled_internal` † | 1 if radio measurement (802.11k) is on in the configuration. | SDK `esp_common.c` |
| `esp_wifi_is_btm_enabled_internal` † | 1 if roaming advice (802.11v) is on. | SDK `esp_common.c` |
| `esp_wifi_set_rssi_threshold` † | Signal level that triggers a one-time "weak signal" event. | nothing |

## Saved settings (`ieee80211_nvs.o`)

39 settings, numbered 0-38. The defaults are in the topic page.

| Function | What it does | Called by |
|---|---|---|
| `wifi_nvs_init` | Clears the settings in RAM, opens the flash storage and loads them. Runs once. | `esp_wifi_init_internal` |
| `wifi_nvs_deinit` | Closes the flash storage. | `esp_wifi_deinit_internal` |
| `wifi_nvs_load` | Reads every setting from flash, or uses its default. With 1 it writes the defaults instead. | `wifi_nvs_init`, `wifi_nvs_restore` |
| `wifi_nvs_set` | Stores one setting in RAM and, if asked, in flash at once. | `cnx_auth_done`, `esp_wifi_set_auto_connect`, `esp_wifi_set_config` and 9 more |
| `wifi_nvs_get` | Pointer to the settings in RAM. | `esp_wifi_get_config`, `esp_wifi_set_auto_connect`, `wifi_station_save_ap_channel` and 2 more |
| `wifi_nvs_commit` | Calls `nvs_commit()`, a placeholder in this SDK. | `esp_wifi_set_auto_connect`, `esp_wifi_set_config`, `esp_wifi_set_country` and 6 more |
| `wifi_nvs_restore` † | Writes all defaults. | `esp_wifi_restore` |
| `wifi_nvs_sta_restore` † | Empty. | nothing |
| `wifi_nvs_ap_restore` † | Empty. | nothing |
| `wifi_nvs_validate_ap_num` | Start-up check: at most 5 saved networks. | `wifi_nvs_load` |
| `wifi_nvs_validate_sta_listen_interval` | Start-up check: a blank listen interval becomes 0. | `wifi_nvs_load` |
| `wifi_nvs_validate_sta_password` | Start-up check: a password of all `0xFF` (blank flash) becomes empty. | `wifi_nvs_load` |
| `wifi_nvs_validate_ap_ssid` | Start-up check: a missing soft-AP name gets the default. | `wifi_nvs_load` |
| `wifi_nvs_validate_ap_password` | Start-up check: a blank soft-AP password becomes empty. | `wifi_nvs_load` |
| `wifi_nvs_validate_ap_chan` | Start-up check: a soft-AP channel out of range becomes the lowest one. | `wifi_nvs_load` |
| `wifi_nvs_validate_ap_pmk` | Start-up check: calculates a missing soft-AP key, which takes the full 4,096 rounds. | `wifi_nvs_load` |
| `wifi_nvs_validate_country` | Start-up check: a bad country becomes CN, channels 1-13. | `wifi_nvs_load` |
| `wifi_nvs_get_sta_listen_interval` | Reads the listen interval. | `pm_attach`, `pm_wifi_connected` |
| `wifi_get_ap_chan` † | Soft-AP channel. | nothing |
| `wifi_set_default_ssid` | Fills in the default soft-AP name. | `wifi_nvs_validate_ap_ssid` |
| `ieee80211_nvs_set_default_ssid` † | Same, from a given MAC address. | nothing |
| `ieee80211_adjust_2nd_chan` † | Empty. | nothing |

## Station (`ieee80211_sta.o`)

Station state: 0 idle, 2 authenticating, 3 associating, 5 running.

| Function | What it does | Called by |
|---|---|---|
| `wifi_station_start` | Turns the station on, sends the "started" event and checks the saved key. **Does not connect.** | `esp_wifi_set_country`, `esp_wifi_set_mac`, `esp_wifi_set_mode` and 2 more |
| `wifi_station_stop` | Disconnects, turns it off, sends the "stopped" event and tells the WPA code. | `esp_restart`, `esp_wifi_restart`, `esp_wifi_set_country` and 4 more |
| `sta_input` | Handles every frame the station receives: beacons, answers to our requests, goodbyes, data. Drops repeats and unencrypted data. | `ppTask` |
| `sta_rx_eapol` | Passes key-exchange frames to the WPA code. | `sta_input` |
| `ieee80211_sta_new_state` | Moves between the states above. Sends the request that belongs to the new state; on going idle it cleans up and sends the "disconnected" event. | `cnx_assoc_timeout`, `cnx_auth_timeout`, `cnx_handshake_timeout` and 6 more |
| `ieee80211_parse_wmeparams` | Reads the queue settings from a beacon. Returns -1 if the element is wrong. | `cnx_update_bss_more`, `sta_input` |
| `ieee80211_wme_standard_ac_to_esp_ac` | Queue number in the standard to queue number in this chip. | `ieee80211_parse_wmeparams` |
| `wifi_pmk_is_valid` | 0 if the stored key is blank (all `0xFF`). | `esp_wifi_set_config`, `wifi_station_start` |
| `ieee80211_setup_pmf` | Registers the four "are we still connected?" (SA query) functions below. | `wifi_mode_set` |
| `sta_try_sa_query_process_timeout` | Sends an SA query after an unsigned goodbye, and again every 205 ms. | `sta_input`, `sta_try_sa_query_process_timeout` |
| `sta_sa_query_process_timeout` | After 1.02 s: carries on if an answer came, otherwise disconnects. | `sta_try_sa_query_process_timeout` |
| `sta_send_sa_query_req` | Builds the question and marks it for encryption. **Has a bug**, see above. | nothing |
| `sta_send_sa_query_resp` | Builds the answer. Same bug. | nothing |
| `sta_recv_sa_query_req` | Answers one from the access point. | nothing |
| `sta_recv_sa_query_resp` | Notes that ours was answered. | nothing |
| `sta_action_output` | Sets the rate of such a frame and sends it. | `sta_send_sa_query_req`, `sta_send_sa_query_resp` |

## Connection manager: finding an access point (`wl_cnx.o`)

Up to 3 candidates are kept, 392 bytes each. A candidate's score is its signal with past success counted.

| Function | What it does | Called by |
|---|---|---|
| `cnx_attach` | Clears the manager and registers its "probe sent" callback. | `esp_wifi_init_internal` |
| `cnx_sta_connect_cmd` | Starts the scan for `esp_wifi_connect()`: saved or fixed channel first. | `esp_wifi_connect` |
| `cnx_sta_scan_cmd` | Starts a scan for `esp_wifi_scan_start()`: name, address, channel and times. | `esp_wifi_promiscuous_scan_start`, `wifi_station_scan` |
| `cnx_start_handoff_cb` | Runs when the scan ends; starts connecting. | `cnx_sta_connect_cmd` |
| `cnx_do_handoff` | Picks the best candidate and connects. With none left, reports 201, 205 or 15 and switches the radio off. | `cnx_connect_next_ap`, `cnx_start_handoff_cb` |
| `cnx_connect_next_ap` | Tries the next candidate, if there is one. | `ieee80211_sta_new_state` |
| `cnx_connect_to_bss` | Connects to one. If a soft-AP is on another channel, it announces the move in 3 beacons first. | `cnx_csa_fn`, `cnx_do_handoff` |
| `cnx_connect_op` | Runs once the radio is on the right channel: sends the first request. | `cnx_connect_to_bss` |
| `cnx_bss_alloc` | Takes a slot for a new candidate. Refuses weak signals, weak security, blacklisted access points, and open ones when a password is set. | `scan_parse_beacon` |
| `cnx_update_bss` | Copies address, channel and rates from a beacon. | `scan_parse_beacon` |
| `cnx_update_bss_more` | Copies the rest: beacon interval, clock, queue settings, rates. | `scan_parse_beacon` |
| `cnx_add_rc` | Puts a candidate in the sorted list. | `scan_parse_beacon` |
| `cnx_remove_rc` | Takes one out. | `cnx_bss_alloc`, `cnx_rc_update_state_metric`, `cnx_sta_leave` and 1 more |
| `cnx_remove_all_rc` | Empties the list. | `cnx_do_handoff` |
| `cnx_rc_search` | Finds one by address. | `cnx_probe_rc_tx_cb`, `scan_parse_beacon` |
| `cnx_cal_rc_util` | Calculates the score. | `cnx_bss_alloc`, `cnx_do_handoff` |
| `cnx_rc_update_rssi` | Smooths the signal: 13/16 old, 3/16 new. | `hostap_input`, `scan_parse_beacon` |
| `cnx_rc_update_state_metric` | Changes the success value, 0-10 (15 for the current access point). At 0 the candidate is removed. | `cnx_probe_rc_tx_cb`, `cnx_sta_leave`, `scan_parse_beacon` |
| `cnx_probe_rc` | Sends a probe request to a candidate. | `cnx_probe_rc_tx_cb` |
| `cnx_probe_rc_tx_cb` | Runs when it was sent; lowers its success value if there was no ACK, then probes the next one. | nothing |
| `cnx_add_to_blacklist` | Skip this access point from now on. | `ieee80211_sta_new_state` |
| `cnx_check_bssid_in_blacklist` | 1 if it is on that list. | `cnx_add_to_blacklist`, `cnx_bss_alloc` |
| `cnx_clear_blacklist` | Empties it. | `cnx_auth_done`, `cnx_do_handoff`, `esp_wifi_set_config` and 1 more |

## Connection manager: staying connected (`wl_cnx.o`)

| Function | What it does | Called by |
|---|---|---|
| `cnx_sta_associated` | Association accepted: sets up rate control and starts the beacon timer and the key-handshake timer. | `ieee80211_sta_new_state` |
| `cnx_auth_done` | Connection complete: prints the "connected" line, saves channel and address, sends the event. | `esp_wifi_auth_done_internal`, `ieee80211_sta_new_state` |
| `cnx_sta_leave` | Cleans up after a connection: rate records, keys, filters, block-ACK sessions. | `ieee80211_sta_new_state` |
| `cnx_auth_timeout` | No answer to authentication: reason 2. | `ieee80211_mlme_connect_bss` |
| `cnx_assoc_timeout` | No answer to association: reason 4. | `sta_input` |
| `cnx_handshake_timeout` | Key handshake took too long: reason 204. | `cnx_sta_associated` |
| `cnx_beacon_timeout` | Beacon timer ran out: starts asking the access point. | nothing |
| `send_ap_probe` | Sends one of those probe requests and waits 500 ms. | `cnx_beacon_timeout`, `mgd_probe_send_timeout` |
| `mgd_probe_send_timeout` | If the access point answered, starts the beacon timer again. If not, asks again, or gives up after 5 with reason 200. | nothing |
| `dhcp_bind_check` | 15 s after connecting, for WEP only: changes the old-style connection status. | `cnx_auth_done` |
| `cnx_csa_fn` | Timer function. Given an access point, it connects to it; without one, it moves the home channel to where our access point said it is going. | `cnx_connect_to_bss`, `sta_input` |

## Connection manager: soft-AP clients (`wl_cnx.o`)

One 392-byte record per client. Record 0 stands for broadcasts.

| Function | What it does | Called by |
|---|---|---|
| `cnx_node_alloc` | New record, or 0 if all are taken. | `hostap_input` |
| `cnx_node_search` | Finds a client by address. A multicast address gives the broadcast record. | `addba_response_txcb`, `esp_wifi_set_ap_key_internal`, `hostap_input` and 3 more |
| `cnx_node_join` | Accepts a client: gives it the lowest free number, sends the event and the answer. Refuses with status 17 when full. | `hostap_input` |
| `cnx_node_leave` | A client is gone: sends the event, frees its number and record. | `cnx_node_join`, `esp_wifi_deauth_sta`, `hostap_handle_timer` and 3 more |
| `cnx_node_remove` | Frees its keys, held frames and record. | `cnx_node_leave` |
| `wifi_softap_staconnected_event_policy` † | Stores a flag that nothing reads. | nothing |
| `wifi_softap_toomany_deny` † | Refuses the client that is being accepted at this moment. | nothing |

## Channel manager (`wl_chm.o`)

Only one job at a time may move the radio. A job has a priority; a lower number wins.

| Function | What it does | Called by |
|---|---|---|
| `chm_init` | Clears the state, sets its two timers and goes to the home channel. | `ieee80211_ifattach` |
| `chm_acquire_lock` | Reserves the radio. An equal or better priority cancels the current owner; otherwise returns 3. | `cnx_connect_to_bss`, `cnx_csa_fn`, `scan_start` |
| `chm_release_lock` | Gives it back. | `cnx_connect_op`, `cnx_probe_rc_tx_cb`, `scan_done` |
| `chm_start_op` | Goes to a channel for a minimum and maximum time and calls a function at each end. Returns 3 if busy. | `cnx_connect_to_bss`, `cnx_csa_fn`, `cnx_probe_rc` and 1 more |
| `chm_end_op` | Ends the visit and calls the end function. | `chm_cancel_op`, `chm_end_op_timeout` |
| `chm_end_op_timeout` | Same, from the timer. | nothing |
| `chm_cancel_op` | Ends it early with status 4. | `chm_acquire_lock`, `scan_cancel` |
| `chm_return_home_channel` | Goes back to the home channel. | `cnx_probe_rc_tx_cb`, `scan_done`, `scan_op_end` |
| `chm_check_same_channel` | 1 if the radio is there. In IRAM. | `hostap_input`, `ieee80211_hostap_send_beacon`, `ieee80211_mgmt_output` and 6 more |
| `chm_get_current_channel` | Channel the radio is on. In IRAM. | `cnx_connect_to_bss`, `cnx_probe_rc`, `esp_wifi_get_channel` and 3 more |
| `chm_set_current_channel` | Retunes the radio and stores the channel number. | `chm_init`, `chm_return_home_channel`, `chm_start_op` and 3 more |

## Scan (`ieee80211_scan.o`)

Results are 92-byte heap records in a list. **Nothing limits how many are kept** while the scan runs.

| Function | What it does | Called by |
|---|---|---|
| `ieee80211_scan_attach` | Sets the defaults: 120 ms active, 360 ms listening only. | `ieee80211_ifattach` |
| `scan_start` | Starts a scan. If the radio is waking up, tries again 10 ms later. | `cnx_sta_connect_cmd`, `cnx_sta_scan_cmd`, `slp_wk_cpu_scan_wait_timout` |
| `slp_wk_cpu_scan_wait_timout` | That second try. | nothing |
| `scan_next_channel` | Goes to the next allowed channel, or finishes. | `scan_enter_oper_channel`, `scan_start` |
| `scan_op_start` | Runs on arrival: sends a probe request, unless we may only listen. | nothing |
| `scan_op_end` | Runs on leaving: goes home for 30 ms if we are connected or host, and sends the frames that waited. | nothing |
| `scan_enter_oper_channel` | Ends those 30 ms. | nothing |
| `scan_done` | Finishes: back home, results to the caller or the "scan done" event. While hosting as well, it disconnects every client if the radio is then still off the home channel; a plain scan does not cause that, because it goes home first. | `scan_next_channel`, `scan_op_end` |
| `scan_cancel` | Stops a scan without reporting. | `esp_wifi_disconnect`, `esp_wifi_scan_stop`, `scan_start` |
| `scan_parse_beacon` | Handles each beacon or probe answer: adds it to the results or to the candidates, and updates our own access point's signal. | `sta_input` |
| `scan_profile_check` | Does this access point fit our configuration? Also works out security type and ciphers. | `scan_parse_beacon` |
| `scan_check_hidden` | 1 if the name is empty or all zeros. | `scan_add_ssid`, `scan_profile_check` |
| `scan_add_ssid` | Adds one result to the list. | `scan_parse_beacon` |
| `clear_bss_queue` | Frees the list. | `scan_done`, `scan_start` |
| `scan_fill_wps_scan_ie` | Prepares a result for WPS. | `scan_parse_beacon` |
| `scan_build_chan_list` | Channels 1-14, with one moved to the front. | `cnx_sta_connect_cmd`, `cnx_sta_scan_cmd`, `scan_done` |
| `scan_prefer_chan` | Channel saved for a network name, or 1. | `cnx_sta_connect_cmd`, `cnx_sta_scan_cmd` |
| `scan_add_probe_ssid` | Name to ask for; 3 slots. | `cnx_sta_connect_cmd`, `cnx_sta_scan_cmd` |
| `scan_remove_probe_ssid` | Clears a slot. | `cnx_sta_scan_cmd` |
| `scan_add_bssid` | Look for one address only. | `cnx_sta_scan_cmd` |
| `scan_remove_bssid` | Look for any. | `cnx_sta_connect_cmd`, `cnx_sta_scan_cmd` |
| `scan_hidden_ssid` | Include hidden networks or not. | `cnx_sta_connect_cmd`, `cnx_sta_scan_cmd` |
| `scan_set_desChan` | Scan one channel only. | `cnx_sta_scan_cmd` |
| `scan_set_act_duration` | Time per channel when asking, minimum and maximum. | `cnx_sta_scan_cmd` |
| `scan_set_pas_duration` | Time per channel when only listening. | `cnx_sta_scan_cmd` |
| `scan_set_scan_id` | Number for the "scan done" event. | `esp_wifi_scan_start` |
| `scan_get_scan_id` | Reads it. | `esp_wifi_scan_start` |
| `scan_get_type` † | Current scan options. | nothing |

## Reading received frames (`ieee80211_input.o`)

| Function | What it does | Called by |
|---|---|---|
| `ieee80211_parse_beacon` | Splits a beacon or probe answer into its parts. Returns problem bits: 1 cut short, 2 bad rates, 4 too many rates, 8 bad name, `0x20` wrong channel. | `hostap_input`, `sta_input` |
| `ieee80211_parse_rsn` | Reads the WPA2/WPA3 element; decides on the ciphers and on PMF. | `scan_profile_check` |
| `ieee80211_parse_wpa` | Reads the older WPA element. | `scan_profile_check` |
| `ieee80211_match_security` | 1 if an access point still has the security we joined with. | `scan_parse_beacon` |
| `ieee80211_better_rsn_pairwise_cipher` | Compares two ciphers. | `ieee80211_parse_rsn` |
| `ieee80211_rsn_cipher_priority` | Rank of a cipher. | `ieee80211_better_rsn_pairwise_cipher` |
| `rsn_cipher` | WPA2 cipher code to our number; 32 if unknown. | `ieee80211_match_security`, `ieee80211_parse_rsn` |
| `wpa_cipher` | WPA cipher code to our number; 32 if unknown. | `ieee80211_match_security`, `ieee80211_parse_wpa` |
| `rsn_keymgmt_to_bitfield` | Key-exchange code to our bits. | `ieee80211_match_security`, `ieee80211_parse_rsn` |
| `ieee80211_is_ht_cipher` | 0 for WEP and TKIP, which 802.11n does not allow. | `cnx_update_bss_more`, `ieee80211_send_mgmt`, `sta_input` |
| `ieee80211_setup_phy_mode` | Decides between 802.11b, g and n for a peer. | `cnx_update_bss_more`, `hostap_input` |
| `ieee80211_setup_rates` | Picks the rates both sides know. | `cnx_update_bss_more`, `hostap_input`, `sta_input` |
| `ieee80211_setup_rateset` | Does nothing and returns 0. | `cnx_update_bss` |
| `ieee80211_get_phyrate` | Rate from the standard to rate number. | `ieee80211_setup_rates` |
| `ieee80211_parse_action` | Checks an action frame; -1 if too short or not from our access point. | `sta_input` |
| `ieee80211_alloc_challenge` | 128 bytes for WEP shared-key login. | `sta_input` |
| `ieee80211_decap` | Turns a Wi-Fi header into an Ethernet header, in place. | `hostap_input`, `sta_input` |
| `ieee80211_deliver_data` | Hands a packet to the network stack. When hardware buffers run short it copies the packet to the heap, or drops it if less than 6 KB is free. | `hostap_input`, `sta_input` |
| `esp_wifi_internal_reg_rxcb` | Function that takes received packets, one per interface. | SDK `tcpip_adapter_lwip.c` |
| `esp_wifi_internal_free_rx_buffer` | The network stack is done with a packet. | SDK `tcpip_adapter_lwip.c` |

## Building and sending frames (`ieee80211_output.o`)

| Function | What it does | Called by |
|---|---|---|
| `ieee80211_output_pbuf` | Sends a packet from the network stack. See section 8 of the topic page. | `hostap_input`; SDK `esp_wifi.c`, SDK `wlanif.c` |
| `ieee80211_send_setup` | Fills in addresses, sequence number and rate. | `ieee80211_beacon_alloc`, `ieee80211_mgmt_output`, `ieee80211_send_action_vendor_spec` and 5 more |
| `ieee80211_mgmt_output` | Sends a management frame, encrypted if needed. Off channel it waits in a list. | `esp_wifi_send_mgmt_frm_internal`, `ht_send_action_ba_addba`, `ieee80211_send_mgmt` and 1 more |
| `ieee80211_send_mgmt` | Builds and sends association requests and answers, authentication, and both goodbyes. | `cnx_connect_op`, `cnx_node_join`, `esp_wifi_deauth_sta` and 7 more |
| `ieee80211_send_probereq` | Probe request. Always goes out at once. | `cnx_probe_rc`, `scan_op_start`, `send_ap_probe` |
| `ieee80211_send_proberesp` | Probe answer. Thrown away when off channel. | `hostap_input` |
| `ieee80211_alloc_proberesp` | Builds it. | `ieee80211_send_proberesp` |
| `ieee80211_send_deauth` | Goodbye to a sender that is not one of our clients. | `hostap_input` |
| `ieee80211_alloc_deauth` | Builds it. | `ieee80211_send_deauth` |
| `ieee80211_send_nulldata` | Empty frame, used by the soft-AP to answer a sleeping client. | `hostap_input` |
| `ieee80211_beacon_alloc` | Builds our beacon. Sleeping clients must wake for every one (DTIM period 1). | `ieee80211_hostap_attach`, `ieee80211_hostap_send_beacon` |
| `ieee80211_freedom_output` † | Sends a raw frame. Only data, beacon, probe request, probe answer and action frames. | `esp_wifi_80211_tx` |
| `ieee80211_setup_robust_mgmtframe` | Encrypts a management frame (PMF). **Has a trap**, see above. | `ieee80211_mgmt_output` |
| `ieee80211_tx_mgt_cb` | After a protected goodbye was sent: frees the keys and ends PMF. | `ieee80211_proto_attach` |
| `ieee80211_getcapinfo` | Capability bits for beacons and requests. | `ieee80211_alloc_proberesp`, `ieee80211_beacon_alloc`, `ieee80211_send_mgmt` |
| `ieee80211_add_rates` | Adds the first 8 rates. | `ieee80211_alloc_proberesp`, `ieee80211_beacon_alloc`, `ieee80211_send_mgmt` and 1 more |
| `ieee80211_add_xrates` | Adds the others. | `ieee80211_alloc_proberesp`, `ieee80211_beacon_alloc`, `ieee80211_send_mgmt` and 1 more |
| `ieee80211_add_extended_caps` | Adds "supports roaming advice". | `ieee80211_send_mgmt`, `ieee80211_send_probereq` |
| `ieee80211_add_rm_enabled_caps` | Adds the radio-measurement element, always 7 bytes. | `ieee80211_send_mgmt` |
| `add_appie` | Copies a stored element into a frame. | `ieee80211_alloc_proberesp`, `ieee80211_send_mgmt`, `ieee80211_send_probereq` |
| `esp_wifi_set_dhcp_tx_with_unicast` † | Soft-AP option: send DHCP broadcasts to the client directly. | nothing |
| `esp_wifi_get_dhcp_tx_with_unicast` † | Reads it. | nothing |

## Soft-AP (`ieee80211_hostap.o`)

| Function | What it does | Called by |
|---|---|---|
| `wifi_softap_start` | Turns the soft-AP on: radio, channel, first beacon, "started" event. | `esp_wifi_set_config`, `esp_wifi_set_country`, `esp_wifi_set_mac` and 4 more |
| `wifi_softap_stop` | Says goodbye to every client, stops the beacon, frees keys and WPA data. | `esp_restart`, `esp_wifi_restart`, `esp_wifi_set_config` and 5 more |
| `ieee80211_hostap_attach` | Builds the beacon and starts the beacon timer. | `wifi_softap_start` |
| `ieee80211_hostap_send_beacon` | Runs at each beacon time: updates the changing parts and sends it. Off channel, that beacon is skipped. | nothing |
| `ieee80211_hostapd_beacon_txcb` | Runs when it has left: sets the next timer and sends held broadcasts. | nothing |
| `ieee80211_hostapd_ps_txcb` | Runs when a held frame has left; updates the counts. | `ieee80211_hostap_attach` |
| `hostap_input` | Handles every frame the soft-AP receives: logins, data, sleep changes. Passes traffic between clients. Accepts open-system authentication only. | `ppTask` |
| `hostap_send_cb` | Frees the copy made for that. | nothing |
| `hostap_handle_timer` | Every 2 s per client: disconnects it after too long a silence, otherwise drops frames held for over 1 s. | `hostap_input` |
| `is_esp_manufacturer_oui` | 1 for an Espressif vendor element. | `hostap_input` |
| `is_non_esp_oui` | 1 for any other vendor's. | `hostap_input` |

## Frames held for sleeping clients (`ieee80211_power.o`)

At most 16 frames, all clients together.

| Function | What it does | Called by |
|---|---|---|
| `ieee80211_psq_init` | Sets a new queue to empty, with a limit of 10 frames. | `hostap_input` |
| `ieee80211_pwrsave` | Holds a frame. If 16 are held, first makes room with one of the next two functions. | `ieee80211_output_pbuf` |
| `ieee80211_psq_drop_one_pkt` | Drops the oldest frame of a client. | `ieee80211_pwrsave` |
| `ieee80211_psq_send_one_pkt` | Sends a held broadcast early. | `ieee80211_pwrsave` |
| `ieee80211_psq_find_max_bss` | Client with the most frames held. | `ieee80211_pwrsave` |
| `ieee80211_psq_take_head` | Takes the oldest frame. | `ieee80211_psq_drop_one_pkt`, `ieee80211_psq_send_one_pkt` |
| `ieee80211_psq_take_tail` † | Takes the newest. | nothing |
| `ieee80211_node_pwrsave` | A client went to sleep or woke up. On waking it gets its frames. | `hostap_input` |
| `pwrsave_flushq` | Empties a queue: 0 send all, 1 drop all, a larger number drops what is older than that many µs. | `hostap_handle_timer`, `ieee80211_hostapd_beacon_txcb`, `ieee80211_node_pwrsave` and 1 more |
| `ieee80211_set_tim` | Sets or clears a client's "frames waiting" bit in the beacon. | `hostap_input`, `ieee80211_node_pwrsave`, `ieee80211_psq_drop_one_pkt` and 2 more |
| `ieee80211_pwrsave_txcb` | Runs when a held frame has left. | `ieee80211_hostapd_ps_txcb` |
| `ieee80211_pwrsave_node_cleanup` | Drops a client's frames when it leaves. | `cnx_node_remove` |
| `ieee80211_psq_cleanup` † | Empty. | nothing |

## 802.11n and block-ACK (`ieee80211_ht.o`)

Only used when the protocol includes 802.11n.

| Function | What it does | Called by |
|---|---|---|
| `ieee80211_ht_attach` | Turns 802.11n on for an interface and registers the block-ACK functions. | `esp_wifi_set_protocol`, `ieee80211_ifattach`, `wifi_mode_set` |
| `ieee80211_ht_node_init` | Marks a peer as 802.11n. | `sta_input` |
| `ieee80211_ht_node_cleanup` | Undoes that. | `ieee80211_ht_node_init` |
| `ieee80211_ht_updateparams` | Takes over a peer's 802.11n settings. | `cnx_update_bss_more`, `sta_input` |
| `ieee80211_parse_htcap` | Reads its capability element. | `ieee80211_ht_updateparams` |
| `ieee80211_setup_htrates` | List of 802.11n rates both sides know. | `sta_input` |
| `ieee80211_setup_basic_htrates` | Marks the required ones. | `sta_input` |
| `ieee80211_set_basic_htrates` | Writes the required ones into an element. | `ieee80211_add_htinfo`, `ieee80211_add_htinfo_vendor` |
| `ieee80211_add_htcap` | Adds our capability element. | `ieee80211_alloc_proberesp`, `ieee80211_beacon_alloc`, `ieee80211_send_mgmt` |
| `ieee80211_add_htcap_vendor` | Same in the older vendor form. | `ieee80211_send_mgmt` |
| `ieee80211_add_htcap_body` | Its content. | `ieee80211_add_htcap`, `ieee80211_add_htcap_vendor` |
| `ieee80211_add_htinfo` | Adds the soft-AP's 802.11n element. | `ieee80211_alloc_proberesp`, `ieee80211_beacon_alloc`, `ieee80211_send_mgmt` |
| `ieee80211_add_htinfo_vendor` | Same in the older vendor form. | `ieee80211_send_mgmt` |
| `ht_recv_action_ba_addba_request` | A peer wants to send in blocks. Refused in our build. **Can lose memory**, see above. | nothing |
| `ht_send_action_ba_addba` | Builds the answer. | nothing |
| `addba_response_txcb` | Runs when the answer has left; starts the session. | nothing |
| `ampdu_alloc_rx_ba_index` | Takes one of 4 session slots, or -1. | `ht_recv_action_ba_addba_request` |
| `ieee80211_decap_amsdu` | Splits a frame that holds several packets and copies each. Stops at the first one that fails. | `sta_input` |
| `ieee80211_decap1` | Reads one packet's length and rewrites its header in place. 0 if the frame is too short. | `ieee80211_decap_amsdu` |

## Encryption: choosing the cipher (`ieee80211_crypto.o`)

| Function | What it does | Called by |
|---|---|---|
| `ieee80211_crypto_attach` | Empty. | `ieee80211_ifattach` |
| `ieee80211_crypto_available` † | Always 0. | nothing |
| `ieee80211_crypto_setkey` † | Always 0. | nothing |
| `ieee80211_crypto_encap` | Before sending: picks the key and lets its cipher add the header. | `ieee80211_output_pbuf`, `ieee80211_send_mgmt` |
| `ieee80211_crypto_decap` | After receiving: finds the key and lets its cipher check the header. 0 means drop. | `hostap_input`, `sta_input` |
| `ieee80211_crypto_aes_128_cmac_encrypt` † | Signs a broadcast management frame. | nothing |
| `ieee80211_crypto_aes_128_cmac_decrypt` | Checks such a signature. **Has a bug**, see above. | `sta_input` |

## Encryption: AES (WPA2) (`ieee80211_crypto_ccmp.o`)

The hardware encrypts data. These add and check headers, and encrypt management frames in software.

| Function | What it does | Called by |
|---|---|---|
| `ccmp_encap` | Adds the 8-byte header with the next packet number. | nothing |
| `ccmp_decap` | Checks the packet number against repeats, separately per traffic class, and removes the header. | nothing |
| `ieee80211_ccmp_encrypt` | Software encryption of a management frame. | `ieee80211_setup_robust_mgmtframe` |
| `ieee80211_ccmp_decrypt` | Software decryption. | `sta_input` |
| `ieee80211_decrypt_espnow_pkt` | Decrypts an ESP-NOW frame with the peer's key. | `sta_input` |

## Encryption: TKIP (old WPA) (`ieee80211_crypto_tkip.o`)

| Function | What it does | Called by |
|---|---|---|
| `tkip_encap` | Adds the header. Refuses while a block flag is set. | nothing |
| `tkip_decap` | Checks the packet number and removes the header. Same block flag. | nothing |

## Encryption: WEP (`ieee80211_crypto_wep.o`)

| Function | What it does | Called by |
|---|---|---|
| `wep_encap` | Adds the 4-byte header. | nothing |
| `wep_decap` | Removes it. | nothing |

## Country and channels (`ieee80211_regdomain.o`)

In automatic mode the access point's country replaces ours while we are connected.

| Function | What it does | Called by |
|---|---|---|
| `ieee80211_regdomain_get_country` | The country in force. | `esp_wifi_get_country`, `ieee80211_add_countryie`, `ieee80211_regdomain_chan_num` and 3 more |
| `ieee80211_regdomain_policy` | 0 automatic, 1 manual. | `get_total_scan_time` |
| `ieee80211_regdomain_min_chan` | First channel. | `cnx_sta_connect_cmd`, `cnx_sta_scan_cmd`, `esp_wifi_set_config` and 5 more |
| `ieee80211_regdomain_max_chan` | Last channel. | `cnx_sta_connect_cmd`, `cnx_sta_scan_cmd`, `esp_wifi_get_config` and 7 more |
| `ieee80211_regdomain_chan_num` | Number of channels. | `get_total_scan_time` |
| `ieee80211_regdomain_chan_in_range` | 1 if a channel is allowed. | `ieee80211_regdomain_is_active_scan`, `scan_next_channel` |
| `ieee80211_regdomain_is_active_scan` | 1 if we may send on it before hearing anything: up to 11 in automatic mode, all in manual mode. | `cnx_probe_rc_tx_cb`, `scan_next_channel`, `scan_op_start` |
| `ieee80211_regdomain_update` | Takes over a country element. **Ignores some**, see above. | `ieee80211_regdomain_update_in_connect`, `ieee80211_regdomain_update_in_scan` |
| `ieee80211_regdomain_update_in_scan` | Same, for what a scan finds. | `scan_add_ssid` |
| `ieee80211_regdomain_update_in_connect` | Same, for our access point. | `cnx_update_bss_more` |
| `ieee80211_add_countryie` | Adds our country to the beacon. Always says 20 dBm. | `ieee80211_alloc_proberesp`, `ieee80211_beacon_alloc` |

## Protocol helpers (`ieee80211_proto.o`)

| Function | What it does | Called by |
|---|---|---|
| `ieee80211_proto_attach` | Registers the "management frame sent" callback. | `ieee80211_ifattach` |
| `ieee80211_mlme_connect_bss` | Starts authentication and its timer: 1 s, or 8 s for WPA3. | `cnx_connect_op` |
| `ieee80211_set_shortslottime` | Stores whether short slots are used. | `cnx_update_bss_more`, `sta_input` |
| `ieee80211_wme_updateparams` | Passes the access point's settings for the 4 queues to the hardware. | `cnx_update_bss_more`, `sta_input` |
| `ieee80211_wme_initparams` † | Empty. | nothing |
| `ieee80211_iserp_rateset` † | 1 if a list has all the required 802.11g rates. | nothing |

## Rates (`ieee80211_phy.o`)

| Function | What it does | Called by |
|---|---|---|
| `ieee80211_phy_init` | Sets up the rate table. | `cnx_update_bss_more`, `esp_wifi_init_internal`, `esp_wifi_set_protocol` and 1 more |
| `ieee80211_setup_ratetable` | Fills it: 4 rates for 802.11b, 12 otherwise. | `ieee80211_phy_init` |
| `ieee80211_phy_type_get` | Kind of peer: 0 for b, 1 for g, 2 or 3 for n. | `cnx_node_join`, `cnx_node_leave`, `cnx_sta_associated` and 1 more |

## Start-up (`ieee80211.o`)

| Function | What it does | Called by |
|---|---|---|
| `ieee80211_ifattach` | Calls the attach function of every part. | `esp_wifi_init_internal` |
| `wifi_mode_set` | Creates or frees the 404-byte interface records for a mode. New ones start with 6 s (station) and 300 s (soft-AP) of allowed silence. | `esp_wifi_set_mode`, `esp_wifi_start` |
| `ieee80211_rate_ref_init` | Clears fixed rate and rate limit. | `ieee80211_ifattach` |
| `ieee80211_ie_ref_init` | Clears the pointers to user and vendor elements. | `ieee80211_ifattach` |
| `ieee80211_freedom_init` | Marks the raw-frame slot free and registers the next function. | `ieee80211_ifattach` |
| `ieee80211_freedom_inside_cb` | Runs when a raw frame has left: frees the slot and tells the user whether it worked. | `ieee80211_freedom_init` |
| `ieee80211_mhz2ieee` † | Frequency to channel number. | nothing |

## Action frames: dispatch (`ieee80211_action.o`)

Known categories: 3 block-ACK, 7 802.11n, 8 SA query, 127 vendor (ESP-NOW).

| Function | What it does | Called by |
|---|---|---|
| `ieee80211_send_action` | Calls the function registered for a category and code. | `ht_recv_action_ba_addba_request`, `sta_recv_sa_query_req`, `sta_try_sa_query_process_timeout` |
| `ieee80211_recv_action` | Same for a received frame. | `hostap_input`, `ppTask`, `sta_input` |
| `ieee80211_send_action_register` | Registers one; -1 for an unknown category. | `ieee80211_ht_attach`, `ieee80211_send_action_unregister`, `ieee80211_setup_pmf` |
| `ieee80211_recv_action_register` | Same for receiving. | `ieee80211_action_vendor_spec_attach`, `ieee80211_ht_attach`, `ieee80211_recv_action_unregister` and 1 more |
| `ieee80211_send_action_unregister` † | Removes one. | nothing |
| `ieee80211_recv_action_unregister` † | Same for receiving. | nothing |
| `send_inval` | Stands in for "none registered": returns -1. | nothing |
| `recv_inval` | Same. | nothing |

## Action frames: ESP-NOW (`ieee80211_action_vendor.o`)

| Function | What it does | Called by |
|---|---|---|
| `ieee80211_action_vendor_spec_attach` | Registers the receiver. | `ieee80211_ifattach` |
| `ieee80211_send_action_vendor_spec` † | Sends an ESP-NOW frame. | `mt_send` |
| `ieee80211_alloc_action_vendor_spec` † | Builds it, with an encryption header if the peer has a key. | `ieee80211_send_action_vendor_spec` |
| `ieee80211_add_action_vendor_spec_esp` † | Writes the start of it: category, vendor number and a random number that never repeats the last one. | `ieee80211_alloc_action_vendor_spec` |
| `ieee80211_recv_action_vendor_spec` | Checks a received one and passes it on. -1 too short, -2 wrong length, -3 not encrypted although the peer has a key, -30 repeat. | `ieee80211_action_vendor_spec_attach` |
| `register_ieee80211_action_vendor_spec_cb` † | Sets the receive callback. | `mt_init` |
| `unregister_ieee80211_action_vendor_spec_cb` | Clears it. | `mt_deinit`, `mt_init` |
| `register_ieee80211_action_vendor_get_key_cb` † | Sets the function that finds a peer's key. | `mt_init` |
| `unregister_ieee80211_action_vendor_get_key_cb` | Clears it. | `mt_deinit` |
| `get_iav_key` | Asks that function; 0 if none. | `ieee80211_decrypt_espnow_pkt`, `ieee80211_recv_action_vendor_spec`, `ieee80211_send_action_vendor_spec` and 1 more |

## Espressif's own elements (`ieee80211_ie_vendor.o`)

| Function | What it does | Called by |
|---|---|---|
| `ieee80211_add_ie_vendor_esp_head` | Common start: 221, length, vendor number, type, version 1. | `ieee80211_add_ie_vendor_esp_freq_annon`, `ieee80211_add_ie_vendor_esp_manufacturer`, `ieee80211_add_ie_vendor_esp_now` and 2 more |
| `ieee80211_add_ie_vendor_esp_manufacturer` | User data (type 221), for `wifi_set_user_ie`. | `ieee80211_alloc_proberesp`, `ieee80211_beacon_alloc`, `ieee80211_send_mgmt` and 1 more |
| `ieee80211_add_ie_vendor_esp_now` † | ESP-NOW data (type 4). | `ieee80211_alloc_action_vendor_spec` |
| `ieee80211_add_ie_vendor_esp_simple_pair` † | Pairing data (type 5). | nothing |
| `ieee80211_add_ie_vendor_esp_freq_annon` † | Frequency offset (type 3). | nothing |
| `ieee80211_add_ie_vendor_esp_ssid` † | Network name (type 6). | nothing |

## LOCP receive hook (`ieee80211_rfid.o`)

Passes certain frames the soft-AP receives to a callback. Needs soft-AP mode.

| Function | What it does | Called by |
|---|---|---|
| `esp_wifi_rfid_locp_recv_open` † | Turns it on. | nothing |
| `ieee80211_rfid_locp_recv_open` † | Its body: one hardware bit. -1 without a soft-AP. | `esp_wifi_rfid_locp_recv_open` |
| `esp_wifi_rfid_locp_recv_close` † | Turns it off. | nothing |
| `ieee80211_rfid_locp_recv_close` † | Its body. | `esp_wifi_rfid_locp_recv_close` |
| `esp_wifi_register_rfid_locp_recv_cb` † | Sets the callback. | nothing |
| `register_ieee80211_rfid_locp_recv_cb` † | Its body. | nothing |
| `esp_wifi_unregister_rfid_locp_recv_cb` † | Clears it. | nothing |
| `unregister_ieee80211_rfid_locp_recv_cb` † | Its body. | nothing |
| `ieee80211_rfid_locp_recv` | Calls it. | `hostap_input` |
| `ieee80211_rfid_locp_recv_reset` | Off, no callback. Runs at start-up. | `ieee80211_ifattach` |

## Management buffers (`ieee80211_ets.o`)

| Function | What it does | Called by |
|---|---|---|
| `ieee80211_getmgtframe` | Takes a buffer: up to 64 bytes from a fixed pool, larger ones from the heap. | `esp_wifi_send_mgmt_frm_internal`, `ht_send_action_ba_addba`, `ieee80211_alloc_action_vendor_spec` and 10 more |
