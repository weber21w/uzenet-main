# Exact numeric NMI transfer phase

This component models the original transfer queue and its clock work without
executing guest instructions, copying graphics, or performing device I/O.
It is an experimental building block for predictive timing. It targets the tracked Build46 baseline. For the separately observed public
Build47 publication, see [HANDOFF.md](../../HANDOFF.md).

The earlier timing draft treated all queued transfers as an aggregate byte
count, took up to5,500 bytes per interrupt, and cleared OAM-ready first. The
original processes complete descriptors with type-specific overhead. A descriptor
that cannot fit stops the queue and skips OAM. Only after the queue drains does
the original test the remaining budget and OAM-ready flag.

## Verified result

| Original workload | Independent component observations | State mismatches | Clock mismatches |
| --- | ---: | ---: | ---: |
| Active input, first10,000 display fields | 9,985 | 0 | 0 |
| Idle setup-seed1, first10,000 display fields | 9,985 | 0 | 0 |
| Controlled descriptor/budget boundaries | 436 | 0 | 0 |
| Total | 20,406 | 0 | 0 |

Each observation supplies its own initial queue, budget, palette length,
OAM-ready byte, raster position, refresh position and field bit. The model computes
the outcome and elapsed clock; expected endpoints are compared, never injected.
These are independently initialized component checks, **not20,406 continuous
gameplay updates** or a whole-match scheduling proof.

Compared outputs are queue head, remaining budget, pending palette length,
OAM-ready, raster endpoint, refresh position, field bit, and elapsed original
master cycles. These are the original system's modeled master-cycle units,
not ESP8266 execution cycles or physical performance measurements.

The natural recaptures also match their historical raw gameplay-phase prefixes
byte for byte:4,051 active phases and4,296 idle phases. The controlled fixture
deliberately overwrites queue/budget inputs in the reference and makes no natural
gameplay claim. Its436 cases cover descriptor kinds00/01/FA/FB/FC/FD/FE/FF,
insufficient/exact budgets, palette subtraction borrow, ring wrap, and OAM
readiness on both sides of the622-unit threshold.
The natural observations include startup as well as live play; they are not all
on-ice gameplay updates.

The old draft's unconditional OAM-ready clearing disagrees with23 natural and184
controlled observations. This comparison is specifically the flag shortcut;
it is not a full replay of the old scheduler.

## Reproduction

From `client-programs/NHL94`, using Python3 and a host C compiler:

```sh
python3 experiments/transfer-timing/check_transfers.py --build build/transfer-timing
python3 experiments/transfer-timing/check_transfers.py \
  --build build/transfer-timing-sanitize --sanitize
```

Both commands pass all20,406 cases. The second uses AddressSanitizer and
UndefinedBehaviorSanitizer. Reports are written to the selected build directory.
No ROM, reference emulator, network, AVR toolchain, or hardware is required for
these packaged checks. The compressed state and clock files are test fixtures;
they are not runtime SD dependencies. Deployment still requires only the single
padded `NHL94.UZE`.

`reference.json` pins fixture and observer hashes and records the scope of each
corpus. `evidence/` holds normal and sanitizer results. The controlled input
generator reproduces its pinned input file:

```sh
python3 experiments/transfer-timing/make_boundary_inputs.py \
  --out build/transfer-boundaries.bin
```

## Component behavior

`transfer_queue.c` is portable C, with no allocation or lookup tables. It visits
at most127 pending descriptors. The header defines numeric state/items/results.
It validates ring geometry before modifying state.

An object-only ESP8266 Xtensa compile with the existing profile's `-Os` flags
uses822 text bytes, zero data/BSS, and reported local stack frames48 bytes for
drain /16 for clock advance. See `evidence/xtensa-object.json`. These are component
compile results, not a linked-firmware fit or a physical execution benchmark.
The object references `memset`; its implementation and caller storage are outside
those size/stack numbers.

The original queue uses8-byte descriptors in a1,024-byte ring. State accounting
preserves these rules:

