# Iteration 106 status

## Focus

Continue the Mode 13 visual-correctness pass by removing a false spawn sprite at the screen origin and completing the score-popup sprite path.

## Changes

- Fixed the neutral view renderer so `State_Born2` birds are not emitted as normal bird/rider sprites before a spawn platform has been selected and X/Y coordinates have been assigned.
  - This removes the red/orange bird-and-rider block that appeared at the upper-left corner of the iteration 105 preview.
  - `State_Born1` and `State_Born2` remain represented by the spawn-platform presentation path rather than ordinary actor sprites.
- Added `JoustView_GetScorePopupVariant()` to preserve the six full-byte score-popup character-pointer values:
  - `$B3` -> 250
  - `$B7` -> 500
  - `$BB` -> 750
  - `$BF` -> 1000
  - `$C3` -> 500 rider bonus
  - `$C7` -> 3000 gladiator bonus
- Removed the old low-nibble-only mapping, which collapsed the six original values into four ambiguous tile IDs.
- Added six generated 16x8 Mode 13 score-popup frames in the HUD sprite bank, using compact 3x5 digits with a two-tone foreground/shadow treatment.
- Reduced the score-popup asset manifest range from 16 placeholder variants to the six semantic variants actually used by the gameplay core.
- Added a deterministic 1000-point popup to the desktop preview so the two-cell HUD sprite path is visibly exercised.
- Expanded C and Python validation for:
  - suppressing unpositioned `State_Born2` actors,
  - all six full-byte popup mappings,
  - score-popup manifest stride/count,
  - visible popup pixels,
  - at least five distinct popup images (the two 500 variants intentionally share artwork).

No gameplay, score calculation, AI, collision, or physics behavior was changed.

## Validation

- `python3 -m py_compile tools/*.py`
- `make test`
- `make mode13-assets-check`
- `make preview`
- `make uzebox-port-check`
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1`
- `make -n -C default`

## Remaining visual work

- Replace the fallback mounted rider silhouettes with exact decoded source artwork or a closer hand-authored reconstruction.
- Improve the bird/rider composite alignment and animation readability.
- Improve platform, bridge, and lava patterns against reference captures.
- Integrate the generated Mode 13 banks into a native AVR Mode 13 presenter after translated RAM compaction.
