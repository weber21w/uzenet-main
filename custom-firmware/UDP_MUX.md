# `UMX1` — Lightweight Reliable Multiplexed UDP Tunnel

Replaces an always-open `mbedTLS` TCP connection (`~24–32 KiB` ESP8266 heap) with **one single UDP socket (`~2–4 KiB` heap)** after initial TLS login, reclaiming **`~24–30 KiB` DRAM** for the coprocessor / Uzebox OS while keeping **multiple concurrent authenticated streams** alive via a server-side helper.

Zero flash writes, zero static DRAM when unused, and reuses `un_relay.h`'s existing `ur_mac()` (HMAC-SHA256, domain-separated) and `ur_replay()` (64-bit sliding window).

## 1. Memory Comparison (ESP8266, 1 MiB / 2 MiB)
| Mode | TLS Heap | UzeNet Static Borrowable | Approx. Coproc / OS Arena |
| :--- | ---: | ---: | ---: |
| Wi-Fi + `mbedTLS` open | `~24–32 KiB` | optional (`~9.3 KiB`) | `~12–20 KiB` |
| Wi-Fi + **`UMX1` UDP-only** | **`0 B`** (closed after login) | optional (`~9.3 KiB`) | **`~36–46 KiB`** (`~45–54 KiB` w/ borrow) |

## 2. Session Handoff Lifecycle
1. Client authenticates **once** over normal UzeNet TLS.
2. Server allocates a `UMX1` session and returns `{ session_id (4 B), key[32], udp_host, udp_port }`.
3. Client **closes TLS immediately** (freeing `~24–30 KiB` heap) and opens 1 UDP socket.
4. Client sends `UMX_HELLO` authenticated with `key[32]`; server replies `UMX_HELLO_OK` and pins the NAT `IP:port`.
5. Multiple logical streams (`stream_id` `0..15` default) share that single UDP tunnel.

## 3. Packet Wire Format (Little-Endian, matching `ur_put32`/`ur_get32`)
Total framing overhead: **`22 B` header + `16 B` HMAC-SHA256 tag = `38 B`**.

| Offset | Size | Field | Notes |
| ---: | ---: | :--- | :--- |
| `0` | `4` | `magic` | `"UMX1"` |
| `4` | `4` | `session_id` | Server-assigned session token |
| `8` | `4` | `pkt_seq` | Monotonic per-direction sequence (starts at `1`), checked by `ur_replay()` |
| `12` | `4` | `ack_seq` | Highest contiguous `pkt_seq` received from peer |
| `16` | `1` | `type` | `UMX_*` packet type |
| `17` | `1` | `stream_id` | Logical stream ID (`0..255`, `0` reserved for control/keepalive) |
| `18` | `1` | `flags` | Bit 0: `UMX_FLAG_UNRELIABLE`, bit 1: `UMX_FLAG_ACK_REQ`, bit 2: `UMX_FLAG_FIN` |
| `19` | `1` | `ext` | Credit grant (`ACK`/`OPEN_OK`) or error code (`RST`) |
| `20` | `2` | `payload_len` | `0..UMX_MAX_PAYLOAD` (`256 B` default) |
| `22` | `N` | `payload` | Packet payload |
| `22+N` | `16` | `tag` | `ur_mac(key, domain, pkt[0..22+N], 22+N, tag)` (`domain 0=C->S, 1=S->C`) |

## 4. Packet Types
| Value | Name | Purpose |
| ---: | :--- | :--- |
| `0x01` / `0x81` | `UMX_HELLO` / `UMX_HELLO_OK` | Bind NAT endpoint and prove key possession |
| `0x02` / `0x82` | `UMX_OPEN` / `UMX_OPEN_OK` | Open stream (`payload[0] = svc_type`, optional target bytes); `ext` grants initial credits |
| `0x03` | `UMX_DATA` | Reliable stream bytes (or unsequenced/no-retry when `UMX_FLAG_UNRELIABLE` is set) |
| `0x04` | `UMX_ACK` | Standalone cumulative ACK + `ext` credit replenishment for `stream_id` |
| `0x05` | `UMX_CLOSE` | Graceful stream close |
| `0x06` | `UMX_RST` | Immediate stream abort (`ext` = error code) |
| `0x07` / `0x87` | `UMX_PING` / `UMX_PONG` | NAT keepalive + RTT probe |

## 5. Server Helper Service Types (`UMX_OPEN payload[0]`)
- `0x01` (`UMX_SVC_TCP`): real outbound TCP/TLS socket (`host:port` handled server-side)
- `0x02` (`UMX_SVC_HTTP`): simplified HTTP/browser fetch (server parses/transcodes like UzenetRadio)
- `0x03` (`UMX_SVC_SWAP`): remote virtual-disk / swap pages for the OS
- `0x04` (`UMX_SVC_RPC`): custom app/lobby/matchmaking message stream
- `0x05` (`UMX_SVC_AUDIO`): low-latency `UMX_FLAG_UNRELIABLE` ADPCM/PCM stream

## 6. Reliability & Minimal RAM Design
- **Single-lane reliable channel** with `UMX_TX_SLOTS` (`4`) in-flight slots × `256 B` max payload.
- Per-stream state is only **`4 B`** (`state`, `tx_credits`, `rx_credits`, `svc_type`) → **16 concurrent streams = `64 B`**.
- Measured footprint: **`sizeof(umx_ctx_t) = 1,384 B`** (caller-allocated — `0 B` static BSS), **`2,043 B` Xtensa LX106 `.text`**.
- `UMX_FLAG_UNRELIABLE` packets bypass the retransmit ring and deliver immediately without head-of-line blocking (ideal for audio/telemetry).

## 7. Firmware AT Interface (`CONFIG_UN_MUX`, `AT+UNMUX`)
Existing UzeNet auto-connect and TLS/SSL stay **completely untouched by default** unless the ATmega644 explicitly starts `AT+UNMUX`:
- `AT+UNMUX?` → `+UNMUX:<enabled>,<connected>,<port>,<streams_open>`
- `AT+UNMUX=0` → close UDP socket and free `umx_ctx_t` (`0 B` RAM idle)
- `AT+UNMUX=1,<sid_hex8>,<key_hex64>,<ip>,<port>` → open 1 UDP socket & send `UMX_HELLO`
- `AT+UNMUX=2,<stream_id>,<svc_type>[,<target>]` → open logical stream
- `AT+UNMUX=3,<stream_id>[,<err_code>]` → close (2 args) or reset (3 args) stream
- `AT+UNMUX=4,<stream_id>,<data>[,<flags>]` → send stream payload
- Unsolicited notifications: `+UNMUXE:<type>,<stream_id>,<ext>` and `+UNMUXD:<stream_id>,<len>:<bytes>`

## 8. Portable Implementation & Server Helper
- Header: [include/un_mux_core.h](file:///home/datastream/dev/uzenet-main/custom-firmware/include/un_mux_core.h)
- Source: [src/un_mux_core.c](file:///home/datastream/dev/uzenet-main/custom-firmware/src/un_mux_core.c)
- Firmware adapter: [firmware/un_mux.inc](file:///home/datastream/dev/uzenet-main/custom-firmware/firmware/un_mux.inc) (`--unmux` in `build_firmware.py`)
- Server helper: [server/umx_helper.py](file:///home/datastream/dev/uzenet-main/custom-firmware/server/umx_helper.py) (`RPC`, `SWAP`, non-blocking `TCP` relay, `AUDIO` sink)
- Tests: [tests/test_mux_core.c](file:///home/datastream/dev/uzenet-main/custom-firmware/tests/test_mux_core.c)
