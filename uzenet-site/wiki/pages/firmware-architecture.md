# UzeNet Custom Firmware Architecture & Efficiency Design

This page documents how the UzeNet custom ESP8266 / ESP32-C3 firmware is structured, how it achieves **zero-round-trip full-duplex networking over a single UART + PA7 pin**, how it maintains 100% behavioral parity across hardware and emulators, and the exact math behind its byte, latency, and CPU budgets.

---

## 1. Core Architectural Goals

An ATmega644 Uzebox has **4 KiB of SRAM**, **60 KiB of usable Flash**, a **single 2-byte UART RX FIFO**, and spends **65–85% of every 16.6 ms frame generating NTSC video in cycle-exact assembly**. Traditional AT-command networking (`AT+CIPSEND` / `+IPD`) wastes hundreds of bytes of RAM, stalls gameplay on text parsing, and loses UART bytes whenever video scanlines mask interrupts.

The UzeNet custom firmware solves this by pushing **all network state, cryptography, packet recovery, direct P2P hole-punching, voice mixing, and display-status formatting** onto the ESP module while keeping the AVR client tiny (`un_minimal_avr.S` + a single 42-byte `UnMinimal` struct + 26-byte scratch buffer).

### Four-Target Parity Architecture

One portable C core (`custom-firmware/src/un_*.c`) compiles unchanged into all four runtime targets:

| Target | Transport Adapter | Network Backend |
| --- | --- | --- |
| **ESP8266 / ESP32-C3 Hardware** | `un_esp.inc` + `un_net.inc` (FreeRTOS + lwIP + mbedTLS) | Real Wi-Fi STA/SoftAP + saved mutual-TLS Room socket + UDP |
| **Native CUzeBox EX** | `cu_esp_uzenet.c` + `cu_esp_uzenet_net.inc` + `cu_esp_voice.inc` | Host POSIX/Winsock UDP + OpenSSL TLS + SoftAP `UrRoomCore` |
| **Browser Gateway (`endpoint.so`)** | `uzenet-browser/endpoint.c` | Server-side WebSocket ↔ UDP bridge |
| **Web Emulator (`/try/` WASM)** | `browser_endpoint.c` + `browser_uart.inc` (Emscripten) | Browser WebSocket relay + WebRTC direct DataChannel + WebAudio mic |

Every protocol change, bug fix, or optimization in `un_endpoint.c`, `un_client.c`, `un_relay.c`, or `un_voice_core.c` automatically ships identically to real hardware, native desktop emulators, and `/try/` web players.

---

## 2. Dual-Mode UART Ownership & Stock AT Compatibility

The firmware overlays upstream `ESP-AT` without replacing stock AT commands, Wi-Fi provisioning, or saved mutual-TLS passthrough:

1. **Pin-Only Entry (`PA7` → ESP `GPIO0` / C3 `GPIO9`):** A 20–100 ms open-drain low pulse after 100 ms idle-high transitions the module into binary UART v4 mode. Literal `"AT+..."` strings in legacy TCP games are never intercepted.
2. **Device-Boundary Ownership:** `un_at_read()`, `un_at_available()`, and `un_at_write()` gate the stock AT core behind `un_rx_lock` and `un_tx_lock`. While binary mode is active, asynchronous stock AT output (`+IPD`, Wi-Fi events) is buffered in `UN_DEFERRED_BYTES` (512 B) rather than corrupting the binary wire, and restored byte-for-byte on `UN_EXIT`.
3. **Saved Mutual-TLS Passthrough:** Room matchmaking (`UR_OPEN` → 68-byte `UNCT` ticket) rides invisibly inside the already-authenticated saved TLS tunnel (`un_inject` / `un_capture`), keeping credentials and traffic keys strictly inside the ESP (never exposed to the AVR).
4. **Lazy Heap Allocation (`CONFIG_UN_LAZY_CLIENT`) & Power Policy:** `UrClient` (~few KiB of history/OOB/pacing buffers) is heap-allocated only upon binary entry and scrubbed (`volatile` key zeroing) + freed when idle. `WIFI_PS_NONE` + balanced `esp_sleep_lock()` are acquired only while a match is active and released immediately on close.

