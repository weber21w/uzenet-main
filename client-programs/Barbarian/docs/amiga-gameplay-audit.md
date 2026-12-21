# Further original-ROM gameplay comparison

22 November 2026. Comparison only; both production UZEs and gameplay code are
unchanged from the adopted attack/walk timelines. Evidence: `build/amiga-other/`.
Reference remains the supplied original ADF on FS-UAE3.1.66 A1200/Kickstart3/PAL.

## Confirmed differences

| Aspect | Original executable | Current port |
| --- | --- | --- |
| Repeated jump |29-field first-phase intervals |47 logical ticks |
| Crouch entry |one update from entry pose to held crouch, about7–8 fields |12 ticks to held pose |
| Rising from crouch |one update before standing, about7–8 fields |12 ticks to standing pose |
| High-guard retreat |2 x-cells, in two steps |1 cell |
| High-guard preparation |3 selectors, settled last phase about14 ticks after entry |held guard at6 ticks |
| Middle-guard preparation |2 selectors, about7–8 fields to held pose |7 ticks; nominally close |
| Middle-guard exit |explicit exit selector for one update |immediate stand on accepted neutral input |

The high-guard retreat is measured away from the stage boundary: x13→12→11.
The separated guard capture starts at x5, where the boundary hides movement;
it must not be used to infer zero displacement. These are guard entry/exit
comparisons, not certification of the entire blocking matrix.

In the held-jump replay, original first selectors occur at6/35/64. Releasing
after field72 returns its state to standing at79 and its picture at80. The
port's equivalent72-tick hold returns its state at93 and picture at94, after
finishing the second jump. Original completion flags persist across repeated
scripts, so this trace does not establish that releasing the first jump can
always cancel it. First-jump versus repeated-jump input replay needs separate
coverage before implementing a release fix.

## Scoring

Successful hits against an ordinary standing opponent have these point values:

| Attack | Original points | Port points |
| --- | ---: | ---: |
| Neck |125 |250 |
| Middle |100 |250 |
| Knee |100 |100 |
| Twirl/web, each of its two attack profiles |100 |100 |
| Kick |125 |250 |
| Headbutt |200 |250 |
| Decapitation |5000 |500 |
| Overhead/front |125 |100 |

Original values come from the active-selector profile, standing-selector
reaction entry and the executable's score-add path at PC0x2de18. The original
12-byte reaction rows and profile entries are extracted in `original-tables.json`.
There are conditional reactions for guards, crouches and different distances;
the table is not a universal score for every possible contact.

Two original decapitation captures independently change score0→5000, at field42
in `build/amiga-attacks/fire-left/` and field94 in `aligned-decap/`. A new actual
middle-hit replay changes score0→100 and health12→11 at field28. The victim moves
from x18 to20 at29 and22 at37, then returns to idle at52.

The complete port path was checked in the packaged AVR emulator, through both
contact selection and reaction handling. All8 cases are in
`native-hits/results.json`, with the unchanged production ROM hash. Decapitation
adds250 during contact and250 in the fatal branch, totaling500. The earlier
intermediate observation of250 described only its fatal branch, not a complete
hit. The ordinary host probe agrees with all8 scores. Native checks also include
the platform blade hook, which clears fatal health to0; the core-only host probe
omits that hook and must not be used to claim a fatal-health mismatch.

## Matches and narrower differences

Both games start with12 health units and ordinary successful hits remove one.
The original decrement is at PC0x2accc; its reaction table's last byte is a blood
location/index, not a damage amount. The original middle-hit capture and all7
nonfatal AVR hit fixtures confirm the one-unit decrement.

Movement tables and port traces agree on total forward-roll travel12 cells,
backward-roll travel10, ordinary hit knockback4 and knockdown travel5. The
backward-roll capture itself hits the left boundary, so total unconstrained
travel comes from the original selector displacement table, not that clamped
trace. The first roll's return to neutral occurs about36 fields after its first
selector in the original, versus37 ticks after the port's first roll pose.
Repeated-roll cadence and the distribution of movement within a roll still
differ; do not replace the whole roll with a guessed fixed multiplier.

The original ordinary hit reaction uses3 selectors, nominal21 ticks; the port
releases its corresponding reaction at21 ticks. The original knockdown uses4
selectors, nominal28; the port releases at26. The time spent in OS/main-loop
work must remain separate from these nominal phase counts.

## Contact geometry remains a separate audit

A middle attack misses at original x14 versus18, and at16 versus18. After
walking through real input until x17, it hits x18, dealing one unit and100
points. The port AVR fixture hits at x12 versus16. Original reaction rows also
contain explicit permitted distance entries. These facts identify different
raw-coordinate contact rules. Original sprite anchors/facing conventions must
be normalized against the port's body/weapon boxes before claiming the same
screen-space reach or directly replacing ranges. The near/far Amiga replays use
actual joystick input, never RAM position patches.

The full guard/attack matrix, invulnerability during reactions, crossing/facing
changes, and AI decision rules remain to compare. This pass does not certify
complete combat equivalence. The clearest independent next corrections are the
point awards, jump cadence/release handling and guard transitions.

## Evidence and reproduction

Eleven accepted new Amiga traces contain1176 consecutive one-field intervals.
Every sample verifies a one-count CIA-A TOD advance and scanline100/101 alignment.
They cover jump, crouch/rise, both guards, both rolls, backward walking, the
unclamped high guard and3 middle-attack distance setups. Each normal capture
holds input for72 fields and observes40 release fields; the unclamped guard
uses32+24. Saved State1 and the disk are unchanged. The probe now supports longer
release observation, optional setup input and stopping setup at a measured X.
Its previous version is preserved as `probe-before.py` in the evidence folder.

`tools/audit_other_gameplay.py` captures current host input/state/hit probes and
summarizes original traces. `tools/audit_port_hits_native.py` checks actual AVR
contact/reaction scores. Core host probes exclude renderer/poll timing and
platform hooks. Original scripts, graphics aliases, displacement words, attack
profiles and reaction rows are extracted under `original-tables.json`.
`summary.json`, `port-other.csv`, `hittrace.txt`, console logs and final PNGs retain
the detailed observations. `evidence.json` records hashes and validation scope.

No physical Amiga or Uzebox hardware was tested. No game changes, rebuild,
upload or publication occurred. Both existing deployment files remain the
single padded PackRom dependency UZEs with their embedded assets.
