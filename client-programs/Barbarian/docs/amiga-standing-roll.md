# Standing-roll reach corrected — 22 November 2026

This continues amiga-landing-hitboxes.md. Standing and idle pictures0..3 now use
the original roll contact distances: first/third contacts accept gap0; middle
accepts0..1. Both players/facings accept equality, reject targets behind them,
and require the published one-tick weapon pulse. Held roll pictures do not
repeat contact. Trips retain0 damage/0 points, including a one-health victim.

The reference is the preceding executed original collision matrix at
build/amiga-roll-air/original-matrix/results.json and the original profiles9..11.
Those calls ran the actual initialized Amiga executable under FS-UAE; they were
controlled function probes, not natural-input replays. This pass reuses that
recorded evidence and performs new port host/AVR comparisons. No new original
emulator session or hardware verification was performed.

## Implementation and preserved rules

barbarian_contacts.inc consolidates four duplicated legacy contact blocks into
one bounded four-point routine, called at their existing A/B collision slots.
It retains point priority (front, throat, middle, leg), strict ordering for other
contacts, guard and attack reaction selection, positionSANG writes and each
counter's original increment/wrap behavior. Only standing-picture roll contacts
use the new per-profile actor-distance path. All other targets retain their
previous rules; do not claim full original collision equivalence.

A rejected standing-roll contact returns0 and continues the existing input/busy
flow. It does not force a skip of the player's input. A successful trip selects
72/74 through the existing reaction handler; recovery, censorship, effects and
roll health refund remain there. No new canonical byte or network field is used.

The point/counter offset tables occupy38 flash bytes in .text sections after
the mixer alignment. No new SRAM/SPI allocation is needed, and ISR LUT pages
remain0x600/0x800. Byte offsets have a compile-time state-size bound. The compact
routing saves460 flash bytes overall: full60952 (488 free), public58322 (3118
free). SRAM3634 and SPI130614 reserved/458 free are unchanged. Both padded UZEs
remain325293 bytes with the complete, unchanged PackRom dependency payload.
Deploy only BARBARIN.UZE or BARBCENS.UZE, retaining its filename.

## Independent validation

The expanded oracle in tests/check_logic.py keeps the old geometry/guard/counter
branches verbatim, with a literal standing-roll override. Production uses the
shared C routine instead. The full comparison passes2,642,784 state/sound cases.
Frozen source/reference files and edited PNGs are unchanged.

check_contact_legacy.py independently extracts the frozen contact branches and
checks27,720 point-priority/guard/attack/order/counter-wrap cases. Earlier removed
pre-contact scoring is intentionally excluded; scoring is tested through actual
reaction paths. It also checks the helper's exact permitted memory writes.

check_ground_roll.py checks960 standing/idle distance/pulse/write-bound cases.
The original-vs-port range audit now matches all84 outcomes (previously68
mismatches). B fixtures seed the published roll picture as well as its weapon;
the old geometry used only the latter. Idle selectors1..3 have the same original
reaction rows as standing0, verified against the decoded profiles.

check_contact_avr.py executes the final linked routine against28,680 frozen-C /
new-rule fixtures, checking actual flash-table reads, state writes and ABI. The
observed range is44..337 CPU clocks per isolated call (excluding caller overhead
and interrupt preemption); no IRQ masking or hardware access occurs. This is a
fixture/model bound, not a measurement of complete game-frame worst-case time.

Each packaged edition passes168 new full-tick range cases, both actors/facings,
all three roll phases, gaps0..6 and health1/12. Existing landing/air-roll/attack,
combat/censorship, resident asset/music, timer/SPI and network tests also run on
the final hashes. Evidence is build/amiga-ground-roll/verified; extra expanded
contact fixtures are in contact-boundaries.log and linked-contact.json.

## Further discrepancies

Read-only target audits (84 cases each) compare port behavior with decoded
original profile rows. Crouch58, held high guard81 and held middle guard24 each
still have68 range mismatches: they use the legacy1..5 reach rather than0/0..1.
Middle-guard preparation63 and exit64 have60 mismatches each: the original roll
profiles do not list those targets at all, so those transitions ignore rolls;
the port can still trip them at gaps1..5. This is roll-only immunity, not immunity
to other attacks (preparation63 can still be decapitated).

The same port picture17 represents held high guard, middle preparation/exit and
other actions, so the follow-up must classify state/phase. Relevant states:
mid prep42/44; mid exit reuses rise28/31 with protegeD==2; ordinary rise with flag0
is different. Do not expand the standing-picture predicate to picture17 blindly.
Evidence: next-crouch, next-high_guard, next-middle_guard, next-middle_prep and
next-middle_exit under build/amiga-ground-roll/. These are table/host audits,
not new original-game input replays. Other attack targets/ranges, crossing,
turning, AI and original sound mapping/timing remain to be compared.
