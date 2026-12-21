# MegaDoom (DoomNew) Error Codes

MegaDoom reports two categories of errors: UzeNet online errors shown on the title screen as `ERR <n>`, and SD/SPI RAM map-loading errors shown as a boxed `X` with `<n>` vertical tally marks (`DoomUzenet.c`, `DoomWireframe.c`).

## Network Error Codes (`ERR <n>` on Title Screen)

| Code | Meaning |
|---:|---|
| `1` | Binary PA7 session entry or `UN_SET_BAUD` live baud switch failed |
| `2` | ESP8266 PA7 serial fault (`UM_FAULT`) |
| `3` | Failed to queue `UM_START` request |
| `4` | Room/endpoint error (`UM_ERROR` without detail code, or `UM_REPAIR`) |
| `5` | Network progress timeout (>2 minutes / 7200 frames without progress) |
| `6` | Invalid `UM_START` match reply (seat mask or player count invalid) |
| `7` | Join-state snapshot transfer failed (invalid chunk size, status, or total size >1536 B) |
| `8` | Invalid player name reply (`UM_NAME_GET`) |
| `9` | Invalid live match reply length or missing `UM_OK` |

> If the ESP8266 Room endpoint returns `UM_ERROR` with a non-zero detail byte (`1`–`11`), that endpoint error code (`UE_BAD_REQUEST=1` .. `UE_SESSION_TIMEOUT=11`) is displayed directly as `ERR <n>`.

## Storage / SPI RAM Support Errors (Boxed `X` + Tally Marks)

| Tallies | Source Constant | Meaning |
|---:|---|---|
| `1` | `DOOM_SUPPORT_ERR_FAT_INIT` | SD card / Petit FatFs mount failed |
| `2` | `DOOM_SUPPORT_ERR_SPIRAM` | SPI RAM not detected |
| `3` | `DOOM_SUPPORT_ERR_UZE_OPEN` | Could not open `MEGADOOM.UZE` on SD card |
| `4` | `DOOM_SUPPORT_ERR_DEP_SEEK` | Seek to embedded map/support record failed |
| `5` | `DOOM_SUPPORT_ERR_DEP_READ` | Short read while loading support/map record from SD |
| `6` | `DOOM_SUPPORT_ERR_MAGIC` | Support or map header magic/version mismatch (`DWS1` / `DWM1`) |
| `7` | `DOOM_SUPPORT_ERR_SIZE` | Invalid map or support record size |
