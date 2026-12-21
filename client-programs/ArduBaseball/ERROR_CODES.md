# ArduBaseball Error Codes

When UzeNet online play fails to connect or disconnects mid-match, ArduBaseball displays `UZENET ERROR` or `MATCH DISCONNECTED` with an `E<n>` code (`Uzebox/SoccerNet.h`, `Uzebox/SoccerNet.c`, `Uzebox/UzeboxPlatform.cpp`).

## Network Error Codes (`E<n>`)

| Code | On-Screen Text | Source Constant | Meaning |
|---:|---|---|---|
| `E1` | `E1 CHECK ESP` / `E1 MODULE FAULT` | `SOCCER_NET_ERR_MODULE` (`1`) | ESP8266 PA7 bootstrap timed out (>5 s), serial framing fault (`UM_FAULT`), baud switch failed, or incompatible firmware/service capabilities |
| `E2` | `E2 PROTO ERROR` | `SOCCER_NET_ERR_PROTOCOL` (`2`) | Unexpected/malformed Room reply, bad seat/mask/compatibility response, or invalid input stream frame |
| `E3` | `E3 TIMEOUT` / `E3 INPUT TIMEOUT` | `SOCCER_NET_ERR_TIMEOUT` (`3`) | Live input stream timed out (>6 s without advancing) |
| `E4` | `E4 ROOM ERROR` / `E4 ROOM LOST` | `SOCCER_NET_ERR_BACKEND` (`4`) | UzeNet Room server or ESP backend reported an error (`UM_ERROR`) or dropped the match |