---

## 3. PA7 Open-Drain Hardware Flow Control & Tail Math

Because the ATmega644 lacks hardware RTS/CTS pins and cannot drain UART bytes during active video scanlines, **PA7 serves a second role after entry**: active-low **AVR-owned readiness**.

- **AVR pulls PA7 LOW (`ready`)** only when its RX ring has strictly more than `reserve` free bytes.
- **AVR releases PA7 HIGH (`paused`, open-drain)** whenever active video begins or RX ring space drops to `reserve`.
- **ESP Hardware Rule:** The ESP checks `gpio_get_level(UN_ENTRY_GPIO) == 0` **only when the hardware TX FIFO is empty** and admits at most `tx_batch` encoded bytes per burst:

```c
UN_PA7_TX_BATCH_FOR_BAUD(baud) = clamp(ceil(baud / 10000), 1, UN_ENCODED_MAX)
UN_PA7_RX_TAIL_RESERVE(baud)   = UN_PA7_TX_BATCH_FOR_BAUD(baud) + 1
```

**Why this guarantees zero RX overflow:** Even if the AVR releases PA7 high *1 nanosecond* after the ESP samples it low, the ESP can admit at most `tx_batch` bytes into its empty TX FIFO plus 1 byte already in the hardware shift register (`tail = tx_batch + 1`). Adding the AVR's 2-byte hardware RX FIFO (`hardware = 2`) yields `reserve = tail + 2`. As long as the AVR opens PA7 only when `free > reserve`, **a buffer overrun is mathematically impossible at any baud rate**.

