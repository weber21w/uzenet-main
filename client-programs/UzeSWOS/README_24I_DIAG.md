# UzeSWOS Pass 24I — post-tactic EEPROM bisect

Pass 24H's EEPROM dump ended at `0x34`. That proves both `TeamDb_Tactic()` calls returned, and narrows the failure to the next statistics/player-flags initialization block in `SWOS_Init()`.

Build the same Stage-1 control:

```sh
make clean && make UZESWOS_ASSET_STAGE=1
```

Let it fail, then save/send the 2048-byte EEPROM image.

## New LAST markers (`EEPROM[0x07ff]`)

- `50` before clearing `possessionTicks[]`
- `51` after possession, before `cornersWon[]`
- `52` after corners, before `goalAttempts[]`
- `53` after attempts, before `onTarget[]`
- `54` after on-target, before `showStats`
- `55` after `showStats`, before the player-flags loop
- `A0..B5` immediately before clearing `players[0..21].flags`
- `C0..D5` immediately after clearing `players[0..21].flags`
- `56` after all 22 flag stores

The original later markers remain unchanged.

## RAM-layout snapshot

One time at boot, Pass 24I also writes diagnostic metadata to EEPROM `0x07e0..0x07f0`: magic/version, `sizeof(SwosPlayer)`, `sizeof(SwosMatch)`, the runtime addresses of `swosMatch`, player 0, player 21, end-of-match object, the entry stack pointer, and `__bss_end`. This lets the EEPROM dump expose a static-RAM/stack collision without relying on corrupted video.
