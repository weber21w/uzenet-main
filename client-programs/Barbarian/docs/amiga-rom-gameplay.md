# Original-disk gameplay corrections — 22 November 2026

This supersedes the pending items in amiga-gameplay-audit.md. The reference is
our user's ADF running in FS-UAE 3.1.66 with the supplied Kickstart, plus decoded
scripts and reaction tables from that executable. The frozen remake is useful
for port field/art mapping; it is not the timing oracle. Evidence is under
build/amiga-gameplay-fix/ and build/amiga-other/original-tables.json.

## Changes

- Contact awards are applied once by the actual reaction: neck125, middle100,
  knee100, web100, kick125, headbutt200, decapitation5000, front125. A protected
  nonfatal decapitation awards125. Remove pre-contact points and old extra fall
  awards; rolls remain zero. Both actors/facings and lethal ordinary hits tested.
- Jump has four seven-tick phases, port poses7/8/7/0, completes at28, repeats
  every29 accepted ticks. A first jump completes after release; a repeated jump
  can cancel. New original captures jfirst and jrepeat establish the distinction.
  Existing spriteavance==5 stores the completed-jump latch; walking uses1..4.
- Crouch entry and rise take7 ticks. Completion immediately establishes the
  seated flag. B uses its own reference and attack-height field.
- High guard retreats one cell in each of its first two phases, starts with
  walk pose6, then guard pose17, and settles at14 ticks. Original guardpic
  screenshots confirm the first pose against the remake image mapping.
- Middle guard takes7 ticks to enter and7 to exit. Its first phase remains
  decapitable; the held phase prevents fatal decapitation. Exit reuses rise
  states28/31 and protegeD==2. Both tags already participate in canonical sync.
- Ordinary recovery now has poses44/43/0 at0/7/14 and completes at21. Recoil is
  two cells at entry and two at7, preserving total4. Initial displacement and
  hurt pose are set in the entry handler so the next tick cannot miss them.
- Knockdown phases45/46/47/59 begin at0/7/14/21 and complete at28. Recoil is
  two cells at entry and three at7, preserving total5. Pose59 is the port's
  existing held last fall picture; this does not certify pixel-for-pixel art.
- Collision routing skips hurt/fall pictures43..47 and59. All nine decoded
  attack profiles omit original hurt selectors29/30 and knockdown76..79.
  Ordinary recovery returns to vulnerable standing at14 while still occupied
  until21. This prevents repeated damage during the protected phases.
- The existing fall sound at age2 and headbutt suppression are preserved in a
  shared helper. Original sample-index mapping and knockdown sound timing are
  still pending; do not describe the sound sequence as fully matched.

## Space and generation

`tools/amiga_rom_gameplay.py` applies explicit overrides before compression;
`data/amiga-rom-gameplay.json` records independent original facts. Source
reference files and edited PNGs remain unchanged. `barbarian_actor.h` asserts
paired field offsets before sharing address selection across movement helpers.
State remains133 bytes, snapshot139; static SRAM remains3666 bytes.

Runtime asset padding is computed from every deduplicated program's rounded,
actor-clamped read extent. A full maximum cache of padding was unnecessary;
assertions prove all possible reads end inside the program bank. Current padding
is zero. Fetch cadence and SPI instructions remain unchanged.

## Further discrepancies / limits

Forward roll has original per-phase travel1/4/2/4 plus a one-cell tail; backward
roll has -1/-5/-2/-2/0. Total12/-10 matches the port, but movement distribution
and release timing differ. These roll phases are now corrected; see amiga-roll-timing.md.

Original middle attack missed at raw positions14/18 and16/18 and hit at17/18;
the port fixture hits12/16. These are different facing/image anchor systems.
Normalize the sprite and body origins before changing contact distances. Full
blocking matrix, collision across fighters, and AI choices remain unaudited.
Health12, ordinary damage1, ordinary stun21 and recoil totals4/5 match.

Tests distinguish compression equivalence from original fidelity. The large
check_logic comparison shares intentional overrides and specialized helpers;
independent ROM-fact tests and packaged AVR traces provide the phase/score
oracle. Emulator checks cannot establish hardware behavior. No hardware tests
were performed during this pass.

## Reproduction

Run tools/build_timelines.py after editing overrides. Then build with:

```
UZENET_DIR=/home/datastream/dev/uzenet-master/custom-firmware python3 tools/build_editions.py
```

Deploy only default/BARBARIN.UZE or default/BARBCENS.UZE, retaining its filename.
Both are padded PackRom images containing their complete dependency payload.
No separate runtime SD files are required. See HANDOFF.md for exact final hashes
and final validation paths.

## Final validation

All final runs under build/amiga-gameplay-fix/verified passed. Independent facts:
496 noncombat states,68 score contacts,232 recovery/contact states; compression
comparison2,642,784 and movement2,365,440 cases. Packaged AVR each edition:
120 noncombat/recovery states,274 attack states,8 actual hit awards,16 combat
and32 corpse fixtures. Music each:128 exact parameter frames and1200 fields,
zero underruns or gameplay SD reads. Byte-exact assets and five matched private
room checksum checks including pause/sync. Linked timing checks retain18/17
SPI spacing, both compare deadlines, interrupt-enabled foreground and nested
exit protection. Final flash61348/58716; SPI130926; each UZE325605 bytes.
