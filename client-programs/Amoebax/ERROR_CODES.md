# Amoebax Error Codes

When an online match stops or fails to connect, Amoebax displays `CONNECTION STOPPED` followed by `ERR <nn>` (`amoebax_network.c`, `amoebax_render.c`).

## Network Error Codes (`ERR <nn>`)

| Code | Meaning |
|---:|---|
| `01` | ESP8266 PA7 serial link fault (`UM_FAULT` — module not responding or framing error) |
| `02` | Failed to switch live UART baud rate (`UN_SET_BAUD` reply invalid or rejected) |
| `03` | Pending network request timed out (>5 s without reply) |
| `04` | Protocol / server error (`UM_ERROR` without detail code, `UM_REPAIR`, or malformed reply header) |
| `05` | Unexpected reply status flags |
| `06` | Invalid reply payload for `UM_START`, `UM_POLL`, `UM_NAME_GET`, `UM_BARRIER`, or `UM_INPUT_SEND` |
| `07` | Invalid or out-of-sequence input frame packet (`UM_INPUT_READ` / `UM_INPUT_SEND`) |
| `08` | Peer timeout (>5 s without peer input during play) or local netplay state failure |

### Firmware / Room Endpoint Codes (`UM_ERROR`)

When the ESP8266 Room endpoint replies with `UM_ERROR` and a non-zero detail byte, that byte is shown directly as `ERR <nn>`:

| Code | Firmware Constant | Meaning |
|---:|---|---|
| `01` | `UE_BAD_REQUEST` | Malformed request |
| `02` | `UE_BAD_SEQUENCE` | Sequence/tag mismatch |
| `03` | `UE_NOT_READY` | Session or room not ready |
| `04` | `UE_BACKEND` | Backend/room connection error |
| `05` | `UE_EXHAUSTED` | Frame counter or buffer exhausted |
| `06` | `UE_DESYNC` | Peer checksum desync |
| `07` | `UE_NEGOTIATION` | Version/compat negotiation mismatch |
| `08` | `UE_METADATA` | Invalid peer metadata |
| `09` | `UE_ENDED` | Session ended by server/peer |
| `10` | `UE_SYNC_ERROR` | Barrier/label sync mismatch |
| `11` | `UE_SESSION_TIMEOUT` | Room session timed out |
