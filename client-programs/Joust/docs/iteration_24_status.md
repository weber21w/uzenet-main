# Iteration 24 status

Focus: player-vs-player team/gladiator scoring edge cases and troll grab/death regression coverage.

## Gameplay fix

- `HandlePlayerAndBirdCollision()` now uses the original loop-Y object as the coordinate source for the gladiator score popup in player-vs-player jousts.
- This preserves the original asymmetry: scoring goes to the joust winner, but the gladiator popup coordinates come from the Y object in the collision loop.

## New deterministic tests

Added regression coverage for:

- player-vs-player team flag clearing
- standard player-vs-player score award without popup
- gladiator score award and popup slot/zone/x/value RAM bytes
- troll target search choosing the highest valid bird index
- troll safe-band invalidation into retreat
- troll grab pull velocity, including low-byte wrap carry into high byte
- held-player lava-death frame timing
- held-enemy kill path
- egg removal at troll grab height

## Build/test

```sh
make clean && make test
make && ./joust7800_port
```

Current expected standalone output:

```text
P0 state=04 x=46 y=A0 score=000000 lives=04
```
