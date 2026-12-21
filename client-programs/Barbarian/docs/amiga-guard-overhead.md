# Overhead strikes during guard preparation — 22 November 2026

Late high-guard preparation now blocks an overhead strike while keeping its
current animation phase and original fourteen-tick completion deadline. Middle
guard preparation/exit and neck-attack windup now evade overheads. Held high
guard also rejects the near distance omitted by the original reaction table.

## Reference and bounds

Original overhead profile 7 gives selectors 75/81 (late/held high guard) a
harmless block at distances 1–3, with next-state zero. Selectors 63/64/65
(middle preparation/exit and neck windup) have no overhead reaction.

New FS-UAE collision-routine probes cover selector 32 against all seven guard
targets, both actors/facings and gaps 0–4: 140 cases. Returned states, health and
score all agree with the decoded profile, including retained first-high-guard
and held-middle-guard hits. These are isolated calls with synthetic return
traps, not natural-input replays. Original disk/save files remain unchanged;
owned FS-UAE and Xvfb:94 were stopped. Reference rows and hashes are recorded in
`data/amiga-guard-overhead.json`.

The high-guard block range is locally normalized against the first high-guard
headbutt maximum: port 4 versus original 0, with identical port guard body-box
origins. Thus original block gaps 1–3 correspond to port 5–7 in these fixtures.
This does not establish a global coordinate mapping or certify all guard ranges.
First-high and held-middle overhead contacts retain their preceding behavior;
their far boundary remains a separate audit item.

## Implementation

The upper-contact gate rejects the immune overhead cases before any blood or
counter write. A preparation block returns its current state (38/40) instead of
the held-guard reaction 77. Incoming-contact callers interpret the nonzero
result below 64 as a clash request, retain the phase and enter normal animation
management. All existing damage/block entry states are above 63. No transient
clash code is stored in canonical state, and the timeline reference is preserved.
The expanded oracle uses independent actor/state/gap predicates.

Flash was recovered through existing checked actor-pair accesses, one shared
score-addition path with an explicit adjacent-score layout assertion, and
arithmetic selection among the three contiguous clash samples. An independent
6,400-case test checks every initial clash-counter byte and every attacker-state
byte for both score owners, all three reaction modes and four initial scores.
Complete state writes and ordered sound events match the preceding formulas.

Contact retains a zero-byte local frame and guarded interruptible PUSH/POP/RET.
No interrupt masking, hardware-register writes, EEPROM, canonical/network field,
audio-buffer, renderer or UART ownership changes were introduced.

## Builds and verification

- `default/BARBARIN.UZE`: 61,434 flash bytes, **6 free**. SHA256 `a7c8badddf47fc8345baf1a7fe71ee5fcf4dfbcf06d3e7a8a2b95f9322763a3c`.
- `default/BARBCENS.UZE`: 58,804 flash bytes, **2,636 free**. SHA256 `7fa40469b66eebd08268f3f1fa0803c23edc7f8015237da84ae35da732ba55b0`.

Both padded UZEs are 325,293 bytes with the unchanged 263,341-byte asset payload
embedded through PackRom `dependency=`. Deploy only the chosen UZE, retaining
its filename. Payload SHA256 remains
`0d58b3fbae0cc491a898137e0cd33d3aa4289f12e4b96a5045e4115dc5bcb456`.
SRAM remains 3,634 bytes; SPI reservation 130,614 with 458 free; runtime assets
11,948 bytes; canonical state/snapshot 133/139 bytes.

Evidence is in `build/amiga-guard-overhead/verified/`:

- 336 new native overhead cases per edition check seven phases, actors/facings,
  gaps 1/4/5/6/7/8, health 1/12, actual damage/score and clash calls/counters.
- Another 144 cases per edition exercise preparation ages 8/13/14, including a
  block on the completion tick. Reference time stays unchanged, preparation
  persists through age 13, and held guard begins at age 14. Total new native
  coverage is **960 cases**.
- The updated 5,544-case guard helper matrix verifies full state-write bounds;
  149,664 linked AVR contact cases preserve ABI/writes/interrupts. Observed calls
  take 54–426 clocks, versus the preceding fixture maximum of 446. This is not
  a full-frame worst-case claim or an assertion that every path became faster.
- Nine regression groups pass: 2,642,784 full logic/ordered-sound comparisons,
  prior duck/standing/roll/landing/attack matrices, actual scoring, public/corpse,
  retained-rendering, timer/UART/SPI and network checks. Each edition passes
  1,200 captured music fields/128 exact parameter frames with zero music SD reads
  or underruns; observed stack clearance remains 169 bytes full / 190 censored.

The final warning cleanup moved only a layout typedef and added comments. The
source-derived network compatibility ID consequently changed. The final UZEs
differ from the first tested packages at exactly four compatibility-ID bytes
and four header CRC bytes; every instruction, other constant and payload byte
is identical. `compatibility-only-rebuild.json` records both hash sets, and
`final_verify.py` rechecks the exact byte whitelist. Native reports retain their
actual tested hashes. A separate final network run validates the final identity,
five settled checksums, pause/sync and UART teardown. `final-check.json` ties
those results to the final deployment copies and embedded payloads.

Hardware remains untested. Remaining guard work includes distance-dependent
fatal/nonfatal decapitation, first-high/held-middle overhead far boundaries and
the broader low-strike range/reaction matrix. Overlap/crossing/facing, AI and
sound mapping/timing also remain to audit.