Games with tight scanline windows (e.g. Mode 23's 129 µs render pairs in Doom) can pass an explicit `max_batch` cap in `UN_SET_BAUD` (e.g. `cap = 8` or `12`) to shrink `tail` further so an entire reply fits inside a 32-byte RX ring without pausing mid-frame.

---

## 4. UV3 Unified Authenticated UDP Transport

Legacy `UNR2` (which required separate magic headers, separate voice sockets, and extra relay paths) has been completely retired in favor of **UV3** — one compact, authenticated UDP packet format on a single port (`43810`):

- **Single Match Tunnel:** One UDP socket carries lockstep inputs, OOB reliable messages (names, barriers, checksums, chat, join snapshots), pacing probes, **and piggybacked ADPCM2/ADPCM4 voice frames**.
- **Voice Piggybacking:** When voice audio is ready on a frame that already has an outbound input/heartbeat packet, the voice record is appended directly inside the same UDP datagram (zero extra IP/UDP header overhead, zero extra HMAC call, zero extra NAT mapping). When silent, **0 voice bytes** are sent.
- **Security & Replay Protection:** Every packet is authenticated with **HMAC-SHA256 truncated to 128 bits** (`ur_mac` with domain separation) and checked against a 64-packet sliding replay bitmap (`UrReplay`).
- **Direct P2P + Transparent Relay Fallback:** During play, the Room server exchanges encrypted `UNCP` peer introductions over TLS; peers perform simultaneous UDP hole punching (`ud_next`) and switch to direct peer-to-peer routes automatically while keeping the Room relay as a live fallback and recovery copy. Neither the AVR nor game code ever needs to know whether a frame came direct or relayed.
- **Browser-to-Browser WebRTC Direct DataChannel (`/try/` ↔ `/try/`):** When two authenticated `/try/` browser sessions hold tickets for the same 64-bit Room `match` ID, `packet-frontend` exchanges SDP/ICE signaling (`rtc_peer` / `rtc_signal`) directly over their existing authenticated WebSockets and brings up an unordered, unreliable DTLS-encrypted `RTCDataChannel('uv3', { ordered: false, maxRetransmits: 0 })`. `browser_endpoint.c` mirrors outbound lockstep inputs and voice frames onto `kind = 4` (`0xD3`) direct datagrams and merges incoming DataChannel frames straight into `UrClient` (lighting up `UN_SLIM_FLAG_DIRECT` on the AVR HUD) while Room WebSocket relay remains the live fallback and recovery backbone.
- **2-Frame Redundancy for Wide 3–4 Byte Inputs (`UR_PROFILE_REDUNDANT`):** Narrow 1–2 byte inputs carry up to 4 frames (`UR_SAMPLES = 4`, 32 B) per UV3 packet. Wide 3–4 byte inputs (mouse / keyboard / dual-pad) carry **2 frames** (`32 B`, `rl = 38 <= 38`) inside the exact same `pads[32]` buffer with zero RAM growth, absorbing single-packet Wi-Fi loss with zero stall.
- **Pitch-Period Waveform-Extrapolated Voice PLC + Sequence Deduplication (`un_voice_core.c`):** On a lost voice packet, instead of flat sample decay, the ESP runs an integer SAD pitch search (`lag = 12..64`, step 2) directly over the recent decoded samples already sitting behind `p->rd` in `p->pcm[]` (**zero extra RAM**) and loops the matched pitch period across a smooth 4-frame linear fade (`224 → 176 → 112 → 48 → 0`). Incoming voice frames also deduplicate simultaneous direct + relay races by sequence number within 500 ms so dual-path arrival never stutters the jitter buffer.

---

## 5. Immediate UDP-RX → UART Dispatch & Hardware Latency Fixes

Several subtle ESP8266/ESP32-C3 hardware behaviors used to add 5–15 ms of avoidable jitter; the custom firmware eliminates all of them:

1. **Immediate UDP-RX Wake (`un_udp_wake_task`):**
   - On ESP8266 RTOS SDK, `configTICK_RATE_HZ = 100`, so `vTaskDelay(1)` or `ulTaskNotifyTake(..., 1)` sleeps for **10 full milliseconds**!
   - A lightweight `un_udp_wake_task` blocks in standard lwIP `select()` on `un_socket` (0% idle CPU) and calls `xTaskNotifyGive(un_task_handle)` the microsecond a UDP packet arrives. `un_worker` wakes immediately, runs `recvfrom()`, `ue_tick()`, `ue_service()`, and flushes to UART — cutting ESP8266 RX-to-UART jitter from **0–10 ms down to <0.2 ms**.
2. **Hardware UART RX Timeout (`UART_RX_TOUT_THRHD`):**
   - Stock ESP8266 UART waits 10+ character times before raising an RX timeout interrupt on short frames. Custom mode shortens `UART_CONF1` RX timeout during binary ownership (and restores the exact saved register value on exit) so 5–10 byte AVR frames trigger `un_worker` immediately.
3. **Warm-Start TLS During Baud Settle (`UN_SET_BAUD_FLAG_LINK_START`):**
   - Passing optional 7th byte `0x01` on `UN_SET_BAUD` immediately triggers `un_session_link_ctrl(1)` before sending `UN_SET_BAUD_REPLY`. The saved Room TLS socket starts connecting *in parallel* with the AVR's 34 ms baud-switch settle delay, saving an entire round trip and shaving startup latency.
4. **Internal `UE_NOT_READY` Auto-Retry:**
   - When a game starts with `UE_DEFER` + `UE_START_OPT_STATUS_PUSH`, if PA7 entry beats saved TLS startup, `un_endpoint.c` retries `ue_start()` internally every 250 ms (up to 15 s) while pushing `UN_STATUS_FRAME("CONNECTING...")` — eliminating client-side retry loops completely.
5. **Bootloader 6 → Game Warm-Session Handoff (`un_boot6_release_locked`):**
   - When Bootloader 6 finishes flashing a game from the network and releases the ESP back to AT/idle before resetting the AVR, `un_boot6.inc` immediately kicks off a held saved Room TLS connection (`un_link_requested = true`) while the ATmega644 reboots. The newly launched game enters PA7 mode warm (skipping PD3 hard reset unless the probe times out), saving 1.5–3 seconds of Wi-Fi re-association + TLS handshake on every game launch!

---

## 6. Zero-Round-Trip UART v4 Streaming & Efficiency Analysis

Traditional request/reply UART v4 (`UE_REQUEST 0x30` → `UE_REPLY 0xB1`) forces every frame, name lookup, checksum, voice tick, and join chunk to wait a full AVR → ESP → AVR turn-around. Version 6 (`UE_SERVICE_INFO` v6) collapses setup into a single 22-byte `UE_START` and moves **every recurring gameplay path to full-duplex fire-and-forget + unsolicited push**:

### Before vs. After Round-Trip & Bandwidth Budget

| Phase / Feature | Legacy UART v4 (Stop-and-Wait) | Zero-RT UART v4 (v6 Streaming) | Savings |
| --- | --- | --- | --- |
| **Session Setup** | `SET_BAUD` + `SERVICE_INFO` + `NAME_FORMAT` + `START` + `INPUT_STREAM` (**5–6 RTs**) | `SET_BAUD(+LINK_START)` + 22-byte `START(opts)` (**1–2 RTs**) | **~70% fewer setup RTs** |
| **Matchmaking Wait** | 4 Hz `UM_POLL` + 2–4× `UM_STATUS_TEXT` chunks (**12–20 RTs/sec**) | `UE_DEFER` + `UN_STATUS_FRAME` push on change (**0 Hz idle**) | **100% idle traffic eliminated** |
| **60 Hz Lockstep Inputs** | `UM_EXCHANGE` (1 RT/frame) or `UN_INPUT_WRITE` (14 B uplink / 15 B downlink) | `UN_INPUT_SLIM_WRITE` (2 B hdr) + `UN_INPUT_SLIM_FRAME` (3 B hdr, up to 8 frames coalesced) | **0 RTs; ~55% fewer UART bytes/frame** (~400–600 AVR cycles/frame saved) |
| **Remote Peer Names** | Per-seat `UM_DISPLAY_NAME` polling loop | One-shot `UN_NAME_FRAME` push + `UPPERCASE_NAME` flag | **0 RTs, 0 polling** |
| **Periodic Checksums** | Stop-and-wait `UM_CHECK` (1 RT every N frames) | Fire-and-forget `UN_CHECK_WRITE` (zero reply) | **0 RTs** |
| **Voice Chat (ADPCM)** | 60 Hz stop-and-wait coproc poll even when silent | `UN_VOICE_WRITE` + push `UN_VOICE_FRAME` only when active + 1 silence tail | **0 Hz idle UART, 0 ms wake** |
| **Drop-In Snapshots** | 16 B stop-and-wait `UM_JOIN` (256 RTs for 4 KiB = ~1.5 s) | 22 B streaming `UN_JOIN_WRITE` / `UN_JOIN_FRAME` (**0 per-chunk RTs**) | **10–20× faster join (~80–150 ms)** |
| **OOB / Chat Receive** | `UE_OOB` flag → `UE_CHAT_READ` + `UE_CHAT_NEXT` (2 RTs/chunk) | Push `UN_OOB_FRAME` with automatic `uo_ack` at EOF | **0 RTs** |

### Why Slim 8-bit Sequence Framing Is Exact

`UN_INPUT_SLIM_WRITE` (`0x36`) and `UN_INPUT_SLIM_FRAME` (`0xB7`) replace the two 32-bit frame cursors (`8 bytes`) plus explicit `count` byte (`1 byte`) with just **two 8-bit low-byte cursors** (`consumed_lo`, `first_lo`), deriving `count` from `(payload_len - hdr_len) / stride`.

Because the authenticated sliding window (`UR_WINDOW = 16..32`) is strictly less than 128 frames, signed 8-bit modular differences:

```c
int8_t dc = (int8_t)(consumed_lo - (uint8_t)e->frame);
int8_t df = (int8_t)(first_lo    - (uint8_t)c->next);
```

reconstruct the exact 32-bit cursor with zero ambiguity across 256-frame wraparounds, cutting per-frame header overhead from **9–10 bytes down to 2–3 bytes** and removing 32-bit `memcpy`/comparisons from the AVR hot loop.

### Zero-Cost Live Link Quality, Zero-RT Auto-Delay & Drop-In `un_easy.h`

- **Live Link Quality & Direct P2P Bits (0 extra bytes):** `UN_INPUT_SLIM_FRAME` packs live network telemetry into unused bits of `flags` (`p[0]`):
  - Bit 1 (`UN_SLIM_FLAG_DIRECT = 0x02`): active direct P2P route (native UDP hole-punch OR browser WebRTC DataChannel)
  - Bits 2..3 (`UN_SLIM_LQ(flags) = 0..3`): `0` = excellent (<45 ms RTT & <15 ms jitter), `1` = fair (45–99 ms / 15–34 ms), `2` = high latency (>=100 ms / >=35 ms), `3` = stalled / retry requested.
  - Games render live signal bars and P2P badges at 60 Hz with **zero `UE_NET_STATUS` / `UE_PEER_STATUS` polling**.
- **Zero-RT Auto-Delay Handshake:** When `UE_START` requests both `UM_AUTO_DELAY` (`0x80 | max_delay`) and `UE_START_OPT_INPUT_STREAM | UE_START_OPT_INPUT_SLIM`, the `UE_OK` reply appends the final negotiated `delay` as an 11th byte (`v[10]`), eliminating the post-`START` `UE_NET_STATUS` query while keeping legacy 21-arg replies unchanged.
- **Drop-In `client/un_easy.h` AVR Client (~2.2 KiB Flash, zero heap):** Wraps the entire v6 lifecycle (warm BL6 PA7 entry with fallback PD3 reset, `um_set_baud_warm`, 22-byte `UM_START`, auto-delay, slim input + live LQ/direct getters, status/name/voice/OOB push, checks, and live spectating) into a single header for new Uzebox games.

---

## 8. Live Match Spectating (`local_seats = 0`)

Lockstep matches (profiles 6 and 7) support up to **2 simultaneous live spectators** (`UR_SPECTATORS = 2` in `server/un_room.inc` and `UrRoomCore`) without occupying any of the 4 player seats:

- **Zero Player Impact:** Spectators send `UR_OPEN` with `cfg[16] = 0` (`local_seats = 0`) matching an existing room's `(game_id, compat, room_key, total_seats, width/flags)`. They never create rooms, never modify `claimed`/`active`/`history.floor`, and `UR_LEAVE` or idle timeout cleanses only the spectator slot without ending the players' match.
- **Strict Read-Only Enforcement:** Both Room (`un_room.inc` / `un_room_core.c`) and the browser gateways (`native_gateway.c` / `packet_gateway.py`) enforce that `mask == 0` sessions may only send `UR_HELLO`, `UR_CONFIRM`, `UR_PING`, `UR_LEAVE`, and `UR_FETCH` (all `UR_INPUT`, `UR_RELEASE`, `UR_PACE`, OOB, and uplink voice packets are rejected).
- **Full Fanout + Mid-Match Catch-Up:** Room fans out `UR_READY`, `UR_FRAME` (including redundant frames), `UR_END`, and voice chat to all bound spectators. `un_client.c` and `un_endpoint.c` skip `UrServices` negotiation for spectators, snap `floor` automatically when joining mid-match or catching up from a stall, stream all players' pads via `UN_INPUT_SLIM_FRAME`, and accept 2-byte `UN_INPUT_SLIM_WRITE` consumption ACKs.

---

## 9. Local SoftAP Room (`UrRoomCore`)

When playing offline/LAN via `AT+UNROOM`, the host ESP (or native CUzeBox EX) runs `UrRoomCore` — a portable, zero-OS single-room implementation of the exact Room relay wire protocol (`UR_OPEN` → 68-byte `UNCT` ticket → UV3 authenticated UDP, including 3–4 byte redundancy and up to 2 live spectators). Every game uses the exact same `un_minimal` + UART v4 code path for both online UzeNet matches and local SoftAP LAN play with zero game-side branching.
