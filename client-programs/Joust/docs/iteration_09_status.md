# Iteration 09 Status

Focus: player death, explosion sequencing, and game-over delay behavior.

## Added / changed

- Implemented the player explosion frame scheduler path hidden behind ES routine indexes `$16`-`$1B`.
- Preserved the original RAM alias behavior where `SpawnPlatformDissolved1 + scheduler_slot` aliases `P0DeathState` / `P1DeathState` for scheduler slots 5 and 6.
- Added the `$16`-`$19` explosion-frame increments, `$1A` delay-only entry, and `$1B` cleanup/clear behavior.
- Added a platform-level `MuteAudio()` stub.
- Added game-ending delay handling in `Frame()`:
  - if `GameEndDelayTimer` is negative, reload `$40`
  - decrement once per frame
  - continue normal object/scheduler processing while nonzero
  - mute audio and stop gameplay tick when the high-score/attract transition would start

## Still incomplete

- High Score Cartridge score-entry / attract-mode return is stubbed at the transition point.
- Full MARIA display list rendering is still intentionally stubbed.
- Message timer/HUD string buffer management is still incomplete.
- Console switch handling is still partial.

## Build check

```sh
make clean && make
./joust7800_port
```
