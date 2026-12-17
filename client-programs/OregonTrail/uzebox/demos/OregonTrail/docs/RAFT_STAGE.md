# Current raft checkpoint — Pass 75

Deploy only `default/OREGON85.UZE`,351,744 bytes with all assets and embedded
programs appended using packrom dependency=. Flash: menu44,780/journey 61,272/
raft 57,412; free journey 168/raft 4,028. Static raft SRAM remains2,816 bytes.
All ordinary repeatable actions remain resident.

Normal collision rolling now waits for calibrated live work before sound.
Source inventory/RNG/RND-call counts match 3,072 new boundaries and 14 original
paths, with original rolling error below 0.086 fields. The collision player has
84 notes plus 84 gaps,8,323 samples. Generic setup and body timing are recovered
from original instructions; GUI drawing after player return is still open.
The expanded queue shares disposable graphics scratch and preserves persistent
sprite metadata. Every source graphics-clock/DPB check passes with scratch
replaced between calls. See PARITY_WORK_IN_PROGRESS.md for actual ROM results.

Prior source-work bodies, collision restore/compaction/removal order and queued
steering remain. BASIC/heap timing is calibrated, not 1:1. Window/terminal,
input/progressive drawing, analog audio, other gameplay cadence and hardware
remain authenticity work. See RAFT_AUDIO_TIMING.md and AUTHENTICITY_BACKLOG.md.

--- Earlier implementation notes (current checkpoint above takes precedence) ---

# Party transfer and embedded raft stage (Passes 56–66)

The release remains **one file**, `default/OREGON85.UZE`. It contains the main
startup/store program, asset prefix, embedded journey/hunting and endgame/raft programs,
and stage footer.
Keep that canonical name on the SD card. Intermediate build files are not deployed.

Pass 65 runs hunting directly inside the journey. Stage 1 is endgame/raft only;
Barlow returns once to stage 2, and completed arrival/death returns to menu stage
0. Repeatable gameplay and ordinary Back/Escape do not reflash. See
`RESIDENT_HUNTING.md`; the wire ABI is version 5 / 165 bytes.

## Source and gameplay

`tools/build_raft_assets.py` extracts and detokenizes original Disk-2 `END.LIB`,
`FLOAT` and `WIN` into `data/generated/raft/*.basic.txt`.

- END 50010–50040 supplies the Dalles choice and Barlow toll: $5 plus $0.50 per
  ox, retaining the original strict `MY > V` payment condition.
- FLOAT 1030–1170 supplies initial position 16, drift -1, positions 0–17, two
  rock slots, +8/-4 rock movement, steering and inner hit boxes. Signs appear at
  ticks 60/120/170, the landing at 175, successful landing after 205, and a
  missed landing after 225.
- FLOAT 700–760 / 50175–50210 supplies drowning, ox/cargo losses, leader
  protection and the destruction cutoff. A missed landing loses cargo and
  still reaches Oregon if the party survives.
- WIN 130–140 / 305 / 625 supplies people/health, wagon, oxen, parts, clothing,
  bullets, food, cash and occupation scoring.

At the Dalles (landmark 16), Continue opens the end-route choice in the embedded
ROM. Paying for Barlow returns to the trail with cash deducted and a flag
preventing a second charge. Overland arrival at landmark 17 opens the same
embedded arrival/scoring flow. Raft completion lands there directly. Scoring
and party-death flows return to the parent's menu.

Arrow keys and joypad direction edges change drift one step between up/left,
stopped, and down/right; they do not instantly choose a track. Space/Enter
continues dialogs, with joypad A/Start alternatives. Land after the third sign.

## Graphics recovery

All six nonzero ORSPRITE records are raw row-major HGR bytes after a two-byte
width/height header. Every record is exactly `2 + width*height` bytes.
DALLESUTIL `$3689–$36C9` advances its source by width after each scanline,
explaining the earlier rejected column-major interpretation.

| Zero-based record | Dimensions | Use |
| --- | --- | --- |
| 0 | 42×28 | raft mask |
| 1 | 42×28 | raft pixels |
| 2 | 35×14 | rock mask |
| 3 | 35×14 | rock pixels |
| 4 | 42×25 | direction sign |
| 5 | 42×34 | landing trail |

`RAFT.BIN` holds exact decoded RIVER/L16/L17 pages followed by the original
ORSPRITE file. This cold asset is appended to the existing asset prefix and
loaded into SPI-RAM bank 0 at `$4000`. The framebuffer stays at zero and the
resident font/UI cache stays in bank 1. Generated manifests retain hashes.

## Versioned party record

`party_state.h` defines a packed **123-byte**, little-endian version-4 record
inside the CRC16/publish-last EEPROM envelope at `$0700`. It carries:

