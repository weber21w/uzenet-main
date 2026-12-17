# Hunting follow-up — Pass90

All7500 original idle/armed/moving hunt ticks now match the actual resident AVR
hunter/actor/projectile/ammo/meat/kill/RNG state and final results, with one
initial hunt seed and no later state corrections. Accepted logical inputs are
injected at the control boundary; physical key timing is separate. All three
complete hunts have zero programming/SPM hits and unchanged FLASH/EEPROM.

The original draws without a main-loop VSync wait; the user accepts approximate
hunting raster/instruction timing. Port1464-field scheduling remains, versus
source1463/1454/1539 for these hunts. Main-game startup seed-clock equivalence
is not closed by this acceptance. Fresh original shooting observations preserve
all5000 tick states, cycles, fields and HGR hashes. No speaker-state edges are
observed; headless PCM/physical audio are not certified. A normal three-hunt
mixed-input/pause/abort regression also passes. Runtime bytes remain Pass88/89.
See ../PASS90_HUNTING.txt and RESIDENT_HUNTING.md for exact scope.

# Rare river follow-up — Pass89

Nine new input-only original variants and actual resident AVR histories close
the named shallow/wet/muddy/rejection/ferry-loss capture gaps. All126 menu states,
result/compaction endpoints and1808 individual animation RNG draws match. No
later port state injections, programming/SPM hits or FLASH/EEPROM changes occur.
The original prefixes remain byte-identical in low RAM. Source invariants show
rough fording and guided fording unreachable in ordinary play;16 explicitly
synthetic original50120→50125 cases verify ferry trouble with no loss.

Production/release bytes remain identical to Pass88. The earlier continuous TAS
route result (July9,1798 points) applies to that identical binary; it is not
rerun in Pass89. See `../PASS89_RARE_RIVERS.txt` and RIVER_GAMEPLAY.md for distinct
natural/synthetic/reachability scopes. Full arbitrary-history1:1 remains unproven.

# TAS gameplay comparison — snowbound follow-up Pass88

A complete keyboard-only original winter branch travels from Fort Laramie to
Independence Rock, December2,1848→January15,1849. Production C and actual resident
AVR match33 outer days and11 nested rest days, including six blizzards and a
four-day snowbound recovery. Full stored numeric/RNG/inventory/actor/cache state,
half oxen and all44 observed probability matrices match. Native preparation
checks independently cover217 rest days. This fixes probability literal/FAC
precision, blizzard water assignment rounding and nested-rest RE refresh.

The source boots the unmodified verified core/disks, retains13096 original TAS
frames and changes only keyboard inputs. All53641216 prefix low-RAM bytes match.
Port runs use labeled initial checkpoints, with no later injection inside the
rest/travel windows. Actual AVR travel preserves all FLASH/EEPROM with zero
programming/SPM hits. Presentation clocks are excluded. Full parity remains
unproven; raft timing is unchanged. Release SHA256:
`71a61478249e120590aa26d5f9768fbd604e8594641b504892c0c6cf3cc345af`. See `../PASS88_SNOWBOUND.txt`.

# TAS gameplay comparison (Pass 67; survival follow-up Pass87)

Latest survival follow-up: Pass87 fixes a parsed .8 literal-extension mismatch
in fatigue on day232 of a new original winter sequence. Production C and actual
resident AVR match536 complete/terminal day endpoints from two original keyboard-
only runs:150-day starvation and386-day winter/year-rollover/medical-death play.
All10 removals,21 medical follow-ups and80 snow days are included. Comparisons
start at one labeled initial rest checkpoint per case, with no later injections.
1058 isolated original-ROM literal cases also pass. Original travel events and
snowbound winter movement are outside these rest cases; full parity is unproven.
A fresh actual continuous original-route comparison on the rebuilt UZE also
reaches July9,1848, five survivors,524 food,$853.20 and1798 points, with12
landmark/music/mixed-control checks and no later state/RNG injections. Resident
journey programming/SPM guards pass. The Pass87 UZE SHA256 was
`12ac0a0370197147ea426db18957e0dd72efb07467c494065b1e3c25c078f032`.
Raft timing is unchanged. See `../PASS87_SURVIVAL.txt`. Earlier Q8 numeric
figures in the historical Pass67 table/narrative below are retained as history;
current stored-number verification is described in DAILY_SIMULATION.md.

