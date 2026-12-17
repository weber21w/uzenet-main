# Daily simulation — Pass 88

The journey executes the original daily equations, primary RNG and cached-factor
boundaries in resident production code. Its numeric simulation uses stored
five-byte Applesoft values; Q8 fields are display/migration mirrors. Earlier
Pass59–65 Q8 drift figures are historical and no longer describe the current
engine. Normal native checks match all693 numeric outputs across99 original
TAS days, plus original-ROM weather/event boundary cases.

Pass87 adds two continuous original keyboard-only rest sequences through medical
party death. It also corrects a parsed-literal rounding gap that the longer
winter sequence exposed. See `../PASS87_SURVIVAL.txt` for hash-bound evidence.

## Original snowbound travel (Pass88)

The complete original Fort Laramie winter branch includes217 preparation rest
days,33 outer travel days and11 nested rest days. Six blizzards and one four-day
snowbound delay end at Independence Rock on January15,1849, food724, RNG80294f3585.
Native production C matches both separately seeded continuous windows; actual
resident AVR matches the44 travel/rest endpoints and44 probability matrices
from one December2 travel checkpoint. No later state injection occurs.
All numeric/actor/cache/RNG state and half oxen match; source temporary rest
P=0/D=0 is normalized. FLASH/EEPROM stay unchanged with zero programming/SPM hits.
These are Fort Laramie-region winter rules; other mountain climates remain open.

Source3160 runs during each nested rest day, refreshing RE before weather with
original temporary D=0. The outer scan resumes with the last refreshed matrix.
The shared foreground matrix replaces the former caller-stack matrix; it fits
existing HGR alignment padding, leaves total SRAM unchanged and saves75 stack
bytes. This also saves enough flash to fit the corrections without chainloading.

Original FIN stores .007/.01/.02/.03/.04/.06/.003 differently from nearest host
binary constants. Tables now use actual original FIN bytes. Source H/1500+.01
retains the division FAC extension until addition. The regenerated480-case
original-ROM weather/event oracle matches7200 thresholds and480 weather/RNG
results, including these literal and intermediate rules. In10602 a blizzard
executes AR=AR+1 then AR=AR-1; both assignments round. The port now preserves
both instead of canceling them algebraically. See `../PASS88_SNOWBOUND.txt`.

## Original survival sequences

Both original movies retain9275 supplied TAS frames, then use only ration/rest
choices and SPACE acknowledgments. They boot the hash-verified disks/firmware in
the unmodified Virtu DLL, with no guest RAM/code/RNG patches or savestates. Every
one of37990400 low-RAM prefix bytes matches the existing original full replay.

| Sequence | Original outcome |
| --- | --- |
| Filling rations, repeated rest |150 daily attempts; food exhausted August12,1848; five deaths September1/4/6/9/11 |
| Bare-bones rations, rest through winter |386 daily attempts;80 days with positive snow;1848→1849 rollover and28-day February; food exhausted April6,1849; five deaths April22/26 and May1/3/5 |

The final death interrupts each last day's tail. There are534 fully completed
updates plus two terminal partial days,21 medical follow-ups and10 removals.
Production C matches full stored numeric state, weather/RNG, calendar, food/
cash/items, names, conditions/durations, population and cached factors at each
of the536 endpoints. Port comparisons start from a labeled initial rest
checkpoint and do not inject later state. These are rest sequences in the early
trail climate region; snowbound travel and all mountain winter branches remain
outside this coverage.

## Parsed literal precision

Original3225 evaluates `FS+.8`. CHRGET/FIN supplies .8 as exponent$80,
mantissa$CCCCCCCC, extension$80. Rounding that literal to five bytes before the
addition changes some low fatigue inputs. On winter day232, the old result was
$804CCCCCE7 while the original stored$804CCCCCE6, a difference of about2.33e-10.
The corrected bad-fatigue path retains the literal extension until the sum is
stored. A separate1058-case untouched-ROM arithmetic fixture exercises this
actual production path;132 cases disagreed with the old rounded-literal path.
This does not certify every other parsed-literal expression.

The equivalent FAC loader now packs stored bytes directly, retaining all sign/
zero/exponent/extension semantics while reducing its journey-linked function
from156 to78 bytes. Existing8992 original-ROM arithmetic primitives,4096 chain
operations and2057 numeric text conversions pass. No approximation or host
floating-point arithmetic enters the runtime.

## Daily rules and state

The engine follows original650/660,3200–3255 and29000/29004:

- Monthly/region climate, retained precipitation, weather refresh and heavy
  precipitation consume the original five-byte RNG in source order.
- Illness durations, health exposure, food/rations/starvation, fatigue and
  supplied acute-event health are updated in original expression order.
- Rain, snow, decay and thaw retain stored-number rounding. Movement includes
  the original illness/oxen/pace/snow factors and near-landmark snap.
- Rest suppresses movement/pace strain, advances calendar/food/physiology and
  runs the original medical follow-up when health exceeds139. River rest sets
  originalW1 suppression; ordinary rest does not.
- Medical deaths cap health105, swap names/conditions/durations and refresh
  cached factors with original rest-time P=0. River drowning's direct TOMB calls
  intentionally retain the prior factors, as separately checked in Pass86.

Original4505 temporarily uses P=0 andD=0. Native rest retains selected pace and
remaining distance; checks normalize these temporary source fields, assert
native pace/distance unchanged, and compare restored originals at block return.
The final medical day stops before calendar completion when nobody survives.

Party wire version5 is165 bytes. Its six authoritative five-byte simulation
values, cached factors, primary RNG, conditions and inventory survive validated
chapter handoff. Older version1–4 checkpoints migrate through the existing
CRC-protected handoff envelope. Missing old fields initialize through documented
migration behavior; such checkpoints cannot recover data they never stored.

## Verification and release

```sh
make -C default
python3 tools/verify_daily_sim.py
python3 tools/verify_survival_rules.py
python3 tools/verify_fatigue_literal.py
python3 tools/verify_snowbound.py
python3 tools/test_snowbound_emulator.py --emulator /path/to/cuzebox
python3 tools/test_survival_emulator.py --emulator /path/to/cuzebox
```

`survival_original.json.gz` and `fatigue_literal_original.json.gz` under
`tests/fixtures/` are development fixtures, not runtime data. Routine tests need
no reference firmware or py65. Optional original capture regeneration is in the
Pass87 evidence file. Actual AVR tests also match all536 endpoints through resident rest menus and
medical acknowledgments, with no later state injection, zero programming/SPM hits
and unchanged FLASH/EEPROM. Results: `tests/results/survival_emulator.json`.

All gameplay/assets remain in the single padded `default/OREGON85.UZE` using
packrom `dependency=`. Rest, hunting, trades, information and normal Back remain
resident. Current release hash/budgets are in `../DEVELOPMENT_STATUS.md`.

Other mountain winter travel, broader rare/medical/input histories, original seed
clock, presentation/timing/color/audio and physical hardware remain open. Raft
timing stays at the accepted best effort. Full1:1 gameplay is not established.
