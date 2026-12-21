# Original-disk roll correction — 22 November 2026

This continues docs/amiga-rom-gameplay.md. The original executable's scripts,
selector displacement table and new FS-UAE captures establish the roll phases.
The remake's many small movement steps are superseded for these states only.

| Nominal tick | Forward picture / displacement | Backward picture / displacement |
| --- | --- | --- |
| 0 | roll1 / +1 | reversed roll1 / -1 |
| 7 | roll2 / +4 | reversed roll2 / -5 |
| 14 | roll3 / +2 | roll3 / -2 |
| 21 | reversed roll2 / +4 | roll2 / -2 |
| 28 | reversed roll1 / +1 | roll1 / 0 |
| 35 | standing / 0 | standing / 0 |

Port pose IDs are11/12/13/14/16 forward,16/14/13/12/11 backward. Renderer already
flips14 and16; no new art or renderer changes are required. Total displacement
remains12 forward and10 backward, with signs reversed for the other facing.
The original forward state18 runs four phases then state25 one phase. The port
keeps its roll state through the fifth phase, then uses the existing end-roll
crossing resolver. Busy stays set until35, preventing premature neutral input.
Existing roll-to-kick/front attack handoffs are retained, not newly certified.

The original assigns attack profiles9/10/11 to selectors36/37/38. Forward roll
now emits one contact pulse at7,14,21 instead of two pulses during the old middle
picture. Neutral weapon coordinates update after displacement; holding rows
reset the weapon and do not repeat displacement or sound. Roll sound occurs
at phase14, matching the original script's command8. Backward roll has no attack
profiles. Existing ground reach/body conventions and crossing behavior remain;
this is not a replacement of the full original collision matrix.

## Evidence and limits

New captures are build/amiga-roll-fix/forward and back, with112 verified one-field
intervals total and automatic picture captures. original-summary.json records
transitions. Backward starts at16 and reaches6, demonstrating full unconstrained
travel10 rather than the previous boundary-clamped capture. Forward starts10;
its later movement meets the opponent, so its observed travel9 must not be used
as unconstrained travel. The displacement table and preceding far-start capture
establish12. Observed OS/main-loop stalls are separate from nominal seven-tick
script phases; no global speed multiplier was introduced.

Original attack profiles9..11 and raw reaction bytes are saved in
original-roll-profiles.json. Ordinary standing reactions17/18 select knockdown
state26 with0 points and0 health change. The port retains those trip semantics.
All three profiles also exclude hurt selectors29/30 and knockdown76..79,
corroborating the previous recovery protection with all12 attack profiles.

Now corrected in amiga-roll-air.md: profiles9/11 against original airborne selector56 use
reaction1 (ordinary hit,100 points,one health unit). The port now distinguishes these descending-jump contacts. Full target/profile matching remains
pending, along with normalized contact distances, guard coverage, crossing and
AI. Do not claim complete roll combat equivalence from phase tests alone.

## Implementation and budgets

Overrides live in tools/amiga_rom_gameplay.py; independent facts in
 data/amiga-rom-rolls.json and tests/check_rom_rolls.py. Existing generator entry
points and PackRom dependency packaging are unchanged. Frozen references and
user PNG inputs are preserved. No canonical-state/network snapshot expansion.

Final static SRAM3634 (32 fewer bytes), because actor timeline caches decrease
from113/112 to79/104 bytes. SPI130614 reserved,458 free (312 fewer reserved bytes).
Flash remains61348 full /58716 public, leaving92 /2724 bytes. Each padded UZE is
325293 bytes, containing the whole asset dependency. Only BARBARIN.UZE or
BARBCENS.UZE is needed for deployment, retaining its filename.

Final validation evidence is under build/amiga-roll-fix/verified; HANDOFF.md
records exact hashes/results. Tests compare every phase, displacement, contact
pulse and sound for both actors and facings, then run the actual packaged AVR
ROMs, resident music/assets, timer/SPI checks and private network synchronization.
Emulator/instruction-model evidence is separate from hardware; no hardware
verification was performed during this pass.

Final runs all passed:288 independent roll states covering both actors/facings,
2,642,784 full logic comparisons, and existing movement/combat/recovery tests.
Each packaged AVR:192 noncombat/roll states plus36 targeted trip/recovery states,
274 attack states and8 scored contacts. The trip probe confirms0 health loss,
0 points and unchanged recovery start despite later roll contact pulses.
Both editions pass16 combat/32 corpse fixtures,1200music fields/128 exact music
parameter frames,zero music/SFX underruns or gameplay SD reads. Observed stack
clearance169 full/190 public. Byte-exact resident assets;5 matched two-console
room checksums with pause/sync; UART19831/timer3640 cases;18/17SPI clocks.
Final native JSON hashes match verified/editions.json.
