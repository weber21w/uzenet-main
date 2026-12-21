# Amiga-derived round clock

The supplied 1988 Amiga disk, running with the user's Kickstart 3.0 on an
emulated PAL A1200, initializes its counter to 450. Its two-digit rendering
shows 45. The native code subtracts one internal unit on an Intuition tick
while the fight is active. Four consecutive measured intervals were seven
PAL fields each. See `build/amiga-rom-audit/timer-watch.txt`, the reset watch,
the disassembly, and the preserved original-game save state.

The port now stores that counter as `chronometre * 10 + chronoPart`:

- Round start is 45 whole units and zero fractional units.
- One internal unit is consumed per seven 50 Hz simulation ticks.
- The first whole-unit decrement leaves nine fractional units.
- Zero whole units with a nonzero fraction does not cause an early timeout.
- All new-round paths clear the fraction; pause freezes simulation time.
- Whole-unit bonus conversion retains its existing path.

At steady cadence, 450 internal decrements take 3,150 simulation ticks,
nominally 63 seconds. This replaces the remake-derived 60-unit countdown
with a strict `temps > chrono + 50` deadline. The signed modular elapsed-time
check also crosses the 16-bit clock boundary safely for normal bounded ages.
The global simulation remains nominally 50 Hz; rendering and sound scheduling
are unchanged. This change does not rescale attack or animation deadlines.

The extra byte is canonical game state, included in all eight rollback slots
and the pause/network CRC. The AVR core is now 133 bytes; snapshots use 139
bytes including scene, blade levels and pause edges. Old builds have different
UzeNet compatibility fingerprints and cannot join these builds.

The private SPI initialization template ended in zero scores. Trimming its
zero tail and clearing that tail directly at load preserves every initialized
state byte while keeping the new fraction from pushing a whole pose into SPI
bank 1. Source/packed startup checks cover 256 fills and all 65,536 x-cell
combinations on round reset. Runtime storage is six bytes smaller; art, poses,
samples and music content remain unchanged.

## Limits of the Amiga timing reference

This is a nominal counter/cadence correction based on the supplied disk and
Kickstart 3.0 configuration. It is not an A500/Kickstart 1.3 certification.
The original OS can delay Intuition-event delivery: a longer observed tail
from 222 units to zero took 1,633 fields, rather than the ideal 1,554. Those
stalls are recorded under `build/amiga-round-clock/original-tail-*.txt`.
We do not reproduce incidental OS scheduling stalls in the port's deterministic
clock, nor claim that a complete original round was measured as exactly 63 s.
Likewise, the port's wall-clock round length can stretch under rendering stalls;
3,150 logical steps are guaranteed by the tests, not a hardware real-time bound.
Movement, individual attacks and AI still need independent original-ROM audit.

## Verification and builds

`tests/check_amiga_round_clock.py` checks 22,057 states against an independent
450-unit countdown, including seven clock-wrap epochs, the final fractional
unit and repeated calls with paused simulation time. `check_round_clock_native.py`
runs a complete idle local round through the actual AVR scheduler in both
editions, watching the timeout flag and checking the exact simulation time.

The 2,642,784-pass general logic regression still passes, with an explicit
ROM-derived override for the six former 60-unit reset statements; the frozen
remake reference is preserved. Round reset, packed startup, gameplay/corpse
fixtures, resident asset loading, native audio, snapshot/CRC, UART deadlines,
SPI cadence and mixer checks pass. A two-console UzeNet run passes five settled
checksums plus forced flow pause/resume, synchronized game pause/Back and Quit.
Hardware has not been tested.

Both deployment files remain self-contained padded PackRom dependency UZEs:

| File under default/ | Flash free | Size | SHA-256 |
| --- | ---: | ---: | --- |
| BARBARIN.UZE | 110 | 325665 | 351b365f0d80d857b620b56d60ee944b499e705eda928625a121eb58dff96af4 |
| BARBCENS.UZE | 2704 | 325665 | cc9c06199a4ba67dbf4f8520f9ba0a29983ea2d8417da40c9174db35f6abc38e |

Static SRAM stays 3,666 bytes because alignment absorbs the added state byte.
SPI free space is 86 bytes. Deploy only the chosen UZE, retaining its filename;
no separate data file is required. Evidence and rollback are under
`build/amiga-round-clock/`. No upload or publication occurred.
