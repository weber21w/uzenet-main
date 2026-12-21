# UzeNet Radio Error Codes

UzeNet Radio displays full descriptive status banners for both network recovery and SD utility launching (`UzenetRadio.c`, `radio_network_task.h`, `radio_boot_task.c`).

## Network Recovery Codes (`radio_network_result_t`)

| Code | Source Constant | On-Screen Status | Meaning |
|---:|---|---|---|
| `0` | `RADIO_NET_OK` | — | Connected |
| `1` | `RADIO_NET_ESP` | `ESP8266 UZENET BOOTSTRAP NOT RESPONDING` | ESP8266 did not answer PA7/bootstrap checks (run UNTool to check firmware and UART) |
| `2` | `RADIO_NET_WIFI` | `WI-FI NOT CONNECTED` | ESP8266 has no Wi-Fi association (`UZENET_BOOT_NO_WIFI`) |
| `3` | `RADIO_NET_ROOM` | `UZENET SERVER NOT ANSWERING` | Saved link exists, but the UzeNet Radio server did not respond or hello/tunnel setup failed |
| `4` | `RADIO_NET_LOGIN` | `ROOM LOGIN RESPONSE FAILED` | TLS link succeeded, but Room login/identify reply failed or was rejected |
| `5` | `RADIO_NET_PROTOCOL` | `UZENET RADIO PROTOCOL MISMATCH` | Client and server protocol versions do not match; update UzeNet Radio |
| `6` | `RADIO_NET_BAUD` | `AUDIO BAUD LINK CHECK FAILED` | Initial SSL login succeeded, but switching to the live high-speed audio UART baud (`UN_SET_BAUD`) failed |
| `7` | `RADIO_NET_SETUP` | `UZENET CERTIFICATE NOT SET UP` | Wi-Fi is connected, but the ESP8266 has no saved UzeNet link/certificate (`UZENET_BOOT_NOT_SET_UP`; press `A` to open UNTool) |

## SD / Utility Launch Errors (`radio_boot_error_t`)

| Code | Source Constant | Meaning |
|---:|---|---|
| `0` | `RADIO_BOOT_ERROR_NONE` | No error |
| `1` | `RADIO_BOOT_ERROR_SD` | `SD CARD OR FAT FILESYSTEM ERROR` — SD card missing or FAT mount failed |
| `2` | `RADIO_BOOT_ERROR_NOT_FOUND` | Requested utility ROM (`UN_TOOL.UZE`, etc.) not found on SD card |
| `3` | `RADIO_BOOT_ERROR_READ` | SD sector read failed while inspecting utility ROM |
| `4` | `RADIO_BOOT_ERROR_BAD_UZE` | Utility file is not a valid `.UZE` image |
