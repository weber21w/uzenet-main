# SID parser audit and duration read reuse — 23 November 2026

Extended-duration commandF4 now reads its second immutable duration operand
once instead of three times. It reuses that byte in the two page-crossing timing
checks and the duration lookup. Source-driver elapsed clocks remain unchanged.
The data lives in the resident SPI archive; this removes two SPI transactions,
not SD reads (stable gameplay already has no music SD reads).

Audit scope included the assembly oscillator/packing kernel, software envelopes,
pitch conversion, score parser/backend, shallow producer and PCM queues. No
claim of a globally optimal implementation is made. The existing lossless
waveform, exact envelopes/pitch rounding, distributed refill and SPI ownership
remain intact. No persistent SRAM, canonical/network fields or IRQ-masking path
was added. Existing compiler stack-pointer handling is unchanged.

The selected code reads the operand at its first actual use, after the preceding
page-crossing checks. This shortens its live range. It saves28 cycles in the
isolated F4 comparison even with read bodies excluded, and additionally avoids
two real read bodies and their bus waits. Notes, ordinary durations and rests are checked for no slowdown. Rare tempo
and subroutine-call controls cost1/2 additional cycles in these fixtures;
pattern jumps/returns save2. Instrument/filter controls match. An earlier placement saved the same flash but slowed other
commands by1–11 cycles; that form was rejected. F4 occurs31 times per song in
the complete-loop fixtures, so avoiding common-path regressions matters.
This is a targeted command improvement, not a whole-game FPS claim.

A wider16-bit envelope span deadline was also tested in disposable files. It
passes the independent envelope and full-song PCM checks and reduces advance
counts by roughly5%, but an event-heavy ScoreEmit path rises542→551 cycles and
uses another SRAM byte. It was rejected. The production conservative255-clock
span cap remains. Diagnostic envelope-wide.c/wide.elf and synthetic wide/late-trial/count-trial UZEs
underbuild are test artifacts, not deployable game packages.

Evidence under `build/sid-duration-read/` includes:

- 2826 linked duration/parser cases per edition across voices, normal/page-crossing
  patterns, duration operands and ordinary note/duration controls; complete
  score state, emulated driver clocks, read traces, ABI/stack and interrupt
  state match the baseline. Two duplicate operand reads are removed perF4.
- All three complete songs match the frozen PCM catalog byte-for-byte, both
  starved and staged, with song changes, recursive refill and scratch checks.
- Independent envelope checks cover200000 states,5000000 timed writes and4096
  amplitudes; pitch checks exhaust65536 inputs. The unchanged assembly kernel
  passes arithmetic/state/ABI and per-case no-slowdown comparisons. Its test now
  has an explicit --allow-equal regression mode; the default still requires an
  improvement when comparing a kernel optimization.
- Idle producer18531cases,6259 reentry attempts; native1200fields and128 exact
  parameter frames peredition, zero SD reads/audio underruns; timer/UART/SPI and
  mixer checks; final network5 settled checksums with pause/sync and teardown.
- `final-check.json` pins final ROM/native hashes, report copies and the exact
  embedded dependency bytes. Hardware remains untested.

Full flash61410/61440 (**30 free**); censored58780 (**2660 free**). StaticSRAM3634,
SPI130614 reserved/458 free, runtime11948 and canonical133/snapshot139 unchanged.
Both325293-byte padded UZEs embed the unchanged263341-byte payload with PackRom
`dependency=`. Deploy only BARBARIN.UZE or BARBCENS.UZE, retaining its filename.
Final hashes are in `editions.json` alongside the verification. No decapitation
port correction is included; its original sound-only finding remains pending.
