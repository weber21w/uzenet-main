# Overhead reach against first-high and held-middle guards — 23 November 2026

First high-guard picture6 and held-middle picture18 now reject exact overhead
weapon/body-edge equality. Their overhead maximum is6 cells instead of7;
headbutt remains4. The original profiles likewise give overhead two extra cells
beyond headbutt. All eight target/actor/facing comparisons match. These are
relative bounds, not a proposed global coordinate conversion.

`data/amiga-overhead-boundary.json` records the eight comparisons and hashes of
existing original reference facts. The original overhead140 and head/kick/knee336
routine probes from the preceding passes are reused; no new original emulator
run is claimed. The read-only final audit is under
`build/amiga-overhead-boundary/after/`.

Production changes only the equality filter for overhead states60/61 against
pictures6/18. Independent expanded C uses strict comparisons there. Nearer hits
retain125 points and one health; misses make no blood/counter writes or clash.
Standing strike bounds, other guard rules and animation deadlines are retained.

To fit flash, the two grunt sound calls share one call with sample selection.
All256 initial signed-counter bytes retain the same final counter and ordered
sound events. `tests/check_combat_helpers.py` now covers6656 cases, including
prior exhaustive clash-counter and scoring controls. Contact keeps its guarded
zero-local-frame, interruptible PUSH/POP/RET, with no added hardware access or
interrupt masking. No canonical/network fields, EEPROM, audio buffering,
renderer, UART ownership, assets or frozen source were changed.

Final packages:

- BARBARIN.UZE:61440 flash bytes, **0 free**; SHA256 `b3916ca2f47b5748646ecb403f62d3c57e1f78a2673cd77d237da847dae69eff`.
- BARBCENS.UZE:58810 flash bytes, **2630 free**; SHA256 `62ebc5e41323f9508a4c2e35f1e5a65ad2f6c6fd252f69d979c63cf4f9aa7cec`.

Each325293-byte padded UZE embeds its complete unchanged263341-byte asset
payload using PackRom dependency=. Deploy only the chosen UZE, retaining the
filename. Payload SHA256 remains
`0d58b3fbae0cc491a898137e0cd33d3aa4289f12e4b96a5045e4115dc5bcb456`.
SRAM3634;SPI130614 reserved/458 free;runtime11948;canonical133/snapshot139.

Final evidence is pinned in `build/amiga-overhead-boundary/verified/`. The runner
has eleven groups, including336 overhead and144 phase-boundary native cases per
edition (960 total),240 previous guard-contact cases per edition,5544 guard
helper cases,149664 linked contact ABI/write/IRQ checks (54–433 observed CPU
clocks, not full-frame WCET),2642784 full logic/ordered-sound comparisons,
prior movement/roll/standing/duck/landing/attack/scoring/public-corpse checks,
music and private network room pause/sync. `final-check.json` verifies every
native hash against the exact final editions and checks embedded payload bytes.
No compatibility-only rebuild exemption is needed for this pass.

Hardware remains untested. Remaining work includes distance-dependent
fatal/nonfatal decapitation, broader lower-strike guard ranges, overlap/crossing/
facing, AI and sound mapping/timing. Full flash is at the limit; further fixes
must recover space while preserving the zero-frame interruptible helper.
