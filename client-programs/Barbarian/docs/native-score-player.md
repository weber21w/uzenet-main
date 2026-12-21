> Historical checkpoint, superseded by [resident-music-native.md](resident-music-native.md).
> Production now uses native resident music in both editions. The old 4,972-byte
> sampled archive was replaced by a 5,074-byte complete control-flow closure.
> Statements below about streaming, missing integration and old budgets describe
> the earlier checkpoint, not the current source or ROMs.

# Native resident-score sequencer prototype — 6 November 2026

Implementation is isolated in `build/native-score-20261106/`. Production source
and both deployable ROMs are unchanged. Music still streams in the game. This
continuation implements and tests a native sequencer and its score read backend;
it does not yet integrate a complete replacement music producer.

## What now works

The SID driver is completely mapped for the three used songs: 733 observed
instructions, 1,540 bytes, 23 direct subroutine entries and one indirect command
dispatch. The previous static traversal missed eight executed command handlers.
`trace.py` records instruction starts separately from executed operand bytes;
its full SIDDump captures remain byte-identical to the existing reference.

`generate.py` lowers that driver to native C with direct calls and branches,
without instruction fetch or a 6502 interpreter dispatch loop. It reproduces
all three complete reference JSON captures byte for byte, including original
SID-write cycle offsets and loop points. Its 34,110-byte AVR object is far too
large to ship; retain it as an independent timing/output oracle.

`compact.c` is the structured port; `residentize.py` produces `resident.c` with
157 bytes of explicit state plus one sequencer-observation byte. It uses no
6502 register file or stack and reads immutable data through the score API.
The initial speculative operand read was removed: note/rest commands must not
read a following operand that may lie outside the packed coverage. Voice-table
index `$9f38+v` is replaced by the equivalent `3*v`.

The strict host adapter permits reads ONLY from the existing 4,972-byte packed
archive (54 ranges), never from the original loaded SID image. Instruments
read 12 bytes in one block, filter templates 11, and words two. Every required
byte and every contiguous requested block is covered. `score_io.c` implements
the target mapping with 216 bytes of flash tables and the existing kernel's
`SpiRamReadInto`, using the proposed score base 122640 (bank 1, offset 57104).
It contains no SD path, cache, or shared graphics scratch. Its caller must own
the music producer's reentry guard and enter with the SPI bus released. The
address map is build-audited for this fixed score; malformed score validation
is not a new runtime feature.

## Verification and measured limits

Run `python3 build/native-score-20261106/validate.py` from the production root.
Results are in that directory's `results.json`.

| Song | Complete captured calls | SID writes | Loop frame |
| --- | ---: | ---: | ---: |
| Completion | 150323 | 925600 | 9 |
| Normal/menu | 150323 | 925600 | 9 |
| Sorcerer | 150926 | 929325 | 612 |

The structured port matches every SID register/value pair in the same order,
initialization writes, CIA period, call count and loop point. Both its strict
archive adapter and actual target address-mapping backend produce identical
host captures. Target SPI operations are mocked here: these are NOT linked
AVR execution, interrupt cadence, underrun or native rendering measurements.
AddressSanitizer and UndefinedBehaviorSanitizer also pass all three complete
SPI-backend captures with unchanged output. The separate IO test checks all 4,972 bytes and 4,918 adjacent words against
original SID bytes, with 9,890 SPI calls and bounds/ownership checks.

Unlike the large direct translation, the compact port does NOT yet preserve
SID-write offsets within a CIA period or report original CPU cycle counts.
Software ADSR and conversion to the existing 15-byte synth parameter format
are also unfinished. Do not claim byte-exact PCM or complete timing fidelity.

Observed maximum score traffic across each captured track is **73 SPI calls,
448 bus bytes per player call**, including the four command/address bytes for
each transaction. This is a host transaction count, not measured AVR latency or
a proof over indefinitely evolving PWM phase. All calls are SPI RAM reads.
An earlier single 32-byte cache increased worst traffic substantially through
thrashing. Even with the latest block-read source, a byte-cache simulation
would transfer up to 2,340 bytes for that design versus 448 for actual block
reads. Keep batching before considering a cache; average throughput alone is
not the acceptance criterion.

Unlinked AVR object sizes:

- Sequencer with production C flags: 2,182 text, 158 BSS.
- Same sequencer with plain `-Os`: 2,334 text, 158 BSS.
- Score read backend: 426 text, including its 216-byte mapping tables; no BSS.

These exclude ADSR, precise write timing, PCM producer integration and complete
link/prologue costs. Existing streaming code cannot all be removed: FIFO,
synthesis and reentry behavior still need replacements or preservation. There
is NO final flash/SRAM/stack fit claim. GCC's current stack-usage report lists
74 bytes for `sequence` and 13 for `ScoreStep`, excluding nested IO/kernel and
interrupt frames. Preserve this distinction from the 158-byte static state.

## Next implementation work

Finish SID-write timing and software ADSR, feed the existing PCM synth/FIFO,
and integrate the score IO with guarded foreground ownership. Then measure the
complete linked AVR footprint and stack, keeping the original edition within
its application limit. Use the isolated pose+timeline storage candidate in
`build/resident-score-20261106/work/Barbarian`; do not adopt the rejected narrow
framebuffers or compressed background renderers. Revalidate real SPI cadence,
interrupt service, worst camera/wound/death/effect cases and rollback, and prove
combat executes no `SidDiskRead`. Stage-transition `LoadBG` reads are separate.

Deployment must still be one padded `BARBARIN.UZE` containing the appended data
through packrom `dependency=`. The score archive is an intermediate input,
never a separate SD deployment requirement. While production streaming remains,
keep its 337-byte embedded padding and SID archive offset 324769.
