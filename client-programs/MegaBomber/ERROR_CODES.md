# MegaBomber (MIDI & EX ADPCM) Error Codes

Gameplay ROMs keep a compact numeric error UI; the 4 MiB ADPCM edition's dedicated INTRO ROM also shows descriptive startup messages for cold hardware/SD checks. (Mirrors [ERROR_CODES.txt](ERROR_CODES.txt).)

## Hardware, Storage & Network Error Codes

| Code | Meaning |
|---:|---|
| `1` | SPI RAM initialization/detection failed |
| `2` | SPI RAM capacity is too small for this edition (ADPCM EX requires 4 MiB; MIDI requires 128 KiB) |
| `3` | Bootloader5/6 filesystem entry points are unavailable |
| `10` | Generic SD/FAT initialization failure |
| `11` | FAT/SD init returned code 1 (`CMD0` stage) |
| `12` | FAT/SD init returned code 2 (`CMD59` stage) |
| `13` | FAT/SD init returned code 3 (`ACMD41` stage) |
| `14` | FAT/SD init returned code 4 (`ACMD41` timeout) |
| `15` | FAT/SD init returned code 5 (`CMD58` stage) |
| `16` | FAT/SD init returned code 6 (sector read stage) |
| `17` | FAT/SD init returned code 7 (filesystem not recognized) |
| `20` | Common asset bundle load failed |
| `21` | Common asset cache sanity check failed |
| `30` | ADPCM SPI RAM capacity/range check failed |
| `31` | ADPCM bundle load failed |
| `32` | ADPCM cache sanity check failed |
| `40` | Child-ROM persistent-cache/handoff check failed; return to/reload `MAP0` |
| `50` | UzeNet resume/rejoin state failed |