Previous branch follow-up: Pass86 verifies four complete alternate original river
crossings: failed Kansas ford, six-day ferry, Green ford with four drownings,
and failed Green float after nine camp days with one drowning. Original movies
retain TAS prefixes and change only keys; C and actual resident AVR menus match
numeric/inventory/RNG/name/condition/cache state. All678 animation draws match.
Port runs use initial crossing checkpoints, with no later injections. Production
code/release bytes remain Pass85; no timing changes. See `../PASS86_RIVER_BRANCHES.txt`.

Previous gameplay-rule follow-up: Pass85 corrects arrival-category occupation
scaling and half-ox rounding. Production C matches all 10,504 category values
and totals from 1,313 original END/WIN instruction cases; three actual AVR score
pages and terminal saved scores/ratings also match. The original TAS total stays
1,798. A fresh score-observed original replay preserves all 124,755,968 low-RAM
bytes. These are bounded numeric-rule checks; general gameplay parity remains
unproven. Raft presentation timing stays at the accepted best effort, with no
retiming or renderer redesign. See `../PASS85_SCORE_RULES.txt`.

Previous raft follow-up: Pass 84 restores900's final river picture and pre-disk
gate. A fresh controller-only original normal landing, the original missed
landing and nine labeled boundaries match 11 native images/DPB/cycle endpoints.
AVR checkpoint error is below 1.119 source fields; 33000 disk reads and WIN
startup/presentation remain unproven. See `../PASS84_RAFT_LANDING.txt`.

Earlier follow-up: Pass 83 measures the complete 960 glide through 900, with
3,593 native frame/DPB/cycle matches and171 matching AVR frames across all 18
positions. The final gate is within 0.520 source fields in the tested cases.
Normal 900 loading/arrival and full-frame parity remain unproven; see
`../PASS83_RAFT_GLIDE.txt`.

Earlier follow-up: Pass 82 extends measured preparation, progressive drawing,
input gating and restoration to missed landings, with 2,048 labeled source
boundaries and 1,313 matching intermediate HGR images. Clocks remain calibrated;
see `../PASS82_RAFT_MISSED.txt`.

Earlier follow-up: Pass79 restores the collision dialog construction and
first-input gate. Pass81 also matches all 316 original drawing-stage checkpoints
in production C and actual AVR, revealing collision dialogs progressively with
assembly glyph writes. Source-stage timing remains calibrated, and transient
pixels inside each native batch remain unproven; see `../PASS81_RAFT_PROGRESS.txt`.
Pass80 reproduces final dialog framebuffers: 14 original
collision dialogs, one missed landing and 4,096 source text boundaries match
production C across 31,572,480 HGR bytes. See `../PASS80_RAFT_DIALOG_PIXELS.txt`,
`../PASS79_RAFT_DIALOG.txt` and `AUTHENTICITY_BACKLOG.md` A023 for evidence and
remaining timing/progressive-presentation limits. At Pass84, menu/journey
executables and the asset prefix remained byte-identical to Pass78. Pass85 changes
menu/raft scoring while retaining the journey and assets; prior route/trade
evidence carries forward for those unchanged components. This does not turn the
semantic TAS comparison below into frame-accurate playback.

The supplied TAS now runs to completion in the original 1.10.0 Virtu core with
verified game/firmware identity. The original result is **July 9, 1848, five
survivors, 1,798 points**. Two runs reproduce the same recorded state and video.
Setup and reproducible commands are in `TAS_REFERENCE.md`.

The observed route now matches continuous departure-to-Oregon semantic
checkpoints. **General game and frame/timing equivalence remain unverified.** The checks below compare
semantic milestones rather than replaying timed Apple-II key frames into
Uzebox. The release under test is the Pass 67 verified single-file UZE (byte-identical to Pass 66):
`57ebaf72f7634343541e8afab221fa16ec9093cde362ef4cdf4a7cb0e0da9b6e`.

