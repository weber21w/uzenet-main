# UzenetTube — ESP8266 Coprocessor Firmware Requirements

This specification defines the exact capabilities **UzenetTube** needs from the Uzebox ESP8266 coprocessor firmware. It is designed to **co-exist with existing coprocessor features** (Wi-Fi setup, AT/binary control commands, UzeNet sockets, etc.) by adding a minimal, self-contained **Stream Burst Mode** on top of a tuned TLS 1.2 connection.

---

## 1. Summary of Responsibilities

| Layer | Owns | Does NOT Need to Know |
| :--- | :--- | :--- |
| **ESP8266 Coprocessor** | Wi-Fi, persistent TLS 1.2 connection, 3-byte TLS stream frame unwrapping, 4 KiB staging ring, 1.5 KiB last-burst retry cache, AVR-paced high-baud UART bursts | Video codecs (CCC), IMA-ADPCM audio, YouTube APIs, SPI RAM layout |
| **ATmega644 (Uzebox)** | 128 KiB SPI RAM ring buffer (3–4 s jitter buffer), NTSC video + 15.734 kHz audio, VBLANK burst pacing, menu UI | Wi-Fi, TLS/SSL, TCP sockets |
| **Server Helper (`tls_server.py`)** | `yt-dlp`, `ffmpeg`, CCC + ADPCM encoding, TLS 1.2 record size cap (`<= 1,536 B`) | UART timing, SPI RAM |

---

## 2. TLS 1.2 & Networking Requirements

UzenetTube relies on a **single persistent TLS 1.2 connection** to the helper server (kept open across `ping`, `search`, `thumb`, `play`, and `stop` so switching videos incurs zero TLS handshake delay).

### Required TLS Configuration
1. **CPU Frequency:** Run ESP8266 at **160 MHz** (`system_update_cpu_freq(160)`) while TLS streaming is active so ~40 KB/s ChaCha20/AES decryption stays `< 10%` CPU.
2. **Low-RAM BearSSL Buffers:** Configure `BearSSL::WiFiClientSecure::setBufferSizes(2048, 512)` (or `4096, 512` if heap allows).
   * *Server guarantee:* `tls_server.py` caps every single TLS write to **`<= 1,536 bytes`**, so BearSSL will never receive an oversized (>2 KiB) TLS record, even without RFC 6066 MFLN.
3. **Cipher Suite & Cert Type:** Support TLS 1.2 with **ECDSA P-256 (`prime256v1`)** server certs and `TLS_ECDHE_ECDSA_WITH_CHACHA20_POLY1305_SHA256` (preferred) or `TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256`.
4. **Certificate Verification:** Support pinning a 32-byte SHA-256 server cert fingerprint (or small custom Root CA in `PROGMEM`), plus an optional insecure dev mode.
5. **Low-Jitter Socket Settings:** Enable `TCP_NODELAY` (`setNoDelay(true)`) and disable Wi-Fi modem sleep (`WiFi.setSleepMode(WIFI_NONE_SLEEP)`) during active streaming.

---

## 3. Reusing Existing Coprocessor Features vs. New Additions

### Can Reuse Existing Coprocessor Features
* Wi-Fi connection / credential management.
* Opening/closing a TLS TCP connection to `host:port`.
* Control-mode request/response exchange at standard baud (`115,200` or existing default) for menu browsing, YouTube search, and static thumbnail fetches.

### New Coprocessor Feature Needed: "Stream Burst Mode"
Add one command in the existing coprocessor control interface to **enter Stream Burst Mode** on an already-open TLS connection:
* **Input parameter:** `baud_preset` (`447K`, `895K`, `1193K`, or optional `1790K`).
* **Entry sequence:**
  1. Coprocessor acknowledges the command at the current control baud rate and flushes UART TX.
  2. Both ATmega644 and ESP8266 switch UART0 to the exact clock-matched baud rate.
  3. Coprocessor resets its staging ring buffer, sequence counter (`seq = 0`), and last-burst cache, and begins strictly **AVR-paced half-duplex burst operation**.
* **Exit sequence:** When the ATmega644 sends `CMD_STOP` (`0xFF`), the coprocessor flushes its staging buffer, flushes UART TX, switches UART0 back to the control baud rate, and returns to normal Control Mode *(keeping the TLS socket open if possible, or ready to send a control `stop` frame)*.

> [!IMPORTANT]
> **Strict Silence Rule in Stream Burst Mode:** While in Stream Burst Mode, the ESP8266 must **NEVER** send unsolicited bytes (no debug logs, no async notifications, no AT echoes) on the UART TX line. The ATmega644 disables UART RX during active NTSC scanlines and only listens immediately after sending a 1-byte VBLANK trigger.

