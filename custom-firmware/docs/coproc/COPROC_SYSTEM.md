# UzeNet Coprocessor — Flash Cache, OTA, Clock & UMX1 Tunnel

Beyond compute, graphics, and audio, the Coprocessor exposes **4 MiB ESP8266 flash storage** (both raw and firmware-managed multi-game cache), **dual-slot firmware OTA**, a **live NTP/RTC UTC clock**, and the **`UMX_IO` multiplexed UDP/WebSocket tunnel** — all over the same `0xA5`/`0xA6` binary protocol.

---

## 1. Persistent Flash Storage & Firmware-Managed `FLASH_SLOT` Cache (`0x50..0x53`)

### Raw Flash Access
| Opcode | Command | Reply | Description |
|---:|---|---|---|
| `0x50` | `FLASH_INFO` | `FLASH_INFO (0xD0)` | Returns total usable flash data region size, sector size (`4,096 B`), and capabilities |
| `0x51` | `FLASH_WRITE` | `ACK` | Write bytes to `flash_offset` (when using `FLASH_SLOT`, guarded strictly to the active `OPEN` allocation span) |
| `0x52` | `FLASH_LOAD` | `ACK` | Stream `byte_len` bytes directly from `flash_offset` into an arena `dst_slot` (or load directly into APU samples via `COPROC_APU_SAMP_FLASH`) |

### Wear-Leveled Multi-Game Cache (`COPROC_CMD_FLASH_SLOT = 0x53`)
Instead of games clobbering each other's hardcoded flash offsets, **`FLASH_SLOT`** maintains a power-fail-safe, CRC32-verified directory (`"UZFC"`, up to **31 entries**, ping-pong top 2 sectors) over a wear-leveled circular ring:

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
| `0x56` | `FW_INFO` | `FW_INFO (0xD6)` | Returns running ESP firmware `build_id`, `flash_bytes`, and OTA capability flags |
| `0x57` | `FW_OTA` | `FW_OTA (0xD7)` | Stream a verified 2/4 MiB inactive-slot ESP8266 firmware update (`BEGIN`, `WRITE`, `FINISH`, `ABORT`) directly from AVR/SD with offset, magic, and CRC validation |
| `0x59` | `DIAG` | `DIAG (0xD9)` | Read 24-byte binary diagnostics page `0..10` (`page 0` opens with little-endian `build_id`; replaces legacy `AT+UNDIAG?`) |

---

## 3. Firmware NTP / RTC Clock (`COPROC_CMD_CLOCK = 0x58`)

Provides wall-clock UTC time and a persisted local timezone offset (`-720..+840` minutes) for OS taskbars (e.g., UNOS), save timestamps, and daily events:

```c
typedef struct {
    uint8_t  flags;   /* Bit 1: SET_TZ, Bit 2: RESYNC (0 = pure query) */
    uint8_t  reserved;
    int16_t  tz_min;  /* Local timezone offset in minutes when SET_TZ is set */
} coproc_cmd_clock_t; /* 4 B (0-byte payload also valid as pure query) */
```
Replies **`COPROC_RSP_CLOCK (0xD8)`** (`12 B`) containing UTC epoch seconds, `tz_min`, and `COPROC_CLK_FLAG_SYNCED` (bit `0` = valid NTP/RTC time).

---

## 4. `UMX_IO` Multi-Stream Network Tunnel (`COPROC_CMD_UMX_IO = 0x60`)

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
