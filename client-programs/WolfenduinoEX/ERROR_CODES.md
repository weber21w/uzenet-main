# Wolfenduino EX Error Codes

When multiplayer fails to connect or disconnects, Wolfenduino EX displays `ERROR <n>` (`Game/WolfNetwork.h`, `Game/WolfNetwork.c`, `Game/Engine.c`), backed by lower-level UzeNet status codes in `UzeNet_GetError()` (`Game/UzeNet.h`, `Game/UzeNet.c`).

## On-Screen Multiplayer Error Codes (`ERROR <n>`)

| Code | Source Constant | Meaning |
|---:|---|---|
| `0` | `WolfNetworkError_None` | No error |
| `1` | `WolfNetworkError_Seed` | Multiplayer RNG seed exchange failed (link mode) |
| `2` | `WolfNetworkError_Sync` | Initial difficulty/match synchronization timed out or failed |
| `3` | `WolfNetworkError_Gameplay` | Live gameplay input exchange timed out (peer lost) |
| `4` | `WolfNetworkError_UzeNet` | UzeNet transport/ESP8266 error (see `UzeNetError` below) |

## Internal UzeNet Sub-Codes (`UzeNet_GetError()`)

| Code | Source Constant | Meaning |
|---:|---|---|
| `0` | `UZENET_ERROR_NONE` | No error |
| `1` | `UZENET_ERROR_NO_SPI_RAM` | Required SPI RAM was not detected |
| `2` | `UZENET_ERROR_NO_ESP` | ESP8266 PA7 `UN_SET_BAUD` switch failed or module did not respond |
| `3` | `UZENET_ERROR_WIFI` | Wi-Fi not connected |
| `4` | `UZENET_ERROR_SERVER` | Server timeout |
| `5` | `UZENET_ERROR_PROTOCOL` | Serial `UM_FAULT`, Room `UM_ERROR`/`UM_REPAIR`, or malformed reply |
| `6` | `UZENET_ERROR_OVERFLOW` | UART RX buffer overflow |
| `7` | `UZENET_ERROR_CLOSED` | Session closed by server or peer |
