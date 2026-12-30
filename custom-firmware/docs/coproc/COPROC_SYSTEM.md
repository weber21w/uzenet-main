# UzeNet Coprocessor — Flash Cache, OTA, Clock, SysCtl & UMX1

Beyond compute, graphics, and audio, the Coprocessor exposes **4 MiB ESP8266 flash storage** (both raw and firmware-managed multi-game cache), **dual-slot firmware OTA**, a **persisted NTP/RTC UTC clock**, **binary system & provisioning control (`SYS_CTL`)**, and the **`UMX_IO` multiplexed UDP/WebSocket tunnel** — all over the same `0xA5`/`0xA6` binary protocol.

> For the architectural rationale behind eliminating all custom `AT+UN*` commands and moving PKI verification, saved-link proof, enrollment, and Wi-Fi control to binary `SYS_CTL`, see **[Binary Provisioning & Design Decisions](BINARY_PROVISIONING.md)**.

---

## 1. Persistent Flash Storage & Firmware-Managed `FLASH_SLOT` Cache (`0x50..0x53`)

### Raw Flash Access
| Opcode | Command | Reply | Description |
|---:|---|---|---|
| `0x50` | `FLASH_INFO` | `FLASH_INFO (0xD0)` | Returns total usable flash data region size, sector size (`4,096 B`), and capabilities |
| `0x51` | `FLASH_WRITE` | `ACK` | Write bytes to `flash_offset` (when using `FLASH_SLOT`, guarded strictly to the active `OPEN` allocation span) |
| `0x52` | `FLASH_LOAD` | `ACK` | Stream `byte_len` bytes directly from `flash_offset` into an arena `dst_slot` (or load directly into APU samples via `COPROC_APU_SAMP_FLASH`) |

### Wear-Leveled Multi-Game Cache (`COPROC_CMD_FLASH_SLOT = 0x53`)
Instead of games clobbering each other's hardcoded flash offsets, **`FLASH_SLOT`** maintains a power-fail-safe, CRC32-verified directory (`"UZFC"`, up to **31 entries**, ping-pong top 2 sectors) over a wear-leveled circular ring in upper flash (`>= 0x200000`, available on 4 MiB+ modules; returns `ST_UNSUPPORTED` on 1 MiB builds):

