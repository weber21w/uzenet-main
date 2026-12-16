# Iteration 45 — persistent sprites and faster break updates

## Problem

The renderer cleared all Mode 13 sprite descriptors at the start of `GameTick`.
Full-rack physics can take longer than one 60 Hz interval on AVR. If a VSync
occurred before `Pool_RenderEnd`, `VideoModeVsync()` processed the cleared list,
so most displayed frames contained no balls. Paused frames were fast and did
not expose this window, matching the emulator report.

## Renderer changes

- Preserve the last completed sprite list throughout game/physics calculation.
- Stage overlays outside the kernel `sprites[]` array.
- Commit the replacement compact list only at `Pool_RenderEnd`.
- Prioritize active, dropping, and airborne balls before stopped balls.
- Hold each rotating priority phase for two updates by default.
- Replace the 51-byte 24x17 occupancy bitset with a 16-entry cell list.

The net renderer-state increase for the 16-tile profile is approximately 16
bytes, primarily for private overlay staging.

## Physics changes

- Conservative integer broad phase before fixed-point sphere collision work.
- Pocket-region mask before building pocket jaw/capture geometry.
- One orientation integration per game update, even when trajectory collision
  handling uses two half-steps.

No collision, cushion, pocket, jump, English, or rule behavior was intentionally
removed.

## Validation

`tools/run_host_tests.sh` now verifies that:

- `Pool_RenderBegin` leaves the live list untouched;
- moving balls receive admission before stopped balls under a four-tile test
  budget;
- separated balls never enter the expensive fixed-point pair solver;
- interior balls do not build pocket geometry;
- near-pocket balls still run pocket geometry;
- all prior physics, rules, CPU, audio, packing, page-placement, and artwork
  tests continue to pass.
