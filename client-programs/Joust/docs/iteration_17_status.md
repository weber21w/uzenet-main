# Iteration 17 status

Focus: remaining NMI/input/audio timing exactness.

Added/changed:

- Added a portable `NmiProcessNormalGame()` path that follows the original normal-game NMI ordering:
  - service active SFX voices
  - sample/debounce P0 fire
  - sample/debounce P1 fire
  - increment `TimerLo`/`TimerHi`
- Replaced direct raw-fire writes with the original `P0LastFire/P0CurrentFire` and `P1LastFire/P1CurrentFire` latch behavior:
  - press edge is visible immediately
  - release edge is delayed until the next matching sample
  - raw fire is masked to bit 7 like `INPT4/INPT5 & $80`
- Corrected frame timer handling so `IncrementingRandSeed` is no longer advanced every frame; it now advances through the translated event scheduler and RNG paths, matching the original source locations.
- Replaced the previous single-last-SFX stub with two RAM-backed SFX channels:
  - `SFXChannel0Index/SFXChannel1Index`
  - just-scheduled high-bit marker
  - free-channel scan from channel 1 down to channel 0
  - interrupt group priority replacement behavior
  - per-channel timer/cursor bytes at `$2100-$2107`
  - finite channel lifetimes based on original AUDF end-marker step counts
- Added hardware register shadows for `INPT4/INPT5`, `AUDC0/1`, `AUDF0/1`, and `AUDV0/1`.
- `MuteAudio()` now clears both audio volumes, both SFX channels, and the `$2100-$2107` SFX work bytes.

Still stubbed:

- The SFX service still emits representative register values rather than fully interpreting every original AUDF/AUDV/AUDC command byte. Channel timing, scheduling, priority, and RAM side effects are now represented; exact wave/noise output remains for a later real audio backend.
