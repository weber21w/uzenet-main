# Original-disk attack and walk cadence adopted

22 November 2026. This supersedes the verification-only status in
[the original audit](amiga-attack-timing.md). Both editions now use individual
original-disk phase deadlines, with the existing 50Hz simulation clock.

| Held move | Previous port ticks | Corrected port ticks | Original PAL fields observed |
| --- | ---: | ---: | ---: |
| Neck | 47 | 36 | 36,38 |
| Middle | 47 | 36 | 36,36 |
| Knee | 47 | 36 | 36 |
| Sword twirl/web | 26 | 29 | 28,29 |
| Kick | 52 | 29 | 29,29 |
| Headbutt | 39 | 22 | 22,22,22 |
| Decapitation | 60 | 50 | 50, first separated cycle |
| Overhead/front | 47 | 36 | 36,36 |
| Forward walk | 38 | 29 | 29,29 |

The table measures first-phase recurrence while input is held, including
recovery and restarting. Port ticks are logical steps, not rendered FPS.
The original A1200/Kick3 executable can stall in OS/main-loop/render work.
The deterministic port uses seven ticks per script phase and consumes its
last phase before accepting another action. It does not imitate those stalls.

## Phase and attack-check mapping

`data/amiga-rom-attack-timing.json` records the original 41-byte script rows,
selector-to-picture aliases, selector attack profiles, sound commands and
semantic port poses. The source is the preserved original-game RAM dump,
whose SHA is recorded there. This is independent of the 2012 remake.

An ordinary original selector persists until the next game update; damaging
selectors and visually identical recovery selectors have different attack
profiles. The port keeps one collision-check pulse at each damaging phase
entry, preserving its finer-grained simulation without dealing damage on
all seven intermediate ticks. Neck, middle, knee and overhead check at age14;
kick and headbutt at7; the twirl has both7 and21; decapitation checks at28.
The existing spatial collision/guard and damage-response rules are retained.
Their full equivalence to the original game is not certified by this change.

Decapitation now follows spin1/spin2/spin3/neck2/neck3/neck3/neck2 at ages
0/7/14/21/28/35/42, releases at49 and restarts under held input at50. Movement
is two cells at entry, then one at7,14,21,42: six total, with direction mirrored.
It no longer inserts the remake's extra high-guard wind-up. Headbutt changes
poses at0/7/14, releases at21, and retains its world-cell anchor, as measured
in the original. The source's temporary actor-position nudge was removed.

Original command1 (sword whoosh) follows damaging selector entry. It now sounds
at the strike, rather than the earlier wind-up, for neck/middle/knee/overhead.
The twirl whooshes at both checks. Decapitation keeps neck-swing at7 and adds
its strike whoosh at28. Rotating grunt commands remain at7, including the
corrected left-player neck entry. Both actors/facing directions are checked.
Existing hit/defeat sounds, immediate laugh and sample data are preserved.

Walking uses ages0/7/14/21 and releases its phase counter at28. All movement
orientations use that cadence; attack interruption gates and cell displacement
remain source-derived. Display-only walking smoothing changes from9/16 to12/16
pixel per tick to follow the faster canonical steps. It remains outside game
state, snapshots and collision calculations.

`tools/amiga_rom_attacks.py` applies explicit overrides after the frozen remake
translation and before timeline compression. A missing exit in the remake's
normal player-B middle-attack wind-up is corrected so it retains its second
pose. Generated audit metadata explicitly identifies the timing override.
The frozen reference source and user-edited PNGs remain intact. The global
simulation, fractional round clock, UART ownership, kernel, mixer and music
buffering are unchanged.

## Verification

Evidence and rollback: `build/amiga-timing-fix/`. `before/source.tar` and the
previous UZEs preserve the prior implementation. The old audit CSV files were
restored after capturing the corrected CSVs in this new evidence directory.

- Independent original-script fixture:1,096 phase/pulse/sound states across
  both actors and both facings, both ordinary host arrays and packed SPI data.
- General regression:2,642,784 state/ordered-sound comparisons with an explicit
  original-ROM override; the frozen remake remains unchanged.
- Movement:2,365,440 cases, all direction/attack gates. Display motion:21,046
  immutable-state renders. Startup and all65,536 coordinate reset pairs pass.
- Actual packaged AVR ROMs:all8 attacks,274 consecutive logical states per
  edition, checked at real scheduler entry points for pose, attack pulse,
  position and release. See `native-final/results.json` and per-edition traces.
- Both editions:16 fatal/wound combat fixtures and32 corpse/render fixtures
  each; sync intervals910/1820 clocks and pulse widths68/136/774 clocks.
- Native resident poses/runtime/effects/music match packaged payload bytes.
  Music:1,200 fields per edition,128 exact parameter frames, no gameplay SD
  reads or music/SFX underruns; observed stack clearances139/140 bytes.
- Linked UART:19,831 paths and3,640 timer phases, both compare deadlines and
  nested exit; SPI minimum18 write/17 read clocks; mixer240-cycle body;
  frame setup/retained-buffer checks pass.
- Two actual AVR consoles:five settled checksums, forced UART pause/resume,
  synchronized pause/Back/Quit and cancel/disconnect, with clean sync captures.
  Room evidence:`build/network-room/20261122-054404/`.

The obsolete `check_uart_timing.py` expects removed pre-ownership UART symbols;
its attempted run stopped at that missing-symbol check. The current applicable
`check_sync_slots.py` passed the final linked ROM's full UART/timer checks above.
No physical Amiga or Uzebox hardware was tested. Mirrored port behavior is
checked against reflected original phase facts, not a newly captured physical
Amiga match. AI, every guard/collision outcome and arbitrary input replay remain
outside this timing correction's fidelity claim.

## Deployment

Both files are padded PackRom `dependency=` UZEs with their complete asset/data
payload embedded. Copy only the desired UZE, retaining its filename. They may
coexist; no separate runtime data file is needed. Old online builds have a
different compatibility fingerprint.

| File under default/ | Bytes | Flash free | SHA256 |
| --- | ---: | ---: | --- |
| BARBARIN.UZE | 325638 | 88 | 3ab22521feb81298f55c7557e19d4f31a6c46e78631ade2cf5566452479a3349 |
| BARBCENS.UZE | 325638 | 2684 | 4335e381f4b3eeb7502773b75a9d156a6ec98e78c6d55cc3615ef6e8b58acbb3 |

Static SRAM remains3666 bytes, with430 bytes before stack use. SPI reservation
is130959 bytes, leaving113 free. Resident runtime is12293 bytes,27 fewer than
the round-clock checkpoint. No EEPROM code or midgame music SD streaming was
introduced. No upload or publication occurred.
