# Upper strikes against ducking fighters — 22 November 2026

Held crouch and the knee-attack poses now evade upper strikes. A decapitation
strike that connects during ordinary crouch entry or rise now produces the
original ordinary hit: one health and 125 points. At one health it causes a
normal defeat, including in the full-blood edition.

## Original reference

Original standing/crouch/attack selectors are not interchangeable. The held
crouch selector 58 and knee selectors 10/11/12/91/57 have no reaction entries for
neck, headbutt, decapitation or front/overhead attack profiles 12/8/5/7. These
selectors map to port pictures 10/24/25. Crouch entry 13 and rise 59 instead have
normal decapitation reactions: state 14, 125 points, health mode 1, not fatal state 9.

A new original-executable matrix calls collision routine 0x2e5c6 in FS-UAE for
four active upper-strike selectors, eight target selectors, both actors/facings,
and gaps 0/2: 256 cases. All returned reaction states, health and points agree with
the decoded profiles. These are isolated function calls with volatile RAM and
a synthetic return trap; this is not a new natural-input replay. The original
disk/save state remain unchanged. Owned FS-UAE and Xvfb:94 were stopped.

Raw reference rows and source/probe hashes are preserved in
`data/amiga-duck-contacts.json`. Entry/rise neck and decapitation contacts are
retained as controls; the low-strike controls preserve prior behavior and do not
certify the complete lower-attack range matrix against the original.

## Changes

`BarbarianContact` rejects upper attack heights for held-duck/knee pictures before
blood or counter writes. The existing roll path precedes this rule, and lower
attack heights retain their collision path. The four damage-entry branches
require a non-crouch picture for fatal decapitation; picture 9 takes the ordinary
125-point reaction instead. Middle-guard exit uses picture 17 and retains its
separate behavior. No new canonical state bytes are introduced.

To fit the full build, roll-target classification now sets one byte flag instead
of preserving several Boolean intermediates. The expanded oracle retains its
independent literal predicates. Opponent-pose access uses the existing checked
actor-pair layout. The final contact helper retains its zero-byte local frame
and interruptible PUSH/POP/RET path. No audio, renderer, UART or EEPROM behavior
was changed. The final program is six flash bytes smaller than the prior build.

## Final builds and validation

- `default/BARBARIN.UZE`: 61,422 flash bytes, 18 free. SHA256 `26a9c308cfbfffb1788bd6554abf343622c449bf73f85e5e38e23f0aa8697ca2`.
- `default/BARBCENS.UZE`: 58,792 flash bytes, 2,648 free. SHA256 `19f216a9b3fdf5426162d7833f5aeb9f67b116ae831792f2299c51f57856a1e9`.

Each padded UZE is 325,293 bytes and contains the complete unchanged 263,341-byte
asset dependency using PackRom `dependency=`. Deployment requires only the
chosen UZE, retaining its filename. Payload SHA256 remains
`0d58b3fbae0cc491a898137e0cd33d3aa4289f12e4b96a5045e4115dc5bcb456`.
Static SRAM is 3,634 bytes; SPI reservation is 130,614 with 458 free; runtime
assets use 11,948 bytes; canonical state/snapshot remain 133/139 bytes.

Final evidence is under `build/amiga-duck-contacts/verified/`, pinned by its
`editions.json` and confirmed by `final-check.json`:

- 3,648 new helper cases check upper immunity, preserved lower attacks, retained
  transition contacts and complete-state write bounds. Provenance assertions also
  validate the original missing upper reactions and 125-point transition rows.
- 672 native cases per edition (1,344 total) check all six held-duck/knee classes,
  four upper strikes, both actors/facings, near/far gaps and health 1/12; entry/rise
  neck/decapitation cases also check actual score, health and ordinary defeat.
- 138,576 linked AVR contact cases (69,288 per edition), observed 56–440 CPU clocks
  per call, preserved ABI/state writes/interrupt enable. This is the fixture
  maximum, not a complete-frame worst-case claim.
- 2,642,784 full logic and ordered-sound comparisons pass, plus the prior roll,
  crouch/guard, landing, attack, standing-range, real score, public/corpse,
  retained-rendering and word-flag checks.
- All eight verification groups pass. Each edition passes 1,200 music fields and
  128 exact parameter frames, with zero SD reads/underruns and stack clearance
  169 bytes full / 190 censored. Five private-room checksums pass with pause/sync;
  timer/UART checks retain 3,640/19,831 cases and 18/17 SPI clock spacing.
- Final native result hashes, deployment copies and embedded payload bytes match
  both final UZEs. User-edited assets and the frozen remake reference are preserved.

Hardware remains untested. Remaining audits include ordinary low-strike ranges,
the broader guard/attack matrix, overlap/crossing/facing, AI and sound mapping.
The extracted reference profiles contain further pose-dependent rules; this pass
certifies the changes above, not all of those remaining areas.
