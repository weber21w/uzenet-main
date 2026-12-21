# Generator spawning in assembly

The October 27 generator pass moves Generate and its normal spawning path
into actor-probes.S. Flash falls from **61,074 to 61,028 bytes**, saving
**46 bytes** and leaving **412 free**. Static SRAM stays at **3,881 bytes**,
with **215 bytes reserved for the stack**.

The linked Generate body falls from 426 to 376 bytes; caller/layout changes
bring the complete firmware saving to 46 bytes. The function now saves ten
register bytes instead of fifteen, retaining its eight-byte local Monster
record. This saves five bytes in that local frame, not a measured whole-game
stack bound.

## Implementation

The assembly shifts the captured frame mask to visit direction bits 7
through 0, replacing repeated GameBit calls for that fixed eight-direction
scan. Coordinates still use two-tile offsets, byte conversion before
vertical wrapping, and the original horizontal mask.

Terrain and linked-column occupancy probes retain their order. Dynamic
cache reads retain the documented r19/r21 contract. Generation still
retains the last free record, constructs a separate Monster with the
generator's original family and health, and performs Put, ObjectInsert,
QueueDraw, Occupy and LevelMonster in the original order. Counter updates,
the peak comparison and generator cooldown selection follow the same rules.
Failed generation still leaves a zero cooldown.

The synthetic stress build keeps its standalone C Spawn/FreeSlot functions
for its separate stress-spawn call. Normal generation uses assembly in
both default and TAS builds. Direction tables are exported for assembly;
their contents are unchanged.

No gameplay rules, actor limits, new persistent state, networking behavior,
raster code or SPI transfer timing changed. The user's permission to consider
small default-build rule changes remains available for future optimization;
substantial trades still need discussion before implementation.

## Verification

`tools/check_generator_step.py` runs **38,912 AVR cases** against the retained
C Generate/Spawn rules, with **19,000 successful spawns**. It covers every
frame-mask byte, generator kinds 28 through 45, an additional full kind-byte
sweep, coordinate and signed-wrap patterns, strength bytes, queue and
counter wrap, linked occupancy probes, unavailable free lists and retention
of the terminal free record. The comparison includes ordered helper calls,
the constructed actor, generator state, cache head, queue and counters.
GeneratorFamily and GameBit use their production assembly; the dynamic
cache-read mock preserves its private register contract.

The short level 9 two-player cardinal walking/shooting benchmark matches
**all 52 serialized gameplay fields and actor/NES/projectile hashes through
120 updates**, plus **three complete 128 KiB SPI snapshots**. Missed frames
remain **6**. Average elapsed cycles change from **110,801.23 to 110,788.62**;
maximum cycles remain **495,071**. These include interrupt and frame-boundary
effects. This pass mainly recovers space; long frames remain.

Verification was limited to that short run and the targeted generator
checks; no diagonal rerun or full TAS replay was performed this pass. All
114 bundled assets and the firmware CRC verify. Emulator testing reused
default/cuzebox.exe; no executable copies were created. The build remains
local and uzenet.us is unchanged.

Reports, retained source and previous firmware are under
`build/generator-step/`. The gameplay trace is under
`build/monster-animation/generator-step-after/`.

UZE SHA-256:
`94e38482f91e4fd06fcc9864d00bddba83130a71df603087429cd03da40405e3`.
