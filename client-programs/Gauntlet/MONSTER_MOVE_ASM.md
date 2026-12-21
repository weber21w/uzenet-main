# Monster movement and local kernel video services

The default build now uses `monster-move.S` for the common actor movement path.
The original C implementation remains selected for TAS, C-reference and stress
builds. Ghost pursuit, blocked movement, grunt/demon contact, sorcerer visibility,
Death's drain counter, movable blocks and special-actor dispatch keep the same
rules and helper order. No actor limits, scheduler admission rules or gameplay
timers were reduced.

The assembly keeps the actor pointer, slot, kind and direction in registers.
Special actors dispatch before allocating a save frame. Common coordinate and
argument operations are inlined; table lookup and visibility helpers that did
not save bytes were also inlined. The foreground linker layout puts the routine
beside its helpers so eligible calls remain short. An initial smaller draft
was rejected because helper-call overhead made moving actors slower.

Final movement-only measurements compare the preceding firmware with the new
routine using real AVR helpers and SPI RAM. All 24 cases produce identical
actor records, player health and full 128-KiB SPI hashes. Savings range from
19 to 62 cycles per call: moving ghosts save 39, moving grunts 38, moving
sorcerers 29, and strong-grunt contact 62. These are local call measurements,
not a new whole-frame or multiplayer timing benchmark. The measured untouched
stack guard increases from 144 to 145 bytes in this fixture.

The accompanying [local kernel module](kernel/README.md) replaces only the
used C video services. Startup/controllers, scanline timing, and mixer/SPI
assembly remain shared and unchanged.

| Resource | Before | After |
| --- | ---: | ---: |
| Normal application flash | 61,438 | 61,326 |
| Free application flash | 2 | 114 |
| Static SRAM | 3,895 | 3,895 |
| Stack reserve | 201 | 201 |

Movement and linker changes save 62 bytes; local video services save another
50. The single-file UZE retains the same embedded assets. Nothing was published.

Validation for this pass:

- 32,768 ordered C/assembly movement comparisons with diagnostics off, plus
  another 32,768 with counters enabled, cover wrap, obstruction, damage and
  saturation, invisible phases, animation flags, special dispatch and records.
- 24 real-helper before/after cases verify full SPI state and return ABI.
- 37,384 AVR kernel cases verify fade entry/endpoints, intervals and wait counts.
- Three level-11 pause/resume cycles verify full black before tile swaps,
  unchanged stats while fading, restored HUD pixels and BACK/QUIT controls.
- All 16,176 retained protected raster/mixer/SPI bytes match, allowing relocation
  operands. The discarded eight-byte `GetVsyncFlag` is a foreground accessor.
- The isolated TAS/reference build succeeds at 65,188 bytes, with 348 bytes
  free in its 64-KiB profile. No full TAS replay was run.

Artifacts and logs: `build/move-asm/`. The reported level-10 elf/ghost issue is
still open pending a reproducible location; this optimization does not claim
to fix it.
