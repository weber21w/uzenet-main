# KittyBros Error Codes

When UzeNet online play fails, KittyBros displays a descriptive reason together with `E<nn>` (`KittyBros.c`, `kitty_network.c`).

## Network Error Codes (`E<nn>`)

| Code | On-Screen Summary | Meaning |
|---:|---|---|
| `E01` | `MODULE NOT RESPONDING` | PA7 session entry timed out (>5 s) or serial `UM_FAULT` during initial session start (`net.boot == 1`) |
| `E02` | `MODULE NOT RESPONDING` | Binary `UN_SET_BAUD` reply failed, rejected, or timed out (`net.boot == 2`) |
| `E03` | `MODULE NOT RESPONDING` | Post-baud settle stage fault (`net.boot == 3`) |
| `E04` | `MODULE NOT RESPONDING` | Legacy/reserved bootstrap module stage fault |
| `E05`–`E07` | `UART SETUP FAILED` | Legacy/reserved UART configuration failure range |
| `E08`–`E09` | `MODULE LINK FAILED` | ESP8266 PA7 serial link fault (`UM_FAULT`, code `09`) after bootstrap completed |
| `E10` | `ROOM/PROTOCOL ERROR` | Room protocol error (`UMP_FAILED`), invalid match/player-mask/input reply, preview queue overflow, or drop-in session failure |
| `E11` | `NETWORK TIMED OUT` | No reply from UzeNet Room server / peer for >15 s during active match or negotiation |
