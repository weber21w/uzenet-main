# Link's Awakening DX Error Codes

When UzeNet co-op encounters a failure, Link's Awakening DX displays `UZENET ERR <nn>` in the top HUD banner (`network.h`, `chat.h`).

## Network Error Codes (`UZENET ERR <nn>`)

| Code | Meaning |
|---:|---|
| `01` | ESP8266 PA7 serial link fault (`UM_FAULT` — module not responding or framing error) |
| `02` | Binary PA7 `UN_SET_BAUD` live baud switch failed or returned an unexpected reply |
| `03` | Pending network request timed out (>5 s without reply) |
| `04` | Protocol / server error (`UM_ERROR` without detail code, `UM_REPAIR`, or malformed reply header) |
| `05` | Invalid reply length or fields for `UM_LIVE`, `UM_SERVICE_INFO` (requires version ≥5), `UM_START`/`UM_POLL`, or `UM_CHAT_*` |
| `06` | UART RX ring buffer overflow (`link_overflow`) |

### Firmware / Room Endpoint Codes (`UM_ERROR`)

When the ESP8266 Room endpoint replies with `UM_ERROR` and a non-zero detail byte, that byte is displayed directly as `UZENET ERR <nn>`:

| Code | Firmware Constant | Meaning |
|---:|---|---|
| `01` | `UE_BAD_REQUEST` | Malformed request |
| `02` | `UE_BAD_SEQUENCE` | Sequence/tag mismatch |
| `03` | `UE_NOT_READY` | Session or room not ready |
| `04` | `UE_BACKEND` | Backend/room connection error |
| `05` | `UE_EXHAUSTED` | Counter/buffer exhausted |
| `06` | `UE_DESYNC` | Peer desync |
| `07` | `UE_NEGOTIATION` | Version/compat negotiation mismatch |
| `08` | `UE_METADATA` | Invalid peer metadata |
| `09` | `UE_ENDED` | Session ended by server/peer |
| `10` | `UE_SYNC_ERROR` | Sync mismatch |
| `11` | `UE_SESSION_TIMEOUT` | Room session timed out |
