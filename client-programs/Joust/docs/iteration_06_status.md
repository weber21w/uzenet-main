# Iteration 06 status

This pass translates the pterodactyl gameplay sequence. Pterry is no longer just a physics placeholder.

## Added / changed

- Added `src/pterry.c`.
- Replaced the simplified `RunPterryCountdown` and `RunPterryProcessing` implementations from `game.c`.
- Added exact-style pterry countdown handling:
  - Beginner difficulty exits without spawning.
  - Three active pterrys is the cap.
  - The 16-bit countdown uses the original underflow/spawn convention.
  - Spawning is delayed while enemy birds are in `Born1`, `Invincible`, or `Born2`.
- Added pterry spawn initialization:
  - Y spawn LUT: `$94,$52,$52,$15`.
  - X spawn LUT: `$15,$BA`.
  - Direction LUT: right/left.
  - X velocity LUT: `$05,$FB`.
  - Initial state/timer/frame fields match the source path.
  - Spawn location rejects positions too close to live players and re-rolls.
- Added normal, charging, leaving, and defeated visual state behavior:
  - normal state decrements the charge timer and runs AI/animation
  - charge state runs for `$5A` frames, then returns to normal speed
  - leaving state uses charge-speed X velocity with altitude Y adjustment
  - defeated visual consumes X/Y subpixel countdowns, then clears state and decrements active count
- Added pterry AI/animation support:
  - two-frame AI timer path
  - nearest valid target selection using original proximity metric
  - vertical tracking against target Y + 2/+3
  - altitude fallback via the shared AI timer tables for type 4, which double as pterry Y velocity constants
  - frame adjustment sequence using `$FF,+1,+1,$FF`
- Preserved existing player-vs-pterry collision/scoring behavior and connected it to the new defeated visual cleanup.

## Still incomplete

- Troll AI state machine remains a stub.
- Most visual-only event scheduler routines still need exact translation.
- Spawn invulnerability/platform animation is still simplified.
- Exact ROM `$B0xx` random table extraction remains pending.
- Video/sound/input remain portable stubs.

## Build check

`make clean && make` passes with `-Wall -Wextra -Werror`.

`./joust7800_port` runs the smoke-test harness.
