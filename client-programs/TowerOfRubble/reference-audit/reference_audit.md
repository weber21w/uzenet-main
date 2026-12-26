# Tower of Rubble reference mechanics audit

## Atari 2600 movement scripts

- Logical table length: `165` bytes.
- Exact ROM matches: `0x0C00`.
- Expected unique location: `0x0C00`.
- Result: `PASS`.

The decoded movement-command semantics match the Uzebox interpreter:
bit 0 changes script cadence; bits 1-5 move the player; bit 6 is a 2600 audio trigger; bit 7 flips facing.

| Script | Start | End | Entries | Frames | Relative X | Relative Y | Flips | Audio triggers |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| WALK_A | 0x00 | 0x0A | 8 | 16 | 8 | 0 | 0 | 1 |
| CLIMB_U | 0x1B | 0x2D | 13 | 33 | 8 | -8 | 0 | 0 |
| CLIMB_D | 0x2E | 0x3E | 12 | 33 | -8 | 8 | 0 | 0 |
| WALK_B | 0x3F | 0x48 | 8 | 16 | 8 | 0 | 0 | 0 |
| DROP_D | 0x4F | 0x54 | 4 | 8 | 0 | 8 | 0 | 0 |
| JUMP | 0x55 | 0x66 | 11 | 22 | 8 | 0 | 1 | 0 |
| HOP | 0x70 | 0x7E | 10 | 21 | 8 | 0 | 0 | 1 |
| FLIP | 0x7F | 0x85 | 5 | 10 | 0 | 0 | 1 | 0 |
| DEATH | 0x9B | 0xA4 | 8 | 16 | 0 | 0 | 1 | 0 |

## Commodore 64 disk inventory

| File | Type byte | Start | Bytes |
|---|---:|---:|---:|
| TOWER OF RUBBLE | 0x82 | 17/0 | 20364 |
| DATA | 0x82 | 19/1 | 20 |
