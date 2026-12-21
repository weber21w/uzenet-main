# Mole Mania Error Codes

Mole Mania reports VS UzeNet network errors as `ERR <nn>` (`net/mole_network.c`, `vs_view.c`) and fatal SD/SPI RAM startup errors as `CODE <n>` (`spi_video/error_screen.c`).

## Network Error Codes (`ERR <nn>`)

| Code | Meaning |
|---:|---|
| `01` | ESP8266 PA7 serial link fault (`UM_FAULT` — module not responding or framing error) |
| `02` | Binary PA7 `UN_SET_BAUD` live baud switch failed or returned an unexpected reply |
| `03` | Pending network request timed out (>5 s without reply outside matchmaking) |
| `04` | Protocol / server error (`UM_ERROR` without detail code, `UM_REPAIR`, or malformed reply header) |
| `05` | Invalid reply length or fields for `UM_START`/`UM_POLL`, `UM_BARRIER`, `UM_EXCHANGE`, `UM_END`, or `UM_CHECK` |
| `06` | Local input preview queue overflow (4 pending frames) |

### Firmware / Room Endpoint Codes (`UM_ERROR`)

When the ESP8266 Room endpoint replies with `UM_ERROR` and a non-zero detail byte, that byte is displayed directly as `ERR <nn>` (note: code `9` / `UE_ENDED` during `MOLE_NET_ENDING` is treated as normal match termination):

| Code | Firmware Constant | Meaning |
|---:|---|---|
| `01` | `UE_BAD_REQUEST` | Malformed request |
| `02` | `UE_BAD_SEQUENCE` | Sequence/tag mismatch |
| `03` | `UE_NOT_READY` | Session or room not ready |
| `04` | `UE_BACKEND` | Backend/room connection error |
| `05` | `UE_EXHAUSTED` | Counter/buffer exhausted |
| `06` | `UE_DESYNC` | Peer checksum desync |
| `07` | `UE_NEGOTIATION` | Version/compat negotiation mismatch |
| `08` | `UE_METADATA` | Invalid peer metadata |
| `09` | `UE_ENDED` | Session ended by server/peer |
| `10` | `UE_SYNC_ERROR` | Barrier/label sync mismatch |
| `11` | `UE_SESSION_TIMEOUT` | Room session timed out |

## Video / Storage Startup Errors (`CODE <n>`)

| Code | On-Screen Text | Meaning |
|---:|---|---|
| `1` | `SD CARD ERROR` | SD card or FAT mount failed |
| `2` | `SPI RAM REQUIRED` | Required SPI RAM was not detected |
| `3`+ | `ASSET ERROR` | Embedded asset bundle could not be opened or verified |
