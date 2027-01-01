# `libesp8266_at_core.a`: every function

One line for each of the 406 functions, static ones included. How the AT core behaves as a whole is in [libesp8266_at_core.md](libesp8266_at_core.md); this page is for looking up a name you met in a crash dump, a map file or a call.

- **†** means the function is not in our firmware.
- "Called by" covers the eight closed libraries, the open SDK, ESP-AT and our own firmware. "nothing" means no caller in any of them. Command handlers are reached through the command tables, and callbacks through a stored pointer, so both show "nothing".
- Handlers are named after their command: `at_exe_cmd_` runs `AT+X`, `at_query_cmd_` runs `AT+X?` and `at_setup_cmd_` runs `AT+X=...`.

## Bugs and surprises: in our firmware

All read from the release library, none tried on a console. *(derived)* marks an effect worked out from the code.

| Function | Problem | What to do |
|---|---|---|
| `at_recv_task` | Outside transparent mode: if more bytes wait than fit in its 2,048-byte buffer, it reads none of them and does not try again by itself *(derived)* | Send exactly the number of bytes announced |
| `at_recv_task` | In `AT+CIPSEND` data, a read of exactly `+++` cancels the send. In transparent mode, `+++` also throws away bytes not yet sent | Stay silent for more than 20 ms before `+++` |
| `at_recv_task` | In transparent mode a new block can overwrite one that is still being sent | Fixed in `un_uart0_fast.S` |
| `at_process_recv_socket` | Without a free block of 2,988 bytes it **closes the link**, even for one received byte | Keep heap free |
| `at_process_recv_socket` | An **empty UDP packet closes the link**. Anyone who can reach the port can send one | Open the link again after `CLOSED` |
| `at_create_server_socket`, `at_unlisten_when_reach_conn_max` | If the port cannot be opened, the socket task waits for itself, **for ever**. A server of type `"UDP"` always does this | Ask only for TCP servers, on a free port |
| `at_socket_server_listen` | A server of type `"SSL"` is accepted, but its clients have no TLS data. The first byte probably crashes the chip *(derived)* | Do not use it |
| `at_socket_client_trigger_event` | Needs a free socket for a moment. Without one, `AT+CIPCLOSE` says `OK` and closes nothing, and `AT+CIPRECVDATA` stays busy for ever | Leave one of the 8 sockets free |
| `at_server_timeout_cb` | Reads in passive mode do not count, so a client that only receives is closed | Send something now and then |
| `at_setup_cmd_cipsendex` | Stays on for that link number, even for later connections: `AT+CIPSEND` then also treats backslashes as special | Do not use it |
| `at_setup_cmd_cipstart`, `at_setup_cmd_cipstartex` | The host name is not checked. More than 64 characters **overwrite the port and the next link** | Keep names short |
| `at_setup_cmd_savetranslink` | A host name of 64 or more characters is cut and stored without an end, so it runs into the port | Keep names below 64 |
| `at_setup_cmd_savetranslink`, `at_setup_cmd_cwautoconn` | Write to flash even after `AT+SYSSTORE=0` | Do not use them in a game |
| `at_create_tcp_socket` | With type `"TCP"` it takes the first 4 bytes of an IPv6 address as an IPv4 address and connects **somewhere else** | Use `"TCPv6"`. Matters only with IPv6 on |
| `at_exe_cmd_cipstatus`, `at_query_cmd_cipstate` | The buffer has 352 bytes. Five links with long IPv6 addresses overflow it. IPv4 always fits | Matters only with IPv6 on |
| `at_socket_client_create_cfg` | With neither an SNI nor a certificate name set, **the server's name is not checked**, only its CA. These names are forgotten when the link closes, and are never saved | Set `AT+CIPSSLCSNI` before **every** connection |
| `at_socket_client_create_cfg` | With `AT+CIPSSLCCONF=2`, every attempt that fails because the CA is missing, or because there is no memory for it, loses 68 bytes. It never connects without the check | Load the CA first |
| `at_setup_cmd_cipsslcconf` | For a missing certificate, key or CA it prints `NO CERT FOUND`, `NO PRVT_KEY FOUND` or `NO CA FOUND`, and **still says `OK`**. Connecting fails later | Look for that line before `OK` |
| `at_setup_cmd_psk`, `at_setup_cmd_psk_hex` | Shared keys are switched off in our TLS library. The command says `OK`, then connecting fails. If a CA is used, the key is ignored | Use certificates |
| `at_setup_cmd_psk_common` | The hex form accepts the letters g to z and stores a wrong key | Check the text first |
| `at_setup_cmd_cipher` | Setting a list for **all links** frees the same memory once per link | Set one link at a time |
| `at_setup_cmd_Cipsntpcfg` | `+0030` is taken as `-0030`. Other time zones are right | None needed: no country uses it |
| `at_query_cmd_cipsntpcfg` | Shows only the hours: 530 is shown as 5. The clock itself is right | None |
| `at_exe_cmd_cwlap`, `at_setup_cmd_cwlap` | A scan during a join stops it. With reconnect interval 0 it is never taken up again | Scan before joining |
| `at_setup_cmd_cwreconncfg` | New values do not restart retries that have already stopped | Send `AT+CWJAP` |
| `at_setup_cmd_cwapproto`, `at_setup_cmd_cwstaproto` | `AT+CWAPPROTO=7` in station mode says `ERROR`, but has **stopped the station** and saved 802.11n for it. `AT+CWSTAPROTO=7` does the same to the soft-AP when there is no station. The cause is [`esp_wifi_set_protocol`](libnet80211_functions.md#bugs-and-surprises) | Use the command for the mode you are in. `AT+RST` recovers |
| `at_query_cmd_sleep` | Shows 3 after `AT+SLEEP=2` | Remember what you set |
| `at_setup_cmd_sleepwkcfg` | Times above 4,294,967 ms (71 minutes) wrap round to a short one | Stay below |
| `at_setup_cmd_sysflash` | After a failed write, and after a write past the end of the partition, the parser **stays busy** until `AT+RST` or a reset | Check offset and length first |
| `at_setup_cmd_sysreg` | Reads and writes any address without a check | Not for games |
| `at_nvm_ssl_client_conf_get`, `at_nvm_ssl_client_conf_update` | Leave NVS open at every start if no TLS setting is saved: six times, about 300 bytes in all *(derived)* | Save one with `AT+CIPSSLCCONF` |
| `at_nvm_sockopt_get` | The same for each link without saved options, as soon as one link has some | Save them for all links |
| All `at_nvm_..._set`, and some `_get` | Leave NVS open when reading or writing fails | None |
| `at_nvm_wifi_reconn_config_get` | If the number of retries is missing, it clears the interval too. Converting an old setting cannot work, because it opened NVS only for reading | Set both again |
| `trans_config_reinit` | Announces transparent mode a moment before the send buffer exists. A block sent right then would probably crash the chip *(derived)* | Wait for `>` |
| `at_transparent_transmit_set_func`, `at_plink_set_psk`, `at_setup_cmd_alpn`, `at_setup_cmd_cipher` | Out of memory: endless loop until the watchdog restarts the chip | Keep heap free |
| `esp_at_ping_process` | Ignores a failed start and then uses a handle that was never set | Keep heap free |

These use memory without checking that they got it: `at_set_custom_version`, `esp_at_printf_error_code`, `at_custom_partitions_load`, `at_cwlap_response`, `at_create_client_socket`, `at_exe_cmd_Cwlif`, `at_exe_cmd_cipstatus`, `at_setup_cmd_sni`, `at_setup_cmd_common_name`, and the queries `cipstate`, `cipap`, `cipapmac`, `cipsta`, `cipstamac`, `cipipdinfo`, `cwsap` and `cwdhcps`. The same goes for the semaphores that `at_socket_client_trigger_event`, `esp_at_ping_process` and `at_setup_cmd_sysflash` make.

## Bugs and surprises: in parts we leave out

| Function | Problem |
|---|---|
| `mqtt_event_handler` † | Copies the topic of a message into 129 bytes without checking its length. **The server can damage our memory** with a long topic |
| `at_setup_cmd_mqtt_long_client_id` †, `at_setup_cmd_mqtt_long_username` †, `at_setup_cmd_mqtt_long_password` † | Never free the buffer for the received text |
| `at_setup_cmd_mqtt_subscribe` † | After subscribing with QoS 0, the next one with QoS 1 or 2 can say `OK` before the server has answered |
| `at_setup_cmd_httpclient` † | An error while setting the content type or an extra header leaks the client. A failed transfer does not |
| `at_setup_cmd_httpcpost` † | Leaks the client if setting the content type fails |
| `at_setup_cmd_join_eap` † | Leaks 144 bytes for a wrong number of parameters or a bad time limit. Drops the old login before it checks the new one |
| `at_wps_event_handler` † | Ignores the event "WPS failed": WPS stays on and nothing is printed |

Without a memory check: `at_setup_cmd_mqtt_publish_raw` †, `at_query_cmd_mqtt_subscribe` †, `at_smartconfig_event_handler` †, `at_query_cmd_join_eap` † and `at_conn_wpa2_enterprise` †.

## Result codes

What a command handler returns, and what `esp_at_response_result` prints for it.

| Code | Prints | Parser free again |
|---:|---|---|
| 0 | `OK` | yes |
| 1, 2 | `ERROR` | yes |
| 3 | `SEND OK` | yes |
| 4 | `SEND FAIL` | yes |
| 5 | nothing | **no** |
| 6 | nothing | yes |
| 7 | `OK` and `>` | **no** |

A command of ours may return 5 only after it has ended the command itself with `at_handle_result_code`.

## Error codes

Shown as `ERR CODE:0x...` after `AT+SYSLOG=1`.

| Code | Meaning |
|---|---|
| `0x01020000` | No line end |
| `0x01030000` | Too short, too long, or does not start with `AT` |
| `0x0106nngg` | Wrong number of parameters: `nn` needed, `gg` given |
| `0x010700nn` | Parameter `nn` has a bad value, counted from 1 |
| `0x010800nn` | Parameter `nn` cannot be read, counted **from 0** |
| `0x01090000` | Unknown command, or extra text after it |
| `0x010A0000` to `0x010A0003` | `AT+SYSFLASH`: no such partition; outside it or not on a 4 KB border; no memory or erase failed; reading or writing failed. Many Wi-Fi and address commands use the first one for "refused by the driver", "wrong Wi-Fi mode" or "nothing stored" |
| `0x010A60nn`, `0x010A7nnn`, `0x010A80nn` | MQTT, HTTP (with the HTTP status), EAP |
| `0x010B0000` | The previous command is still running |

## Functions our firmware replaces

| Function | Our version |
|---|---|
| `at_cmd_parse` | `un_rx_filter_at.c`: takes the short line `AT+F=` first, then calls the original |
| `at_cmd_process`, `at_sys_store_mode_is_flash`, `at_nvm_sys_msg_set`, `at_port_print`, `esp_at_get_para_as_digit` | `un_at17`: the old `_CUR` and `_DEF` names of AT 1.7 |
| `at_nvm_restore` | `un_saved_link.inc`: keeps the UzeNet link through `AT+RESTORE` |
| `at_trans_client_init` | `un_saved_link.inc`: skips the saved link once after a session without Wi-Fi |
| `esp_at_custom_ops_regist`, `esp_at_device_ops_regist`, `at_transparent_transmit`, `at_transparent_transmit_preprocess` | `un_uart0_fast.S`: fast UART path, and two blocks in turn for transparent mode |
| `at_release_wpa2` | `un_compact_crypto.c`: does nothing, because EAP is off |

## Command intake and results (`at_port.c.obj`)

Two tasks run everything. What they do with each byte is described in [libesp8266_at_core.md](libesp8266_at_core.md).

| Function | What it does | Called by |
|---|---|---|
| `esp_at_module_init` | Starts the library: keeps the version text for `AT+GMR`, makes the link table, the queues and both tasks, throws away what the UART already holds, and loads the saved settings with `at_nvm_init`. Restarts the chip if a queue cannot be made. | AT `app_main.c` |
| `at_recv_task` | Task, priority 6. Reads the UART, finds command lines, collects the data for `AT+CIPSEND`, and runs transparent and specific mode. **Has bugs**, see above. | nothing |
| `at_process_task` | Task, priority 4. Runs every command handler, every `AT+CIPSEND` and every transparent block, one at a time. | nothing |
| `at_handle_result_code` | Ends a command. Results 0 to 4 and 6 first free the parser and wait until that has happened, then print. Results 5 and 7 only print, so the parser **stays busy**. | `at_process_passive_read_event`, `at_process_task` and 3 more; AT `at_user_cmd.c` |
| `esp_at_response_result` | Prints the text of a result code, see the table above. Does not free the parser. | `at_exe_cmd_cipsend`, `at_handle_restart` and 9 more; AT `at_uart_task.c`, AT `at_user_cmd.c` |
| `esp_at_port_enter_specific` | Hands the UART to a callback and waits, without a time limit, until the receive task has switched. That task then runs the callback for every notification. Bytes that are already waiting do not cause a call. | `at_setup_cmd_httpcpost`, `at_setup_cmd_mqtt_long_client_id` and 4 more; AT `at_user_cmd.c` |
| `esp_at_port_exit_specific` | Takes the UART back; also waits without a limit. The parser is then still busy, until the command returns a normal result. | `at_setup_cmd_httpcpost`, `at_setup_cmd_mqtt_long_client_id` and 4 more; AT `at_user_cmd.c` |
| `at_handle_restart` | Prints `OK`, waits up to 3 s for the UART to empty, calls the restart callback, waits 20 ms and restarts the chip. | `at_exe_cmd_restore`, `at_exe_cmd_rst`, `at_exe_cmd_sysrollback` and 1 more |
| `at_send_busy` | Prints `busy p...`. | `at_recv_task` |
| `esp_at_clear_recv_queue` | Clears nothing, in spite of its name. It sets a flag, and the receive task then leaves transparent mode. | `esp_at_transmit_terminal` |
| `at_cipsendex_process` | For `AT+CIPSENDEX`: removes the backslash in front of a byte, and ends the data at `\0`. | `at_recv_task` |

## Parsing, command lookup and the UART port (`at_commom.c.obj`)

The library never touches the UART itself. It calls the four functions that `at_uart_task.c` registers.

| Function | What it does | Called by |
|---|---|---|
| `at_cmd_parse` | Splits one line into name, form and parameters. Makes the name upper case and splits at every comma that has no backslash in front of it, even inside quotes. Accepts 2 to 256 bytes. More than 15 commas give garbage, because the count is not limited. | `at_recv_task` |
| `at_cmd_process` | Copies the parsed line, looks the command up and calls the handler for its form. A missing handler gives `ERROR`, an unknown name also the code `0x01090000`. | `at_process_task` |
| `at_cmd_search` | Finds a command by comparing its name with every registered one, in order of registration. The first match wins. | `at_cmd_process` |
| `esp_at_custom_cmd_array_regist` | Adds a table of commands to the end of the list. Costs 12 bytes of heap for every table after the first. The table itself is not copied. Returns 0 if memory runs out. | `esp_at_base_cmd_regist`, `esp_at_eap_cmd_regist` and 8 more; our `un_esp.inc`, AT `at_uart_task.c` and 1 more open file |
| `esp_at_get_cmd_list` | Returns the start of that list. | `at_query_cmd_cmd`; our `un_boot6.inc` |
| `esp_at_get_current_cmd_name` | Name of the running command, for example `+CIPSTA`. | `at_exe_cmd_Cwlif`, `at_exe_cmd_cwjap` and 10 more; AT `at_user_cmd.c` |
| `esp_at_get_para_as_digit` | Reads parameter n as a number: decimal, negative or `0x` hex. Returns 0 for good, 1 for an empty place, -1 for bad or past the last parameter. A `-` or `0x` alone counts as 0. A number above 32 bits returns -1 without an `ERR CODE` line. | `at_setup_cmd_Cipsntpcfg`, `at_setup_cmd_alpn` and 64 more; AT `at_uart_task.c`, AT `at_user_cmd.c` |
| `esp_at_get_para_as_str` | Reads parameter n as a text in double quotes, and removes the backslashes in place. Same return values. An empty text `""` is good, not left out. | `at_setup_cmd_Cipsntpcfg`, `at_setup_cmd_alpn` and 37 more; our `un_rx_filter.inc` |
| `esp_at_custom_ops_regist` | Stores the five callbacks: mode change, before light sleep, before deep sleep, before restart, before an unrequested message. `NULL` clears them all. | AT `at_uart_task.c` |
| `esp_at_device_ops_regist` | Stores the four UART functions: read, write, bytes waiting, wait until sent. Each missing one is replaced by its default below. | AT `at_uart_task.c` |
| `esp_at_port_read_data` | Calls the read function. | `at_recv_task`, `at_setup_cmd_httpcpost` and 6 more; AT `at_user_cmd.c` |
| `esp_at_port_write_data` | Calls the write function. | `at_http_event_handler`, `at_port_print` and 14 more; our `un_esp.inc`, our `un_rx_filter.inc` and 2 more open files |
| `esp_at_port_get_data_length` | Calls the "bytes waiting" function. | `at_recv_task`, `at_setup_cmd_httpcpost` and 6 more; AT `at_user_cmd.c` |
| `esp_at_port_wait_write_complete` | Calls the "wait until sent" function, with a limit in milliseconds. | `at_handle_restart`, `at_setup_cmd_gslp`; AT `at_uart_task.c`, AT `at_user_cmd.c` |
| `esp_at_port_read_data_default` | Stands in for a missing function; returns -1. | nothing |
| `esp_at_port_write_data_default` | Same. | nothing |
| `esp_at_port_get_data_length_default` | Same. | nothing |
| `esp_at_port_wait_write_complete_default` | Same, but returns 1. | nothing |
| `esp_at_port_active_write_data` | Writes a message nobody asked for, such as `WIFI GOT IP`: calls the callback for that, then the write function. | `at_port_active_print`, `at_post_link_data` and 1 more; AT `at_uart_task.c` |
| `at_port_active_print` | The same for a text. | `at_create_client_socket`, `at_smartconfig_event_handler`, `at_socket_server_listen` and 3 more |
| `at_port_print` | Writes a text. Most answers go through here. | `at_cwlap_response`, `at_exe_cmd_Cwlif`, `at_exe_cmd_cifsr` and 62 more |
| `esp_at_port_recv_data_notify` | Tells the receive task to look at the UART. The length is ignored. The time limit is in ticks, 1 ms each here. Returns 0 if the queue is full or does not exist yet. | `at_setup_cmd_httpcpost`, `at_setup_cmd_mqtt_long_client_id` and 4 more; our `un_esp.h`, our `un_coproc.inc` and 2 more open files |
| `esp_at_port_recv_data_notify_from_isr` † | The same from an interrupt. A full queue is not reported. | nothing |
| `esp_at_custom_status_callback` | Calls the callback for a mode change: 1 on entering transparent mode, 0 on leaving it. Specific mode does not call it. | `at_recv_task` |
| `esp_at_custom_pre_sleep_callback` | Calls the callback for `AT+SLEEP`, with the chosen mode. | `at_setup_cmd_sleep` |
| `esp_at_custom_pre_deepsleep_callback` | Calls the callback before deep sleep. | `at_setup_cmd_gslp` |
| `esp_at_custom_pre_restart_callback` | Calls the callback before a restart. | `at_handle_restart` |
| `esp_at_custom_pre_active_write_data_callback` | Calls the callback before an unrequested message. | `esp_at_port_active_write_data` |
| `esp_at_custom_cmd_line_terminator_get` | Returns the end-of-line text: CR LF. | `at_recv_task` |
| `esp_at_custom_cmd_line_terminator_set` † | Changes it, to exactly one character. Returns 0 for any other length. | AT `app_main.c` |
| `esp_at_printf_error_code` | Prints `ERR CODE:0x...`, but only after `AT+SYSLOG=1`. | `at_cmd_process`, `at_cwlap_response`, `at_eap_print` and 23 more |
| `esp_at_get_version` † | Version of this library as a number: `0x02030000`. | nothing |
| `at_str_2_mac` | Turns `aa:bb:cc:dd:ee:ff` into 6 bytes. Returns 0 unless the text has exactly that shape. | `at_setup_cmd_cipapmac`, `at_setup_cmd_cipstamac`, `at_setup_cmd_cwjap` and 2 more |
| `at_str_is_null` † | 1 for a null pointer or an empty text. | `at_setup_cmd_mqtt_client_id`, `at_setup_cmd_mqtt_password`, `at_setup_cmd_mqtt_user_config` and 1 more |
| `at_set_str_if_config` † | Replaces a text on the heap with a copy of another one. | `at_setup_cmd_mqtt_client_id`, `at_setup_cmd_mqtt_long_client_id`, `at_setup_cmd_mqtt_long_password` and 4 more |

## Loading the saved settings (`at_init_para.c.obj`)

| Function | What it does | Called by |
|---|---|---|
| `at_nvm_init` | Applies the saved settings at start, in this order: station MAC, messages, station IP, IPv6, soft-AP MAC and IP, DHCP server, DHCP on or off, DNS, SSL, reconnect interval of the saved link, saved link, Wi-Fi reconnect, automatic join. With nothing saved, DHCP is on and the DNS servers are 208.67.222.222 and 8.8.8.8. | `esp_at_module_init` |

## Base commands (`at_baseCmd.c.obj`)

Handlers are named after their command. `at_exe_cmd_` runs `AT+X`, `at_query_cmd_` runs `AT+X?` and `at_setup_cmd_` runs `AT+X=...`.

| Function | What it does | Called by |
|---|---|---|
| `esp_at_base_cmd_regist` | Registers the 19 commands of this group. | AT `app_main.c` |
| `at_exe_cmd_null` | `AT`: answers `OK`. | nothing |
| `at_exe_cmd_e0` | `ATE0`: echo off. Not saved. | nothing |
| `at_exe_cmd_e1` | `ATE1`: echo on, the state after every start. | nothing |
| `at_exe_cmd_rst` | `AT+RST`: restarts, see `at_handle_restart`. | nothing |
| `at_exe_cmd_restore` | `AT+RESTORE`: erases all saved settings, then restarts. | nothing |
| `at_exe_cmd_gmr` | `AT+GMR`: AT version (2.3.0.0), SDK version and our own version text. | nothing |
| `at_exe_cmd_sysrollback` | `AT+SYSROLLBACK`: makes the other firmware slot the one to start, then restarts. | nothing |
| `at_query_cmd_cmd` | `AT+CMD?`: lists every command, with a 0 or 1 for each form it has: test, query, set, run. | nothing |
| `at_setup_cmd_gslp` | `AT+GSLP`: answers `OK`, then deep sleep for the given number of milliseconds. | nothing |
| `at_query_cmd_systimestamp` | `AT+SYSTIMESTAMP?`: the clock, in seconds. | nothing |
| `at_setup_cmd_systimestamp` | Sets the clock. | nothing |
| `at_query_cmd_sleep` | `AT+SLEEP?`: the Wi-Fi power save mode. **Wrong after `AT+SLEEP=2`**, see above. | nothing |
| `at_setup_cmd_sleep` | `AT+SLEEP=0..3`: 0 off, 1 and 3 Wi-Fi power save, 2 light sleep. Only 0 is allowed while the soft-AP is on. | nothing |
| `at_setup_cmd_sleepwkcfg` | `AT+SLEEPWKCFG`: what ends light sleep: 0 a time in ms, 2 a pin with its level. 1 is refused. Pin numbers are not checked. **Long times go wrong**, see above. | nothing |
| `at_query_cmd_sysram` | `AT+SYSRAM?`: free heap now, and the lowest it has been. No line end. | nothing |
| `at_query_cmd_rfpower` | `AT+RFPOWER?`: transmit power limit, in 0.25 dBm. | nothing |
| `at_setup_cmd_rfpower` | Sets it, 40 to 82. Not saved. | nothing |
| `at_query_cmd_sysmsg` | `AT+SYSMSG?`: which extra messages are on. No line end. | nothing |
| `at_setup_cmd_sysmsg` | Sets them, 0 to 7: 1 `+QUITT` on leaving transparent mode, 2 longer link messages, 4 messages during transparent mode. Saved. | nothing |
| `at_query_cmd_syslog` | `AT+SYSLOG?` | nothing |
| `at_setup_cmd_syslog` | Turns `ERR CODE` lines on or off. Not saved. | nothing |
| `at_query_cmd_sysstore` | `AT+SYSSTORE?` | nothing |
| `at_setup_cmd_sysstore` | Decides whether settings are saved to flash; 1 after every start. Also tells the Wi-Fi driver. | nothing |
| `at_setup_cmd_sysreg` | `AT+SYSREG`: reads or writes any address. **Nothing is checked**, see above. | nothing |
| `at_modem_sleep` | Sets the Wi-Fi power save mode for `AT+SLEEP`. Modes 2 and 3 are both "maximum". | `at_setup_cmd_sleep` |
| `at_auto_light_sleep` | Turns light sleep on or off. Always returns 0, even if the SDK refused. | `at_setup_cmd_sleep` |
| `at_check_ps_mode_is_none` † | 1 if Wi-Fi power save is off. | nothing |
| `at_get_echo_flag` | Returns the echo setting. | `at_recv_task` |
| `at_set_echo_flag` | Stores it. | `at_exe_cmd_e0`, `at_exe_cmd_e1` |
| `at_get_sys_msg` | Returns the `AT+SYSMSG` value. | `at_create_client_socket`, `at_query_cmd_sysmsg` and 4 more; our `un_at17.c`, our `un_at17_xtensa.S` |
| `at_set_sys_msg` | Stores it. | `at_nvm_init`, `at_setup_cmd_sysmsg` |
| `at_get_syslog_flag` | Returns the `AT+SYSLOG` value. | `at_query_cmd_syslog`, `esp_at_printf_error_code` |
| `at_sys_store_mode_is_flash` | Returns the `AT+SYSSTORE` value. | `at_plink_savesockopt`, `at_query_cmd_sysstore`, `at_setup_cmd_cipap` and 14 more |
| `at_sys_load_mode_is_flash` | Always 0. That is why queries show the values in use, never the saved ones. | `at_query_cmd_cipap`, `at_query_cmd_cipapmac`, `at_query_cmd_cipdns` and 16 more |
| `at_set_custom_version` | Keeps a copy of our version text for `AT+GMR`. Does not check for lack of memory. | `esp_at_module_init` |

## Wi-Fi: joining and reconnecting (`at_wifiCmd.c.obj`)

The library keeps its own station state: 0 nothing yet, 1 joined, 2 has an address, 3 joining, 4 not joined.

| Function | What it does | Called by |
|---|---|---|
| `esp_at_wifi_cmd_regist` | Makes the reconnect timer, starts the automatic join if it is on and a network is stored, and registers the 17 commands. Turns Wi-Fi off if the mode is 0. | AT `app_main.c` |
| `esp_at_wifi_event_handler` | Gets every Wi-Fi event. Prints the messages (`WIFI CONNECTED`, `WIFI GOT IP`, `WIFI DISCONNECT`, `+STA_CONNECTED`, `+STA_DISCONNECTED`, `+DIST_STA_IP` and two for IPv6), keeps the state, starts retries and closes TCP links when the network is lost. Then calls `esp_at_wifi_event_handler_cb`, if the firmware has one. | AT `app_main.c` |
| `at_wifi_connect` | Starts a join, in state 0 or 4 only. Waits up to 21 s for a running scan first. | `at_eap_boot_start_fun`, `at_exe_cmd_cwjap`, `at_setup_cmd_cwjap` and 7 more |
| `at_wifi_disconnect` | Leaves the network and stops all retries. | `at_exe_cmd_cwjap`, `at_exe_cmd_cwqap`, `at_setup_cmd_cwjap` and 4 more |
| `at_wifi_scan_start` | Runs a scan and waits for it. A join that was being retried stops first and is given back to the reconnect timer after the scan. **Has a trap**, see `at_exe_cmd_cwlap` above. | `at_exe_cmd_cwlap`, `at_setup_cmd_cwlap` |
| `at_wifi_reconnect` | Starts the timer for the next retry. Does nothing in soft-AP mode, without a stored network, with interval 0 or during a scan. Gives up after the set number of tries. | `at_setup_cmd_cwreconncfg`, `at_wifi_scan_start`, `esp_at_wifi_event_handler` |
| `at_wifi_reconnect_fn` | The timer: tries again. Can hold up **all** software timers for up to 21 s while a scan runs. | nothing |
| `at_wifi_reconnect_init` | Resets the try counter. With 1, a failed join is repeated at once; with 0, the timer does it. | `at_eap_boot_start_fun`, `at_exe_cmd_cwjap`, `at_setup_cmd_cwjap` and 7 more |
| `at_wifi_reconnect_stop` † | Ends the retries. | `at_exe_cmd_smartstart`, `at_setup_cmd_smartstart`, `at_setup_cmd_wps` |
| `at_wifi_sta_has_valid_ssid` | 1 if the driver has a network name stored. | `esp_at_wifi_cmd_regist` |
| `at_wifi_get_sta_state` | Returns the station state. | `at_exe_cmd_cifsr`, `at_exe_cmd_cwjap`, `at_query_cmd_cwjap` and 6 more |
| `at_wifi_set_sta_state` | Stores it. | `at_wifi_connect`, `at_wifi_disconnect`, `esp_at_wifi_event_handler` |
| `at_wifi_set_disconnected_rc` | Turns the reason of a failed join into the number that `+CWJAP:` shows. The reason for "connection failed" (205) keeps the number from before. | `at_setup_cmd_cwjap`, `esp_at_wifi_event_handler` |
| `at_wifi_get_disconnected_rc` | Returns that number. | `at_exe_cmd_cwjap`, `at_setup_cmd_cwjap` |
| `at_get_wifi_reconn_interval` | Seconds between retries. | `at_query_cmd_cwjap`, `at_query_cmd_cwreconncfg`, `at_wifi_reconnect` and 1 more |
| `at_set_wifi_reconn_interval` | Stores it. | `at_nvm_init`, `at_setup_cmd_cwjap`, `at_setup_cmd_cwreconncfg` |
| `at_get_wifi_reconn_count` | Number of retries, 0 for no limit. | `at_query_cmd_cwreconncfg`, `at_wifi_reconnect`, `at_wifi_reconnect_fn` |
| `at_set_wifi_reconn_count` | Stores it. | `at_nvm_init`, `at_setup_cmd_cwreconncfg` |
| `at_get_wifi_reconn_current_index` | Retries made so far. | `at_wifi_reconnect_fn` |
| `at_get_wifi_poweron_autoconn` | Whether to join at start. | `at_query_cmd_cwautoconn`, `esp_at_wifi_cmd_regist` |
| `at_set_wifi_poweron_autoconn` | Stores it. | `at_nvm_init`, `at_setup_cmd_cwautoconn` |
| `at_wifi_get_auth_floor` † | Weakest encryption that WPS and SmartConfig may accept. | `at_smartconfig_event_handler`, `at_wps_event_handler` |
| `at_wifi_set_auth_floor` † | Stores it. | `at_setup_cmd_smartstart`, `at_setup_cmd_wps` |
| `esp_at_wifi_get_configure_type` | What is setting up Wi-Fi: 0 nothing, 2 WPS, 3 SmartConfig. | `esp_at_wifi_event_handler` |
| `esp_at_wifi_set_configure_type` † | Stores it. | `at_exe_cmd_smartstart`, `at_exe_cmd_smartstop`, `at_setup_cmd_smartstart` and 1 more |
| `at_eth_station_get_connect_status` | State of the Ethernet port. This chip has none. | `at_setup_cmd_cipstart` |
| `at_get_dhcp_status` | Whether DHCP is on: 1 for the station, 2 for the soft-AP, 3 for both. | `at_query_cmd_cwdhcp`, `at_setup_cmd_cipap`, `at_setup_cmd_cipsta` and 1 more |
| `at_set_dhcp_status` | Turns DHCP on or off for the station (1), the soft-AP (2) or both (3). | `at_nvm_init`, `at_setup_cmd_cwdhcp` |
| `at_add_node_to_ap_station_list` | Remembers a client of our soft-AP, with its number. | `esp_at_wifi_event_handler` |
| `at_del_node_from_ap_station_list` | Forgets it. | `esp_at_wifi_event_handler` |
| `at_get_ap_station_aid` | Finds the number of a client by its address, 255 if unknown. | `at_setup_cmd_cwqif` |

## Wi-Fi commands (`at_wifiCmd.c.obj`)

| Function | What it does | Called by |
|---|---|---|
| `at_query_cmd_cwmode` | `AT+CWMODE?` | nothing |
| `at_setup_cmd_cwmode` | 0 off, 1 station, 2 soft-AP, 3 both. If the station is new, joins the stored network in the background, unless the second value is 0. | nothing |
| `at_query_cmd_cwstate` | `AT+CWSTATE?`: the station state and the network name. | nothing |
| `at_query_cmd_cwjap` | `AT+CWJAP?`: the current network. Only `OK` without one. | nothing |
| `at_exe_cmd_cwjap` | `AT+CWJAP`: joins the stored network, 15 s at most. | nothing |
| `at_setup_cmd_cwjap` | Joins a network and waits for the address. Stores name and password **before** it tries them. Repeats failed tries until the time is over, so a wrong password takes the full time. | nothing |
| `at_query_cmd_cwreconncfg` | `AT+CWRECONNCFG?`: interval and number of retries. | nothing |
| `at_setup_cmd_cwreconncfg` | Interval 0 to 7200 s, retries 0 to 1000. **Does not restart retries that have stopped**, see above. | nothing |
| `at_exe_cmd_cwlap` | `AT+CWLAP`: lists all networks, hidden ones too. **Can end a join**, see above. | nothing |
| `at_setup_cmd_cwlap` | The same with a filter: name, address, channel, active or passive scan, shortest and longest time per channel up to 1500 ms. **Can end a join** too. | nothing |
| `at_setup_cmd_cwlapopt` | Order, columns, weakest signal and encryption types for that list. Not saved. | nothing |
| `at_cwlap_response` | Prints the list. Needs one free block of 80 bytes per network, otherwise `ERROR`. The two frequency columns are always -1. | `at_exe_cmd_cwlap`, `at_setup_cmd_cwlap` |
| `at_exe_cmd_cwqap` | `AT+CWQAP`: leaves the network. Nothing is retried afterwards. | nothing |
| `at_query_cmd_cwsap` | `AT+CWSAP?`: soft-AP settings, **with the password**. | nothing |
| `at_setup_cmd_cwsap` | Sets name, password, channel, encryption (0, 2, 3 or 4), number of clients 1 to 10, hidden or not. The mode must include the soft-AP. | nothing |
| `at_exe_cmd_Cwlif` | `AT+CWLIF`: addresses of the soft-AP clients. | nothing |
| `at_exe_cmd_cwqif` | `AT+CWQIF`: throws out all clients. | nothing |
| `at_setup_cmd_cwqif` | Throws out one client. An unknown address is passed on as client 255. | nothing |
| `at_query_cmd_cwdhcp` | `AT+CWDHCP?` | nothing |
| `at_setup_cmd_cwdhcp` | DHCP on or off. Turning it off for the station loads the saved fixed address. | nothing |
| `at_query_cmd_cwdhcps` | `AT+CWDHCPS?`: lease time and address range of the soft-AP. | nothing |
| `at_setup_cmd_cwdhcps` | Sets them; lease 1 to 2880 minutes. 0 alone returns to the defaults. | nothing |
| `at_query_cmd_cwstaproto` | `AT+CWSTAPROTO?` | nothing |
| `at_setup_cmd_cwstaproto` | Station: 1 for 11b, 3 for 11b/g, 7 for 11b/g/n. Other values give `ERROR`. Changes the soft-AP too. **Has a trap**, see above. | nothing |
| `at_query_cmd_cwapproto` | `AT+CWAPPROTO?` | nothing |
| `at_setup_cmd_cwapproto` | The same for the soft-AP; changes the station too. **Has a trap**, see above. | nothing |
| `at_query_cmd_cwautoconn` | `AT+CWAUTOCONN?` | nothing |
| `at_setup_cmd_cwautoconn` | Join at start, 0 or 1. **Always saved**, see above. | nothing |
| `at_query_cmd_cwhostname` | `AT+CWHOSTNAME?` | nothing |
| `at_setup_cmd_cwhostname` | Name shown to the router. Never saved. | nothing |
| `at_query_cmd_cwcountry` | `AT+CWCOUNTRY?` | nothing |
| `at_setup_cmd_cwcountry` | Policy 0 or 1, country code, first channel and number of channels, up to channel 14. | nothing |

## Saved settings (NVS) (`at_nvm.c.obj`)

Each pair saves and loads one group of settings, in its own NVS namespace. All return **1 for success and 0 for failure**. A setter writes and commits. Many of them forget to close NVS when something fails, see above.

| Function | What it does | Called by |
|---|---|---|
| `at_nvm_softap_ip_config_get` | Soft-AP address, router and mask. `NVM_001`. | `at_nvm_init`, `at_query_cmd_cipap` |
| `at_nvm_softap_ip_config_set` | Saves them. | `at_setup_cmd_cipap` |
| `at_nvm_station_ip_config_get` | The same for the station. `NVM_002`. | `at_nvm_init`, `at_query_cmd_cipsta`, `at_setup_cmd_cwdhcp` |
| `at_nvm_station_ip_config_set` | Saves them. | `at_setup_cmd_cipsta` |
| `at_nvm_softap_mac_config_get` | Soft-AP MAC address. `NVM_003`. | `at_nvm_init`, `at_query_cmd_cipapmac` |
| `at_nvm_softap_mac_config_set` | Saves it. | `at_setup_cmd_cipapmac` |
| `at_nvm_station_mac_config_get` | Station MAC address. `NVM_004`. | `at_nvm_init`, `at_query_cmd_cipstamac` |
| `at_nvm_station_mac_config_set` | Saves it. | `at_setup_cmd_cipstamac` |
| `at_nvm_trans_config_get` | The saved link of `AT+SAVETRANSLINK`. `NVM_005`. | `at_nvm_init`; our `un_saved_link.inc` |
| `at_nvm_trans_config_set` | Saves it. | `at_setup_cmd_savetranslink`; our `un_saved_link.inc` |
| `at_nvm_dhcp_config_get` | DHCP on or off. `NVM_006`. | `at_nvm_init`, `at_query_cmd_cwdhcp` |
| `at_nvm_dhcp_config_set` | Saves it. | `at_setup_cmd_cipap`, `at_setup_cmd_cipsta`, `at_setup_cmd_cwdhcp` |
| `at_nvm_dhcps_config_get` | Lease time and address range of the soft-AP. `NVM_007`. | `at_nvm_init`, `at_query_cmd_cwdhcps` |
| `at_nvm_dhcps_config_set` | Saves them. | `at_setup_cmd_cwdhcps` |
| `at_nvm_dns_server_get` | The three DNS servers. Converts entries of older versions. `NVM_008`. | `at_nvm_init`, `at_query_cmd_cipdns` |
| `at_nvm_dns_server_set` | Saves them. | `at_setup_cmd_cipdns` |
| `at_nvm_dns_server_erase` | Deletes them. | `at_setup_cmd_cipdns` |
| `at_nvm_ssl_client_conf_get` | SSL settings of one link. `NVM_009`. **Leaks at every start**, see above. | `at_nvm_init` |
| `at_nvm_ssl_client_conf_set` | Saves them. | `at_setup_cmd_cipsslcconf` |
| `at_nvm_ssl_client_conf_update` | Deletes the entries of links that no longer exist, if the number of links became smaller. **Leaks at every start** too. | `at_nvm_init` |
| `at_nvm_sys_msg_get` | `AT+SYSMSG`. `NVM_012`. | `at_nvm_init`, `at_query_cmd_sysmsg` |
| `at_nvm_sys_msg_set` | Saves it. | `at_setup_cmd_sysmsg` |
| `at_nvm_ap_type_config_get` | Whether the network needs a user name (EAP). `NVM_013`. | `esp_at_wifi_cmd_regist` |
| `at_nvm_ap_type_config_set` | Saves it. | `at_wifi_set_ap_type` |
| `at_nvm_eap_config_get` † | Name, method and login of an EAP network. `NVM_014`. | `at_eap_boot_start_fun`, `at_query_cmd_join_eap` |
| `at_nvm_eap_config_set` † | Saves them. | `at_setup_cmd_join_eap` |
| `at_nvm_wifi_reconn_config_get` | Interval and number of Wi-Fi retries. `NVM_017`. **Has a bug**, see above. | `at_nvm_init`, `at_query_cmd_cwjap`, `at_query_cmd_cwreconncfg` and 1 more |
| `at_nvm_wifi_reconn_config_set` | Saves them. | `at_setup_cmd_cwjap`, `at_setup_cmd_cwreconncfg` |
| `at_nvm_transmit_reconnect_config_get` | Reconnect interval of the transparent link. `NVM_018`. | `at_nvm_init`, `at_query_cmd_cipreconnintv` |
| `at_nvm_transmit_reconnect_config_set` | Saves it. | `at_setup_cmd_cipreconnintv` |
| `at_nvm_sockopt_get` | `AT+CIPTCPOPT` values of one link. `NVM_020`. **Can leak at every start**, see above. | `at_load_sockopt_from_flash`, `at_query_cmd_ciptcpopt` |
| `at_nvm_sockopt_set` | Saves them. | `at_plink_savesockopt` |
| `at_nvm_ipv6_config_get` | IPv6 on or off. `NVM_021`. | `at_nvm_init`, `at_setup_cmd_cipv6` |
| `at_nvm_ipv6_config_set` | Saves it. | `at_setup_cmd_cipv6` |
| `at_nvm_wifi_autoconn_config_get` | Join at start. `NVM_022`. If nothing is saved, takes the driver's old setting, or 1, and saves that. | `at_nvm_init` |
| `at_nvm_wifi_autoconn_config_set` | Saves it. | `at_setup_cmd_cwautoconn` |
| `at_nvm_restore` | For `AT+RESTORE`: stops Wi-Fi and erases the whole first NVS partition, including everything our firmware keeps there. A failure is not reported. | `at_exe_cmd_restore` |

## Extra flash partitions (`at_custom_partitions.c.obj`)

| Function | What it does | Called by |
|---|---|---|
| `at_custom_partitions_load` | Reads the table of partitions (certificates, factory settings) once, and keeps 40 bytes of heap per entry. Does not check for lack of memory. | `at_query_cmd_sysflash`, `esp_at_custom_partition_find` |
| `esp_at_custom_partition_find` | Finds one by name. The type and subtype it is given are ignored. | `at_get_pki_count`, `at_get_pki_item_data` and 2 more; our `un_sys_ctl.inc`, AT `at_uart_task.c` and 1 more open file |
| `at_query_cmd_sysflash` | `AT+SYSFLASH?`: lists them. | nothing |
| `at_setup_cmd_sysflash` | Erases (0), writes (1) or reads (2) a part of one. **Has bugs**, see above. | nothing |
| `at_flash_wait_data_callback` | Runs in the receive task when bytes arrive for a write, and wakes the command. | nothing |

## Ping (`at_pingCmd.c.obj`)

| Function | What it does | Called by |
|---|---|---|
| `esp_at_ping_cmd_regist` | Registers `AT+PING`. | AT `app_main.c` |
| `at_setup_cmd_ping` | `AT+PING`: prints the time in ms, or `+PING:TIMEOUT` and `ERROR`. | nothing |
| `esp_at_ping_process` | Looks up the host, sends one packet of 64 bytes and waits for the end, about 1 s at most plus the lookup. **Ignores a failed start**, see above. | `at_setup_cmd_ping` |
| `cmd_ping_on_ping_success` | Callback: keeps the time. 0 ms becomes 1. | nothing |
| `cmd_ping_on_ping_timeout` | Callback: keeps 1000 as the time. | nothing |
| `cmd_ping_on_ping_end` | Callback: writes the statistics to the log and wakes the command. | nothing |

## Sockets: the socket task (`at_ipCmd.c.obj`)

One task opens, accepts, reads and closes every link. Other tasks send it a request through a local UDP socket and wait for the answer. There are 5 links, numbered 0 to 4.

| Function | What it does | Called by |
|---|---|---|
| `esp_at_net_cmd_regist` | Starts the socket task and registers the 36 commands of this object. Returns 0 if the task cannot start. | AT `app_main.c` |
| `at_netconn_init` | Makes the table of links (196 bytes each) and loads the saved `AT+CIPTCPOPT` values. Restarts the chip if there is no memory. | `esp_at_module_init` |
| `at_socket_task` | Task, priority 4. Waits for data, new clients and requests at the same time. Takes new clients first, then reads from the links, then handles one request. | nothing |
| `at_create_local_socket` | Makes the local socket for requests: UDP, address 127.0.0.1, port 334. | `at_socket_task` |
| `at_socket_client_trigger_event` | Sends a request and waits, **without a time limit**, until the socket task has done it. Request 0 opens, 3 closes, 5 connects the transparent link again, 6 closes it after `+++`, 7 reads for `AT+CIPRECVDATA`; 2 and 4 only wake the task. Returns 1 for good, 0 for failed. **Needs a free socket**, see above. | `at_exe_cmd_cipclose`, `at_reconnect_timeout_cb`, `at_sending_data` and 9 more |
| `at_create_socket_handler` | Request 0: opens a link for number 0 to 4, the server for number 6. | `at_socket_task` |
| `at_update_link_state` | Works out the `STATUS:` number: 3 while a TCP or SSL link is open; otherwise, with an address, 4 if a link was closed before and 2 if not. | `at_create_client_socket`, `at_socket_server_listen`, `esp_at_socket_close_handle` and 1 more |
| `at_print_socket_errno` | Writes the error number of a socket to the log. | `at_get_link_available_bytes`, `at_sending_data`, `at_transparent_transmit_tcpip` |

## Sockets: opening and closing (`at_ipCmd.c.obj`)

| Function | What it does | Called by |
|---|---|---|
| `at_new_socket` | Makes a socket for a link type. Returns -1 for an unknown type. | `at_create_local_socket`, `at_create_server_socket`, `at_create_tcp_socket` and 4 more |
| `at_create_client_socket` | Opens a link of any type and prints `CONNECT` or `+LINK_CONN`. Does not check whether it got memory for that text. | `at_create_socket_handler`, `at_socket_retry_conn` |
| `at_create_tcp_socket` | Connects a TCP link. Waits as long as lwIP keeps trying, about 9.5 s for a silent host. **Has a bug with IPv6 addresses**, see above. | `at_create_client_socket` |
| `at_create_udp_socket` | Opens a UDP link. A link that follows the sender is refused in transparent mode. | `at_create_client_socket` |
| `at_create_ssl_socket` | Connects a TLS link, 10 s at most, with the CPU at 160 MHz. Frees the certificates afterwards. | `at_create_client_socket` |
| `at_plink_setsockopt` | Sets the socket options of a link. TCP and TLS: keepalive (first test after the set time, then every second, 3 tries). TCP only: linger, send time limit, no-delay. UDP: broadcast, and joining a multicast group. | `at_create_ssl_socket`, `at_create_tcp_socket`, `at_create_udp_socket` and 3 more |
| `at_plink_savesockopt` | Keeps the `AT+CIPTCPOPT` values, and saves them if `AT+SYSSTORE=1`. | `at_setup_cmd_ciptcpopt` |
| `at_load_sockopt_from_flash` | Loads them at start. Without saved values: linger off, Nagle on, no send time limit. | `at_netconn_init` |
| `esp_at_socket_close_handle` | Closes a link and frees its TLS data, prints `CLOSED`, and lets the server listen again when there is room. | `at_socket_task` |
| `at_socket_client_cleanup_all_task` | For a lost network: closes the plain TCP links, but not TLS or UDP. In passive mode a link with unread data stays open. | `esp_at_wifi_event_handler`; our `un_boot6.inc`, our `un_saved_link.inc` |
| `at_create_server_socket` | Opens the server port. **Can hang the socket task for ever**, see above. | `at_create_socket_handler` |
| `at_socket_server_listen` | Accepts a client on the lowest free link and prints `CONNECT`. The client gets the keepalive time that this link number had before. **Not usable for SSL**, see above. | `at_socket_task` |
| `at_socket_server_cleanup` | Asks the socket task to close the server. Always returns 1. | `at_create_server_socket`, `at_setup_cmd_cipserver`, `at_unlisten_when_reach_conn_max` |
| `at_unlisten_when_reach_conn_max` | When the server is full, closes its port and only reserves it, so new clients are refused. **Can hang** in the same way as `at_create_server_socket`. | `at_socket_task` |
| `at_server_timeout_cb` | Timer, every second: closes clients that were quiet for `AT+CIPSTO` seconds. **Ignores passive reads**, see above. | nothing |
| `trans_client_create` † | Only makes a socket and sets its options. Connects nothing. | nothing |

## Sockets: receiving and sending (`at_ipCmd.c.obj`)

Return values of the send functions: 3 `SEND OK`, 4 `SEND FAIL`.

| Function | What it does | Called by |
|---|---|---|
| `at_process_recv_socket` | Reads what a link has received, up to 2,920 bytes at a time, and prints it. Needs a free block of 2,988 bytes. **Closes links it should not**, see above. | `at_socket_task` |
| `at_read_data_from_link` | Reads from a TCP, TLS or UDP link. For UDP also keeps the sender. | `at_process_recv_socket` |
| `at_construct_head` | Writes the `+IPD` header, with the sender if `AT+CIPDINFO=1`. | `at_process_recv_socket` |
| `at_construct_tail` | Adds CR LF after the data. The length in `+IPD` does not count it. | `at_process_recv_socket` |
| `at_post_link_data` | Hands the data to the UART, or to the link's own callback. Also decides where a UDP link sends next: change mode 2 follows every sender, 1 only the first. | `at_process_recv_socket` |
| `at_get_link_available_bytes` | Bytes waiting on a link. For TLS the decoded bytes if there are any, otherwise the raw ones. | `at_process_passive_read_event`, `at_process_recv_socket`, `at_query_cmd_ciprecvlen` and 2 more |
| `at_process_passive_read_event` | Request 7: answers `AT+CIPRECVDATA`. `ERROR` if nothing is there. Announces what is left with a new `+IPD`. | `at_socket_task` |
| `at_sending_data` | Sends the data of `AT+CIPSEND`: prints `Recv n bytes`, repeats until all is accepted, and keeps to the send time limit if there is one. | `at_process_task` |
| `at_write_data_to_link` | Writes to a TCP, TLS or UDP link. | `at_sending_data`, `at_transparent_transmit_tcpip` |
| `esp_at_tls_conn_read` † | Reads from a TLS link. ESP-AT replaces it with the version in `at_workaround.c`. | `at_get_link_available_bytes`, `at_process_passive_read_event`, `at_read_data_from_link` |
| `esp_at_tls_conn_write` † | The same for writing. | `at_write_data_to_link` |
| `at_set_sending_id` | Stores which link the next data is for. | `at_recv_task` |
| `at_current_is_sendex_mode` | 1 if that data came with `AT+CIPSENDEX`. | `at_recv_task` |
| `at_is_waiting_data_to_send` † | Always 0. | nothing |

## Sockets: transparent mode (`at_ipCmd.c.obj`)

Always link 0. How it behaves is described in [libesp8266_at_core.md](libesp8266_at_core.md).

| Function | What it does | Called by |
|---|---|---|
| `at_trans_client_init` | Prepares link 0 from the saved link and starts transparent mode. Needs the link to be switched on, the client role and a host name. | `at_nvm_init` |
| `trans_config_reinit` | Enters transparent mode at start and prints `>` at once. The first connection attempt comes one reconnect interval later. **Too early by a moment**, see above. | `at_trans_client_init` |
| `at_transparent_transmit_set_func` | Sets the send function and makes the 2,920-byte buffer. **Loops for ever without memory**, see above. | `at_exe_cmd_cipsend`, `trans_config_reinit` |
| `at_transparent_transmit_preprocess` | Gets each block from the receive task. A block of exactly `+++` ends the mode; any other is copied into the buffer and queued. | `at_recv_task` |
| `at_transparent_transmit` | Sends a queued block, while holding the socket lock. | `at_process_task` |
| `at_transparent_transmit_tcpip` | The send function for link 0. Returns the length, or -1. Drops the block if the link is down. | nothing |
| `esp_at_transmit_terminal` | Leaves transparent mode: stops the retries and frees the buffer. Waits for the socket lock first. `AT+CIPMODE` stays 1, so `AT+CIPSEND=<n>` is refused until `AT+CIPMODE=0`. | `at_recv_task`, `at_transparent_transmit_preprocess`; our `un_boot6.inc`, our `un_saved_link.inc` and 1 more open file |
| `esp_at_transmit_terminal_from_isr` † | Only sends the "leave" message, from an interrupt. | nothing |
| `at_reconnect_timeout_cb` | Timer: asks for a new connection attempt. Without an address it only starts itself again, except in soft-AP mode. | nothing |
| `at_socket_retry_conn` | Request 5: looks up the host again and connects. Returns 0 for a failure, and the socket task then starts the timer again. | `at_socket_task` |
| `at_get_transmission_mode` | 0 normal, 1 after `AT+CIPMODE=1`, 3 while transparent mode is running. | `at_create_udp_socket`, `at_exe_cmd_cipsend` and 14 more; our `un_boot6.inc`, our `un_saved_link.inc` |
| `at_set_transmission_mode` | Stores it. | `at_exe_cmd_cipsend`, `at_recv_task`, `at_setup_cmd_cipmode` and 2 more |
| `at_is_transmission_send_mode` | 1 while transparent mode is running. | `at_create_client_socket`, `at_free_tls_cfg`, `esp_at_wifi_event_handler` |
| `at_get_transmit_reconnect_interval` | Time between attempts, in ms. | `at_reconnect_timeout_cb`, `at_socket_task` |
| `at_set_transmit_reconnect_interval` | Stores it, 1 to 36000. Returns 0, or -1 for a value outside that. | `at_nvm_init`, `at_setup_cmd_cipreconnintv`; our `un_saved_link.inc` |

## Sockets: links, types and addresses (`at_ipCmd.c.obj`)

Link types: 0 TCP, 1 UDP, 2 SSL; 3, 4 and 5 are the same three for IPv6.

| Function | What it does | Called by |
|---|---|---|
| `at_get_netconn_max_num` | Number of links: 5. | `at_nvm_init` |
| `at_get_active_netconn_num` | Number of open links. | `at_setup_cmd_cipmux` |
| `at_get_netconn_avail_num` | Number of free links. | `at_unlisten_when_reach_conn_max` |
| `at_get_orphan_link_num` | Clients that are still open although their server was closed. | `at_setup_cmd_cipservermaxconn`, `at_unlisten_when_reach_conn_max`, `esp_at_socket_close_handle` |
| `at_get_unused_link_id` | Lowest free link, or -1. | `at_setup_cmd_cipstart` |
| `at_link_id_is_connected` | 1 if the link is open. With number 5: 1 if any link is open. | `at_setup_cmd_alpn`, `at_setup_cmd_common_name`, `at_setup_cmd_psk_common` and 1 more |
| `esp_at_get_socket_by_link_id` † | Socket number of a link, or -1. | nothing |
| `esp_at_custom_net_ops_regist` † | Sets callbacks for receiving, connecting and closing on one link. With them, the data does not go to the UART. | nothing |
| `at_get_socket_type_id_by_type_str` | Turns `"TCP"`, `"UDP"`, `"SSL"` and the three with `v6` into the number. No text means TCP, an unknown one gives -1. | `at_setup_cmd_cipserver`, `at_setup_cmd_cipstart`, `at_setup_cmd_savetranslink` |
| `at_get_socket_type_str_by_type_id` | The other way round. | `at_create_client_socket`, `at_exe_cmd_cipstatus`, `at_query_cmd_cipserver` and 3 more |
| `at_get_trans_proto_by_type_id` | 1 TCP, 2 UDP, 3 SSL, 0 unknown. | `at_create_client_socket`, `at_plink_setsockopt`, `at_process_passive_read_event` and 10 more |
| `at_get_ip_proto_by_type_id` | Which addresses a type accepts: 1 for types 0 to 2, IPv4 or IPv6; 3 for the others, only IPv6. | `at_setup_cmd_cipsend`, `at_setup_cmd_cipstart`, `at_socket_retry_conn` |
| `at_get_socket_family_by_type_id` | The lwIP number: 2 for IPv4, 10 for IPv6, 0 unknown. | `at_create_client_socket`, `at_create_server_socket`, `at_socket_server_listen` and 1 more |
| `at_get_cip_recv_mode` | 0 active, 1 passive. | `at_query_cmd_ciprecvmode`, `at_setup_cmd_ciprecvdata`, `at_socket_client_cleanup_all_task` and 1 more |
| `at_set_cip_recv_mode` | Stores it. Ignores values above 1. | `at_setup_cmd_ciprecvmode` |
| `at_get_cipstart_mode` | 0 if the command names the link, 1 for `AT+CIPSTARTEX`. | `at_setup_cmd_cipstart`, `at_setup_cmd_ciptcpopt` |
| `at_set_cipstart_mode` | Stores it. Ignores values above 1. | `at_setup_cmd_cipstartex` |
| `at_hostname_to_ipaddr` | Looks up a host name. The second value picks the kind: 1 either, 2 IPv4, 3 IPv6. An address written as text is accepted whatever its kind. Returns -1 on failure. | `at_setup_cmd_cipdomain`, `at_setup_cmd_cipsend`, `at_setup_cmd_cipstart` and 3 more |
| `at_ipv4_addr_is_valid` | 1 for four numbers up to 255 with dots. | `at_str_to_ip4addr` |
| `at_str_to_ip4addr` | Turns such a text into an address. 0, or -1 if it is wrong. | `at_setup_cmd_cipap`, `at_setup_cmd_cipsta` |
| `at_ipv6_is_enable` | Returns the `AT+CIPV6` setting. | `at_exe_cmd_cifsr`, `at_query_cmd_cipap`, `at_query_cmd_cipsta` and 1 more |
| `at_ipv6_set` | Stores it. | `at_nvm_init`, `at_setup_cmd_cipv6`; our `un_saved_link.inc` |
| `at_set_dns_server` | Sets one of the three DNS servers, and notes whether it was set by hand. Not saved. | `at_nvm_init`, `at_setup_cmd_cipdns` |
| `at_restore_dns_server` | Puts servers set by hand back, because DHCP overwrites them. With 1, puts all of them back. | `at_setup_cmd_cipsta`, `at_setup_cmd_cwdhcp`, `esp_at_wifi_event_handler` |

## Sockets: TLS settings and certificates (`at_ipCmd.c.obj`)

Server name, certificate name, ALPN, key and cipher list belong to **one connection**. They are freed when it closes or fails, except in transparent mode, and are never saved.

| Function | What it does | Called by |
|---|---|---|
| `at_socket_client_create_cfg` | Collects the settings and certificates for a TLS connection. **Can switch off checks**, see above. | `at_create_ssl_socket` |
| `at_ssl_client_config_set` | Stores the `AT+CIPSSLCCONF` values of a link in RAM: 0 no certificates, 1 ours, 2 check the server, 3 both; then certificate number and CA number. Of these two only the CA number is checked, below 5. Returns 1, or 0 for bad values. | `at_nvm_init`, `at_setup_cmd_cipsslcconf`; our `un_saved_link.inc` |
| `at_get_pki_partition_name` | Name of a certificate partition. Group: 1 client, 2 server, 3 Wi-Fi login (EAP), 4 MQTT. Kind: 1 CA, 2 certificate, 3 key. | `at_get_pki_count`, `at_get_pki_item_data`, `at_get_pki_item_length` |
| `at_get_pki_count` | Number of entries in it. 255 if it is missing. | `at_setup_cmd_cipsslcconf` |
| `at_get_pki_item_length` | Length of an entry, and where it starts. 0 if it is missing. | `at_conn_wpa2_enterprise`, `at_get_pki_data`, `at_mqtt_tls_config` and 1 more |
| `at_get_pki_item_data` | Reads it. | `at_get_pki_data`, `at_socket_client_create_cfg` |
| `at_get_pki_data` † | Finds and reads an entry in one step. | `at_conn_wpa2_enterprise`, `at_mqtt_tls_config` |
| `at_free_tls_pki` | Frees the certificate copies and the collected settings after connecting. | `at_create_ssl_socket` |
| `at_free_tls_cfg` | Frees these five settings of a link. Does nothing in transparent mode. | `at_create_ssl_socket`, `esp_at_socket_close_handle` |
| `at_free_tls_sni` | Frees the server name (SNI) of one link. This one and the next four treat number 5 as "all links". | `at_free_tls_cfg`, `at_setup_cmd_sni` |
| `at_free_tls_common_name` | Frees the certificate name. | `at_free_tls_cfg`, `at_setup_cmd_common_name` |
| `at_free_tls_alpn` | Frees the ALPN list. | `at_free_tls_cfg`, `at_setup_cmd_alpn` |
| `at_free_tls_psk` | Frees the shared key and its name. | `at_free_tls_cfg`, `at_plink_set_psk`, `at_setup_cmd_psk_common` |
| `at_free_tls_cipher` | Frees the cipher list. | `at_free_tls_cfg`, `at_setup_cmd_cipher` |
| `at_is_valid_cipher_suite` | 1 if our TLS library supports a cipher. | `at_setup_cmd_cipher` |
| `at_plink_set_psk` | Stores a shared key and its name for one link. **Loops for ever without memory**, see above. | `at_setup_cmd_psk_common` |
| `at_port_print_psk` | Prints one, as text or hex. | `at_query_cmd_psk_common` |

## Socket commands: links and data (`at_ipCmd.c.obj`)

With `AT+CIPMUX=1` the link number comes first in the parameters below; with 0 it is left out.

| Function | What it does | Called by |
|---|---|---|
| `at_setup_cmd_cipstart` | `AT+CIPSTART`: opens a link. Type, host, port; then TCP and SSL: keepalive 0 to 7200 s; UDP: local port and change mode 0 to 2; then a local address. **Long host names do damage**, see above. | `at_setup_cmd_cipstartex` |
| `at_setup_cmd_cipstartex` | `AT+CIPSTARTEX`: the same on the lowest free link, **with the same bug**, see above. | nothing |
| `at_exe_cmd_cipclose` | `AT+CIPCLOSE` for `AT+CIPMUX=0`. | nothing |
| `at_setup_cmd_cipclose` | For `AT+CIPMUX=1`: closes one link, or all with 5. Says `OK` even if the request failed. `ERROR` if the link is not open. | nothing |
| `at_setup_cmd_cipsend` | `AT+CIPSEND=<n>`: takes 1 to 2048 bytes after `>`. A UDP link may get a new host and port, which it keeps. Refused unless `AT+CIPMODE=0`. | `at_setup_cmd_cipsendex` |
| `at_setup_cmd_cipsendex` | `AT+CIPSENDEX`: the same, and `\0` ends the data early. **Stays on**, see above. | nothing |
| `at_exe_cmd_cipsend` | `AT+CIPSEND` alone: enters transparent mode. Needs `AT+CIPMUX=0`, `AT+CIPMODE=1` and an open link. | nothing |
| `at_query_cmd_ciprecvmode` | `AT+CIPRECVMODE?` | nothing |
| `at_setup_cmd_ciprecvmode` | 0 active, 1 passive. | nothing |
| `at_query_cmd_ciprecvlen` | `AT+CIPRECVLEN?`: bytes waiting on each link. | nothing |
| `at_setup_cmd_ciprecvdata` | `AT+CIPRECVDATA`: asks for up to that many bytes, in passive mode only. The socket task prints the answer. **Can stay busy**, see `at_socket_client_trigger_event` above. | nothing |
| `at_exe_cmd_cipstatus` | `AT+CIPSTATUS`: the `STATUS:` number and all open links. **Can overflow**, see above. | nothing |
| `at_query_cmd_cipstate` | `AT+CIPSTATE?`: only the links. **Can overflow** too. | nothing |
| `at_query_cmd_cipmux` | `AT+CIPMUX?` | nothing |
| `at_setup_cmd_cipmux` | One link (0) or several (1). Refused while a TCP or SSL link is open. 1 needs `AT+CIPMODE=0`; 0 needs the server off and no link open. | nothing |
| `at_query_cmd_cipmode` | `AT+CIPMODE?` | nothing |
| `at_setup_cmd_cipmode` | Normal (0) or transparent (1). Needs `AT+CIPMUX=0`. Refuses 1 while a UDP link follows its sender. | nothing |
| `at_query_cmd_cipipdinfo` | `AT+CIPDINFO?`: prints `true` or `false`, without a line end. | nothing |
| `at_setup_cmd_cipipdinfo` | Whether `+IPD` shows the sender. | nothing |
| `at_query_cmd_ciptcpopt` | `AT+CIPTCPOPT?` | nothing |
| `at_setup_cmd_ciptcpopt` | Linger (-1 off), no-delay (0 or 1), send time limit in ms. Applied to open links at once. Says `OK` even if saving failed. | nothing |
| `at_query_cmd_cipreconnintv` | `AT+CIPRECONNINTV?` | nothing |
| `at_setup_cmd_cipreconnintv` | Time between attempts in transparent mode, 1 to 36000 times 100 ms. A failed save is not reported. | nothing |
| `at_setup_cmd_savetranslink` | `AT+SAVETRANSLINK`: link to open at start: 1, host, port, type, then keepalive or UDP local port. 0 turns it off. Looks the host up first, so it needs a network for a name. **Has bugs**, see above. | nothing |

## Socket commands: server (`at_ipCmd.c.obj`)

| Function | What it does | Called by |
|---|---|---|
| `at_query_cmd_cipserver` | `AT+CIPSERVER?`: 0, or 1 with port and type. | nothing |
| `at_setup_cmd_cipserver` | Starts the server (port, default 333; type) or stops it. `=0,1` also closes its clients. Needs `AT+CIPMUX=1`. **Can hang**, see `at_create_server_socket` above. | nothing |
| `at_query_cmd_cipservermaxconn` | `AT+CIPSERVERMAXCONN?` | nothing |
| `at_setup_cmd_cipservermaxconn` | Most clients at once, 1 to 5. Only while the server is off. | nothing |
| `at_query_cmd_cipsto` | `AT+CIPSTO?` | nothing |
| `at_setup_cmd_cipsto` | Seconds until a quiet client is closed, 0 to 7200, 0 for never. Only while the server runs. | nothing |

## Socket commands: addresses, DNS and time (`at_ipCmd.c.obj`)

| Function | What it does | Called by |
|---|---|---|
| `at_exe_cmd_cifsr` | `AT+CIFSR`: our addresses and MAC addresses. | nothing |
| `at_query_cmd_cipsta` | `AT+CIPSTA?`: station address, router and mask. | nothing |
| `at_setup_cmd_cipsta` | Sets them and turns DHCP off. Without a router: x.x.x.1; without a mask: 255.255.255.0. With `AT+SYSSTORE=1` saves them and the DHCP state. | nothing |
| `at_query_cmd_cipap` | `AT+CIPAP?`: the same for the soft-AP. | nothing |
| `at_setup_cmd_cipap` | Sets them, with the same defaults, and starts the DHCP server of the soft-AP again. | nothing |
| `at_query_cmd_cipstamac` | `AT+CIPSTAMAC?` | nothing |
| `at_setup_cmd_cipstamac` | Station MAC address. All 00 or all FF is refused. | nothing |
| `at_query_cmd_cipapmac` | `AT+CIPAPMAC?` | nothing |
| `at_setup_cmd_cipapmac` | The same for the soft-AP. | nothing |
| `at_query_cmd_cipv6` | `AT+CIPV6?` | nothing |
| `at_setup_cmd_cipv6` | IPv6 on or off. | nothing |
| `at_query_cmd_cipdns` | `AT+CIPDNS?`: 1 if servers were set by hand, then the servers. | nothing |
| `at_setup_cmd_cipdns` | 1 with up to three servers, or alone for 208.67.222.222 and 8.8.8.8. 0 deletes the saved ones and lets DHCP choose again; until it does, those two are used. | nothing |
| `at_setup_cmd_cipdomain` | `AT+CIPDOMAIN`: looks up a name. Second value: 1 either kind, 2 IPv4, 3 IPv6. | nothing |
| `at_query_cmd_cipsntpcfg` | `AT+CIPSNTPCFG?`: time zone and servers. **Loses minutes**, see above. | nothing |
| `at_setup_cmd_Cipsntpcfg` | Time from the network: on or off, time zone in hours (-12 to 14) or as hhmm, up to three servers. Not saved. **Has a bug below one hour**, see above. | nothing |
| `at_query_cmd_cipsntptime` | `AT+CIPSNTPTIME?`: the time. Does not wait for the first answer from the network, so it can be wrong early on. No line end. | nothing |

## Socket commands: TLS (`at_ipCmd.c.obj`)

SNI, certificate name, ALPN and shared key can change only while the link is closed. The certificates and the ciphers can change at any time, for the next connection. With `AT+CIPMUX=1`, number 5 sets all links.

| Function | What it does | Called by |
|---|---|---|
| `at_query_cmd_cipsslcconf` | `AT+CIPSSLCCONF?` | nothing |
| `at_setup_cmd_cipsslcconf` | Certificates to use, see `at_ssl_client_config_set`. The only TLS setting that is saved. With `AT+CIPMUX=0` it sets all links. **Accepts missing certificates**, see above. | nothing |
| `at_query_cmd_cipher` | `AT+CIPSSLCCIPHER?`: lists the ciphers we **support**, not the ones that were set. | nothing |
| `at_setup_cmd_cipher` | Ciphers to offer: a count, then the numbers. 0 clears the list. Unknown numbers are left in as long as one is good. **Has a bug with all links**, see above. | nothing |
| `at_query_cmd_sni` | `AT+CIPSSLCSNI?` | nothing |
| `at_setup_cmd_sni` | Name of the server, up to 64 characters. It is sent, and the certificate must match it. | nothing |
| `at_query_cmd_common_name` | `AT+CIPSSLCCN?` | nothing |
| `at_setup_cmd_common_name` | Name that the certificate must show. **Ignored if an SNI is set.** | nothing |
| `at_query_cmd_alpn` | `AT+CIPSSLCALPN?` | nothing |
| `at_setup_cmd_alpn` | Protocols to offer: a count up to 5, then the names. **Loops for ever without memory**, see above. | nothing |
| `at_query_cmd_psk` | `AT+CIPSSLCPSK?`: prints the key. | nothing |
| `at_setup_cmd_psk` | Shared key and its name instead of certificates, up to 32 characters each. **Does not work in our build**, see above. | nothing |
| `at_query_cmd_psk_hex` | `AT+CIPSSLCPSKHEX?`: the same in hex. | nothing |
| `at_setup_cmd_psk_hex` | The key in hex. **Does not work in our build** either, see above. | nothing |
| `at_query_cmd_psk_common` | Does the work for both queries. | `at_query_cmd_psk`, `at_query_cmd_psk_hex` |
| `at_setup_cmd_psk_common` | Does the work for both settings. **Takes wrong hex digits**, see above. | `at_setup_cmd_psk`, `at_setup_cmd_psk_hex` |

## Wi-Fi with a user name (EAP) (`at_eapCmd.c.obj`)

`AT+CWJEAP` is off in our build. Our firmware keeps only the three small functions for the network type.

| Function | What it does | Called by |
|---|---|---|
| `esp_at_eap_cmd_regist` † | Joins the saved network if it is of this kind, then registers `AT+CWJEAP`. | AT `app_main.c` |
| `at_wifi_get_ap_type` | Kind of the stored network: 0 normal, 1 with a user name. With 1 our firmware does **not** join at start; the next `AT+CWJAP` sets it back to 0. | `at_setup_cmd_cwmode`, `esp_at_eap_cmd_regist`, `esp_at_wifi_cmd_regist` and 1 more |
| `at_wifi_set_ap_type` | Stores it, and saves it if `AT+SYSSTORE=1`. | `at_exe_cmd_cwjap`, `at_setup_cmd_cwjap`, `at_setup_cmd_join_eap` |
| `at_wifi_set_ap_type_to_ram` | Stores it without saving. | `esp_at_wifi_cmd_regist` |
| `at_eap_print` | Prints an error code of this group, `0x010A80nn`. | `at_conn_wpa2_enterprise`, `at_eap_boot_start_fun`, `at_query_cmd_join_eap` and 2 more |
| `at_eap_boot_start_fun` † | Loads the saved login and joins. Restarts the chip if there is no memory. | `esp_at_eap_cmd_regist` |
| `at_conn_wpa2_enterprise` † | Hands name, login and certificates to the Wi-Fi driver. Returns 0 for good. | `at_eap_boot_start_fun`, `at_setup_cmd_join_eap` |
| `at_release_wpa2` † | Frees the certificates and clears the login in the driver. | `at_eap_boot_start_fun`, `at_setup_cmd_join_eap`, `esp_at_wifi_event_handler` |
| `at_query_cmd_join_eap` † | `AT+CWJEAP?`: prints the login, **with the password**. | nothing |
| `at_setup_cmd_join_eap` † | Network name, method 0 to 2, identity, user name, password, security 0 to 3, time limit 3 to 600 s (15). Method 0 needs our certificate. **Leaks**, see above. | nothing |

## HTTP (`at_httpCmd.c.obj`)

Off in our build.

| Function | What it does | Called by |
|---|---|---|
| `esp_at_http_cmd_regist` † | Registers the three commands. | AT `app_main.c` |
| `at_setup_cmd_httpclient` † | `AT+HTTPCLIENT`: one request. Method (1 HEAD, 2 GET, 3 POST, 4 PUT, 5 DELETE), content type, address, data, extra headers. **Leaks**, see above. | nothing |
| `at_setup_cmd_httpgetsize` † | `AT+HTTPGETSIZE`: size of a page. | nothing |
| `at_setup_cmd_httpcpost` † | `AT+HTTPCPOST`: takes the given number of bytes after `>` and posts them. **Can leak**, see above. | nothing |
| `at_http_event_handler` † | Callback of the HTTP client. Prints what arrives as `+HTTPCLIENT:<length>,<data>`; for HEAD, the headers. | nothing |
| `at_http_post_wait_data_callback` † | Runs in the receive task when bytes for a POST arrive, and wakes the command. | nothing |

## MQTT (`at_mqtt_cmd.c.obj`)

Off in our build. Only link 0 exists.

| Function | What it does | Called by |
|---|---|---|
| `esp_at_mqtt_cmd_regist` † | Registers the 14 commands. | AT `app_main.c` |
| `at_setup_cmd_mqtt_user_config` † | `AT+MQTTUSERCFG`: kind of connection (1 plain, 2 to 5 TLS, 6 WebSocket, 7 to 10 secure WebSocket), client name, user, password, certificates, path. | nothing |
| `at_setup_cmd_mqtt_client_id` † | Replaces the client name. | nothing |
| `at_setup_cmd_mqtt_username` † | Replaces the user name. | nothing |
| `at_setup_cmd_mqtt_password` † | Replaces the password. | nothing |
| `at_setup_cmd_mqtt_long_client_id` † | The same for up to 1,024 bytes, sent after `>`. **Leaks**, see above. | nothing |
| `at_setup_cmd_mqtt_long_username` † | The same for the user name. **Leaks** too. | nothing |
| `at_setup_cmd_mqtt_long_password` † | The same for the password. **Leaks** too. | nothing |
| `at_setup_cmd_mqtt_conn_config` † | `AT+MQTTCONNCFG`: keepalive, session, and the last message the server sends for us. | nothing |
| `at_query_cmd_mqtt_connect` † | `AT+MQTTCONN?`: state and server. | nothing |
| `at_setup_cmd_mqtt_connect` † | Connects and waits, without a time limit of its own. | nothing |
| `at_setup_cmd_mqtt_publish` † | `AT+MQTTPUB`: topic up to 128 and text up to 256 characters. | nothing |
| `at_setup_cmd_mqtt_publish_raw` † | `AT+MQTTPUBRAW`: takes the data after `>`. Answers `+MQTTPUB:OK` or `+MQTTPUB:FAIL`. | nothing |
| `at_query_cmd_mqtt_subscribe` † | `AT+MQTTSUB?`: the topics. | nothing |
| `at_setup_cmd_mqtt_subscribe` † | Adds a topic, 10 at most. **Can say `OK` too early**, see above. | nothing |
| `at_setup_cmd_mqtt_unsubscribe` † | Removes one. | nothing |
| `at_setup_cmd_mqtt_clean` † | `AT+MQTTCLEAN`: disconnects and frees everything. | nothing |
| `mqtt_event_handler` † | Callback of the MQTT client: prints messages and connection changes, wakes waiting commands. **A long topic damages memory**, see above. | nothing |
| `at_mqtt_param_prepare` † | Builds the address and the settings for the client. | `at_setup_cmd_mqtt_connect` |
| `at_mqtt_tls_config` † | Loads the certificates that the kind of connection needs. | `at_mqtt_param_prepare` |
| `at_mqtt_release_tls_config` † | Frees them. | `at_mqtt_free` |
| `at_mqtt_subscribe_topics` † | Subscribes to all topics again after a reconnect. | `mqtt_event_handler` |
| `at_mqtt_reflesh_sub_info` † | Adds a topic to our list or removes it. A full list is only noted in the log. | `at_setup_cmd_mqtt_subscribe`, `at_setup_cmd_mqtt_unsubscribe` |
| `at_mqtt_find_link_index_by_client_handle` † | Finds the link of a client. | `mqtt_event_handler` |
| `at_mqtt_wait_data_callback` † | Runs in the receive task when bytes arrive after `>`, and wakes the command. | nothing |
| `at_mqtt_free` † | Frees parts of a link. A number from 0 to 5 says which. | `at_setup_cmd_mqtt_clean`, `at_setup_cmd_mqtt_connect` |
| `at_free_mqtt_config` † | Frees client name, user name and password. | `at_mqtt_free` |
| `at_hostname_verify` † | 1 if a host name has only letters, digits, `-` and `.`. | `at_setup_cmd_mqtt_connect` |
| `at_mqtt_print` † | Prints an error code of this group, `0x010A60nn`. Those for an empty text are only warnings and go to the log. | `at_mqtt_param_prepare`, `at_mqtt_tls_config`, `at_query_cmd_mqtt_connect` and 15 more |

## mDNS (`at_mdnsCmd.c.obj`)

Off in our build.

| Function | What it does | Called by |
|---|---|---|
| `esp_at_mdns_cmd_regist` † | Registers `AT+MDNS`. | AT `app_main.c` |
| `at_setup_cmd_mdns` † | 1 with host name, service and port: makes us known in the local network, always as a TCP service. 0 stops. | nothing |

## SmartConfig (`at_smartconfigCmd.c.obj`)

Off in our build.

| Function | What it does | Called by |
|---|---|---|
| `esp_at_smartconfig_cmd_regist` † | Registers the two commands. | AT `app_main.c` |
| `at_exe_cmd_smartstart` † | `AT+CWSTARTSMART`: waits for a phone to send the network name and password, by either method. | nothing |
| `at_setup_cmd_smartstart` † | The same with a method (1 ESPTOUCH, 2 AirKiss, 3 both) and the weakest encryption allowed, 0 to 7. | nothing |
| `at_exe_cmd_smartstop` † | `AT+CWSTOPSMART`: stops it. Needed after success too. | nothing |
| `at_smartconfig_event_handler` † | Callback of SmartConfig: prints name and password, stores them and joins. | nothing |

## WPS (`at_wpsCmd.c.obj`)

Off in our build.

| Function | What it does | Called by |
|---|---|---|
| `esp_at_wps_cmd_regist` † | Registers `AT+WPS`. | AT `app_main.c` |
| `at_setup_cmd_wps` † | 1 starts waiting for the button on the router, 0 stops. Then the weakest encryption allowed, 0 to 7. | nothing |
| `at_wps_event_handler` † | Callback for WPS events. **Ignores failures**, see above. | nothing |
