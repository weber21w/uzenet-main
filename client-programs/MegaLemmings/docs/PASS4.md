# Pass 4 notes

Pass 4 adds the remaining six classic behaviors on top of Pass 3's Digger and
Basher.

## New mechanics

- Climber persistent ability and wall-climb state.
- Floater persistent ability with delayed opening and safe terminal descent.
- Bomber countdown flag plus synchronized 8x8 terrain explosion.
- Blocker state that reverses nearby walkers without modifying terrain.
- Builder state using new `World_AddMask()` synchronized visual/collision writes.
- Miner diagonal terrain deletion using `World_EraseMask()`.

## RAM impact

`LemState` gains three bytes (`flags`, `timer`, `work`). On AVR this is 72 bytes
for 24 creature slots. World dimensions and SPI-RAM allocation are unchanged.

## Toolbar

Eight boxes are arranged as a 4x2 upper-right block, leaving the upper-left edge
available for joypad/mouse edge scrolling.

## Validation

`host/run_tests.sh` exercises all eight skills, synchronized terrain addition and
deletion, permanent abilities, countdown timing, crowd traversal, cursor input,
and camera rules.
