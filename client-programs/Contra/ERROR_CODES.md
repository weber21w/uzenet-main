# Contra Error Codes

When online co-op fails or disconnects, Contra displays `ERR <nn>` on the stopped/error screen (`src/net/network.c`, `src/jungle.c`, `src/avr/runtime.s`).

## Network Error Codes (`ERR <nn>`)

| Code | Source | Meaning |
|---:|---|---|
| `01` | `UZENET_BOOT_NO_LINK` | ESP8266 did not report an active UzeNet link |
| `02` | `UZENET_BOOT_LINK_FAILED` | Deferred UzeNet link startup failed |
| `03` | `UZENET_BOOT_SEND_FAILED` | Failed to send bootstrap command |
| `04` | `UZENET_BOOT_BAD_REPLY` | Invalid bootstrap reply |
| `05` | `UZENET_BOOT_BAUD_FAILED` | Binary PA7 session entry or `UN_SET_BAUD` switch failed |
| `06` | `UZENET_BOOT_CANCELLED` | Connection cancelled by user (`SELECT`) |
| `07` | `UZENET_BOOT_NO_WIFI` | ESP8266 is not connected to Wi-Fi (run UNTool) |
| `08` | `UZENET_BOOT_NOT_SET_UP` | ESP8266 has no saved UzeNet link setup (run UNTool) |
| `15` | Clamped runtime error (`>= 16` in `network_error`) | Runtime PA7/Room error — internally distinguished in `network_error` as: `16` = serial `UM_FAULT`, `17` = Room `UM_ERROR`/`UM_REPAIR`, `18` = invalid `UM_START` match reply, `19` = invalid input exchange reply length, `20` = invalid checksum reply length, `21` = unexpected reply phase |

> Note: The compact menu string table displays `ERR 00` through `ERR 15`, so any runtime code `>= 16` renders as `ERR 15`.
