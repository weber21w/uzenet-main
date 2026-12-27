# Astrostack audio chain-ladder pass

## Purpose

The previous chain-intensity work changed priority, volume, ducking, and busy
time, but every real chain still used the same patch stream.  This pass makes
chain progression audible through pitch contour as well as loudness.

## Changes

- Retained patch 40 as the ordinary first-clear score cue.
- Retained patch 33 as the chain-2 cue.
- Added patch 45 for chain 3 with a higher ascending contour.
- Added patch 46 for chain 4+ with a brighter, longer ascent.
- Updated `AS_SfxChain()` routing:
  - chain 1 -> score patch 40
  - chain 2 -> patch 33
  - chain 3 -> patch 45
  - chain 4+ -> patch 46
- Preserved the existing priority, volume, music-duck, cooldown, and busy-guard
  policy.
- All new streams are type-2 channel-5 patches and terminate with
  `PC_NOTE_CUT` before `PATCH_END`.

## Design note

The new patches reuse wavetable 4 and the existing fifth-channel voice.  They
do not add a second simultaneous SFX channel or alter gameplay state.
