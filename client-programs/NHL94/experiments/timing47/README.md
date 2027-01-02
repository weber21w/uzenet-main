# Predictive timing experiment: strict rejection baseline

This is an **unreleased historical experiment** based on Build46, not
certification of the current Build47 game. It does not modify the cartridge,
ESP profile or browser runtime. See [HANDOFF.md](../../HANDOFF.md) for the
current production baseline.
The candidate patch preserves an existing local timing draft for reproducible
investigation without modifying `src/native/game.c`. The SHA-pinned
`baseline-game.c.zlib` preserves its Build46 patch input independently of later
production source changes. The checker expands that file in the selected build
directory; neither Git history nor network access is needed. Its report includes
both historical and current gameplay-source hashes so the two cannot be confused.

The draft advances a virtual NTSC beam through gameplay and estimated omitted
rendering/transfer work. It can generate one-, two-, and three-field timesteps
without a recorded schedule. Its earlier smoke test accepted roughly matching
mean cadence and at least 50 matching RNG updates. Those conditions do not
establish exact gameplay parity.

The strict test compares the original fixture's retained fields and boundary
`Vcount` at the **return from DoGameFrame**, including the draft's omitted
`setvideo` cost. Original DoGameFrame contains setvideo and SpriteFrameEnd;
comparing before that work would introduce an incorrect boundary mismatch.

## Current result

Both active and idle cases initialize with zero compared-byte mismatches, then
first differ at **zero-based update2, original display frame2748**:

| Field | Candidate | Original |
| --- | --- | --- |
| Boundary Vcount | 290 | 291 |
| Fade delay low byte | `02` | `01` |
| Tempo accumulator | `08` | `48` |

The active fixture additionally exposes resource-slot age differences. The
strict run stops at that first difference. Its expected-divergence mode confirms
the draft is rejected; an exit code0 in that mode is not a parity pass.

Substituting exact per-frame sprite piece/DMA header counts for the draft's
piecewise estimates **does not remove this first mismatch**. It is an ablation,
not an approved fix or evidence that the remaining estimates are accurate.
The same candidate still passes the independent 10,270-update recorded-schedule
oracle. That separates model correctness under supplied scheduling from the
draft's ability to predict scheduling.

Earlier full exploratory runs of the unmodified draft's coarse test first lost
RNG equality at update92 (active) and78 (idle). Those later trajectories were
already unpaired at update2. They are diagnostic observations, not exact
prefixes of all gameplay state. Optional continuation after divergence can also
reach model faults in an unpaired trajectory; it is not an acceptance gate.

## Reproduce from the source checkout

From `client-programs/NHL94`, with Python3, `cc`, and the standard `patch` utility:

```sh
# Succeeds only when the pinned draft is rejected at the known first mismatch.
python3 experiments/timing47/check_prediction.py \
  --build build/predictive --expect-divergence

# Same control with exact numeric sprite-header costs.
python3 experiments/timing47/check_prediction.py \
  --build build/predictive-exact --exact-sprites --expect-divergence

# Independent positive oracle using recorded original timing.
# Run after the first command has generated candidate.c.
python3 tools/check_stream_timing.py \
  --build build/predictive-recorded-oracle \
  --source build/predictive/candidate.c
```

Without `--expect-divergence`, a nonmatching prediction exits1. For a revised
candidate, use `--source /absolute/path/to/game.c` without expected-divergence
mode. Instrumentation anchors are checked and fail explicitly when the source
shape changes. `--continue-after-divergence` is optional exploratory work; its
later statistics and outcomes are no longer paired reference evidence.

The script applies `candidate.patch` only to a generated C file in the build
directory after checking the production source hash. It does not edit production
inputs, rebuild the cartridge, or publish an artifact. Exact sprite metadata is
a host-test lookup table; this does not select a hardware storage design.

## Inputs and initialization

The existing compressed numeric fixtures and their hashes are used directly.
The comparison covers238 retained fields in the active fixture and146 in the
idle fixture, using the existing exclusions and `sflags` replay-bit mask. It adds
an explicit boundary-clock comparison. No expected gameplay fields, derived
controller fields, resource allocation results, or RNG are restored after the
initial state.

Raw external controller samples are selected by the candidate's computed Vcount.
The fifth physical-pad detector sample is supplied as external input too; the
original coarse harness discarded it, creating a spurious controller mismatch
at update1. This test-only input adaptation does not add a fifth network player
or reproduce sub-instruction controller-read races.

The common initial state is established after fixture update0. The test uses
that initial boundary clock once, then initializes the candidate's hidden state
from original observations:

- 18 cached sprite frame numbers and their usage marks.
- Three pending type1 transfers totaling2,112 bytes, and OAM-ready state1.
- Observed initial beam phase179,412 master cycles for active input and178,772
  for idle setup-seed1, relative to the same NMI reference.

The original draft instead guessed a warm cache from current objects, omitted
pending transfer bytes, and used phase177,746 for both cases. Correcting those
initial conditions still leaves the update2 mismatch. Initial state and raw input
observations are explicit; no subsequent reference clocks or interrupt positions
are supplied to the predictive run.

`candidate-provenance.json` pins source hashes, initial hidden state, and all976
numeric sprite piece/transfer counts derived from the user-supplied ROM headers.
There are no sprite pixels or audio samples in this metadata.

## Reference recapture and further work

`reference-costs.json` retains the first five phase timelines from fresh
reference-only CPU/raster observations. Active and idle recaptures reproduce
their historical completed-phase prefixes byte for byte. The idle capture uses
the historical seed1/team/exhibition initialization; omitting that setup produces
a different reference run. Raw captures remain in the local workspace.

`capture-costs.patch` adds the observer and optional historical idle setup to
`tools/capture_stream_reference.cpp`. It still requires the separately
instrumented local Snes9x reference core described in [../../HANDOFF.md](../../HANDOFF.md).
It is never linked into the game. Source code is supplied for the observer;
there is not yet a standalone reference-core build pipeline in this project.

The useful next comparison is the **first differing interval**, not the mean
cadence over an already divergent match. Generated `active-stages.csv` and
`idle-stages.csv` identify these candidate boundaries:

| Tag | Boundary |
| --- | --- |
| 1 | Before controller-read timing |
| 6 | Before sprite-cache frame-start accounting |
| 2 / 3 / 4 / 5 | Before bench / periodic / players, then after players |
| 7 / 8 | Before and after window work |
| 9 / 10 | Before and after omitted video-work accounting |

At update2, the original crosses another NMI before returning; the draft does
not. Investigate video-work ordering, complete sprite-cache touches (including
markers/fonts/bench/arrows), transfer-queue processing, and interrupt costs.
The current piecewise frame metadata and 24-entry cache mirror are assumptions
to validate, not the original renderer's complete behavior. Preserve a portable
C reference and deterministic network state while improving the model.

Local investigation: `work/timing47/` contains the isolated draft, raw captures,
early probes, and compilation logs. The older `work/native-port` remains an
unpublished draft; the tracked production source and single-file release remain
Build46. See [../../HANDOFF.md](../../HANDOFF.md) for the wider parity scope.
