# Slime state machine in assembly

Both builds now use `slime.S` for the kind-25 update. `slime.inc` remains the
readable C reference, selectable with `GAUNTLET_C_REFERENCE`. The change
preserves the existing NES rules: four hero drain lengths, proximity threshold,
finite contact drain, invulnerability, idle selection from controller/clock
state, movement stages, horizontal wrap and ordered world-list updates.

The assembly uses the same four saved registers as the previous normal C
implementation, with no local frame or additional SRAM. The normal build keeps
its motion-only actor write; the TAS build retains its full actor-write alias.
Optional diagnostic counters and sound-call ordering are preserved.

Normal flash decreases **46 bytes**, from 61,422 to **61,376 / 61,440**,
leaving **64 bytes**. TAS flash decreases **44 bytes**, from 65,374 to
**65,330 / 65,536**, leaving **206 bytes**. Static SRAM remains 3,915 normal
and 3,901 TAS; the respective stack capacities remain 181 and 195 bytes.

## Validation

`tools/check_slime_asm.py` compares 16,384 cases per mode against the retained
C function in the AVR simulator. It covers all 256 state bytes, all four heroes,
distance boundaries, obstruction masks, controller mixing, zero/low health,
both protection flags, counter wrap and byte-coordinate wrapping. It compares
the full ordered helper arguments and the actor state visible to those calls,
as well as the final actor, health and counters. Pursuit and collision helpers
are stubbed in this component test.

`tools/check_slime_native.py --baseline build/slime-asm/before/default` uses
real engine helpers in CUzeBox and the original 6502 routine as an oracle.
It also measures before/after call cycles with interrupts disabled. Every run
reuses `default/cuzebox.exe`; no executable copies are created. Reports and
cycle samples are under `build/slime-asm`.

All 240 original-ROM cases pass for the preceding normal build, the new normal
build and the new TAS build. Normal saved 464 cycles across these 240 samples:
individual paths range from 21 cycles faster to 4 cycles slower. This is mainly
a flash reduction, not a substantial frame-time improvement. The minimum
measured stack guard is unchanged at 108 bytes for normal; TAS measures 122
bytes in this call fixture. These are fixture measurements, not whole-game
worst-case stack guarantees.

The normal raster/mixer guard check passes over 16,222 protected bytes.
This pass does not rerun the full TAS or the two-player frame benchmark, and
these local cycle savings do not establish that frame misses are eliminated.
