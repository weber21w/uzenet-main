# `libesp8266_at_core.a` — ESP-AT Command Parser, IP Stack Bridge & Port Layer

- **Archive path**: `components/at/lib/libesp8266_at_core.a`
- **Linked objects**: **10**
- **Total linked size**: `190 B` `.iram`, `78,241 B` `.text`, `7,908 B` `.rodata`, `81 B` `.data`, `3,075 B` `.bss`
- **Functions**: **361** (161 of them exported). With the five objects we leave out: 406. Every one has been read
- **ASFLAGS**: `--longcalls` (`separate_literals` — uses separate `.literal.<fn>` sections, NOT `--text-section-literals`!)

**Looking up one function?** See [libesp8266_at_core_functions.md](libesp8266_at_core_functions.md): all 406, with callers, result and error codes, and known bugs.

> **No direct hardware MMIO or IRQ lockouts**: Every single object in `libesp8266_at_core.a` has `0` direct MMIO register accesses, `0` `rsil`/`vPortETSIntrLock` calls, and `0` `ets_delay_us()` calls! All hardware I/O goes through the open-source `main/interface/uart/at_uart_task.c` adapter (which `uzenet-main`'s `apply_overlay.py` wraps) and LwIP / `esp_wifi_*` APIs.

---

## Object Inventory (10 Objects)

| Object | `.text`/`.iram` (B) | `.rodata` | `.data`/`.bss` | Funcs | Subsystem Role |
|---|---:|---:|---:|---:|---|
| `src/libesp8266_at_core/at_ipCmd.S` | 39,567 + **97 IRAM** | 4,323 | 38 / 158 | 157 | Largest single blob object! All `AT+CIP*` commands, TCP/UDP/SSL netconn management, `at_transparent_transmit`, `esp_at_get_socket_by_link_id`, DNS restore/set |
| `src/libesp8266_at_core/at_wifiCmd.S` | 14,389 | 1,462 | 17 / 54 | 63 | All `AT+CW*` commands (`CWJAP`, `CWLAP`, `CWLIF`, DHCP, reconnect/autoconn, auth floor) |
| `src/libesp8266_at_core/at_nvm.S` | 6,429 | 488 | 0 / 0 | 37 | NVS persistence getters/setters for AT Wi-Fi/EAP/SoftAP/reconnect/IP settings |
| `src/libesp8266_at_core/at_eapCmd.S` | 3,732 | 143 | 0 / 152 | 10 | WPA2-Enterprise. Our build links only its small helpers: `AT+CWJEAP` is off |
| `src/libesp8266_at_core/at_port.S` | 3,543 | 339 | 4 / **2,322** | 11 | AT port state machine, command buffer (2,305 bytes), `esp_at_port_enter_specific` / `exit_specific`, `esp_at_response_result`, `esp_at_module_init`, `at_send_busy` |
| `src/libesp8266_at_core/at_baseCmd.S` | 3,149 | 783 | 2 / 9 | 36 | Basic AT commands (`AT`, `ATE`, `AT+RST`, `AT+GMR`, `AT+SYSMSG`, `AT+SYSSTORE`, `AT+SLEEP`) |
| `src/libesp8266_at_core/at_commom.S` | 2,946 + **93 IRAM** | 19 | 20 / 364 | 35 | *(Espressif typo "commom")* Command parser (`at_cmd_parse`), `esp_at_port_recv_data_notify[_from_isr]`, custom callback hooks (`status`, `pre_sleep`, `pre_deepsleep`, `pre_restart`), MAC string parser |
| `src/libesp8266_at_core/at_init_para.S` | 1,731 | 44 | 0 / 0 | 1 | `at_nvm_init` (boot parameter initialization) |
| `src/libesp8266_at_core/at_custom_partitions.S` | 1,573 | 69 | 0 / 8 | 5 | `AT+SYSFLASH` & `esp_at_custom_partition_find` |
| `src/libesp8266_at_core/at_pingCmd.S` | 1,182 | 238 | 0 / 8 | 6 | `AT+PING` (`esp_at_ping_cmd_regist`) |

---

## UzeNet `apply_overlay.py` Integration Touchpoints

`weber21w/uzenet-main`'s `custom-firmware/tools/apply_overlay.py` intercepts the boundary between `at_uart_task.c` and `libesp8266_at_core.a` at these exact hooks:

1. **Port I/O vtable (`at_port.S` / `at_commom.S`)**:
   - `read_data`, `write_data`, `get_data_length`, `wait_write_complete` are routed to `un_at_read`, `un_at_write`, `un_at_available`, `un_at_wait`.
   - `esp_at_port_recv_data_notify()` calls in `at_uart_task.c` are routed through `un_uart_notify()`.
2. **Lifecycle & mode-switch callbacks (`at_commom.S`)**:
   - `at_status_callback(status)` → `un_at_status(status)` (invoked via `esp_at_custom_status_callback` when entering or leaving transparent mode; specific mode does not call it).
   - `at_custom_init()` → `un_start()` (called at the end of `app_main`, after `esp_at_module_init()` and all command registration).
3. **Specific-mode handoff (`at_port.S`)**:
   - `esp_at_port_enter_specific()` / `esp_at_port_exit_specific()` control when `libesp8266_at_core` yields raw UART ownership (used for `UNMUX`, `BL6`, `COPROC`, and binary streaming modes).

### Lab Probing Opportunity
If you ever suspect `libesp8266_at_core` is silently swallowing bytes, issuing `"busy p...\r\n"` (`at_send_busy`), or blocking in `at_port.S` / `at_ipCmd.S` during mode transitions, use `python3 tools/lab_probe.py init libesp8266_at_core/at_port.S` to pulse GPIO2 inside `esp_at_port_enter_specific` / `esp_at_response_result` / `at_send_busy` and inspect the trace alongside UART0!

---

## How the AT Core Behaves

Every function was read. *(derived)* marks a conclusion worked out from the code. Values are for our build settings. Nothing in this section was measured.

### Sending commands

- **Length:** a line may have at most 256 bytes, including CR LF. An unfinished line longer than that is dropped without an answer.
- **Line end:** exactly CR LF. A lone CR or LF becomes part of the line.
- **One at a time.** A second command in the same read, or anything sent while one runs, gets `busy p...` and is lost.
- **When to send the next one:** as soon as the result line (`OK`, `ERROR`) arrives. The parser is free before it prints it.
- **`AT+RST`** is the only command accepted while another runs, and only if the whole line arrives in one read.
- **Recovering from noise:** a zero byte silently clears the line so far.
- **Echo** is on after every start. `ATE0` is not saved.
- **Commas split even inside quotes.** Write `\,` for a comma in a name or password.
- **Our own commands cannot replace stock ones.** The first match wins, and ours are registered last.
- **`ready`** does not mean Wi-Fi is connected.

### Tasks

| Task | Priority | Stack | Work |
|---|---:|---:|---|
| Receive | 6 | 1,536 | Reads the UART, finds lines, collects data to send |
| Process | 4 | 2,048 | Runs **every command**, ours included |
| Sockets | 4 | 4,096 | Connects, accepts, receives, closes |

**Send exactly as many bytes as announced.** If more bytes wait than fit in the 2,048-byte buffer, the receive task reads nothing and does not try again *(derived)*. `AT+CIPSEND=2048` followed by an extra CR LF could then stall until a reset.

### Transparent mode

- Data goes out after 1,460 bytes, or after 20 ms of silence.
- **`+++` must arrive alone,** as one read of exactly 3 bytes. Data still waiting is thrown away, so stay silent for more than 20 ms first.
- Data sent while the link is down is dropped without notice.

### Joining Wi-Fi

- **`AT+CWJAP` saves the new name and password before trying them.** With `AT+SYSSTORE=1`, a wrong password replaces the good one.
- **A wrong password is reported only at the time limit:** 15 s by default, 3 to 600 allowed.
- **After a failed join nothing is retried** until the next `AT+CWJAP`, `AT+CWMODE` or restart.
- **`AT+CWRECONNCFG`:** a count of 0 means for ever. The first retry waits one full interval. Changing it does not restart retries that have stopped.
- **`AT+CWLAP` during a join** can end the join for good, if the reconnect interval is 0. It also needs one free block of 80 bytes per network found.
- `AT+CWHOSTNAME` is never saved.

| `+CWJAP:` code | Meaning |
|---:|---|
| 1 | Time ran out |
| 2 | Wrong password |
| 3 | Network not found |
| 4 | Other failure |

### Saving and resetting

- **`AT+SYSSTORE=0` does not cover everything.** These still write flash: `AT+CWAUTOCONN`, `AT+SAVETRANSLINK`, `AT+UART_DEF`, `AT+SYSFLASH`, `AT+RESTORE`.
- **`AT+RESTORE`** erases all of NVS but not the certificates. Our firmware puts the `uzenet/link` record back afterwards.
- **`AT+RST`** waits up to 3 s for the UART to empty, then 20 ms.
- **`AT+SYSFLASH`:** a write error leaves the parser busy until a reset.
- **`AT+SYSREG`** does not check the address. A bad one can crash the chip *(derived)*.

### Saved link record

| Bytes | Content |
|---|---|
| 0, 1, 2, 3 | Enabled, client/server, link type, mode |
| 4 to 67 | Host name |
| 68 to 71 | **Remote port** |
| 72 to 75 | Local port, UDP only |
| 76, 77 | Keepalive |

> **Known problem in our firmware:** `include/un_saved_link.h` writes and reads the port at byte 72. The library takes the remote port from byte 68, so a link started from the `uzenet/link` record would connect to port 0 *(derived; not tested on hardware)*. For the same reason an existing `AT+SAVETRANSLINK` is not recognised for migration.

### Sockets: receiving

- **Active mode** (default): each `+IPD` carries at most **2,920 bytes**, followed by `\r\n` that is *not* counted in the length. UDP gives one `+IPD` per packet.
- **Memory:** every receive needs one free block of 2,988 bytes, even for a single byte.
- **Slow UART:** TCP data waits in the ESP and nothing is lost. UDP keeps 6 packets per socket; later ones are dropped without notice.
- **Lock:** the UART write holds the socket lock. At 9600 baud a full `+IPD` takes about 3 s *(derived)*, and no link can send during it.
- **Passive mode** (`AT+CIPRECVMODE=1`): one `+IPD,<id>,<len>` notice, then no more until `AT+CIPRECVDATA` is used. `CLOSED` appears only after all data has been read. Several UDP packets are joined into one answer, showing only the last sender.

### Sockets: sending

- `AT+CIPSEND` takes 1 to 2,048 bytes.
- **`SEND OK` means the ESP accepted the bytes,** not that the other side received them. After `SEND FAIL`, part of the data may still have gone out.
- **Nagle is on by default,** so small TCP packets can wait for the previous acknowledgement. `AT+CIPTCPOPT=-1,1` turns it off (`AT+CIPTCPOPT=<id>,-1,1` with `CIPMUX=1`). Games should do this.
- **No send time limit by default.** The last value of `AT+CIPTCPOPT` sets one, in milliseconds, for the whole send.
- A host and port given to a UDP `AT+CIPSEND` are remembered for later sends.
- If the UART delivers exactly `+++` in one read during `AT+CIPSEND`, the send is cancelled and the rest is read as commands. Binary data can trigger this by chance.

### Sockets: what blocks

One task does all connecting, accepting, receiving and closing. While it waits for one link, **every link waits**.

| Command | Waits for | Longest wait |
|---|---|---|
| `AT+CIPSTART` to a silent host | TCP connect | About 9.5 s *(derived)* |
| Any command with a host name | Name lookup | About 7 s per DNS server *(derived)* |
| `AT+CIPSTART="SSL"` | Handshake | 10 s |
| `AT+CIPSEND` | Room in the send buffer | No limit by default |
| `AT+CIPCLOSE`, `AT+CIPRECVDATA`, `AT+CIPSERVER` | The socket task | No limit of its own |
| `AT+PING` | One 64-byte echo | 1 s plus name lookup |

Use an IP address during play, and never open a new link in the middle of a game.

### Sockets: limits and defaults

| Item | Value |
|---|---|
| Links | 5 |
| Sockets in our build | 8. Each request to the socket task needs a spare one for a moment |
| Server port | 333; backlog 1; at most 5 clients. When full, new clients are refused |
| `AT+CIPSTO` | 0 = never. Counts seconds since the last received data (active mode) or finished send |
| Transparent mode | Sends after 1,460 bytes or 20 ms of silence; reconnects every 100 ms for ever |
| `+++` | Must arrive alone as exactly 3 bytes. Data still waiting to be sent is thrown away |
| `AT+CIPTCPOPT` linger | No effect: our lwIP is built without it, but the command says `OK` |

### Socket bugs

All were read in the code; none has been reproduced on a console yet.

| Bug | Effect | Avoid it by |
|---|---|---|
| Out of memory on receive closes the link | `CLOSED` and lost data when no 2,988-byte block is free | Keeping free heap; using passive mode |
| An empty UDP packet closes the UDP link | Anyone who can reach the port can do it | Reopening the link on `CLOSED` |
| `AT+CIPSERVER=1,<port>,"UDP"` answers nothing, for ever | The socket task waits for itself. The same happens if the port is taken. Only `AT+RST` helps | Never asking for a UDP server; using `AT+CIPSTART` with a local port |
| `AT+CIPSENDEX` stays on | Later `AT+CIPSEND` on that link number still treats backslashes as special, even on a new connection | Never using `AT+CIPSENDEX` |
| Failed requests are ignored | With no spare socket, `AT+CIPRECVDATA` stays busy for ever and `AT+CIPCLOSE` says `OK` without closing | Leaving a socket free |
| `AT+CIPSTO` ignores passive reads | A client that only receives is dropped | Sending something now and then |
| Host names over 64 characters overwrite the next fields | Wrong port, or damage to the next link | Keeping names short |
| `AT+CIPSERVER=1,<port>,"SSL"` is accepted | Probably crashes on the first data *(derived)* | Not using it |
| Without `AT+CIPSSLCSNI` or `AT+CIPSSLCCN`, an SSL link does not check the server's name | Any server with a certificate from the same CA is accepted. Both names are forgotten when the link closes | Setting `AT+CIPSSLCSNI` before every connection |
| `AT+CIPSSLCCONF` accepts a certificate that is not there | Prints `NO CERT FOUND`, `NO PRVT_KEY FOUND` or `NO CA FOUND`, then `OK`. Connecting fails later | Looking for that line |
| `AT+CIPSSLCPSK` says `OK` but cannot work | Shared keys are switched off in our TLS library | Using certificates |

The [function list](libesp8266_at_core_functions.md#bugs-and-surprises-in-our-firmware) has more, also outside the sockets.

---

## Verified Closed-Source Bugs & Pure-Assembly Fixes (`at_port.c.obj` + `at_ipCmd.c.obj`)

Hardware high-baud (`921,600`) transparent TCP testing uncovered two closed-source bugs inside `libesp8266_at_core.a` (full analysis and before/after benchmarks in [`HIGH_BAUD_AUDIT.md`](HIGH_BAUD_AUDIT.md) Section 7, Bugs #3 & #4):

1. **Silent `1,460 B` Segment Overwrite Race + `1460 > 1440` MSS Mismatch (`at_port.c.obj` + `at_ipCmd.c.obj`)**:
   - In transparent mode (`state == 4`), `at_recv_task` flushes `1,460 B` (`0x5b4`) chunks into the single shared transmit buffer `*(.L_s697_0)` via `at_transparent_transmit_preprocess()` **without checking its in-flight completion credit (`*(a1+0x184)`)** — silently overwriting Segment `N` while `at_process_task` is still inside `lwip_send()` under full-duplex load.
   - Simultaneously, `at_transparent_transmit_set_func()` already allocates **`2,920 B` (`2 × 1,460 B`)** with the upper half unused, while `sdkconfig` sets `CONFIG_LWIP_TCP_MSS = 1440` and `SND_BUF = 2880` (`2 × 1,440 B`), causing `1,460 B` chunks to split into `1,440 + 20 B` runts and stall on 40 ms TCP Delayed-ACK when serialized to 1-in-flight.
   - **Verified Pure-Assembly Fix (zero extra heap)**: Segment at exact `1,440 B` (`0x5a0`), upgrade `*(a1+0x184)` to a 2-credit counter (`0..2`) checked before every flush, ping-pong `at_transparent_transmit_preprocess()` between `+0` and `+1460` inside the existing `2,920 B` buffer, and clamp `at_recv_task` reads to `min(avail, free_space)`. Verified **`32,768/32,768 B` bit-perfect (`0` drops)** on `921,600` uplink and **zero overwrites** on `921,600` full-duplex.
2. **`+++` after `CLOSED` can stall (`at_ipCmd.c.obj :: esp_at_transmit_terminal`)**:
   - After the remote side closes, the core reconnects every 100 ms and holds the socket lock while it tries. `+++` waits for that lock, about 9.5 s if the other side is silent *(derived)*.
   - There is no endless loop in the code. Why the bench unit never recovered is not explained. Leave transparent mode with `+++` *before* closing the remote TCP socket.
3. **Mandatory `CONFIG_LWIP_NETIF_LOOPBACK=y` Dependency (`at_ipCmd.c.obj :: at_create_local_socket` & `at_socket_client_trigger_event`)**:
   - `at_create_local_socket()` (`at_ipCmd.S:6109`) binds an internal UDP wakeup socket to **`127.0.0.1:334` (`0x14e`)**, and `at_socket_client_trigger_event()` (`at_ipCmd.S:1299`) calls `lwip_sendto()` to `127.0.0.1:334` on every `AT+CIPSTART`, `AT+CIPCLOSE`, `AT+CIPSERVER`, and `AT+CIPSEND` operation to wake `at_socket_task`'s `select()` loop.
   - Disabling `CONFIG_LWIP_NETIF_LOOPBACK` (as `build_firmware.py`'s `--coproc` trim previously did to save `768 B`) makes `lwip_sendto("127.0.0.1:334")` fail with `-1`, silently breaking all ESP-AT `AT+CIP*` socket commands while leaving raw `lwip_socket()` / `AT+USEROTA` functional! Always keep `CONFIG_LWIP_NETIF_LOOPBACK=y` in every ESP-AT `sdkconfig`.
