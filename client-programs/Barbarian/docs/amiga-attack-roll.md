# Attack-phase roll reactions — 22 November 2026

All confirmed roll-versus-attack discrepancies are corrected. Every published
phase of all eight attacks now uses the original reaction tables rather than
the remake's generic body-box test. This includes the previously quantified
neck windup and active kick, plus the newly identified middle/headbutt
first-pulse restrictions. Other attack types retain the existing contact routing, with the neutral-weapon
gate described below.

Each phase lasts seven nominal PAL simulation ticks. The following rules apply
to an incoming forward roll, not to ordinary sword/kick attacks:

| Target attack | Published phase rule |
| --- | --- |
| Neck | Immune at ticks 0–6 and 21–34; normal at 7–20 |
| Middle | Normal at 0–6 and 28–34; first roll pulse only at 7–20; immune at 21–27 |
| Knee | Normal throughout |
| Twirl/web | Normal throughout |
| Kick | Immune at 0–6 and 14–20; wide at 7–13; normal standing at 21–27 |
| Headbutt | First roll pulse only at 7–13; normal otherwise |
| Decapitation | Immune at 35–41; normal in the other phases |
| Front/overhead | Normal throughout |

Normal means actor-X gap 0 for roll pulses 7/21, gap 0..1 for pulse 14. Wide means
gap 0..1 for every roll pulse. First-pulse-only means pulse 7 at gap 0; pulses 14/21
miss. Behind targets, inactive weapons and mismatched published pulses miss.
Successful roll trips still cause zero damage and score, even at one health.

## Implementation and original evidence

`data/amiga-attack-roll.json` preserves the original selector's complete raw
reaction rows for each of the 38 attack phases. The host test verifies those
rows against the hashed original profile extraction, independently builds gap
masks, and compares the production handler's result and complete state writes.
Production stores the rules in a 16-byte flash table, two bits per phase.
The expanded logic oracle uses independent literal conditions instead.

Collision uses the target's published phase. The incoming checks see the last
published target update; the outgoing B check sees A's current update before
fighter separation. The existing snapshot contains the necessary clocks and
references; no new canonical or network bytes are introduced. Repeated images
are distinguished by phase age. Clock wrap is explicitly checked.

The compiler chose shared frame-zero entry/return sequences for the enlarged
helper. The guarded assembly pass now also recognizes the exact zero-frame
shared prologue and replaces it with its specified register PUSH sequence;
the existing verified POP/RET conversion handles the return. Unexpected frame,
save-count or hardware/IRQ access shapes fail the build. This keeps the whole
contact helper interruptible, with no CLI, SP writes or shared helper calls.
Final linked instruction tests check ABI and bounded state writes.

## Neutral ordinary-weapon contacts

The full tick matrix also exposed an inactive kick hitting the roller at close
range. The legacy box test could accept a neutral weapon when fighters overlap.
Ordinary attack states now reject their facing-specific neutral weapon position
before the legacy hit test. This preserves the shorter real headbutt pulse
(forward offset 4 / reverse offset 0); rejecting both possible neutral offsets
would incorrectly suppress that attack. Active attack point priority, counters,
reactions and scores remain checked against the prior behavior.

A separate 36-case original routine probe uses the inactive kick selector 27
against all three roll selectors, both actors/facings, gaps0/1/2. All remain
unchanged, with zero damage/score. The final native matrix keeps counterattacks
enabled; its initial failure is resolved by this gate, not by hiding counterhits
in the final fixtures.

## Builds and validation

- `default/BARBARIN.UZE`: 61,396 flash bytes, 44 free; SHA256 `52b5c416d3d1785dffccfc21ae712a75861e518a5631859c383b191ec735d355`.
- `default/BARBCENS.UZE`: 58,766 flash bytes, 2,674 free; SHA256 `88c212051cff1c24868eaa3ebf8ac7a822372061d58fdbefa3d8403007db5257`.

Each 325,293-byte UZE contains the complete 263,341-byte dependency through PackRom
`dependency=`. Only the chosen UZE is required at deployment. Payload bytes are
unchanged. Static SRAM remains 3,634 bytes; SPI reservation is 130,614 bytes with 458 free;
runtime assets use 11,948 bytes; canonical state/snapshot remain 133/139 bytes.
Renderer, music, UART and user-edited assets are preserved.

Final evidence: `build/amiga-attack-roll/verified/editions.json`, its runner,
logs and native result JSONs. Original collision probes are under
`build/amiga-attack-roll/original/`. The native attack matrix log is
`build/amiga-attack-roll/native-attack.log`.

- 30,720 contact cases: 29,184 attack-phase rule/write cases and 1,536 ordinary
  neutral/active controls. Roll cases cover all 38 phases, three roll pulses, both
  players/facings, incoming/outgoing publication, phase start/end, clock wrap,
  active/inactive weapons and near/behind/out-of-range gaps.
- Both linked AVR helpers pass 127,824 cases (63,912 per edition), with an
  observed 56–427 CPU clocks per call, preserved ABI and unchanged interrupts.
  This is the fixture maximum, not a full-frame worst-case measurement.
- The neck-windup and active-kick reach audits each now match 84/84, previously
  differing in 60 cases each. Six preceding standing/crouch/guard audits remain
  exact. The audit now gives each static target a reference consistent with its
  selected picture, rather than borrowing the attacker's unrelated phase age.
- Packaged AVR ticks cover 1,368 attack-target cases per edition, plus preceding
  guard, standing, landing, air/roll, noncombat, attack, score/corpse, music,
  retained rendering and networking regressions.
- 360 newly executed original attack-target probes match the extracted profiles;
  36 additional original inactive-kick probes confirm no hit. Both are isolated
  routine probes, not natural input replays. Their result hashes are recorded in
  `build/amiga-attack-roll/original-evidence.json`.

All six final regression groups and the separate attack matrix pass.
`verified/final-check.json` confirms final ROM hashes and embedded dependency
bytes. Native music passes 1,200 fields and 128 exact parameter frames in each
edition, with zero SD reads/underruns and observed stack clearance of 169 bytes
full / 190 censored. Five private-room checksums pass with pause and sync; the
UART/timer audit retains 19,831/3,640 passing cases and 18/17 SPI clock spacing.

These are host, emulator and linked-instruction results. Hardware remains
untested. This resolves the confirmed roll/attack list; full-game crossing,
facing changes, AI, non-roll reach and sound mapping/timing remain audit areas,
not certified exact matches or confirmed defects from this change.