- **`OPEN (op=0)`** `{ tag[8], byte_len, crc32 }`:
  - **`ST_HIT (1)`**: Exact `tag + byte_len + crc32` already cached! Returns `flash_offset` immediately with **zero flash writes** (used by MegaBomber's 311 KiB audio/AI pack so level switches never touch flash).
  - **`ST_MISS (2)`**: Reserves a sector-aligned span in RAM and returns `flash_offset`. Stream your asset via `FLASH_WRITE`, then call **`COMMIT (op=1)`** — firmware verifies the full flash CRC32 (`ST_BAD_CRC` leaves the directory untouched) and atomically updates the ping-pong directory (`ST_COMMITTED`).
- **`ABORT (op=2)`**: Cancels a pending `OPEN` reservation.
- **`LIST (op=3)`**: Lists all cached `coproc_flash_slot_entry_t` `{ tag[8], flash_offset, byte_len, crc32 }` entries + free ring space.
- **`WIPE (op=4)`**: Clears the cache directory.

---

## 2. Firmware Info, Binary Diagnostics & Dual-Slot OTA (`0x56..0x59`)

| Opcode | Command | Reply | Description |
|---:|---|---|---|
| `0x56` | `FW_INFO` | `FW_INFO (0xD6)` | Returns running ESP firmware `build_id`, `flash_bytes`, OTA capability flags, and `feature_level` in the last byte: one number for what the coprocessor can do (`COPROC_FEATURE_LEVEL`; 0 on older firmware and the 1 MiB build) |
| `0x57` | `FW_OTA` | `FW_OTA (0xD7)` | Stream a verified 2/4 MiB inactive-slot ESP8266 firmware update (`BEGIN`, `WRITE`, `FINISH`, `ABORT`) directly from AVR/SD with offset, magic, and CRC validation |
| `0x59` | `DIAG` | `DIAG (0xD9)` | Read 24-byte binary diagnostics page `0..10` (`page 0` opens with little-endian `build_id`; replaces legacy `AT+UNDIAG?`) |

---

## 3. Firmware NTP / RTC Clock (`COPROC_CMD_CLOCK = 0x58`)

Provides wall-clock UTC time and a persisted local timezone offset (`-720..+840` minutes) for OS taskbars (e.g., UNOS), save timestamps, daily events, and mbedTLS certificate validity checks:

```c
typedef struct {
    uint8_t  flags;   /* Bit 1: SET_TZ, Bit 2: RESYNC (0 = pure query) */
    uint8_t  reserved;
    int16_t  tz_min;  /* Local timezone offset in minutes when SET_TZ is set */
} coproc_cmd_clock_t; /* 4 B (0-byte payload also valid as pure query) */
```
Replies **`COPROC_RSP_CLOCK (0xD8)`** (`12 B`) containing UTC epoch seconds, `tz_min`, and `COPROC_CLK_FLAG_SYNCED` (bit `0` = valid UTC time).

### Boot-Time UTC Cache & Live SNTP
- On boot (`un_start()`), firmware restores the last cached UTC timestamp from NVS (`uzenet/ntp_utc`) and calls `settimeofday()` at `t = 0 ms`, so mbedTLS `notBefore` checks never fail before SNTP completes.
- As soon as Wi-Fi obtains an IP address, the zero-heap UDP SNTP client queries Cloudflare (`162.159.200.1`) / Google (`216.239.35.0`) anycast NTP (zero DNS delay), updates `settimeofday()`, and persists `uzenet/ntp_utc` to NVS at most once every **6 hours** (negligible flash wear; survives both soft resets and full power cycles).

---

## 4. Binary System, Provisioning & Admin Control (`COPROC_CMD_SYS_CTL = 0x5A`)

All custom `AT+UN*` text commands have been eliminated while leaving **100% of stock Espressif ESP-AT commands untouched**. Every UzeNet administrative, provisioning, PKI, Bootloader 6, LAN, and diagnostic operation now uses **`COPROC_CMD_SYS_CTL (0x5A)` -> `COPROC_RSP_SYS_CTL (0xDA)`** entered seamlessly from idle UART via the CRC-8-verified binary `COPROC_CMD_PING` (`0xA5 0x01`) sniffer (`BORROW_NET | AUTO_BORROW`, zero static DRAM when idle).

Request header: `{ uint8_t op; uint8_t flags; uint8_t data[]; }`  
Reply header: `{ uint8_t op; uint8_t status; uint8_t data[]; }`  
Status codes: `0 = OK`, `1 = BAD_ARG`, `2 = BUSY`, `3 = UNSUPPORTED`, `4 = FAILED`.

| `op` | Constant | Description |
|---:|---|---|
| `0` | `SYS_LINK_STATUS` | Query saved mutual-TLS link state (`saved`, `state`, `kind`, `port`, `keepalive`, `host[64]`) |
| `1` | `SYS_LINK_START` | Claim & start the held deferred saved TLS link immediately after exiting coproc mode |
| `2` | `SYS_LINK_SAVE` | Persist UzeNet private saved mutual-TLS link record in NVS (`kind`, `auth`, `pki`, `ca`, `port`, `keepalive`, `reconnect`, `host`) without touching stock `AT+SAVETRANSLINK` |
| `3` | `SYS_LINK_DEL` | Erase saved UzeNet link and cached TLS session ticket |
| `4` | `SYS_CRASH_GET` | Read RTC-persisted crash record (`reset_reason`, `kind`, `exccause`, `valid`, `pc`, `excvaddr`) |
| `5` | `SYS_CRASH_CLEAR` | Clear RTC crash record |
| `6` | `SYS_SSL_INFO` | Read last saved-link handshake timing (`ip/start/dns/tcp/done_ms`), attempts/failures, mbedTLS error & cert flags |
| `7` | `SYS_BL6_GET` | Read Bootloader 6 preferences (`presence`, `lan_push`, `theme`, `return_rom`, `boot_target`) |
| `8` | `SYS_BL6_SET_RETURN` | Set one-shot RAM (`flags=0`) or sticky NVS (`flags=1`) BL6 return ROM (e.g. `UNOS.UZE`) |
| `9` | `SYS_BL6_SET_BOOT` | Set one-shot RAM BL6 boot target |
| `10` | `SYS_BL6_SET_PRESENCE` | Persist BL6 online presence visibility (`flags=1` show / `0` hide) |
| `11` | `SYS_BL6_SET_THEME` | Persist custom BL6 theme colors `{ fg, bg, accent }` |
| `12` | `SYS_BL6_SET_PUSH` | Persist BL6 LAN push toggle |
| `13` | `SYS_LAN_START` | Start LAN Terminal listener (`port` LE16) on coproc exit |
| `14` | `SYS_ROOM_CTL` | Configure or query local SoftAP LAN Room (`flags=mode` or `0xFF` query; returns `mode`, `slot`, `seats`, `port`) |
| `15` | `SYS_FAULT_SET` | Configure relay fault-injection test parameters (when `CONFIG_UN_FAULT_INJECTION` enabled) |
| `16` | `SYS_PKI_INFO` | Inspect `client_ca (0)`, `client_cert (1)`, or `client_key (2)`: validates `0xF1F1` AtPKI header, computes ROM IEEE CRC32, and parses PEM in-place with mbedTLS v3 |
| `17` | `SYS_PKI_WRITE` | Framed binary PKI flash write (`flags = (sub<<4)\|slot`: `sub=0` BEGIN/erase, `sub=1` 4-byte-aligned CHUNK, `sub=2` COMMIT with CRC32 + mbedTLS parse verify) |
| `18` | `SYS_LINK_TEST` | Zero-reboot mutual-TLS (`:34567`) + `0x37->0x38` ping + `UNTOOL00` Room `0x36` RSVP proof in a temporary 4,608 B worker task; closes cleanly and returns exact stage/error |
| `19` | `SYS_ENROLL` | Autonomous on-ESP TLS enrollment (`:34568` with `:34569` fallback): downloads `UZE2`/`UZP2`, flashes & verifies `client_cert` + `client_key` directly in ESP flash, zeroes key RAM, returns only `{server_status, pki_verified, account, recovery}` |
| `20` | `SYS_WIFI_INFO` | Instant binary STA status (`connected`, `rssi`, `channel`, `ntp_synced`, `ip4`, `gw4`, `mac[6]`, `ssid`) |
| `21` | `SYS_WIFI_JOIN` | Binary STA join (`flags&1`: persist to flash vs RAM-only; payload `{ ssid_len, pass_len, ssid[], pass[] }`) |

---

## 5. `UMX_IO` Multi-Stream Network Tunnel (`COPROC_CMD_UMX_IO = 0x60`)

Bridges up to **16 logical multiplexed streams (`stream_id 0..15`)** over a single HMAC-SHA256-authenticated UDP (or WebSocket in CUzeBoxEX) session without ever leaving binary Coprocessor mode. Powers UNOS's simultaneous Radio audio (Stream 1), Live Chat/Presence (Stream 2), and Web/ROM Store/Cloud Saves/NetFS (Stream 3):

| `op` | Constant | Description |
|---:|---|---|
| `0` | `UMX_OP_POLL` | Pop the next queued event/packet (`ev_type`, `stream_id`, `connected`, `pending`, payload) |
| `1` | `UMX_OP_OPEN` | Open logical `stream_id` with service type `arg0` |
| `2` | `UMX_OP_CLOSE` | Close logical `stream_id` |
| `3` | `UMX_OP_RESET` | Reset logical `stream_id` with error code `arg0` |
| `4` | `UMX_OP_SEND` | Send up to `256 B` (`COPROC_UMX_MAX_DATA`) on `stream_id` |
| `5` | `UMX_OP_START` | Start UMX1 UDP session (`coproc_umx_start_t`: `session_id`, `port`, `ip[4]`, `key[32]`) |
| `6` | `UMX_OP_STOP` | Close UDP socket and free `umx_ctx` |
| `7` | `UMX_OP_DRAIN` | Bulk-drain dedicated Stream-1 RX ring (up to `768 B`/reply) |
| `8` | `UMX_OP_S1_CFG` | Enable Stream-1 byte ring (`UMX_S1_RING`) and optional inline LZ4 decompression (`UMX_S1_LZ4`) |
