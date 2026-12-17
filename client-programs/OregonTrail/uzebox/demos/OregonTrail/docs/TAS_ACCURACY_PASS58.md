# TAS gameplay comparison (Pass 58)

The supplied TAS now runs to completion in the original 1.10.0 Virtu core with
verified game/firmware identity. The original result is **July 9, 1848, five
survivors, 1,798 points**. Two runs reproduce the same recorded state and video.
Setup and reproducible commands are in `TAS_REFERENCE.md`.

The port is **not yet equivalent over the journey**. The checks below compare
semantic milestones rather than replaying timed Apple-II key frames into
Uzebox. The release under test is the unchanged Pass 57 single-file UZE:
`c9664ce76a31e9c5e2b2537b33b91146a51f0247d4b8febbeeb4a5e90094b804`.

| Check | Original | Port | Result |
| --- | --- | --- | --- |
| Initial supplies | 8 oxen, 9 clothing, 0 bullets, 3 of each spare, 1,989 food | Same | Match through real startup/store UI |
| Cash after purchases | $862.20 | $862.20 | Match |
| Departure month/day | April 1, 1848 | April 1, 1848 | Match |
| Route distances/MD/destinations | 19 live LM() rows | Same 19 rows in linked FLASH | Match |
| First travel day, grueling/filling | 40 miles; food 1,974 | Same | Match from identical starting state |
| First travel day, health | 6 | 0 | Different |
| Kansas River arrival | April 9; 1,869 food; health 12.4127 | April 4; 1,944 food; health 0 | Different |
| Barlow toll for eight oxen | $9.00 | $9.00 | Match |
| Barlow cash transfer | $862.20 → $853.20 | Same | Match through actual child/parent handoff |
| WIN score on the original arrival state | 1,798 | 1,798 | Match in production C and displayed port score |
| Default other party names | Sara, Mary, Beth, John | Joey, Anna, Zeke, John in this captured run | Different; port uses timer-seeded RNG |

## What was exercised

`tools/compare_tas_gameplay.py` boots the real release in isolated CUzeBox SD
directories containing only `OREGON85.UZE`. Initial purchasing runs through the
actual new-game and store UI. Keys are injected at the keyboard driver's decoded
buffer boundary; this exercises game input handling, not the physical keyboard
serial transport. The four other names are explicitly entered to isolate
commerce after recording the differing defaults. Port naming prompts require
extra interaction, so this is not identical movie-input playback.

Travel starts from the original departure state through the existing validated
party checkpoint. Rations/pace numbering is converted from original 1-based to
port 0-based values. Original floating-point water and health are quantized to
the existing wire format. Port RNG is explicitly seed 167; this is **not** an
Applesoft RNG conversion. Thus matching food/distance is a useful local check,
while complete random-event synchronization is deliberately not asserted.

The first original day takes health from 0 to 6, but the port's daily helper only
advances the calendar and water decay. Original travel on this leg includes five
days of event delays. The port's different RNG/event coverage omits those
observed delays, reaching the first river five days and 75 food earlier. This
is an observed accuracy gap, not an emulator test failure to hide or rebaseline.

The Barlow comparison seeds the original pre-payment state, selects the road in
the child ROM and compares every returned wire byte against the expected change.
Arrival separately seeds the original final state. The production score function
and the visible score page both yield 1,798; this does **not** mean the port can
currently reproduce that final inventory/date/health through an entire journey.
The original total derives from 1,500 people + 50 wagon + 32 oxen + 18 spare
parts + 8 clothing + 0 bullets + 20 food + 170 cash, with banker multiplier 1.

Sixteen original landmark stops are retained, including the South Pass shortcut
and direct Blue Mountains-to-Dalles branch. The movie does not take Barlow's
alternative raft scene. River-crossing outcomes have not yet been compared
through an equivalent complete port route; their baseline state is preserved.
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
- `port_first_river.png`: observed April 4 arrival/1,944 food discrepancy.

The next implementation priorities are Applesoft-compatible RND and the complete
routine-3100 daily state machine: weather/rain/snow, health, illness/condition
durations, event ordering and event-induced rest days. A014–A017/A020 remain open.
The captured first-day and first-river states now provide concrete regression
targets for that work. No runtime code or release packaging changed in Pass 58.