- Five member names/slots, survivor mask, aggregate health, five condition
  bytes and five duration bytes.
- Seven 16-bit supplies and exact cash in $0.05 units.
- Year/month/day, occupation, pace/rations, water, miles, remaining leg, route,
  landmark/prompt flags and Barlow payment flag.
- Five-byte primary RNG plus legacy minigame RNG, talk variant, sound and raw hunting result.
- Fractional health/distance, snow/fatigue and weather/temperature/precipitation.
- Leg-entry month, preserving the source seasonal fruit probability across month changes.

Version-1/2/3 records migrate while retaining their available prefix fields.
Their missing leg-entry month defaults to the saved calendar month; its original
value cannot be recovered for a leg that already crossed a month boundary.

Phases 0–5 mean trail, raft/end, arrived, dead, hunt and hunt-return. Stage 1
accepts the raft/end phase only. Hunting and its result processing stay in the
journey; the hunt phases remain wire-compatible with older records. The trail
uses the same party object, avoiding duplicate serialization globals.

Loading checks destination, recognized size/version pairs, CRC, calendar/menu/route ranges
and terminated printable names. It validates into a temporary object before
replacing live state. The publish-last marker rejects interrupted writes;
legacy eight-byte stage diagnostics are not accepted as party records.

Hunting is resident from Pass 65. Ammunition, RNG, raw meat, carry limits and
one-day/ration processing use live journey state, without a handoff or flash.

Rare-stage records are entry/return checkpoints; individual raft ticks are not
saved. Hunting creates no EEPROM snapshot. Reset/power-loss behavior retains
the existing A028 platform limits. A missing/invalid raft entry requests menu
stage 0, which consumes a valid return or opens its normal menu.
Pass 59 adds source-derived daily physiology/weather carries to this record.
Validated version-1 (105-byte) and version-2 (116-byte) records remain loadable. See `DAILY_SIMULATION.md`
for current behavior and remaining A014/A015/A020 differences.

## Frame and packaging fixes

With zero active lines, the old mode never published VSYNC, so the first
resident-sector `WaitVsync()` stalled. The vertical callback now publishes the
flag/parity only when rendering is disabled. Active rasters retain their
existing assembly notification. HGR resumes at a fresh vertical boundary after
SPI/page work, preventing a fixed 192-line raster from starting mid-window.
Hunting dynamic blits also run with rendering disabled. The cycle-counted
1,510-clock scanline renderer is unchanged.

`make -C default` builds all three programs, constructs `OTRELEASE.BIN` from the asset
prefix and embedded images/footer, and appends it using packrom `dependency=`.
Preflight and an ELF budget guard gate final packaging, preventing packrom's
warning-and-truncate behavior above 61,440 bytes. All programs receive the
same scanline calibration settings.

| Program | Flash | Static SRAM | Flash headroom |
| --- | ---: | ---: | ---: |
| Startup/store (0) | 43,798 | 1,188 | 17,642 |
| Embedded journey/hunting (2) | 60,716 | 1,510 | 724 |
| Embedded endgame/raft (1) | 36,860 | 1,111 | 24,580 |

The **325,120-byte** release consists of the 61,952-byte outer header/program
reservation and 263,168-byte combined payload. The resident preload remains
55,808 bytes / 109 sectors.

Native tests execute production party/raft/handoff/frame-callback code and
check wire preservation, rejection, steering, signs, deadlines, losses, toll,
scoring and exact graphics provenance. Existing renderer/audio/cache preflight
and native/container packaging verification also pass.

`tools/test_party_raft_emulator.py --emulator /path/to/cuzebox` uses a temporary
SD directory with only the UZE input. It checks all expected Barlow-return
bytes, reaches the raft landing through real joypad input, verifies the full
returned party, and checks three resident hunts with flash-programming guards and unchanged
FLASH/EEPROM. Hunting no longer makes a ROM round trip.
`tests/results/party_raft_emulator.json` records the tested ROM's SHA-256;
matching instruction, river, arrival, score and toll screenshots are retained.

Pass 57 adds sample-rate collision/MS17 audio, the arrival landscape/date,
and fixed six-field deadlines inclusive of drawing. See `RAFT_AUDIO_TIMING.md`
for source traces, linked cycle checks and remaining audio/timing differences.
The supplied BK2 has now been replayed in the original core; `TAS_REFERENCE.md`
and `TAS_ACCURACY.md` document verified identity and measured port differences.
It uses Barlow, so original raft cadence remains unverified.

Hardware remains untested. A023 tracks original cadence, text/compositing
fidelity, death-compaction order and missed-landing glide. A013 tracks audio
differences. A007 still
covers Top Ten qualification/insertion/persistence: the current arrival summary
returns to the menu without that WIN sub-flow.
