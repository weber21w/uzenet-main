# Journey events and TAS accuracy (Pass88 follow-up)

Historical Pass61–65 Q8 results below are retained for context. Current stored-
number checks are documented in DAILY_SIMULATION.md and PASS88_SNOWBOUND.txt.

The then-current Uzebox release reaches the Kansas River on **April 9, 1848** with
**1,869 food**, the original inventory, and original RNG state **7f5f1357cd**
after landmark talk selection. Health is **12.4140625** versus the original
**12.4127213992**, an error of 0.0013411 from the Q8 daily arithmetic.

The continuous native check and the actual AVR UI both reproduce the original
first-leg sequence: three travel days, one rest day after repairing a wagon
tongue, and four rest days after taking a wrong trail. The previous April 4 /
1,944-food result came from omitting those five rest days and their RNG draws.

## Original ordering

`journey_events.c` replaces the old post-travel 2% lost-trail approximation.
It scans all fifteen RE entries before weather and physiology, consuming a draw
even for a zero probability. Nested rest refreshes RE before each rest day at original3160; the outer scan
resumes with the last refreshed matrix. Other event work leaves RE unchanged.
Multiple events can occur in the same day.

Delays execute the daily weather/food/health/calendar update with movement and
pace strain disabled, without recursively selecting more events. The outer
scan then resumes at its next entry. Nested rest resets the acute health
penalty, matching the original HR=0 at line 3180. Wrong-trail selection precedes
the delay draw; those rest days take effect before the acknowledgment. Wagon
repair asks the player and consumes the PART.LIB repair draw before its rest day.
Arrival consumes the original landmark talk draw before asking to look around.

`tools/build_daily_assets.py` recovers original OREGON TRAIL, PART.LIB and LF.LIB
listings and their source hashes into `data/generated/daily/`. No development
listing, reference disk, movie or firmware is required on the runtime SD card.

The departure fixture now uses original frame **3840**, before event selection.
The previous frame 4080 was already past the first fifteen event rolls and was
appropriate only for an isolated daily-physics check.

## Winter branch evidence (Pass88)

A keyboard-only original Fort Laramie winter movie supplies33 outer scans,11
nested rest days, six blizzards and a four-day snowbound delay. C and resident
AVR match all44 endpoints and probability matrices, half oxen and complete
stored numeric/RNG/inventory/actor/cache state. The source retains13096 TAS
frames and uses no guest patches. The port starts at one travel checkpoint,
then runs continuously; it preserves FLASH/EEPROM with zero programming/SPM hits.
Actual FIN probability bytes, unrounded H/1500+.01 and both rounded blizzard
water assignments are now preserved. See `../PASS88_SNOWBOUND.txt`.

## Evidence

- `python3 tools/verify_journey_events.py`: continuous production C, original
  pre-event RNG, real eight-day source trace, repair outcome, four-day delay,
  final inventory, conditions, distance, date and RNG comparisons.
- `python3 tools/compare_tas_gameplay.py --emulator /path/to/cuzebox`: actual
  new-game/store UI; original-state first-leg replay through repair, repaired
  and wrong-trail dialogs; first-river state and RNG; Barlow and original-state
  scoring. Decoded keyboard injection exercises game input, not serial transport.
- `tests/results/journey_events_native.json` and
  `tests/results/tas_accuracy/port_comparison.json`: measured results and scope.
- `port_event_10.png`, `port_event_11.png`, `port_event_18.png` and
  `port_first_river.png` under `tests/results/tas_accuracy/`: live AVR screens.

## Embedded journey executable

There are now three programs inside the single padded release: outer stage 0
for startup/store, stage 2 for the journey, and stage 1 for raft/hunting. Each
has an independent 61,440-byte application limit. The journey was split out
because the previous main program had only 176 bytes left.

The 123-byte version-4 party record carries state across rare
transitions. Pass 65 keeps hunting inside stage 2, alongside journey gameplay.
New games move from stage 0 to 2; endgame stage 1 is entered at the Dalles or
Oregon. Barlow returns to the journey once. Ordinary Back/Escape no longer
reloads the title. All code/assets remain in one `dependency=` payload; deploy
only `default/OREGON85.UZE`. See `RESIDENT_HUNTING.md` and
`EMBEDDED_ROM_STAGES.md`.

## Seasonal fruit probability (Pass 66)

Original OREGON TRAIL line 3060 sets RE(11) to `.04 * (AM > 4 AND AM < 10)`
on leg entry. The previous port recalculated it daily and awarded 20 food on
May 3 during the leg begun April 29. `OregonJourneyBeginLeg` now records the
entry month; rest, hunting and menus preserve it. New legs refresh it. The
123-byte version-4 party record preserves it across rare program transfers.
Missing entry months in older records default to their saved calendar month.

The native continuous simulation now matches Independence Rock on May 9 /
1,419 food / RNG `803e3495c7`, then South Pass on May 14 / 1,344 food / RNG
`7d137d5d5d`. Repair/rest, two illnesses and theft follow the original ordering.
Both later checkpoints retain all inventory, conditions and durations. Health
and water retain the existing Q8 rounding limits; miles differ from the original
stored float by less than 0.00001 at these arrivals.

## Historical Pass62–67 accuracy work

The gaps listed below record that period; several are resolved by later passes.
See AUTHENTICITY_BACKLOG.md for current open work.

Pass 62 extends continuous verification through both early river crossings and
April 14. See `RIVER_GAMEPLAY.md`. A complete original-input journey is not yet
verified.
Pass 64 continues through Chimney Rock and Fort Laramie, with live landmark
picture/music/mixed-input checks; see `LANDMARK_SCENES.md`. Other event branches
have source-derived selection and effects, but
retain these explicit gaps:

- Persistent graves/tomb encounters and death follow-up/party compaction.
- Half-ox strength: the wire format still holds whole oxen; an injury currently
  removes a whole ox. Zero-ox forced trading is also incomplete.
- Forced trading when a breakdown finds no spare part.
- Original cached BS/FC/OP update timing after mid-leg changes.
- Event Return-to-command behavior and persistent hazard text/IMAGE overlays.
- Signed/large water and snow ranges and exact floating-point threshold edges.

River loss/ferry/guide coverage, trade FP rounding edges, the minigame RNGs,
rendering, controls, Top Ten,
physical hardware and other existing authenticity exceptions remain. Pass 67 now verifies the observed route continuously from Independence
through Oregon and scores 1,798 from the live party. Other event branches and
exact timing remain unverified. See `TAS_CONTINUOUS_ROUTE.md`.
