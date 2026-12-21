# Backgammon Error Codes

When online join or gameplay communication fails, Backgammon displays `Error code: <n>` (`net/bg_net.c`, `net/uzenet_boot_client.h`, `Backgammon.c`).

## Network Error Codes (`Error code: <n>`)

| Code | Source | Meaning |
|---:|---|---|
| `1` | `UZENET_BOOT_NO_LINK` | ESP8266 did not report an active UzeNet link |
| `2` | `UZENET_BOOT_LINK_FAILED` | Deferred UzeNet link startup failed |
| `3` | `UZENET_BOOT_SEND_FAILED` | Failed to send Room login/identify request over UART |
| `4` | `UZENET_BOOT_BAD_REPLY` | Invalid or rejected Room identify reply |
| `5` | `UZENET_BOOT_BAUD_FAILED` | UART baud rate negotiation failed |
| `6` | `UZENET_BOOT_CANCELLED` | Connection cancelled by user |
| `7` | `UZENET_BOOT_NO_WIFI` | ESP8266 is not connected to Wi-Fi (run UNTool) |
| `8` | `BGNet_Tick` (`UZENET_BOOT_NOT_SET_UP` during connect / request timeout during play) | During connect: ESP8266 has no saved UzeNet link setup (run UNTool). During active play: request timed out (>6 s / 360 ticks without response). |
| `9` | `BGNet` frame handler | Server rejected the table command (non-zero status byte in reply) |
| `10` | `BGNet` frame handler | Invalid or corrupt board state frame received from server |