---

## 4. Exact Clock-Matched UART Baud Rates

The ATmega644 runs at `28.636363 MHz` (`U2X0 = 1`, 8N1, no hardware RTS/CTS). Standard PC rates (`500000`, `921600`) have >2% clock error and **must not** be used for streaming. The ESP8266's 80 MHz UART divider must support these exact rates:

| Preset ID | AVR `UBRR0` | AVR Actual Baud | ESP8266 Exact Baud (`80M / N`) | Clock Error | Priority |
| :---: | :---: | :---: | :---: | :---: | :--- |
| `0` | `7` | `447,443` | **`446,927`** (`N=179`) | `-0.11%` | **Required** (noisy-wiring fallback) |
| `1` | `3` | `894,886` | **`898,876`** (`N=89`) | `+0.45%` | **Required** (mid fallback) |
| `2` | `2` | `1,193,182` | **`1,194,030`** (`N=67`) | `+0.07%` | **Required** (primary target) |
| `3` | `1` | `1,789,773` | **`1,777,778`** (`N=45`) | `-0.67%` | Optional (turbo) |

---

## 5. Wire Contracts

### A. Server ↔ ESP8266 Multiplexed Binary TLS Framing (Zero JSON)
All data over the persistent TLS connection uses a 3-byte little-endian frame header (`3 + len <= 1,536 B`). No JSON parsing is used anywhere in the stack:

```text
+----------+--------+--------+------------------------+
| msg_type | len_lo | len_hi | payload (0..1533 B)    |
+----------+--------+--------+------------------------+
```

| `msg_type` | Name | Direction | Coprocessor Behavior |
| :---: | :--- | :---: | :--- |
| `0x01`–`0x07` | `MSG_PING` / `SEARCH` / `THUMB` / `PLAY` / `SEEK` / `STOP` / `QUIT` | AVR → Server | Pass binary frame verbatim in Control Mode (`MSG_PLAY` is only `5 + id_len` bytes) |
| `0x81`–`0x84` | `MSG_PONG` (`6 B`) / `MSG_SEARCH_RES` (`1 + N×48 B`) / `MSG_THUMB_DATA` / `MSG_PLAY_ACK` (`4 B`) | Server → AVR | Pass binary frame verbatim in Control Mode (skip if seen after entering Stream Burst Mode) |
| `0x85` | `MSG_STREAM` | Server → ESP | **Strip the 3-byte header** and append raw payload bytes into the 4 KiB staging ring buffer |
| `0x86` | `MSG_EOS` | Server → ESP | Stream ended (an in-band `FLAG_EOS` AvTick is already in the byte stream; continue serving remaining staged bytes until drained) |
| `0xFF` | `MSG_ERR` | Server → AVR | `[uint8 err_code, ascii message]` |

### B. AVR → ESP8266 1-Byte VBLANK Trigger (Stream Burst Mode)
Sent once per 60.05 Hz NTSC field at the start of the bottom 16:9 letterbox (~6.6 ms blank window):

| Byte | Command | Required ESP8266 Action |
| :---: | :--- | :--- |
| `0x00` | `CMD_HOLD` | Send **nothing** over UART. (SPI RAM is `>= 112 KiB`; stop reading TLS once 4 KiB staging buffer fills so TCP backpressure throttles the server.) |
| `0x01` | `CMD_BURST_512` | ACK previous burst. Pop up to **`512 B`** from staging ring, wrap in Burst Frame, cache in retry buffer, transmit immediately. |
| `0x02` | `CMD_BURST_640` | ACK previous burst. Pop up to **`640 B`** from staging ring, wrap in Burst Frame, cache in retry buffer, transmit immediately. |
| `0x03` | `CMD_BURST_1536` | ACK previous burst. Pop up to **`1,536 B`** from staging ring (used on the minimal pre-buffer screen to fill 128 KiB SPI RAM in ~1.1 s). |
| `0x04` | `CMD_RETRY` | NACK previous burst. Retransmit the **exact cached wire bytes** from the previous burst without advancing `seq` or popping new data. |
| `0x10` | `CMD_PAUSE` | *(Optional v2)* Forward pause control frame to server; send nothing over UART. |
| `0x11` | `CMD_RESUME` | *(Optional v2)* Forward resume control frame to server; send nothing over UART. |
| `0x12` | `CMD_SEEK_FWD` | *(Optional v2)* Forward `+15s` seek to server, flush staging ring. |
| `0x13` | `CMD_SEEK_BACK` | *(Optional v2)* Forward `-15s` seek to server, flush staging ring. |
| `0xFF` | `CMD_STOP` | Abort stream, flush staging ring, send `stop` control frame to server, return UART to Control Mode baud rate. |

