# River gameplay verification — Pass 89

Pass89 closes the named rare river-outcome gaps with three distinct kinds of
evidence: full input-only original histories, a source/data reachability argument,
and explicitly synthetic execution of the original zero-loss ferry statement.
Production gameplay and release bytes remain Pass88; nothing is chainloaded for
crossing/rejection/camp/menu actions. Full arbitrary-history parity is unproven.

| New input-only original history | Confirmed outcome |
| --- | --- |
| Kansas, five camp days, ford | Wet supplies; one additional rest day |
| Kansas, seven camp days, ford | Successful dry crossing |
| Kansas, seventeen camp days, float | Accepted at1.5 feet; zero-probability outcome still consumes its draw |
| Big Blue, four camp days, ford | Muddy crossing without getting stuck |
| Big Blue, five camp days, ford | Stuck in mud; one additional rest day |
| Kansas, eighteen camp days | Float and ferry reject1.4-foot water with no RNG/day/inventory cost, then ford succeeds |
| Kansas, decline ferry then float | Offer consumes one draw; refusing changes no money/date/inventory |
| Green, twenty camp days, ferry | Four-day wait; loss of two oxen, axle, three tongues and489 food |
| Green, thirty-eight camp days, ferry | Four-day wait; supply/ox losses, one drowning and original TOMB swaps |

C and resident AVR match all126 river-menu states and all animated/result/
compaction endpoints, including exact stored health/water/snow/fatigue/miles,
weather/RNG, inventory/cash, names, conditions/durations and cached factors.
All1808 individual animation draws match across904 strokes. All nine AVR runs
hit zero programming/SPM guards and preserve65536 FLASH/2048 EEPROM bytes.
Original movies retain5556/7535/17595 supplied TAS frames. Every low-RAM prefix
byte matches the original full replay; all subsequent changes are keyboard
inputs. Port runs start at labeled river checkpoints with no later injection.

## Complete outcome classification

| Outcome codes | Evidence |
| --- | --- |
|0 success;1 muddy safe;2 mud stuck;6 wet supplies;8 shallow float;9 safe float;11 ferry closed;13 ferry loss | New natural histories and actual AVR menus |
|7 deep-ford loss;10 float loss;12 safe ferry | Pass86 complete original/AVR crossings |
|3 rough safe;4 rough loss;5 rough no-loss | Unreachable in normal play; source/data invariant checked, synthetic composed-ROM cases retained |
|14 ferry trouble with no loss | Sixteen original full50120→50125 synthetic post-wait cases, three CPU status starts each; production C matches |

The source restricts departures to March..July, initializes AR=7-month+RND and
has only nonnegative-preserving water updates. The only RB2 rivers have base
depths20 and6 feet; rough fording requires depth<2.5. The guide exists only at
the6-foot-base Snake River and chooses fording only at<=2.4. Those paths cannot
be reached by ordinary input histories. They remain implemented for synthetic/
edited states. This is a source-level reachability argument, not a new playthrough.

The zero-loss ferry cases keep original RIVER statement/ROM instructions intact,
start at50120 after the separately verified payment/wait setup, and supply an
explicit one-person/half-ox/empty-supplies state and selected RNG seeds. They
execute all original supply/drowning/ox subroutines before checking the actual
"nothing lost" message. They are synthetic rule inputs, not16 natural games.
The native zero-day helper isolates this post-wait slice; actual ferry menus
still offer and execute normal2..6-day waits. See `../PASS89_RARE_RIVERS.txt`.

## Previous full branch histories (Pass86)

The supplied TAS's four successful floats match the production rules and its
observed route continues through Oregon. Pass86 adds four complete alternate
original crossings, including losses, waiting and drowning. Full gameplay
parity across all possible branches is still unproven.

| Original keyboard-only variant | Confirmed outcome |
| --- | --- |
| Kansas ford | April9; one ox, three wheels and833 food lost; five survivors,1036 food |
| Kansas ferry | Actual six-day,$5 offer; April15; five survivors,1779 food |
| Green ford | May17; all eight oxen and four members lost; one survivor,1269 food |
| Green float after nine camp days | May27; two wheels,365 food and one member lost; four survivors,784 food |

These original variants boot the hash-verified disks/firmware in the unmodified
Virtu1.10 core. Their first5556/17595 input frames retain the supplied TAS exactly;
all recorded low-RAM bytes in each prefix match the existing full original
replay. Subsequent changes are only keyboard choices/acknowledgments, with no
RAM/code/RNG patches or savestate starts. See `../PASS86_RIVER_BRANCHES.txt`.

## Rules and numeric state

`river_game.c` implements original RIVER.LIB rules for fording, floating,
ferries and guided crossing factors. The UI invokes these production functions.
Listings and hashes are under `data/generated/daily/` from the project root.