| Check | Original | Port | Result |
| --- | --- | --- | --- |
| Initial supplies | 8 oxen, 9 clothing, 0 bullets, 3 of each spare, 1,989 food | Same | Match through real startup/store UI |
| Cash after purchases | $862.20 | $862.20 | Match |
| Departure month/day | April 1, 1848 | April 1, 1848 | Match |
| Route distances/MD/destinations | 19 live LM() rows | Same 19 rows in linked FLASH | Match |
| First travel day, grueling/filling | 40 miles; food 1,974 | Same | Match from identical starting state |
| First travel day, health | 6 | 6 | Match |
| Kansas River arrival | April 9; 1,869 food; health 12.4127 | April 9; 1,869 food; health 12.4141 | Date/inventory/RNG match; health error 0.00134 |
| Kansas River crossed | April 10; 1,854 food; RNG `803ca3eca0` | Same | Match from continuous departure state |
| Big Blue arrival | April 12; 1,824 food; RNG `807e78f9dc` | Same | Match from continuous departure state |
| Big Blue crossed after camping | April 14; 1,794 food; RNG `8013223797` | Same | Match from continuous departure state |
| Trade attempt | 205 bullets for a wheel; no offer at spare capacity; four RNG draws | Same | Match in actual UI |
| After trade rest day | April 16; 1,764 food; RNG `80228237bd` | Same | Match without movement |
| Fort Kearney | April 19; 1,719 food; 304 miles; RNG `801e9b93ad` | Same | Continuous match; health error 0.00348 |
| Mary at Fort Kearney | Typhoid; five days remaining | Same | Match |
| Chimney Rock | April 26; 1,614 food; 554 miles; RNG `806fb9a890` | Same | Continuous match |
| Fort Laramie | April 29; 1,569 food; 640 miles; RNG `7f67182d7d` | Same | Continuous match |
| Independence Rock | May 9; 1,419 food; RNG `803e3495c7` | Same | Continuous match across April/May |
| South Pass | May 14; 1,344 food; RNG `7d137d5d5d` | Same | Continuous match through theft |
| Green River crossed | May 18; 1,284 food; RNG `80548cb292` | Same | Continuous match |
| Fort Hall | May 25; 1,179 food; RNG `7d763e6d95` | Same | Continuous match |
| Snake River crossed with guide | June 14; 879 food; four clothing; RNG `80535e3eae` | Same | Continuous offer/payment/float match |
| Fort Boise | June 19; 804 food; RNG `802de012f2` | Same | Continuous match |
| Blue Mountains | June 27; 704 food; RNG `7f6b7ccb65` | Same | Continuous match |
| The Dalles | July 4; 599 food; RNG `7e344ba652` | Same | Continuous match |
| Continuous Oregon arrival | July 9; five survivors; 524 food; $853.20; RNG `8025aadc99` | Same | No later snapshot injection |
| Score on continuously played party | 1,798 | 1,798 | Production score and actual UI |
| Resident journey through The Dalles | No program reload | Zero programming/SPM hits; unchanged FLASH/EEPROM | Guarded |
| Landmark pictures/music | Fort Kearney through The Dalles, twelve stops | Original art; music plays/stops | Live art bytes and audio verified |
| Mixed input | Keyboard Y opens pictures; joypad Start closes | Both active | No input-mode switch |
| Barlow toll for eight oxen | $9.00 | $9.00 | Match |
| Barlow cash transfer | $862.20 → $853.20 | Same | Match through actual child/parent handoff |
| WIN score on the original arrival state | 1,798 | 1,798 | Match in production C and displayed port score |
| Default other party names | Sara, Mary, Beth, John | Same | Match |
| Initial journey RNG state | `7c1a00ca79` | Same | Match through actual setup |

## What was exercised

`tools/compare_tas_gameplay.py` boots the real release in isolated CUzeBox SD
directories containing only `OREGON85.UZE`. Initial purchasing runs through the
actual new-game and store UI. Keys are injected at the keyboard driver's decoded
buffer boundary; this exercises game input handling, not the physical keyboard
serial transport. The four other names are explicitly entered to keep commerce input consistent
after verifying the matching defaults. Port naming prompts require
extra interaction, so this is not identical movie-input playback.

