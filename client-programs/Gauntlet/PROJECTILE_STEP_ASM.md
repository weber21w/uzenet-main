# Lobber integration and dragon-tail assembly

The October 27 pass moves `LobberAdvance` and `DragonTail` from monsters.c
to actor-probes.S. The default BL5 build falls from **61,136 to 61,074
bytes**, recovering **62 bytes** and leaving **366 free**. Static SRAM
remains **3,881 bytes**, with **215 bytes reserved for the stack**.

## Changes

`LobberAdvance` formerly expanded into FireballsTick. Assembly keeps the
velocity pointer, byte offsets, loop count and carry-minus-sign delta in
caller-saved registers. The kernel SPI byte helpers preserve these
registers. Both axes retain the same fraction read/write, position
read/write order; the lifetime decrement still follows both axes. Byte
offsets still wrap before adding the SPI base. The original 64-byte
velocity table remains in flash and is explicitly retained/exported for
assembly. No velocities, shot limits or collision rules change.

`DragonTail` tests the draw-queue difference before saving any registers.
Active updates save three registers instead of seven, retain the same
coordinate reads and animation/timer writes, then draw and queue the two
tail halves in their previous order. Its linked body is 144 bytes versus
166 for C. The lobber body links to 106 bytes; the former inlined loop
also disappears from FireballsTick. Total linked savings include changes
to caller allocation and call relaxation.

A FireballPut assembly prototype was rejected: its body and effects on C
caller allocation made the combined firmware 64 bytes larger than keeping
that wrapper in C. FireballPut remains unchanged.

These conversions apply to default and TAS builds. Raster code, SPI
transfer timing, persistent state, networking and NES gameplay rules are
unchanged.

## Targeted verification

`tools/check_projectile_step.py` runs **49,152 AVR simulator cases** against
retained C rules. Lobber cases cover four shot slots, all 32 directions
and every fraction-byte value, including signed velocity/carry and byte
position/lifetime wrap. Tail cases cover all 256 slot-byte values, all 16
queue differences, animation phases, coordinate wrap and work-counter
overflow. The tests compare ordered helper arguments and resulting data;
mock adapters retain the helpers' private register contracts.

The short level 9 two-player walking/shooting comparisons give:

| Test | Missed frames before / after | Average elapsed cycles before / after | Maximum before / after |
| --- | ---: | ---: | ---: |
| Cardinal, 120 updates | 6 / 6 | 110,881.48 / 110,801.23 | 495,140 / 495,071 |
| Diagonal, 60 updates | 4 / 3 | 113,464.35 / 107,512.73 | 485,593 / 485,522 |

All **52 serialized gameplay fields and actor/NES/projectile hashes match
at every update**; five complete 128 KiB SPI snapshots also match. Elapsed
timings include video/audio interrupts and frame-boundary effects. Avoiding
one overrun accounts for much of the diagonal average improvement; these
figures are not isolated instruction savings. Long frames remain.

The firmware CRC and all **114 bundled assets** verify. No full TAS replay
or hardware timing certification was performed this pass. Every emulator
run reused default/cuzebox.exe; no executable copies were made. The build
is local and uzenet.us is unchanged.

Reports, tests and the previous source/firmware are under
`build/projectile-step/`. Gameplay traces are under
`build/monster-animation/projectile-step-after/` and
`build/monster-animation/projectile-step-diagonal-after/`.

UZE SHA-256:
`62ac224d0f94dced1aa3a1f168118bdddc61d6a691661abda1dbc183574f9b15`.
