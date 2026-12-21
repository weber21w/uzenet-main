# Decapitation distance: original routine audit — 23 November 2026

**Port correction applied:** see [amiga-decap-distance-port.md](amiga-decap-distance-port.md).
The final pending/budget statements below describe the historical audit checkpoint.

The farther decapitation reaction against late high guard, middle preparation/
exit and neck windup is **sound only**. It does not remove health or award points,
and it leaves the entire defender actor record unchanged. This supersedes the
prior interpretation of its table row as a 100-point, one-health hit.

The raw row still contains next-state0, sound4, points100 and health-mode1.
However, the original routine dispatches sound at0x2dd8c, checks next-state at
0x2ddc8, and branches directly to return0x2e174 when it is zero. It therefore
skips both the score addition at0x2de18 and the later health logic. Table fields
must be interpreted in control-flow order; a nonzero health mode is insufficient.

`tools/probe_amiga_roll_air.py` now supports initial health and full actor-record
capture. The matrix uses active decap selector26, seven defender selectors,
both actors/facings, original gaps0..4 and initial health1/12:280 isolated calls.
`tools/audit_decap_distance.py` independently checks actual state/health/score
against profile5 while respecting that early return, and reconstructs each
initial actor record from the captured baseline for an exact64-byte comparison.

For selectors75/63/64/65, gaps2/3 produce64 sound-only cases across roles/facings/
health. Even at one health, the defender remains at one health with unchanged
state, phase pointers and counters. Near fatal cases still queue originalstate9
and award5000 within the isolated routine; their later full death playback is
outside this probe. Held middle24 uses ordinary state14/125points/onehealth; at1health it queues
normal defeat28 with health0.

Evidence: `build/amiga-decap-distance/original/`, `collision.asm`, `reaction.asm`,
`verified.json`, and portable `data/amiga-decap-distance.json` with original
probe/source/code hashes and all observed rows. These are synthetic routine
calls, not a natural-input replay or hardware test. Disk/save files are unchanged.

No game AVR source or assets changed in this pass. The preceding verified
BARBARIN.UZE/BARBCENS.UZE packages remain deployed, with their complete embedded
payloads. The port correction is still pending: establish the per-pose range,
route the farther result to sound without damage/score/phase replacement, and
retain near fatalities and held-middle ordinary hits. Recover flash before
adding the new reaction; the full build currently has zero free bytes. A normal
hurt entry or a 100-point nonfatal-hit helper would be incorrect.
