# MegaDoom (DoomNew) Error Codes

MegaDoom reports two categories of errors: UzeNet online errors (displayed with
ESP-provided `UM_STATUS_TEXT` v2 friendly text + 8x8 1-bpp `UM_STATUS_ICON` on
chainloaded `MEGADOOM.UZE` builds, or `NET ERR <n>-<sub>` / `ERR <n>` fallback),
and SD/SPI RAM map-loading errors shown as a boxed `X` with `<n>` vertical tally
marks (`DoomUzenet.c`, `DoomWireframe.c`).

## Network Error Codes (`NET ERR <n>-<sub>` / `ERR <n>`)

| Code | Meaning |
|---:|---|
| `1` | Binary PA7 session entry (after up to 5 cold-boot `UM_LOW_ACK` retries) or `UN_SET_BAUD` live baud switch failed (`sub` = last `UnMinimal` phase or `UN_ERROR` detail) |
| `2` | ESP8266 PA7 serial fault (`UM_FAULT`) during active session |
| `3` | `UM_NAME_FORMAT` failed or failed to queue `UM_START` request |
| `4` | Room/endpoint error (`UM_ERROR` without detail code, or `UM_REPAIR`) |
| `5` | Network progress timeout (>2 minutes / 7200 frames without progress; `sub` = network phase) |
| `6` | Invalid `UM_START` match reply (seat mask or player count invalid) |
| `7` | Join-state snapshot transfer failed (invalid chunk size, status, or total size >1536 B) |
| `8` | Invalid player name reply (`UM_DISPLAY_NAME`) |
| `9` | Invalid live match reply length or missing `UM_OK` |

> If the ESP8266 Room endpoint returns `UM_ERROR` with a non-zero detail byte (`1`–`11`), that endpoint error code (`UE_BAD_REQUEST=1` .. `UE_SESSION_TIMEOUT=11`) is recorded as the error code, and MegaDoom fetches wrapped user-facing status text via `UM_STATUS_TEXT` v2 plus its 1-bpp 8x8 icon via `UM_STATUS_ICON` before closing the session.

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