Travel starts from the original departure state through the existing validated
party checkpoint. Rations/pace numbering is converted from original 1-based to
port 0-based values. Original floating-point water and health are quantized to
the existing wire format. The five-byte original RNG state is restored from the corresponding original
snapshot. Generator transitions and 99 isolated weather decisions now match,
and the first two legs/crossings now preserve event and animation call ordering. Pass 67 verifies the observed route continuously through Oregon; exact
movie timing and unobserved branch equivalence are not asserted. The old
byte RNG field remains for the minigame adaptations.

Pass 59 implements the daily health/weather/food/water/snow/movement equations.
The first-day health discrepancy is closed in the live ROM. Independent checks
of all 99 original daily updates show individual arithmetic errors below 0.004
when supplied the recorded weather/event inputs. Rest now also advances food,
health and conditions. See `DAILY_SIMULATION.md` for source evidence and scope.

Pass 61 connects the original fifteen-entry event scan before weather and
physiology. The first leg now reproduces a successful wagon-tongue repair with
one rest day and a wrong trail with four rest days. Both the native production
C check and the actual AVR dialogs reach April 9 with 1,869 food, the original
inventory and exact RNG state `7f5f1357cd` after the landmark talk draw. Health
12.4140625 differs from the original by 0.0013411. The fixture uses original
frame 3840, before the event rolls. See `JOURNEY_EVENTS.md` for source order,
evidence and remaining branch limitations.

Pass 62 continues the same emulated party through the Kansas float, the second
travel leg, a camp day at Big Blue, and its float. Date, food, inventory, miles
and RNG match at every checkpoint. The final checkpoint is April 14 / 1,794
food / RNG `8013223797`. No state or RNG is replaced between departure and
these checks; health/water retain small Q8 differences. Checkpoints represent
semantic milestones, so prompt/route-preparation state is not compared as an
entire wire record.

CROSS.LIB uses the main RNG while filling its banks. Omitting those calls was
the next divergence. The production animation now calculates the source bank
strokes and coordinates; all 912 animation RNG transitions across the original
TAS's four crossings match. All four float resolutions match independently from
original inputs, including the guided factor at Snake River. See
`RIVER_GAMEPLAY.md` for coverage, commands and remaining branches.

Pass 63 extends the same party through Mary's typhoid, the next command
interruption and the original no-offer trade. The trade consumes its original
four draws, then a rest day even though no inventory is exchanged. It reaches
April 16 / 1,764 food / RNG `80228237bd`, with no movement and the illness
reduced by a day. Continuing to Fort Kearney matches April 19 / 1,719 food /
304 miles / RNG `801e9b93ad`, all inventory, conditions and durations. Health
is 48.0078125 versus 48.0043329746. See `TRADE_GAMEPLAY.md` for native and actual
UI evidence, source arithmetic and limitations.

Pass 64 extends this continuous party through Chimney Rock and Fort Laramie.
The final checkpoint matches April 29 / 1,569 food / 640 miles / RNG
`7f67182d7d`, inventory and condition/duration fields. The check opens all three
landmark pictures using keyboard Y and closes them using joypad Start. It
compares the original 6,400 art bytes above the caption, verifies music and
silence on exit, and confirms that looking around preserves the entire party
record. The caption/date/continue overlap is fixed. See `LANDMARK_SCENES.md`
for controls, data provenance, verification scope and physical-hardware limits.

Pass 65 moves hunting into the journey executable and removes repeatable title
reloads from Back/Escape. Event/help text moves into the appended resident data
blob to fit the engine. The hunting background reader now consumes its buffered
tail correctly. Native stream checks, repeated live hunts guarded against
bootloader/SPM execution and full FLASH/EEPROM comparisons cover this change.
The continuous Fort Laramie and landmark checks are retained. See
`RESIDENT_HUNTING.md` for flash boundaries and verification scope.

Pass 66 freezes the fruit probability at leg entry, following original line
3060. An April leg stays fruit-free when May begins, removing an incorrect
20-food event. The same continuous party now reaches Independence Rock and
South Pass with the original dates, inventory, conditions/durations and RNG.
The repair/rest and two illnesses on the mountain leg and clothing theft before
South Pass are included. Five original landmark pictures/music/mixed controls
are exercised. Version 4 appends the entry month in 123 bytes; old records
migrate with the saved calendar month because their entry month was not stored.