- Pending palette work is charged first, including the original unsigned borrow.
- Normal descriptors require102 budget units plus their length. Special DMA
  kinds use120,121 or125 units plus length; FE/FF immediate entries use92.
- A descriptor is either consumed completely or left pending. It is not split
  at an arbitrary byte limit by this NMI routine.
- OAM is considered only after the queue drains, with at least622 budget units
  and a nonzero ready byte. Original NMI_SendOAM does not debit the final budget
  after its last transfer.

The result's `work_cycles` is **uncontended master-cycle work** for the phase
from original NMI_HookReturn entry to NMI_Tick entry. Its branch costs were
isolated in the controlled original runs and validated against both natural
traces. Representative costs, before periodic stalls:

| Work | Uncontended master cycles |
| --- | ---: |
| Base phase, no transfers, sufficient final OAM budget | 1,736 |
| Pending palette | 486 +8 per programmed byte |
| Consumed normal descriptor | 748 +8 per programmed byte |
| FE/FF immediate descriptor | 614 |
| FD descriptor | 832 +8 per programmed byte |
| FC descriptor | 838 +8 per programmed byte |
| FB descriptor | 892 +8 per programmed byte |
| Other high-bit DMA descriptor | 862 +8 per programmed byte |
| Final OAM upload | 4,696 |

Failure paths have separate costs; they do not charge successful-transfer work.
Insufficient final OAM budget skips56 cycles of testing work. The implementation
includes those branch distinctions, not just the representative table.

`nhl_transfer_advance` adds40-cycle memory-refresh stalls at the observed
revision-2 positions534/538, carries refresh phase between lines, and handles
the non-interlaced NTSC short scanline240 on the appropriate field. This accounts
for the otherwise unexplained40-cycle residuals and4-cycle field differences.
It uses a bounded event walk, not a CPU interpreter.

A normal DMA register length of zero physically represents65,536 bytes. Its
queue-budget accounting remains defined, but this experiment marks its clock
result unsupported; that potentially long/reentrant transfer path is not part
of the verified latency corpus. The model does not perform or compare VRAM/OAM
data writes. FE/FF results count immediate entries, not an unverified pixel or
port-write result.

## Capture provenance and integration boundary

The observer is supplied as `capture-transfers.patch` against the existing
`tools/capture_stream_reference.cpp`. Reference capture still needs the external
instrumented Snes9x core and the user's local ROM described in
[the parity handoff](../../HANDOFF.md). No reference runtime or full ROM is bundled.
Natural captures observe the queue without replacing it; rule/idle-seed setup
matches the historical corpora. Optional `NHL_DMA_CASES` inputs intentionally
replace transfer state for the controlled boundary corpus. The observer uses a
zero-filled RAM source and a fixed VRAM destination for those controlled cases;
it is never installed on the Uzebox/ESP8266.

`NH94DMA1` stores numeric before/after observations and descriptor kind/length
only. `NH94DMC1` stores the corresponding initial/final refresh and field phase
and expected elapsed master cycles. Source addresses, graphics and sound data
are omitted. The latency observer reproduces the earlier state-observation
streams byte for byte, as recorded in the manifest.

The component **is not yet wired into the full predictive gameplay scheduler**.
Before integration, the virtual renderer must generate the actual ordered
descriptor workload, including cache/marker/font/bench/arrow effects. The old
aggregate byte count is not an adequate input. Full NMI timing also includes
the entry hook, counter/fade/controller work, and silent resource updates, which
are outside this phase.

Keep clock units consistent: do not add these uncontended work costs on top of
old constants that already include elapsed refresh time. Propagate the clock
state through the surrounding work and re-run the exact-state gate in
[timing47](../timing47/README.md). That candidate still fails at update2; this
component result does not close that global mismatch or certify1:1 gameplay.

Local raw captures, builders, timing analyses and original logs are in
`work/timing48/` on the development machine. The packaged component tests are
self-contained; the local reference-capture pipeline remains separate.
