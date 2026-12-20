# Iteration 17: finite cushions, table exits, miscues, and scoop fouls

## Finite cushion height

Iteration 16 treated the table boundary as an infinitely tall wall. Iteration
17 gives the cushion a finite clearance height. `z_q8` is the height of the
bottom of the ball above the cloth, so a ball above the cushion nose can pass
across the felt boundary instead of being clamped back into the table.

The ball remains visible for a short flight over the 8-pixel rail. Once its
center passes beyond the outside of that rail, it becomes an off-table event
and is removed from physics.

Low airborne balls still contact the cushion. A sufficiently hard cushion hit
can add upward velocity, producing a small rail hop. Side English and the
existing tangential cushion-friction model remain active during the rebound.

## Off-table rules

The game consumes a transient off-table state on the next game tick:

- Cue ball off table: scratch.
- Object ball off table: foul and opponent receives ball in hand.
- 8-ball off table: immediate loss.

For the current simplified 8-ball rules, ordinary object balls driven off the
table remain removed. They are not spotted back onto the foot spot yet.

The transient event is encoded as a special nonzero `pocketed` value instead
of adding another byte to every `Ball`. After the game consumes the event, the
value becomes the normal removed/pocketed state.

## Cue-strike envelope

The cue-tip selector still allows a wide circular range, but the outer edge is
now physically risky:

- Extreme off-centre contact at useful power causes a deterministic miscue.
- A miscue loses linear energy and spin.
- Cue-ball squirt is opposite the side-English tip offset.
- Miscue squirt is stronger and visually easier to recognize.

The HUD displays `MISCUE` before a risky shot and while that shot is moving.
The behavior is deterministic rather than random, so the usable tip boundary
can be learned.

## Illegal scoop shots

An elevated cue combined with a sufficiently low cue-tip strike is classified
as an illegal scoop. The shot still receives an inefficient upward launch so
the physical result is visible, but the turn is recorded as a foul and gives
the opponent ball in hand.

The HUD displays `SCOOP` before the shot and `FOUL SCOOP` while it resolves.
A legal elevated center or upper strike continues to use the normal jump-shot
path.

## Other correction

A duplicated nested `if` in the visual-orientation seeding path prevented
non-striped balls from receiving their intended deterministic starting normal.
The condition is corrected, so solids, the cue ball, and the 8-ball now begin
with varied spot orientations as intended.

## Validation

`tools/run_host_tests.sh` performs:

- Low airborne cushion rebound test.
- High airborne rail-clearance and off-table test.
- Hard cushion impact lift test.
- Legal jump classification test.
- Illegal scoop classification test.
- High-power edge-contact miscue test.
- Low-power edge-contact non-miscue test.
- Strict syntax checking of every game C source.

Directional Clang-AVR application-object comparison against iteration 16:

- Text increased by approximately 348 bytes.
- Static application data/BSS remained unchanged at 1,130 bytes.

The official AVR-GCC link, map file, and Uzebox hardware test remain
authoritative.

## Remaining simplifications

- Off-table object balls are removed instead of spotted.
- Cushion height is uniform and does not vary around pocket openings.
- A ball cannot land and roll along the wooden rail.
- Miscues are deterministic and do not model chalk condition.
- Double-hit/push-shot cue fouls are not modeled.
- Cue-stick animation and visible cue elevation are not rendered yet.
