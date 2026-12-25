# `libesp8266_at_core.a` — ESP-AT Command Parser, IP Stack Bridge & Port Layer

- **Archive path**: `components/at/lib/libesp8266_at_core.a`
- **Linked objects**: **10**
- **Total linked size**: `190 B` `.iram`, `78,241 B` `.text`, `7,908 B` `.rodata`, `81 B` `.data`, `3,075 B` `.bss`
- **Functions**: **161**
- **ASFLAGS**: `--longcalls` (`separate_literals` — uses separate `.literal.<fn>` sections, NOT `--text-section-literals`!)

> **No direct hardware MMIO or IRQ lockouts**: Every single object in `libesp8266_at_core.a` has `0` direct MMIO register accesses, `0` `rsil`/`vPortETSIntrLock` calls, and `0` `ets_delay_us()` calls! All hardware I/O goes through the open-source `main/interface/uart/at_uart_task.c` adapter (which `uzenet-main`'s `apply_overlay.py` wraps) and LwIP / `esp_wifi_*` APIs.

---

## Object Inventory (10 Objects)

| Object | `.text`/`.iram` (B) | `.rodata` | `.data`/`.bss` | Funcs | Subsystem Role |
|---|---:|---:|---:|---:|---|
| `src/libesp8266_at_core/at_ipCmd.S` | 39,567 + **97 IRAM** | 4,323 | 38 / 158 | 42 | Largest single blob object! All `AT+CIP*` commands, TCP/UDP/SSL netconn management, `at_transparent_transmit`, `esp_at_get_socket_by_link_id`, DNS restore/set |
| `src/libesp8266_at_core/at_wifiCmd.S` | 14,389 | 1,462 | 17 / 54 | 21 | All `AT+CW*` commands (`CWJAP`, `CWLAP`, `CWLIF`, DHCP, reconnect/autoconn, auth floor) |
| `src/libesp8266_at_core/at_nvm.S` | 6,429 | 488 | 0 / 0 | 37 | NVS persistence getters/setters for AT Wi-Fi/EAP/SoftAP/reconnect/IP settings |
| `src/libesp8266_at_core/at_eapCmd.S` | 3,732 | 143 | 0 / 152 | 9 | WPA2-Enterprise (`AT+CWJEAP`) command registration & connect/release |
| `src/libesp8266_at_core/at_port.S` | 3,543 | 339 | 4 / **2,322** | 8 | AT port state machine, command buffer (`2,322 B` `.bss`), `esp_at_port_enter_specific` / `exit_specific`, `esp_at_response_result`, `esp_at_module_init`, `at_send_busy` |
| `src/libesp8266_at_core/at_baseCmd.S` | 3,149 | 783 | 2 / 9 | 9 | Basic AT commands (`AT`, `ATE`, `AT+RST`, `AT+GMR`, `AT+SYSMSG`, `AT+SYSSTORE`, `AT+SLEEP`) |
| `src/libesp8266_at_core/at_commom.S` | 2,946 + **93 IRAM** | 19 | 20 / 364 | 30 | *(Espressif typo "commom")* Command parser (`at_cmd_parse`), `esp_at_port_recv_data_notify[_from_isr]`, custom callback hooks (`status`, `pre_sleep`, `pre_deepsleep`, `pre_restart`), MAC string parser |
| `src/libesp8266_at_core/at_init_para.S` | 1,731 | 44 | 0 / 0 | 1 | `at_nvm_init` (boot parameter initialization) |
| `src/libesp8266_at_core/at_custom_partitions.S` | 1,573 | 69 | 0 / 8 | 3 | `AT+SYSFLASH` & `esp_at_custom_partition_find` |
| `src/libesp8266_at_core/at_pingCmd.S` | 1,182 | 238 | 0 / 8 | 1 | `AT+PING` (`esp_at_ping_cmd_regist`) |

---

## UzeNet `apply_overlay.py` Integration Touchpoints

`weber21w/uzenet-main`'s `custom-firmware/tools/apply_overlay.py` intercepts the boundary between `at_uart_task.c` and `libesp8266_at_core.a` at these exact hooks:

1. **Port I/O vtable (`at_port.S` / `at_commom.S`)**:
   - `read_data`, `write_data`, `get_data_length`, `wait_write_complete` are routed to `un_at_read`, `un_at_write`, `un_at_available`, `un_at_wait`.
   - `esp_at_port_recv_data_notify()` calls in `at_uart_task.c` are routed through `un_uart_notify()`.
2. **Lifecycle & mode-switch callbacks (`at_commom.S`)**:
   - `at_status_callback(status)` → `un_at_status(status)` (invoked via `esp_at_custom_status_callback` when entering/leaving transparent/specific mode).
   - `at_custom_init()` → `un_start()` (invoked during `esp_at_module_init()`).
3. **Specific-mode handoff (`at_port.S`)**:
   - `esp_at_port_enter_specific()` / `esp_at_port_exit_specific()` control when `libesp8266_at_core` yields raw UART ownership (used for `UNMUX`, `BL6`, `COPROC`, and binary streaming modes).

### Lab Probing Opportunity
If you ever suspect `libesp8266_at_core` is silently swallowing bytes, issuing `"busy p...\r\n"` (`at_send_busy`), or blocking in `at_port.S` / `at_ipCmd.S` during mode transitions, use `python3 tools/lab_probe.py init libesp8266_at_core/at_port.S` to pulse GPIO2 inside `esp_at_port_enter_specific` / `esp_at_response_result` / `at_send_busy` and inspect the trace alongside UART0!

---

## Verified Closed-Source Bugs & Pure-Assembly Fixes (`at_port.c.obj` + `at_ipCmd.c.obj`)

Hardware high-baud (`921,600`) transparent TCP testing uncovered two closed-source bugs inside `libesp8266_at_core.a` (full analysis and before/after benchmarks in [`HIGH_BAUD_AUDIT.md`](HIGH_BAUD_AUDIT.md) Section 7, Bugs #3 & #4):

1. **Silent `1,460 B` Segment Overwrite Race + `1460 > 1440` MSS Mismatch (`at_port.c.obj` + `at_ipCmd.c.obj`)**:
   - In transparent mode (`state == 4`), `at_recv_task` flushes `1,460 B` (`0x5b4`) chunks into the single shared transmit buffer `*(.L_s697_0)` via `at_transparent_transmit_preprocess()` **without checking its in-flight completion credit (`*(a1+0x184)`)** — silently overwriting Segment `N` while `at_process_task` is still inside `lwip_send()` under full-duplex load.
   - Simultaneously, `at_transparent_transmit_set_func()` already allocates **`2,920 B` (`2 × 1,460 B`)** with the upper half unused, while `sdkconfig` sets `CONFIG_LWIP_TCP_MSS = 1440` and `SND_BUF = 2880` (`2 × 1,440 B`), causing `1,460 B` chunks to split into `1,440 + 20 B` runts and stall on 40 ms TCP Delayed-ACK when serialized to 1-in-flight.
   - **Verified Pure-Assembly Fix (zero extra heap)**: Segment at exact `1,440 B` (`0x5a0`), upgrade `*(a1+0x184)` to a 2-credit counter (`0..2`) checked before every flush, ping-pong `at_transparent_transmit_preprocess()` between `+0` and `+1460` inside the existing `2,920 B` buffer, and clamp `at_recv_task` reads to `min(avail, free_space)`. Verified **`32,768/32,768 B` bit-perfect (`0` drops)** on `921,600` uplink and **zero overwrites** on `921,600` full-duplex.
2. **Post-`CLOSED` `+++` Deadlock (`at_ipCmd.c.obj :: esp_at_transmit_terminal`)**:
   - If the remote TCP peer closes first (`CLOSED\r\n`), sending `+++` afterward enters a hang/loop path in `esp_at_transmit_terminal`. Always exit transparent mode with `+++` *before* closing the remote TCP socket.
3. **Mandatory `CONFIG_LWIP_NETIF_LOOPBACK=y` Dependency (`at_ipCmd.c.obj :: at_create_local_socket` & `at_socket_client_trigger_event`)**:
   - `at_create_local_socket()` (`at_ipCmd.S:6109`) binds an internal UDP wakeup socket to **`127.0.0.1:334` (`0x14e`)**, and `at_socket_client_trigger_event()` (`at_ipCmd.S:1299`) calls `lwip_sendto()` to `127.0.0.1:334` on every `AT+CIPSTART`, `AT+CIPCLOSE`, `AT+CIPSERVER`, and `AT+CIPSEND` operation to wake `at_socket_task`'s `select()` loop.
   - Disabling `CONFIG_LWIP_NETIF_LOOPBACK` (as `build_firmware.py`'s `--coproc` trim previously did to save `768 B`) makes `lwip_sendto("127.0.0.1:334")` fail with `-1`, silently breaking all ESP-AT `AT+CIP*` socket commands while leaving raw `lwip_socket()` / `AT+USEROTA` functional! Always keep `CONFIG_LWIP_NETIF_LOOPBACK=y` in every ESP-AT `sdkconfig`.