Pass 67 continues the original departure party through Green River, Snake
River's two-clothing guide offer/float, Fort Boise, Blue Mountains, The Dalles,
real Barlow payment and the last travel leg. It matches July 9 / five survivors /
524 food / $853.20 / RNG `8025aadc99` and scores 1,798 from that live party.
Arrival health is 70.59375 versus 70.5899533331. The run checks twelve landmark
pictures/music/mixed controls. Programming/SPM guards and full FLASH/EEPROM
comparisons protect the entire journey through The Dalles. No game-code change
or additional ROM space was needed. See `TAS_CONTINUOUS_ROUTE.md`.

The separate Barlow comparison still seeds the original pre-payment state and
compares every returned wire byte. The separate arrival-state score/UI checks
remain regressions alongside the new continuous run.
The original total derives from 1,500 people + 50 wagon + 32 oxen + 18 spare
parts + 8 clothing + 0 bullets + 20 food + 170 cash, with banker multiplier 1.

Sixteen original landmark stops are retained, including the South Pass shortcut
and direct Blue Mountains-to-Dalles branch. The movie does not take Barlow's
alternative raft scene. All four floats and the observed Barlow route are now
compared continuously; other routes and loss branches remain unverified.
UI text/geometry, artifact color and the missing Top Ten insertion flow retain
the existing A001/A003/A005/A007 exceptions. Hardware remains untested.

## Evidence and next accuracy work

- `tests/results/tas_accuracy/replay_manifest.json`: exact original identities
  and capture hashes.
- `determinism.json`: identical frame/state/video observations across runs.
- `original_tas_baseline.json`: original route rows, named fixtures, sixteen
  landmark arrivals and final handoff/score.
- `port_comparison.json`: per-check MATCH/DIFFERENT results, tested UZE hash and
  explicit scope/seed limitations.
- `original_30458.png` / `port_score.png`: visible scoring comparison.
- `port_first_river.png`: matching April 9 arrival/1,869 food.
- `port_event_10.png`, `port_event_11.png`, `port_event_18.png`: actual first-leg dialogs.
- `journey_events_native.json` in the parent results folder: continuous first-leg C check.
- `river_game_native.json`: four original floats, 456 bank strokes/912 RNG transitions, and continuous early crossings.
- `trade_game_native.json`: original trade and rest day, source boundary cases and continuous progression through Oregon and production scoring on that party.
- `port_mary_typhoid.png`, `port_trade_unavailable.png`, `port_fort_kearney.png`: live illness/trade/arrival evidence.
- `port_fort_kearney_landmark.png`, `port_chimney_rock_landmark.png`, `port_fort_laramie_landmark.png`, `port_independence_rock_landmark.png`, `port_south_pass_landmark.png`: actual landmark pictures with music and mixed-input checks.
- `port_snake_guide_offer.png`, `port_green_river_crossed.png`, `port_snake_river_crossed.png`: later river/guide checks.
- `port_continuous_arrival.png`, `port_continuous_score.png`: July 9 arrival and 1,798 points from the live party.
- `port_kansas_crossing.png`, `port_kansas_crossed.png`, `port_big_blue_arrival.png`, `port_big_blue_crossed.png`: live river evidence.

Pass 60 implements Applesoft-compatible RND and verifies all 2,362 observed
transitions. Pass 61 verifies the first leg's event sequence; Pass 62 verifies
both early crossings and the connecting leg. Pass 63 extends the continuous
comparison through illness and trade to Fort Kearney. Pass 64 continues through
Chimney Rock and Fort Laramie, including their pictures/music. Pass 66 extends
to Independence Rock and South Pass, fixing seasonal fruit selection across
April/May. Pass 67 continues through Oregon, including all four floats, the
guide offer, Barlow and scoring. Unobserved event/route branches, trade FP
rounding edges, river loss/ferry coverage,
death follow-up, half-ox strength, tombs and forced spare-part trading remain
priorities. All programs/assets remain in one UZE. Prior reports are retained
under `tests/results/pass66/`, `tests/results/pass65/`, `tests/results/pass64/` and earlier archives.