- Authoritative simulation values and river speed retain the original stored
  five-byte Applesoft numbers and expression-node rounding. Q8 fields are only
  mirrors for display/legacy compatibility; earlier Pass62 Q8 tolerances are
  superseded by the later exact arithmetic implementation.
- Depth rounds to tenths and width truncates to whole feet. Geometry is frozen
  before a crossing's rest/ferry wait; camping returns to the menu and recomputes it.
- Zero/negative-probability rolls consume their original draws. Empty supply
  checks also draw because Applesoft AND evaluates both operands.
- Floating consumes a rest day before its outcome roll; shallow rejection
  consumes neither a day nor a draw. Accepted ferries charge$5 and execute the
  offered wait. All use the original daily engine under river medical suppression.
- Supply/oxen losses and drowning follow source call order. Drowning initially
  marks conditions -2; result acknowledgment then performs TOMB's name/condition/
  duration swaps. Swapped-in drowned members are processed, and pre-crossing
  cached factors remain unchanged at this boundary.

The Pass86 native tests match all four captured branches: geometry, date, food/
cash/items, full stored health/water/snow/fatigue/miles/remaining, weather, RNG,
population, all names/conditions/durations and cached clothing/speed/food/ration
factors. All nine camp-menu states match; the ferry's six waiting days and the
float's additional rest day are executed by the original game in these captures.
This replaces a composed-port-rest oracle for these particular branch tests.

Original food bookkeeping has two temporary representations: losses update I(8)
before line3505 copies it to PF. Fixtures explicitly compare I(8) during loss/
animation and synchronized PF at the separate actual returned-state capture.

The existing1536 expression/boundary cases still cover additional combinations,
including half oxen and rejected/rare outcomes. They remain synthetic composed
cases rather than1536 complete original games.

## Crossing animation advances the gameplay RNG

CROSS.LIB shares the primary Applesoft stream. The source calculates unused
ripple coordinates on every bank stroke even though it never calls50100.

- Successful crossing:53 right-bank plus61 left-bank strokes;228 draws.
- Failed ford:53 first-bank plus22 recovery strokes;172 draws.
- Failed float/ferry:53 first-bank strokes;106 draws.

All678 individual original RNG results across317 new branch strokes match the
actual production calls. First-bank and completed-animation endpoints also
match. Existing four successful TAS floats contribute912 independently captured
matching animation transitions. Final seed comparisons alone are not used as
proof of the new per-draw checks.

Bank endpoints/colors follow CROSS.LIB; exact Apple-II line rasterization,
IMAGE alignment, framing, per-field input and animation cadence remain A001/
A021 presentation differences. Foreground SPI drawing stays render-disabled.
Raft presentation timing is a separate accepted best-effort adaptation and was
not changed in this pass.

## Previous AVR verification and release (Pass86)

`test_river_branches_emulator.py` boots the release in isolated emulator SD
folders containing only OREGON85.UZE. Each labeled initial river checkpoint then
runs through real menus, keyboard choices, joypad acknowledgments, camp/ferry
waits, animation, loss display and drowning compaction without later state writes.
A disassembly-derived breakpoint observes the result-return boundary before
starting another leg and refreshing travel factors.

All four actual AVR states match the original numeric/name/condition/cache
endpoints. Programming-request/SPM guards record zero hits; all65536 FLASH and
2048 EEPROM bytes remain unchanged. Screenshots and reports are archived in
`tests/build/parity-river86/` from project root. These checks cover complete
crossings, not four new departure-to-Oregon port runs or physical hardware.

No production change was needed. Executables/assets remain byte-identical to
Pass85; deploy only the single padded `default/OREGON85.UZE` using packrom
`dependency=`. Intermediate movies, snapshots and fixtures are development-only.

## Reproduction and remaining work

```sh
make -C default preflight
python3 tools/verify_river_branches.py
python3 tools/verify_rare_rivers.py
python3 tools/verify_ferry_no_loss.py
python3 tools/verify_river_reachability.py
python3 tools/test_rare_rivers_emulator.py --emulator /path/to/cuzebox
python3 tools/test_river_branches_emulator.py --emulator /path/to/cuzebox
```

Optional original replay/fixture regeneration is documented in
`../PASS86_RIVER_BRANCHES.txt`. Routine fixture checks need no original firmware.

The named river outcome paths now have the classified evidence above. Broader
control/guide/loss combinations and arbitrary full input histories are not
exhaustively certified. The zero-loss ferry remains a synthetic original-source
check rather than a natural full crossing. Winter/rest/death follow-ups are in
DAILY_SIMULATION.md. Further complete-route comparisons can strengthen coverage. Text/layout,
artifact colors, animation timing and physical Uzebox/Uzenet testing remain
separate from the verified numeric rules above.
