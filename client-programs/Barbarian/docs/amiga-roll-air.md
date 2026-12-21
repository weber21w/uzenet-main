# Roll contact against a descending jump — 22 November 2026

This follows amiga-roll-timing.md. The original collision dispatch at0x2e5c6,
reaction handler0x2dca2 and absolute actor-distance routine0x2e542 were executed
inside the initialized FS-UAE reference. tools/probe_amiga_roll_air.py invokes
the real routines with controlled volatile actor/stack data and a return trap.
This is an isolated executable-function test, not a natural-input replay. The
ADF/save state remain untouched; private FS-UAE/Xvfb:94 were stopped afterward.

All240 original cases matched the decoded tables: both actor roles/facings,
roll selectors36/37/38 (profiles9/10/11), target selectors0/8/9/56, distances0..4.
Evidence: build/amiga-roll-air/original-matrix/results.json and console.log.
The descending-target subset is stored portably with its provenance hash in
 data/amiga-rom-roll-air.json. Health12 and initial score0 were set independently
for each call. Results include actual reaction state, health and score.

| Target / roll contact | Accepted actor distance | Reaction | Health / points |
| --- | --- | --- | --- |
| Descending jump56 / first or third | 0,1,2 | ordinary hurt14 | -1 / +100 |
| Descending jump56 / middle | 0,1 | knockdown26 | 0 / 0 |
| Early jump8 or apex9 / any | none | unchanged | 0 / 0 |
| Standing0 / first or third | 0 | knockdown26 | 0 / 0 |
| Standing0 / middle | 0,1 | knockdown26 | 0 / 0 |

The original distance is the absolute difference between actor X words, with a
separate facing/order test. Original cell motion is8 pixels; the port renders
the corresponding grid with16/3 pixels per cell after its2/3 horizontal scale.
The new descending-jump rule uses the signed forward actor distance, not the
old rectangle/height match. Standing/crouch/guard reach is unchanged in this
patch and still needs the broader normalized collision comparison.

## Port correction

BarbarianHandleJump checks the descending phase14..20 before its regular input
and body setup. An active incoming forward-roll picture12/13/14 selects ordinary
hurt68/70 for pictures12/14 within2 cells, or harmless knockdown72/74 for picture13
within1 cell. It requires the published one-tick roll weapon pulse; held pictures
and backward rolls do not qualify. Those pictures with an active weapon are
exclusive to forward rolls. The existing source damage handlers execute later
in the same pass. Damage takes priority over jumping/attack cancellation.

BarbarianAwardHit receives a reaction kind:0 ordinary,1 decapitation,2 knockdown.
A rolling ordinary hit awards100; a rolling knockdown awards0 and refunds the
existing temporary health decrement. This preserves grounded trip behavior and
also handles a one-health victim through the existing ordinary defeat path.
No new canonical byte, timer, music buffer or network-state field is introduced.

The small existing hit-sound helper now occupies unused space before the
aligned mixer tables. This is a section-placement change only; its counters,
sound order and instructions are retained. The mixer tables remain at their
required addresses. This packing lets the correction fit the full edition.
Final flash61424 full/58794 public (16/2646 free). SRAM3634 and SPI130614 reserved
(458 free) are unchanged. Each padded UZE remains325293 bytes with its complete
embedded PackRom dependency payload; deploy only the edition's .uze.

## Further discrepancy

Standing roll reach still follows the old port contact geometry. Original
profiles9/11 require equal actor X for a standing trip and profile10 allows0..1;
the existing packaged port ground-trip fixture connects at a larger actor gap.
Do not claim full roll collision equivalence. Crouch/guard profile coverage,
other attack reach, crossing and AI remain to be compared. Landing geometry is now corrected; see amiga-landing-hitboxes.md. Original ordinary
and knockdown sound sample/timing equivalence also remains incomplete.

## Validation

Independent host test compares all60 descending-target original results across
both health1/12 and signed timer wrap, plus28 negative cases (268 total).
Packaged AVR tests execute complete ticks for both actors/facings, all three
roll contact phases and health1/12 (24 cases per edition). Existing roll, jump,
score, recovery, censored-combat, resident asset/music, linked timer/SPI and
private-room synchronization checks are repeated on the final builds. Exact
hashes and final evidence paths are in HANDOFF.md. No hardware results claimed.

Final validation passed in all four groups under verified/ (host, native,
combat, integration), with final ROM hashes checked against every native result.
Each edition passes24 new full-tick air-roll cases,228 existing transition/roll
states,274 attack states and the combat/censorship fixtures. Music each runs
1200fields with128 exact native parameter frames,zero SD reads/underruns and
observed stack clearance169 full/190 public. Resident bytes, both timer compares,
18/17SPI spacing and five settled private-room pause/sync checks pass. Hardware
remains untested.
