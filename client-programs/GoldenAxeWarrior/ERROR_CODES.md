# Golden Axe Warrior Error Codes

Golden Axe Warrior reports SD/SPI RAM storage errors directly on screen as `MUSIC LOAD ERROR <n>` and `ASSET LOAD ERROR <n>` (`storage/music.h`, `game/render.c`), and records internal UzeNet co-op stop causes in `net_error` (`network/network.c`).

## Storage & Music Load Errors (`music_status` / `asset_status`)

| Code | Source Constant | Meaning |
|---:|---|---|
| `0` | `MUSIC_READY` | Ready / no error |
| `1` | `MUSIC_NO_BL5` | Bootloader5/6 filesystem entry points unavailable |
| `2` | `MUSIC_NO_SD` | SD card / FAT mount failed |
| `3` | `MUSIC_NO_FILE` | Could not find or open `GAW.UZE` bundle on SD card |
| `4` | `MUSIC_NO_RAM` | Required SPI RAM not detected |
| `5` | `MUSIC_BAD_DATA` | Bundle record read failed or CRC16 verification failed |

## Internal Network Stop Codes (`net_error` in `network/network.c`)

| Code | Meaning |
|---:|---|
| `1` | User toggled online co-op off |
| `2` | Binary PA7 `UN_SET_BAUD` live baud switch failed or invalid reply |
| `3` | Malformed reply header, `UM_ERROR`, or `UM_REPAIR` from Room endpoint |
| `4` | Invalid `UM_LIVE` reply length |
| `5` | Invalid `UM_SERVICE_INFO` reply or firmware service version <6 |
| `6` | Invalid `UM_START` / `UM_POLL` match reply |
| `7` | Invalid `UM_CHAT_STATUS` reply length |
| `8` | Invalid `UM_CHAT_READ` / `UM_CHAT_NEXT` OOB packet header or channel |
| `9` | Out-of-order OOB receive offset |
| `10` | UART RX ring buffer overflow (`link_overflow`) |
| `11` | ESP8266 PA7 serial fault (`UM_FAULT`) |
| `12` | Pending network request timed out (>5 s without reply) |
