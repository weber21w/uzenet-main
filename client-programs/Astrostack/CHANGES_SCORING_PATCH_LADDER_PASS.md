# Astrostack scoring patch ladder pass

## Scoring cues are now sequential

The scoring/chain sound block is now one arithmetic patch range:

- patch 32: score/chain 1
- patch 33: score/chain 2
- patch 34: score/chain 3
- patch 35: score/chain 4
- patch 36: score/chain 5
- patch 37: score/chain 6
- patch 38: score/chain 7
- patch 39: score/chain 8
- patch 40: score/chain 9
- patch 41: score/chain 10 or higher

`AS_SfxChain()` clamps the gameplay chain count to this ten-patch range and
selects it with simple arithmetic. The existing priority, volume, ducking, and
busy-guard policy remains in place.

All non-scoring custom effects were moved after the scoring range, to patches
42-52. The audio diagnostic screen automatically includes the expanded range.

The audio validator now requires exactly ten contiguous score patches and
checks that all ten use the same dedicated channel-5 scoring wavetable.