### C. ESP8266 → AVR Burst Response Frame
Sent immediately in response to `CMD_BURST_512`, `CMD_BURST_640`, `CMD_BURST_1536`, or `CMD_RETRY`:

```text
+------+-----+--------+--------+----------------------+--------+--------+
| 0xA5 | seq | len_lo | len_hi |  payload (0..N B)    | crc_lo | crc_hi |
+------+-----+--------+--------+----------------------+--------+--------+
```

* **`0xA5`:** Fixed burst sync magic (`BURST_MAGIC`).
* **`seq` (`uint8`):** Sequence number `0..255` wrapping; increments by `1` on each **new** burst (unchanged on `CMD_RETRY`).
* **`len` (`uint16_le`):** Actual payload byte count (`0 <= len <= requested_max`).
  * **Important:** If the staging buffer currently has `0` bytes, still reply promptly with a **valid 6-byte `len=0` frame** (`[0xA5, seq, 0x00, 0x00, crc_lo, crc_hi]`) so the ATmega644 finishes early instead of burning VBLANK time waiting for a timeout.
* **`crc16` (`uint16_le`):** **CRC-16/CCITT-FALSE** (`poly = 0x1021`, `init = 0xFFFF`, MSB-first, no reflection, no final XOR) computed over the 4-byte header **plus** `payload[0..len-1]`.
  * Reference check vector: `crc16("123456789") == 0x29B1`.

---

## 6. Timing, Backpressure & RAM Budgets

1. **Command-to-First-Byte Latency (`<= 250 µs`):**
   * The ATmega644 has ~6.6 ms of blanking per 60 Hz frame (`640 B @ 1.193 Mbps` takes `5.42 ms` on the wire).
   * In the ESP8266 main loop, cap each BearSSL read slice to **`<= 256–512 B` per iteration** and check `Serial.available()` before and after TLS reads so the AVR's 1-byte trigger is serviced within `< 250 µs`.
2. **Non-Blocking Hardware-FIFO UART TX:**
   * Feed the ESP8266's 128-byte hardware UART TX FIFO in chunks (`Serial.availableForWrite()`) with `yield()` when full so Wi-Fi/LwIP and the watchdog stay healthy without introducing long stalls mid-burst.
3. **Zero-Overhead End-to-End Backpressure:**
   * When the 4 KiB staging ring is full (because the 644 is sending `CMD_HOLD` while SPI RAM is `> 112 KiB`), **stop calling `_tls.read()`**. LwIP will automatically advertise a zero TCP window and throttle `tls_server.py` (and `ffmpeg`) with zero extra protocol overhead.
4. **ESP8266 RAM Footprint for Stream Mode:**
   * Staging ring buffer: **`4,096 B`** (minimum viable `2,048 B`, recommended `4,096 B`)
   * Retransmit cache: **`1,542 B`** (`4 + 1536 + 2`, or `646 B` if capping bursts at 640 B)
   * BearSSL buffers: **`2,048 B` RX + `512 B` TX**

---

## 7. Reference Implementation & Acceptance Checklist

A complete, ready-to-drop-in reference header implementing every requirement above is available in `esp8266/uzenettube_bridge.h` (with standalone example `esp8266/uzenettube_esp.ino`).

### Coprocessor Verification Checklist (Before Integrating with ATmega644)
- [ ] Connects to `tls_server.py` over TLS 1.2 with ECDSA P-256 cert + `ECDHE-ECDSA-CHACHA20-POLY1305` (or `AES128-GCM`) using `setBufferSizes(2048, 512)` with stable free heap (`>= 6 KiB` remaining).
- [ ] Exchanges binary `MSG_PING` (`[0x01, 0x00, 0x00]`) → 6-byte `MSG_PONG` (`0x81`) over persistent TLS connection without disconnecting.
- [ ] Switches cleanly to `1,194,030` baud (`898,876` and `446,927` fallback presets also selectable) with zero spurious bytes emitted until AVR sends a command byte.
- [ ] Responds to `CMD_BURST_640` within `< 250 µs` with valid `[0xA5, seq, len, payload, crc16]` frame (`crc16("123456789") == 0x29B1`).
- [ ] On `CMD_RETRY`, retransmits the identical wire frame (identical `seq`, `len`, `payload`, `crc16`).
- [ ] On `CMD_HOLD`, emits zero UART bytes and pauses TLS socket reads once staging hits 4 KiB (TCP backpressure verified).
- [ ] On `CMD_STOP`, exits cleanly back to Control Mode baud rate without rebooting or leaking TLS memory.
