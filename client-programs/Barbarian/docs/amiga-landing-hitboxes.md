# Landing hitboxes and standing-roll reach — 22 November 2026

This follows amiga-roll-air.md. Original jump state5 selects standing selector0
in its fourth seven-tick phase (tick21). The original dispatch treats that
selector like standing, including low attacks and fatal decapitation. The
executed original matrix from the preceding checkpoint also includes selector0.
Original selectors, rather than rectangle height fields, define that behavior.

## Landing correction

The port displayed standing from21 but kept yG at the airborne middle height18.
At completion28 it also reset decapite to0 for a tick. Releasing a repeated jump
early similarly left its standing picture with airborne leg height/protection.

BarbarianHandleJump now shares standing restoration among landing21..27,
completion28 and repeated-jump cancellation. It sets sprite0, normal middle/leg
X positions, leg height20 and decapitable1. First-jump release still completes;
repeat cancellation, jump attacks, descending-roll reactions, reference times
and completion latch behavior are preserved. A local grounded flag publishes
leg height and vulnerability once at the end of the handler. This saves12 flash
bytes despite restoring the missing geometry; no canonical byte is added.

Final flash61412 full/58782 public (28/2658 free); SRAM3634; SPI130614 reserved,
458 free. Both padded UZEs325293 bytes, with unchanged complete embedded asset
payload. Deploy only BARBARIN.UZE or BARBCENS.UZE, retaining filename.

## Independent checks

check_jump_landing.py verifies64 geometry/low-hit cases: both actors/facings,
landing21/27, completion28, repeat cancellation, signed clock wrap for geometry.
Low-hit controls use the existing kick at the same coordinates as a standing
victim. Those contact controls use an ordinary clock epoch, isolating the landing
change from host-versus-AVR integer promotion in old attack timer expressions.
They do not certify the original game's kick distance or arbitrary attack wraps.

check_jump_landing_native.py executes16 full AVR ticks per edition, checking
standing pose, leg height, middle/leg X, vulnerability and final state across
both actors/facings and the four transitions. The existing native jump sequence
also checks height/vulnerability at every tick0..28 and repeat cancellation.
Existing descending-roll tests run24 full ticks per edition; existing combat,
music/assets, timer/SPI and network checks run on the final frozen ROM hashes.
Final evidence is build/amiga-landing-fix/verified; see HANDOFF.md. Emulator and
instruction-model evidence only; no hardware tests performed.

## Standing roll reach: historical audit, now corrected in amiga-standing-roll.md

The new read-only tools/audit_standing_roll_reach.py compares actual host contact
and reaction execution with the previously executed original selector0 matrix.
It covers84 cases, both actors/facings, three contact phases, gaps0..6. There
are68 outcome differences. Results are under standing-reach/results.json and
reach.csv. Health remains12 and points0 for ground trips in both versions.

| Contact phase | Original accepted actor gaps | Current port accepted gaps |
| --- | --- | --- |
| 7, profile9 | 0 | 1..5 |
| 14, profile10 | 0..1 | 1..5 |
| 21, profile11 | 0 | 1..5 |

The result is identical for all four actor/facing combinations. It is not just
an image-scale issue: the original routine compares the actor X words and allows
equality. The port's strict ordering tests reject equality, while its published
weapon offsets and standing body offsets admit up to five cells of separation.
For example, right-facing A publishes xAtt=xA+5 against B's xG=xB, inside a
strict xB>xA gate. Mirrored cases produce the same1..5 range algebraically.

A follow-up must route equal-X roll contacts and enforce the per-profile range;
merely shortening the weapon offset leaves equality rejected. Crouch/guard
profiles, other attack reach, crossing/turn behavior and AI still need their
own comparisons. The sound-mapping/timing limits in preceding checkpoints remain.

Final verification passed in all four groups under verified/. Both edition
hashes match every native report. Each edition passes16 new landing ticks,
24 air-roll ticks,228 transition states,274 attack states and combat/censorship
fixtures. Music each:1200fields/128 exact parameter frames,zero SD reads or
underruns; observed stack clearance169 full/190 public. Assets match byte for
byte, UART/timer checks and18/17SPI clocks pass, and five private-room checksum
checks including pause/sync match. No hardware tests performed.
