# Headbutts and middle-guard contacts — 22 November 2026

Three guard rules now follow the original Amiga collision tables. Headbutts miss
the raised-arm picture used by late high-guard preparation, held high guard,
middle-guard preparation/exit and neck-attack windup. Kicks miss held middle
guard without a clash sound. Knees against held middle guard cause immediate
ordinary damage, rather than first entering a block reaction.

## Original reference

Original selectors 75/81/63/64/65 map to port picture 17 and have no headbutt
reaction in profile 8. The first high-guard picture (selector 80, port picture 6)
and held middle guard (24, picture 18) remain vulnerable to headbutts. Held
middle guard has no kick reaction in profile 6; knees use profile 3's state 14,
100-point, one-health reaction. Its middle-strike block remains intact.

New FS-UAE calls into original collision routine 0x2e5c6 cover headbutt, kick and
knee active selectors 34/28/12, seven target selectors, both actors/facings and
gaps 0–3: 336 cases. Every returned state, health and score agrees with the
decoded profiles. These are isolated routine probes with synthetic return traps,
not a new natural-input replay. Original files/save state remain unchanged;
the owned emulator and Xvfb:94 have stopped. Reference rows and source/probe
hashes are archived in `data/amiga-guard-contacts.json`.

## Changes

`BarbarianContact` rejects headbutts against picture 17 before blood/counter
writes. The held-middle leg path rejects kicks without writes and routes knees
directly to the ordinary hurt reaction. Existing box priority, other reactions,
roll rules and standing boundaries remain covered by independent controls.
Blood is written only after an accepted reaction. The expanded oracle uses
literal per-actor predicates and retains the frozen remake as its base.

To fit flash without an AVR local frame, the standing equality check reloads the
opponent state at that boundary instead of keeping an intermediate live, and
reaction paths share their counter handling. Existing actor-pair layout checks
cover the accesses. The helper retains the guarded, interruptible PUSH/POP/RET
path. No canonical bytes, interrupt masking, hardware-register writes, audio,
renderer, UART or EEPROM changes were introduced.

## Final builds and validation

- `default/BARBARIN.UZE`: 61,436 flash bytes, **4 free**. SHA256 `5d26309a8b5444cd7a86dc71f8e68938aaa84eed5e3ced168b81169bc66875ca`.
- `default/BARBCENS.UZE`: 58,806 flash bytes, **2,634 free**. SHA256 `6a598a0015959aa02a42f51a472b8a2cc211c0b580e85c3a7fa436d79f597ede`.

Each padded UZE is 325,293 bytes and contains the complete unchanged 263,341-byte
asset dependency through PackRom `dependency=`. Deploy only the chosen UZE,
retaining its filename. Payload SHA256 is
`0d58b3fbae0cc491a898137e0cd33d3aa4289f12e4b96a5045e4115dc5bcb456`.
SRAM remains 3,634 bytes; SPI reservation 130,614 with 458 free; runtime assets
11,948 bytes; canonical state/snapshot 133/139 bytes.

Evidence is under `build/amiga-guard-contacts/verified/`, pinned by
`editions.json` and checked by `final-check.json`:

- 5,544 new helper cases cover roles/facings, active/inactive weapons, ranges,
  reactions, counters and complete-state write bounds.
- 240 native cases per edition (480 total) cover seven target phases, near/far
  contacts, health 1/12, immediate knee damage/defeat, actual score and clash
  routing. Profiling explicitly enables `PROFILE ON`; both the sound-function
  count and canonical clash counter are checked. Retained middle-strike blocks
  produce one clash, while kick misses and knee hits produce none.
- 149,664 linked AVR contact cases (74,832 per edition) pass ABI, write-bound and
  interrupt checks; observed helper calls take 54–446 CPU clocks. This fixture
  maximum is not a complete-frame worst-case measurement.
- All eight regression groups pass, including 2,642,784 complete logic and
  ordered-sound comparisons, prior duck/standing/roll/landing/attack checks,
  real score/public-corpse cases and five network-room checksums with pause/sync.
- Both editions pass 1,200 music fields and 128 exact parameter frames with
  zero music SD reads or audio underruns; observed stack clearance is 169 bytes
  full / 190 censored. Timer/UART checks retain 3,640/19,831 cases and SPI
  transfer checks retain 18/17-clock spacing.
- Native hashes, deployment copies and exact embedded payload bytes match the
  final ROMs. User-edited assets and the frozen reference remain preserved.

## Remaining guard work

This pass does not establish complete guard fidelity. The current read-only
audit (`tools/audit_guard_contacts.py`, 1,728 cases) also identifies:

- Late high-guard preparation should block overhead strikes without advancing
  into the held phase. Returning the existing held-guard code would prematurely
  replace its animation, so the remaining correction needs phase preservation.
- Middle-guard preparation/exit (and the corresponding neck windup selector)
  have no original overhead reaction; the port can still damage them.
- Late guard/preparation/exit selectors split decapitation into near fatal and
  farther nonfatal reactions. Their ranges still need normalization against the
  port's geometry before implementation.

Original raw actor distances cannot be copied directly: normal port separation
is four cells, and individual box origins vary. Broad guard/lower-strike ranges,
overlap/crossing/facing, AI and sound mapping/timing remain to audit. Hardware
remains untested.
