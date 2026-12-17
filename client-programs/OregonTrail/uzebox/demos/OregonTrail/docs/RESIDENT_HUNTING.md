# Resident hunting — Pass90

Hunting remains inside the resident journey. The actual packed AVR program now
matches7500 complete original logical ticks:2500 idle,2500 shooting and2500
walking/aiming. Every pre-tick hunter/animal/projectile/ammo/meat/kill/RNG state
and all final results match. Source shooting ends with151 bullets/raw138 meat;
moving/aiming ends with149 bullets/raw0. The engine expires all2500 ticks even
when unarmed. Programming/SPM guards record zero hits; FLASH/EEPROM are unchanged.

These tests seed the LC state once at actual OregonHuntRun entry, before field
initialization. Thereafter they deliver source accepted keys at the logical
control boundary, without actor/projectile/RNG corrections. Inputs are aligned
to original logical polls, not original video frames. This does not establish
physical serial-keyboard or same-wall-time key equivalence. Existing actual
resident tests separately exercise repeated hunts, mixed joypad/keyboard,
lower/uppercase Control-P, pause/frozen framebuffer and Escape/back actions.

Existing independent checks cover regional scenery/actor/hunter/corpse banks,
collision/revectoring, projectiles, LC RNG,20480 control ticks over80 sequences,
5000 complete original HGR states and BASIC meat/capacity/rest rules. The new AVR
checks verify the linked game, rather than only the host logical extraction.
Source RNG initialization is exact for equal BASIC bytes/timer; the physical
seed-clock phase is platform dependent and is not claimed identical.

## Accepted hunting timing

The original E0B3 loop runs from instruction time, draws directly and uses the
E0EF busy delay; it has no VSync wait in its main loop. Its captured2500-tick
idle, armed and moving hunts take1463,1454 and1539 Apple video fields respectively.
Per-tick source cost ranges6667..46201 cycles in these captures. The port keeps
its calibrated1464-field budget and can group logical ticks within an output
field. Partial-raster drawing, workload-dependent cadence and associated
field-latched input/seed-clock delivery are not1:1. The user accepts approximate
hunting timing for this free-running original renderer. No new timing constants,
delays or rendering redesign are introduced; gameplay rules remain separately
verified. Main-game startup seed-clock work is not resolved by this acceptance.

Two fresh original armed/moving boot replays add read-only speaker observation.
All5000 saved tick states, RNG, HGR hashes, cycles and frame numbers are unchanged.
No speaker-state edges are seen during those hunts. Headless PCM samples are
unavailable, so this is not an analog acoustic comparison; no gunshot is invented.

## Release and reproduction

Deploy only the padded default/OREGON85.UZE using packrom dependency=. Runtime
bytes remain identical to Pass88/89,356864 bytes; journey61344/61440 (96 free),
static SRAM2816. No hunt handoff, reflash, EEPROM checkpoint or cooldown is added.

  python3 tools/verify_hunt_replay.py
  python3 tools/verify_hunt_timing_contract.py
  python3 tools/test_hunt_rules_emulator.py --emulator /path/to/cuzebox --scenario idle
  python3 tools/test_hunt_rules_emulator.py --emulator /path/to/cuzebox --scenario armed
  python3 tools/test_hunt_rules_emulator.py --emulator /path/to/cuzebox --scenario moving

See ../PASS90_HUNTING.txt and tests/build/parity-hunt90/ for source hashes,
original observation evidence and precise scope. Hunting's logical core is
reasonably verified, not exhaustively proven for every seed/control history.
Presentation, physical audio and actual Uzebox/serial hardware remain separate.

--- Historical implementation notes (current checkpoint above supersedes sizes) ---

# Resident hunting and flash-write boundaries (Passes 65–66)

Hunting now runs directly inside the journey executable. It does **not** enter
the bootloader, write an EEPROM handoff, or reload a ROM. Instructions, the
playable field, results and the following rest day all execute in the same
program. No hunting cooldown or other frequency restriction was added.

The previous per-hunt journey → hunting ROM → journey flow was an inappropriate
boundary for a repeatable action. Stage 1 now contains only the Columbia River,
Barlow choice and ending. Startup and infrequent endgame/terminal transitions
retain the existing chainloader. Back/Escape in the main trail menu no longer
reloads the title; submenu back actions remain local. See `AGENTS.md` for the
persistent packaging and flash-boundary constraints.

## Fitting the resident engine

The hunting engine initially put the journey 310 bytes over the 61,440-byte
application limit. Event text and river-help paragraphs now live in the existing
resident asset blob, appended to the same UZE. This makes room for the complete
current hunting engine. Cache formatting runs with rendering blanked to preserve
the shared-SPI contract. There are no extra runtime files.

| Program | Flash | Static SRAM | Free of 61,440 bytes |
| --- | ---: | ---: | ---: |
| Menu/startup | 43,852 | 1,188 | 17,588 |
| Journey with hunting | 60,778 | 1,510 | 662 |
| Endgame/raft | 36,882 | 1,113 | 24,558 |

Pass 66 appends the leg-entry month to the 123-byte version-4 party record;
version-1/2/3 migration and legacy hunting-result resumes remain supported.
Resident hunting preserves that month even when it differs from the calendar. Further code growth must respect the flash-boundary
policy rather than moving repeatable actions back into another executable.

## Playable-field streaming fix

The resident-hunt test exposed an existing bug in `hunt_blob_next`: it checked
whether the source was exhausted before consuming bytes still in its buffer.
A 17-byte stream returned only its first byte. This truncated the final chunk
of the packed hunting background and could abort directly to the result screen.

The exhaustion check now occurs only when refilling an empty buffer.
`tools/verify_hunt_stream.py` compiles the production reader/background decoder
with host memory stubs. It checks partial/full final chunks and the real asset,
including both the complete 7,680-byte framebuffer and its restore copy. This
runs in normal preflight. The hunting background remains the documented A027
capture-derived fallback; this fix does not certify original scenery/collision.

## No-flash verification

The emulator test runs three consecutive hunts after loading the journey once.
Before them, it arms execute breakpoints at Bootloader5's programming request
(byte address `$F030`, word address `$7818`) and every SPM instruction found in
the resident bootloader. A hit fails immediately before programming proceeds.
Each hunt must reach and remain in the playable field, whose 7,680-byte restore
background is compared with the packaged asset. Aborts use joypad B, keyboard
Escape and joypad B. Results and rest days then return locally to the trail.

After the three hunts, all **65,536 FLASH bytes** and **2,048 EEPROM bytes** must
be unchanged. Expected food/day/condition changes, ammunition, money, names and
distance are also checked. This catches identical-image rewrites that a final
flash checksum alone would miss.

The rest/migration test also guards the programming entry while exercising
Back/Escape in the trail menu and checks unchanged FLASH, EEPROM and party data.
These guards apply after startup; expected initial/story loading is outside the
protected repeatable-action interval.

```sh
python3 tools/test_party_raft_emulator.py --resident-hunt-only --emulator /path/to/cuzebox
python3 tools/test_party_raft_emulator.py --emulator /path/to/cuzebox
python3 tools/test_daily_sim_emulator.py --emulator /path/to/cuzebox
```

Evidence: `tests/results/resident_hunting_emulator.json`,
`party_raft_emulator.json`, `daily_emulator.json`, and the existing native/TAS
reports. Mixed decoded-key/joypad input is tested; physical hardware and serial
keyboard verification remain open. Other existing authenticity exceptions remain.

Deploy only `default/OREGON85.UZE`: one padded file containing every asset and
both embedded executables through packrom `dependency=`.
