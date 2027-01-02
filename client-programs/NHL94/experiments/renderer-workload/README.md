# Numeric sprite workload for predictive timing

Behavior follows the user-provided original game and the C reference credited
in [ATTRIBUTIONS.md](../../ATTRIBUTIONS.md).

This experimental component generates the sprite requests and ordered upload
row lengths needed by a native virtual renderer. It contains numeric state and
metadata, with no pixels, guest instruction execution or device I/O. It targets the tracked Build46
gameplay baseline. The public browser now separately reports Build47; see
[HANDOFF.md](../../HANDOFF.md). This work did not publish or validate that release. The component does not yet predict a match clock.

The old timing draft used a 24-entry cache and touched mainly faceoff sprites
and visible objects. It omitted cache requests from bench animation, off-screen
arrows, player markers, jersey digits and button labels. It also combined
two-row uploads into an aggregate byte count. Those omissions change the work
that the interrupt scheduler must account for.

## Verified result

| Reference corpus | Renderer updates | Generated requests | Cache loads | Ordered upload rows | Mismatches |
| --- | ---: | ---: | ---: | ---: | ---: |
| Active, first 10,000 display fields | 4,049 | 68,405 | 5,067 | 9,606 | 0 |
| Idle seed1, first 10,000 display fields | 4,294 | 79,411 | 3,590 | 7,047 | 0 |
| Total | 8,343 | 147,816 | 8,657 | 16,653 | 0 |

For each renderer update the request generator receives the original numeric
view: camera position, object order, player positions/frames, faceoff state,
controller assignments and jersey numbers. It computes the ordered frame IDs.
Observed frame requests are compared with those IDs. **Those renderer views
are supplied per update; the component does not independently simulate their
gameplay or timing.**

The cache starts from one observed state per corpus, before the first live
SpriteFrameStart at display field 2745. It then ages and consumes the generated
requests continuously. No expected cache state or upload is restored after
initialization. There are zero externally supplied requests outside the
renderer in either packaged corpus. After every operation the checker compares
active cache entries, their order/allocation/use marks, both allocation run
lists and both predecessor lists. Every queued sprite descriptor is compared
for type, length, count and order. Expected return tile addresses and pixel
output are outside this check.

Peak occupancy is 28 active / 26 idle, exceeding the old 24-entry limit. Three
idle loads exercise multi-run block allocation. These natural traces have no
allocation failures, pinned use marks, horizontal rink, shootout or hat-trick
updates. They include 610/1,188 faceoff views and 956/561 bench views. Full-cache,
fragmentation-failure and pinned-entry boundary cases need separate qualification.
Horizontal/shootout branches exist in the request code but are not qualified by
these fixtures. Hat drawing requires the post-update hat state and is excluded.

The observer's full gameplay-phase traces are byte-identical to the previous
10,000-field reference captures for both inputs. Final partial renderer updates
are omitted. A renderer update and a display field are different units.

## Reproduce

From `client-programs/NHL94`, with Python3 and a host C compiler:

```sh
python3 experiments/renderer-workload/check_workload.py \
  --build build/renderer-workload --negative-controls
python3 experiments/renderer-workload/check_workload.py \
  --build build/renderer-workload-sanitize --sanitize
```

Both pass. Sanitized checks enable AddressSanitizer and UndefinedBehaviorSanitizer
with halt-on-error. Leak checking is disabled because LeakSanitizer cannot
enumerate threads under this sandbox's ptrace. No ROM, reference emulator,
network or hardware is required for these packaged tests.

The optional negative controls intentionally introduce three errors. All are
rejected by the original observations:

- Omitting button labels: ordered request mismatch at display field 2747.
- Restoring the 24-entry cache limit: upload mismatch at field 4013.
- Merging sprite upload rows: upload mismatch at field 2831.

`evidence/` contains the reports. `reference.json` pins numeric tables, fixtures,
raw observations, unchanged gameplay traces and observer source hashes.
`capture-renderer.patch` applies to `tools/capture_stream_reference.cpp`; capture
requires the external instrumented reference core and the user's local ROM
described in [HANDOFF.md](../../HANDOFF.md). It observes state without replacing
the natural queue/cache. Local capture/export scripts are in `work/timing49`.

## Implementation and resources

`draw_requests.c/.h` projects/culls objects with original 16-bit arithmetic and
generates faceoff, arrow, bench, sorted-object/cup-overlay, marker and label
requests in original order. It does not advance gameplay or consume RNG.
The request generator stops before crowd/hat drawing.

`sprite_workload.c/.h` maintains 128 cache entries, preserves pinned use marks,
ages/removes entries with last-entry compaction, and allocates/frees the original
8x8 tile and 16x16 block runs. On a miss it emits one or two **separate** row
lengths. The API takes well-formed owned allocator state; it is not an untrusted
state-file parser. All 976 supplied frame headers are nonempty; empty headers'
original X-dependent return is explicitly unsupported.

The Xtensa `-Os` object check reports 1,020 text bytes for the cache and 1,199 for
request generation, with zero static data/BSS in those two objects. Caller-owned
cache storage is 1,210 bytes. Numeric sprite headers need 7,808 bytes and draw
tables 62 bytes, excluded from those object counts. External `memset`, callers,
table placement, total call stack and the firmware link remain outside that
measurement. These are not physical ESP8266 benchmarks or a linked firmware-fit
claim. See `evidence/xtensa-object.json`.

Fixtures are development inputs, not runtime SD files. Deployment continues to
use one padded `NHL94.UZE` with its concatenated `dependency=` payload.

## Full timing integration remains open

An isolated ablation applied the generated request order and a 128-entry cache
to the old timing47 draft, retaining its approximate costs and aggregate DMA
accounting. With exact numeric sprite headers it still fails the strict gate at
update2 / display field2748 in both corpora: Vcount290 versus291, fade02 versus01,
and TempoAcc08 versus48. Initial state matches and there is no model fault.
The result is in `evidence/ordered-request-ablation.json`. The local builder is
`work/timing49/probe_candidate.py`. This ablation is not the allocator component
or a fully connected FIFO/clock model; it only tests whether request omissions
alone explain the first mismatch. They do not fix it.

Next, generate crowd uploads at the existing crowd-frame helper, keeping its
actual width and event order; generate rink scrolling as two descriptors per
row (64 then32 bytes); and maintain the text map's dirty extent. Keep OAM-ready
and queue state across interrupts. Wire that complete FIFO into
[transfer-timing](../transfer-timing/README.md), then compose the remaining
interrupt work with one consistent refresh/short-line clock. Do not add the new
uncontended work to old elapsed-time constants, or tune gameplay parameters to
hide the remaining scheduling error. Re-run the full strict
[timing47 gate](../timing47/README.md) before considering a release.
