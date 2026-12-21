# Gauntlet Error Codes

Gauntlet uses an SD-independent A–Z-only flash font (`GameError(code)` in `Gauntlet.c`) to display `ERR <PREFIX> <SUFFIX>` messages, and records fine-grained network causes in `link_error` (`network/online.inc`).

## On-Screen Error Messages (`GameError`)

| Code | On-Screen Text | Meaning |
|---:|---|---|
| `0` | `ERR LINK RETRY` | Default / unknown error |
| `1` | `ERR SD INIT` | SD card or Petit FatFs initialization failed |
| `2` | `ERR SPI RAM` | Required SPI RAM was not detected |
| `3` | `ERR LEVEL FILE` | Could not locate/open level data in `GAUNT128.UZE` |
| `4` | `ERR LEVEL READ` | SD read failure while loading level data |
| `5` | `ERR LEVEL DATA` | Level data CRC or format check failed |
| `6` | `ERR LEVEL INDEX` | Level index record invalid |
| `7` | `ERR MUSIC FILE` | Could not locate/open music data |
| `8` | `ERR MUSIC READ` | SD read failure while loading music data |
| `9` | `ERR LINK ASSETS` | Online asset compatibility/load failure |
| `10` | `ERR LINK RETRY` | UzeNet online session failed (see `link_error` below) |
| `11` | `ERR MENU FILE` | Could not locate/open menu asset data |
| `12` | `ERR MENU READ` | SD read failure while loading menu data |
| `13` | `ERR MENU DATA` | Menu data CRC/validation failed |
| `14` | `ERR HERO FILE` | Could not locate/open hero sprite data |
| `15` | `ERR HERO READ` | SD read failure while loading hero data |
| `16` | `ERR HERO DATA` | Hero data CRC/validation failed |
| `17` | `ERR HERO COLORS` | Hero palette/color table load failed |
| `18` | `ERR MAP FILE` | Could not locate/open map data |
| `19` | `ERR MAP READ` | SD read failure while loading map data |
| `20` | `ERR MAP DATA` | Map data CRC/validation failed |
| `21` | `ERR SPEECH FILE` | Could not locate/open speech data |
| `22` | `ERR SPEECH READ` | SD read failure while loading speech data |
| `23` | `ERR GUI FILE` | Could not locate/open GUI data |
| `24` | `ERR GUI READ` | SD read failure while loading GUI data |
| `25` | `ERR BOOTLOADER REQUIRED` | Bootloader5/6 filesystem entry points unavailable (BL5/BL6 builds) |

## Internal Network Sub-Codes (`link_error`, displayed as `ERR LINK RETRY`)

| `link_error` | Meaning |
|---:|---|
| `1` | ESP8266 PA7 bootstrap timeout (>5 s), `UN_SET_BAUD` failed, or serial `UM_FAULT` |
| `2` | Room / match / transfer reply timeout (>30 s without reply) |
| `3` | Protocol error (`UM_ERROR`/`UM_REPAIR`, bad reply length/status, or join-state codec/restore failure) |
