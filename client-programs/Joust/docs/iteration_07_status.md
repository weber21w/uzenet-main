# Iteration 07 Status - Troll / Lava Edge Cases

This iteration removes the TrollAiLogic placeholder and ports the troll/lava-facing gameplay slice.

## Added

- `src/troll.c`
- Executed troll state machine:
	- level/difficulty gate
	- hidden target search
	- jump state `$FF`
	- retreat state `$02`
	- nominal holding branch `$01`, preserved even though normal code paths do not appear to assign it
- Troll target validation:
	- target object must be normal/alive
	- target Y must be at or below `TrollMinimumTargetYCoord`
	- target X must be outside the center safe band `$33..$A3`
- Troll jump / grab behavior:
	- target index capture
	- troll X/Y tracking
	- `SFX_TrollJumping` scheduling
	- `ObjectGrabYOffsetLUT`
	- distance-based `TrollGfxOffset` selection
	- target X lock and pulling velocity application
- Lava/troll kill edge-path cleanup:
	- `State_TrollHasBird` pull-down path retained in physics
	- egg lava/troll removal path retained
	- next-level check when last egg/enemy is removed
- Lava/bridge event-scheduler gameplay side effects:
	- wave 1/2/3 lava rise counters
	- lava level byte updates
	- bridge burning width setup/advance
	- bridge flame animation timer loop
	- bridge reform timer loop
	- initial new-game lava event slot setup

## Still stubbed or intentionally incomplete

- Troll sprite rendering is still a video stub/render-list concern.
- Flame sprite graphics bytes are partially maintained, but the actual MARIA display-list update is still a video-port task.
- Lava sparkle display-only event routines are still timed no-ops.
- Exact validation against the assembled ROM remains future work.

## Build check

```sh
make clean && make
./joust7800_port
```
