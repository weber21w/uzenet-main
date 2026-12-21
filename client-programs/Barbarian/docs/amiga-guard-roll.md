# Crouch and guard roll contacts — 22 November 2026

The port now uses the original disk's roll reaction ranges for crouching,
rising, high guard and held middle guard. Middle-guard preparation and exit
ignore forward rolls, as the original reaction profiles specify. This immunity
is restricted to rolls: preparation remains vulnerable to decapitation and the
existing other-attack reactions remain in place.

| Target | Original selector | Roll phases 7 / 14 / 21 |
| --- | --- | --- |
| Crouch entry / held / rise | 13 / 58 / 59 | forward actor-X gap 0 / 0..1 / 0 |
| High guard first prep / later prep / held | 80 / 75 / 81 | 0 / 0..1 / 0 |
| Middle guard held | 24 | 0 / 0..1 / 0 |
| Middle guard preparation / exit | 63 / 64 | no roll reaction |

Actor-X gap is the port's coordinate unit, not a screen pixel. Behind targets,
inactive weapons and mismatched published roll poses do not trigger the new
rules. These are zero-damage, zero-score trips, including at one health.
Picture 17 is shared by high guard, middle preparation and middle exit;
state and the canonical exit flag distinguish their reactions.

## Reference evidence

`data/amiga-guard-roll.json` retains the raw profile records and their source
hash. A new FS-UAE probe executed the original disk's collision routine at
0x2e5c6 in 144 isolated cases: held middle guard, ordinary rise, middle preparation
and middle exit; both actors/facings; all three roll pulses; gaps 0/1/2.
Results: `build/amiga-guard-roll/original/results.json`. The vulnerable classes
trip at 0 / 0..1 / 0; preparation and exit never react in this matrix. Health and
score remain unchanged. These are synthetic routine probes, not a complete
original-game input replay. The preceding decoded profiles and original probes
supply the remaining crouch/high-guard classes.

## Publication and interrupts

A new uninterrupted-roll test exposed a player-B bug in the preceding standing
fix: physical separation moved the roller after weapon publication, so A's next
collision slot rejected the otherwise valid pulse. B now evaluates only the
corrected target rules immediately after its roll update, before separation.
It queues A's existing damage-entry state for the next A slot. No canonical
fields, snapshots or extra position history are added. A still resolves B's
reaction in the current tick; B's contact reaches A's recovery handler on the
next tick, preserving the port's update order. Uncorrected target classes and
non-roll attack handoffs are excluded from this outgoing check.

GCC selected a shared libgcc return for the enlarged contact helper; that return
briefly masks interrupts while writing SP. `tools/outline_logic.py` now guards
against that: when present, it replaces the exact, verified zero-local-frame return with reverse POPs and RET. It checks
the saved-register list and rejects hardware access, IRQ masking or unexpected
shared return shapes in this helper. Linked AVR checks verify the register,
stack, state-write and interrupt behavior for both editions. The final compiler
already emits a direct POP/RET sequence with seven saved registers, so this
build needs no return rewrite; the guard remains active. No ISR, renderer,
audio or UART service changes were made.

## Final artifacts and validation

Both padded files include the complete unchanged 263,341-byte asset dependency
through PackRom `dependency=`. Only the chosen UZE is required on the SD card;
retain its filename. Each file is 325,293 bytes.

- Full blood and decapitation: `default/BARBARIN.UZE`; 61,146 flash bytes, 294 free. SHA256 `bb4c0b74ff91a47078fc3c4ad30206b8fe86462888e7d0fe7ee507708ce7a293`.
- Censored public-display: `default/BARBCENS.UZE`; 58,516 flash bytes, 2,924 free. SHA256 `7ad6b714bbf8d35f4fc27382e1163c770969fe37c8ef181d8d9afa866f94e4f5`.

Static SRAM remains 3,634 bytes; SPI reservation remains 130,614 bytes with 458
free. Resident runtime remains 11,948 bytes; state/snapshot stay 133/139 bytes.
The mixer LUTs remain at 0x600/0x800. Payload SHA256 remains
`0d58b3fbae0cc491a898137e0cd33d3aa4289f12e4b96a5045e4115dc5bcb456`.

Final evidence is under `build/amiga-guard-roll/verified/`, pinned by its
`editions.json`. The earlier `native-guard/` directory and `sequence-before/`
are intermediate diagnostics, not final-ROM evidence.

- Six corrected target reach audits each match 84/84 modeled original cases.
- 4,512 new crouch/guard helper cases; 960 standing cases; 27,720 frozen contact
  cases; 2,642,784 complete logic and ordered sound comparisons.
- Both linked AVR helpers: 66,384 total cases, observed 44..382 CPU clocks per
  call, preserved ABI, bounded state writes and unchanged interrupt enable.
  This is the fixture maximum, not a complete-frame worst-case measurement.
- Native packaged ROMs: 648 crouch/guard tick cases per edition, plus standing,
  landing, air/roll, transition, attack, real scored-contact and corpse checks.
- Uninterrupted roll sequences cover both actors/facings and health 1/12,
  through 40 ticks; exact first reaction, queued state, stable recovery reference,
  completion, zero damage and zero score are checked.
- Resident assets match. Native music passes 1,200 video fields and 128 exact
  parameter frames per edition, with zero music/SFX underruns and zero SD reads.
  Observed stack clearance is 169 bytes full / 190 censored.
- UART/timer checks pass 19,831 / 3,640 cases; SPI spacing remains 18/17 clocks.
  Five two-console private-room settled checksums pass with pause and sync.
  All five runner groups and the separate sequence test pass; `final-check.json`
  confirms result hashes and embedded dependency bytes against both final UZEs.

These results are emulator, linked-instruction and host-model results. No
physical Uzebox test or new exact sync-pin hardware measurement was performed.

## Remaining discrepancies

Read-only audits identify additional attack-target rules, not fixed by this
change. `neck_windup` and `kick_active` each differ in 60/84 roll reach cases.
The original active kick selector 28 accepts gap 0..1 at every roll pulse.
Original roll-immune attack selectors include neck 65/69/60, middle 61, kick
27/70, and decapitation 69 at their respective phases. See
`build/amiga-guard-roll/attack-targets.json` and
`data/amiga-rom-attack-timing.json`. Repeated pictures have different original
selectors, so the next correction must distinguish attack phase/timer as well
as the picture. Selector 50 is headbutt, not neck windup.

Other attack-target reach, crossing/turns, AI and sound mapping/timing remain
broader audit work. Preserve the frozen remake and user-edited PNGs.
