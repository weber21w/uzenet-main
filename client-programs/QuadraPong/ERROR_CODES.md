# QuadraPong Error Codes

When UzeNet online play fails to connect, QuadraPong displays `NETWORK CONNECTION FAILED` followed by `ERR <n>` (`Uzenet.c`, `QuadraPong.c`).

## Network Error Codes (`ERR <n>`)

### Firmware / Room Endpoint Errors (`1`–`11`)

Returned directly when the ESP8266 Room endpoint replies with `UM_ERROR` and a non-zero detail byte:

| Code | Firmware Constant | Meaning |
|---:|---|---|
| `1` | `UE_BAD_REQUEST` | Malformed request |
| `2` | `UE_BAD_SEQUENCE` | Sequence/tag mismatch |
| `3` | `UE_NOT_READY` | Session or room not ready (retried automatically on `UM_START`) |
| `4` | `UE_BACKEND` | Backend/room connection error |
| `5` | `UE_EXHAUSTED` | Counter/buffer exhausted |
| `6` | `UE_DESYNC` | Peer desync |
| `7` | `UE_NEGOTIATION` | Version/compat negotiation mismatch |
| `8` | `UE_METADATA` | Invalid peer metadata |
| `9` | `UE_ENDED` | Session ended by server/peer |
| `10` | `UE_SYNC_ERROR` | Sync mismatch |
| `11` | `UE_SESSION_TIMEOUT` | Room session timed out |

### Client Runtime Errors (`21`–`24`)

| Code | Meaning |
|---:|---|
| `21` | UART RX fault (`uart_rx_faults`) or ESP8266 PA7 serial fault (`UM_FAULT`) |
| `22` | Pending play request timed out (>10 s without reply) |
| `23` | Failed to queue PA7 request (`um_request` rejected) |
| `24` | Protocol / framing validation error (invalid player count, TX/RX SPI buffer bounds, malformed `UM_REPLY` / `UM_START` / `UM_CHAT_*` packet, or `UM_REPAIR`) |

### Bootstrap Errors (`41`–`48`, `40 + UzenetBootResult`)

| Code | Source Constant | Meaning |
|---:|---|---|
| `41` | `UZENET_BOOT_NO_LINK` (`1`) | ESP8266 did not report an active UzeNet link |
| `42` | `UZENET_BOOT_LINK_FAILED` (`2`) | Deferred UzeNet link startup failed |
| `43` | `UZENET_BOOT_SEND_FAILED` (`3`) | Failed to send bootstrap command |
| `44` | `UZENET_BOOT_BAD_REPLY` (`4`) | Invalid bootstrap reply |
| `45` | `UZENET_BOOT_BAUD_FAILED` (`5`) | Binary PA7 `UN_SET_BAUD` switch to 115200 bps failed |
| `46` | `UZENET_BOOT_CANCELLED` (`6`) | Connection cancelled by user (`START` + `SELECT`) |
| `47` | `UZENET_BOOT_NO_WIFI` (`7`) | ESP8266 is not connected to Wi-Fi (run UNTool) |
| `48` | `UZENET_BOOT_NOT_SET_UP` (`8`) | ESP8266 has no saved UzeNet link setup (run UNTool) |
