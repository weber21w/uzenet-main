# Iteration 18 status

Focus: gameplay ordering, especially player/demo/autopilot behavior.

## Added / changed

- Added an explicit `PlayerHitLogic()` routine in `game.c` so the player branch follows the original routine split more closely.
- Player processing now runs in the original order:
  1. player hit/life gate
  2. inactive/dead-player autopilot fallback
  3. egg pickup check for active players
  4. demo-mode autopilot instead of human input
  5. human input only for non-demo active players
  6. pterry collision after the player input/autopilot routine returns
- Demo games now route active player birds through `AutoPilotBirdLogic()` instead of still using raw input.
- Non-alive player birds now still get their autopilot branch before falling through to common platform/physics handling, matching the original `PlayerHitLogic -> AutoPilotBirdLogic` jump.
- Moved pterry collision after the player branch, matching `RunAllBirdsProcessing` more closely.

## Why this matters

This affects demo gameplay, hit/dead-player drift, and same-frame ordering when a player overlaps eggs, pterrys, platforms, and other birds. It is a small patch, but it removes a real control-flow divergence from the original source.

## Still incomplete

- Full 7800 audio bytecode interpretation is still stubbed/representative.
- Actual MARIA rendering remains a backend concern; the RAM-side display-list structures are still the portable target.
- More CPU-flag-sensitive gameplay paths remain worth auditing.
