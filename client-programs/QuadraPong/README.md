# QuadraPong for Uzebox

Four-sided Pong with automatic serves, ADPCM effects, local CPU opponents, four-player UzeNet defensive
ball authority, and joypad or proportional SNES mouse input. This version
replaces the previous shared-world rollback mode with independent local
movement and explicit ownership of each ball's flight.

The included [default/QuadraPong.uze](default/QuadraPong.uze) adds the slower 45/90/150-second multiball
ramp. It is newer than the website release described below. Current build and
pacing checks are recorded in `tests/multiball-pacing.json`.

The last release published on uzenet.us is [build 3](https://uzenet.us/roms.html#quadrapong),
with smoother, more approachable bots using normal joypad speed. Download the
single-file [QUADPONG.UZE](https://uzenet.us/api/roms/38/download) and copy only
that file to the SD card. `tests/publication.json` records verification for
that website release; previous releases remain
in the release history.

## Build and install

```sh
make
make check
```

Requires AVR GCC/binutils, Python 3, the repository's `custom-firmware` and
`uzenet-uzebox-client` sources, and the sibling Uzebox checkout. Another kernel
and tools checkout can be selected with:

```sh
make -C default UZEBOX_ROOT=/absolute/path/to/uzebox-master
```

**Copy only `default/QuadraPong.uze` to the SD card.** The one cartridge contains
its asset capsule through packrom's `dependency=` support, after a padded
60 KiB program area and 512-byte header. Runtime graphics and ADPCM samples are linked in flash.
No asset extraction or separate SD data file is required. Generated payload,
includes and manifests are intermediate build files.

The build checks flash against the 61,440-byte application limit and static
SRAM against 3,840 bytes. The `.uze` is 79,580 bytes. Networking bookkeeping,
message capsules, retained handoffs and pending state live in SPI bank zero;
the AVR retains its current world and compact UART adapter.

## Play and controls

- **Local Game:** choose human, CPU or disabled seats and 1–22 lives, then
  select START BATTLE. Humans use the two standard controller ports. The
  remaining sides can use CPUs. At least two sides must be enabled.
- **UzeNet - 1 Local:** one controller on that console.
- **UzeNet - 2 Local:** two controllers on that console. Four total human seats
  are required. Two consoles can each supply two, or a two-seat console can
  join two one-seat consoles. Online matches use eleven lives.
- **Joypad:** UP/DOWN moves a left/right paddle; LEFT/RIGHT moves a top/bottom
  paddle. START + SELECT leaves
  the match. START confirms menus; B goes back.
- **SNES mouse:** relative Y moves a left/right paddle; relative X moves a
  top/bottom paddle. Movement remains proportional below the shared speed cap.
  Left-click confirms menus. Right-click goes back in
  menus. Both buttons together leave a match. Move the mouse to navigate menus.
  Each port can independently use a joypad or mouse, including two mice.

CPU opponents use directional joypad inputs at the same **four pixels per field**
as human joypad players, with the same movement limits. While moving, they
reassess the ball every **13–24 fields** (about 0.2–0.4 seconds), commit to the
last observed target between decisions, and aim with up to ten pixels of error.
That error stays consistent while balls are approaching. Target changes below
eight pixels are ignored. After reaching a position or before reversing, bots
release the pad for 24 fields (about 0.4 seconds) before making a correction.
Their saves use the same paddle hitboxes as human saves.

Both input devices have a **four-pixel-per-field maximum paddle speed**. Fast
mouse motion is capped rather than queued for later playback. Small mouse
movements retain their one-pixel precision.

Left/right paddles are **8×16 pixels**; top/bottom paddles are **16×8 pixels**.
Ball collisions use those dimensions and rebounds use the paddle centers. Movement limits keep the full bar inside its goal opening.
All four openings span **96 pixels**, so every paddle covers one sixth of its
goal and travels through the same 80-pixel range. Red/blue scores occupy the
top-left/top-right corners; yellow/green occupy bottom-left/bottom-right. Their
existing colored digit tiles include the wall grid behind them, keeping the
black playfield clear without adding tiles.
Eight RAM tiles hold the paddle end caps; solid flash tiles fill the middles,
leaving sixteen RAM tiles for the four ball sprites.

Paddles reflect incoming balls. An undefended goal removes a life; an eliminated
side becomes a wall. The opening ball serves automatically after one second,
and scored balls return to the center for another one-second countdown. New
balls build pressure gradually: the second joins 45 seconds after the opening
serve, the third at 90 seconds, and the fourth at 150 seconds. These are minimum
times in simulation play; a blocked center can delay a serve. Scoring does not
reset the escalation, and a match ends as soon as one side remains. Fire buttons
have no effect on play. The last surviving side wins.

Six original ADPCM effects cover paddle hits, wall bounces, serves, goals,
eliminations and victory. Samples decode in bounded foreground chunks into a
512-byte PCM ring. A project-local constant-time scanline mixer preserves video
sync and the custom firmware's UART=3 service; shared kernel and firmware sources
are unchanged. Higher-priority effects can interrupt lower-priority effects.
Online audio refills use 32-sample chunks between field updates; local field
updates run before network housekeeping. Local contacts schedule sound immediately. Remote effects use event IDs to avoid
replaying the same sound from repeated capsules; they never affect physics or
rebroadcast as new local events. Listen to `default/audio/emulator-preview.wav`
for the six effects captured from actual AVR PWM writes. Samples are packaged
inside the single `.uze`; no separate audio files are needed on the SD card.

## Network behavior

Use this repository's current UART-v4 custom firmware, with provisioned Wi-Fi
and Room access and PA7/GPIO0 flow control. Network play also requires working
SD and 128 KiB SPI RAM. No firmware or server modifications are needed for this
mode. On a cold connection, the ROM proves the provisioned 9600-baud link and
uses the shared helper to change UART_CUR only to 115200. It does not change
saved Wi-Fi, Room settings or UART_DEF. Successful cancellation permits rejoin
without another cold bootstrap.

Room identity is `QPONG002`. All consoles must use the same generated code/asset
compatibility hash. START uses ordinary four-seat profile 6 with one/two local
seats and zero delay/window. The game uses the firmware's reliable message
service on channel 81, rather than waiting for EXCHANGE grants.

- Your local paddles update every processed video field without a remote reply.
- Remote paddles approach their last received positions; they never overwrite
  a locally controlled paddle.
- Balls follow timestamped position/velocity estimates. The next threatened
  player's console receives authority early in the flight.
- Only that authority resolves the local contact or goal. An old owner's
  duplicate proposal cannot undo an accepted save.
- Late unseen approaches retain a small two-tick margin before the contact
  plane. Contact overlap allows two pixels of slop. Paddle history and the
  original flight's arrival time also bound reach: moving across the lane
  during a delayed handoff cannot turn an unreachable ball into a save.
- Catch-up work is limited to four extra flight steps per field, shared across
  balls. A contact awaiting its owner can hold the affected ball; it does not
  block controller sampling. Bad links can still produce holds/corrections.
- Handoffs repeat until every console acknowledges their epoch. The coordinator
  waits for application-level winner acknowledgements before ending a match.

The current mode has no late join, owner migration or public-match anti-cheat
certification. See [NETWORKING.md](NETWORKING.md) for exact protocol boundaries.

## Verification

`make check` runs production input, simulation, authority and adapter code with
AddressSanitizer/UndefinedBehaviorSanitizer, plus shared firmware regressions.
It checks all six ADPCM effects against a scalar decoder, automatic opening and
respawn, inactive fire buttons, duplicate sound suppression, four defensive directions, eliminated walls, contact decisions,
mouse sign/magnitude decoding, equal speed limits, stale/duplicate ownership,
bounded late approaches, two local seats and invalid movement/source records.

A four-peer impairment soak offers 9,600 batches with loss, delays, reordering
and duplicates; ownership and lives converge. Another fixture connects the
actual AVR C adapter to the actual firmware endpoint/OOB handlers, including
escaped 123-byte messages, a slow receiver, UART retries, relay loss and both
four-console and two-console/two-local layouts. The old core snapshot/replay
regression remains a test; EXCHANGE rollback is not the active network mode.

The bot fixture tests 3,040 incoming flights across all four sides, varying
starting paddle position, impact, distance and velocity. Returns are compared with
the published build-2 bots in `tests/bot-tuning.json`. This is a
controlled interception test, not a human win-rate estimate. Details are in
`tests/bot-tuning.json`; the published build-2 validation is preserved in
`tests/validation-build2.json`. The motion fixtures in `tests/bot-motion.json`
verify that stationary targets do not produce repeated reversals and that a
slowly drifting target produces one deliberate turn per side.

Optional full-ROM checks use CUzeBox's local debug API:

```sh
make emulator-check EMULATOR=/absolute/path/to/cuzebox
make avr-check EMULATOR=/absolute/path/to/cuzebox
python3 tests/run_four_emulators.py --emulator /absolute/path/to/private-test-cuzebox
```

The AVR/SPI fixture runs 2,048 updates, 64 forced handoffs and 1,536 received
capsules, mixes joypad/mouse samples and ADPCM playback, and crosses the local tick wrap. Its latest
measured workload has no missed updates. Stack probing checks the actual SRAM
boundary. These are bounded emulated workloads, not Internet/hardware timing
certification. Physical mouse sampling, cold module startup and a real
four-console Wi-Fi match still need hardware acceptance.

`tools/build_test_emulator.py --source PATH` can build an isolated copy of an
existing STACK_PROBE-capable CUzeBox source tree. It initializes the headless
RGB palette for screenshots without changing emulated instruction timing.
The four-instance matrix also needs that source tree's NET_PROBE and controller
packet override support. The builder adds private controller/UART bridge debug
commands. It leaves the shared emulator checkout and production ROM unmodified.
The matrix uses the real firmware endpoint and reliable-message implementation,
two serial joypads and two serial mice, 0–120 ms base one-way delay, up to
120 ms jitter and 10% packet loss, plus duplication, reordering and a 1.7-second
carrier outage. Results are written to `default/four-emulators/results.json`.
See [NETWORKING.md](NETWORKING.md) for fixture boundaries.

This bot-movement update passed eleven four-instance protocol-4 matches. All
four defensive lanes reject unreachable saves, and repeated old offers cannot
reverse an accepted local save. Checks also require convergence, zero UART
overruns, zero skipped simulation fields and zero audio underruns. Exact ROM
hash, counts, stack margins and results are recorded in `tests/validation.json`.
Host and AVR checks cover the complete AI snapshot state, local controls, audio
and video timing. The AVR audio check compares each effect's actual
PWM writes byte-for-byte with the decoded reference and checks NTSC sync widths
and periods while audio runs, including a bounded two-clock interrupt latency
that cancels on the following scanline:

```sh
python3 tests/check_emulator.py --emulator /absolute/path/to/private-test-cuzebox --fixture --audio
```

The audio check keeps its compact summary and WAV preview. Add
`--keep-audio-traces` only when debugging needs the large per-effect PWM/sync
trace files.

The gameplay preview is exported from the emulator's composed 256×192 tile
framebuffer at 2× scale, preserving game-pixel proportions. The raw NTSC sample
capture is also retained as `default/emulator-test/game-signal.png`.
