# Catacombs of the Damned EX Error Codes

When UzeNet co-op fails, Catacombs of the Damned EX displays `NETWORK ERROR` followed by `ERR <nn>` (`UzeNet.h`, `UzeNet.c`, `Menu.c`).

## Network Error Codes (`ERR <nn>`)

| Code | Source Constant | Meaning |
|---:|---|---|
| `00` | `UZENET_ERROR_NONE` | No error |
| `01` | `UZENET_ERROR_NO_SPI_RAM` | Required SPI RAM was not detected |
| `02` | `UZENET_ERROR_NO_ESP` | ESP8266 PA7 bootstrap failed, `UN_SET_BAUD` failed, or serial fault (`UM_FAULT`) |
| `03` | `UZENET_ERROR_WIFI` | Wi-Fi not connected |
| `04` | `UZENET_ERROR_SERVER` | Server/room request or lobby name wait timed out |
| `05` | `UZENET_ERROR_PROTOCOL` | Malformed Room reply, `UM_ERROR`/`UM_REPAIR` status, or invalid join-state chunk |
| `06` | `UZENET_ERROR_OVERFLOW` | UART RX buffer overflow |
| `07` | `UZENET_ERROR_CLOSED` | Session closed by server or peer |
