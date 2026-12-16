# MiniGolf for Uzebox / Uzenet

Nine holes with solo play, local two-controller play, and two-console Uzenet
play. Multiplayer uses alternating shots and **ghost balls only**: a resting
ball stays visible but never blocks or moves another player's ball. A player
who has finished is skipped. The starting player rotates each hole. The lowest
total wins; equal totals are a draw. Multiplayer holes have a 12-stroke limit.

## Latest GitHub download

[Download the latest successful main build of MINIGOLF.UZE](https://github.com/weber21w/uzenet-main/releases/download/minigolf-latest/MINIGOLF.UZE).
This permanent MiniGolf link updates automatically after changes under
`client-programs/MiniGolf/` pass the GitHub Actions build, host sanitizer tests
and packaging checks on `main`. A failed build leaves the previous download
available. Pull requests build and test without publishing. The workflow can
also be run manually from Actions.

Copy only the `.uze` to SD; all runtime data is embedded through packrom's
`dependency=` payload. Both online players should download the same build.
The release also provides `SHA256SUMS.txt` and `build.json` with the exact source
commit, ROM hash, compiler and memory usage. The `minigolf-latest` tag identifies
the download channel; use the source commit in `build.json` to reproduce its
current ROM. The configured game version/build still comes from
`official-rom.json`; change it there when cutting an official game release.

Automatic builds run host checks. The all-hole emulator sweep and physical
hardware validation are separate checks; `validation.json` describes the ROM
hash recorded in that report. This workflow publishes to GitHub; the uzenet.us
official catalog remains part of the tested release deployment.

## Play

Copy **only `MINIGOLF.UZE`** to your SD card. The padded UZE contains the complete
program and its appended dependency payload; no separate runtime files are
needed. No external SPI RAM is required.

Choose **Multiplayer**, then **Two Controllers** or **Uzenet Online**. Online
players need the same release and an ESP module provisioned with compatible
custom Uzenet UART-v4 firmware, saved 115200-baud mutual-TLS Room configuration,
and a valid account/device identity. The game automatically finds another
waiting player; each console uses its first controller. Before the round,
the matchup screen displays both Uzenet player-profile names and identifies
your seat. Both players press A to get ready; B cancels from this screen or
while searching for an opponent. Local play uses controller 1 for P1 and
controller 2 for P2.

- Left/Right: aim.
- Hold A: choose power; release A: putt.
- Hold B: pan around the course with the D-pad; release B: return.
- Joypad B while choosing power: cancel the putt.
- Start: pause in solo/local play. Restart clears both current-hole scores.
- Start+Select: leave an online game. The other player receives a connection
  notice and can return to the menu with A/B.
- At online hole results, P1 presses A to advance both players. P1 also closes
  the final results with A.

Start+Select is only an in-game exit shortcut; it is not required on the waiting
screen. The spectator sees the active player's aiming line, mouse cursor, angle,
camera view and changing power bar before the shot. Hole, score, angle, power
and active-player information use the native text panel below the course. A brief named turn banner
appears whenever control changes, without delaying input.

Nintendo/Hyperkin SNES-port mice and combined SuperMouse reports are supported
on either controller port. Use the physical sensitivity button on Hyperkin
mice. There is no exclusive mouse/joypad selection: D-pad navigation, button
presses and mouse positioning remain available together, including in local
two-player and Uzenet play.

- Move the mouse: point at menu choices or position the aim crosshair.
- Hold the left mouse button: choose power; release it: putt.
- Right click: back in menus. Hold and move it during aiming to pan the course.
- Both legacy mouse buttons together: pause locally or leave an online game.
- The hole selector has clickable Prev/Next controls. On instruction pages,
  click the left/right edge to change pages or the center to return.

Outlined balls and nearby 1/2 labels distinguish the waiting ball from the active
ball. Balls that have not teed off are hidden until their first turn. Online
pause/restart is disabled; leaving ends the session for both players.

## Keyboard chat and text panel

Online matches accept a standard Uzebox PS/2 keyboard adapter on the second
controller port, with the pad, Hyperkin mouse or SuperMouse on the first port.
The reader also samples adapters on either data line; an adapter occupies its
physical controller port. It does not add USB-keyboard support.

- Enter: open chat, then Enter again to send.
- Backspace: delete the last character.
- Escape: discard the draft.
- Messages contain up to 35 printable ASCII characters. Shift and Caps Lock
  work independently per adapter. A full outgoing queue preserves your draft;
  press Enter again when it clears.

Chat works on the matchup screen and during play, including while a ball moves.
Typing suppresses your shot/menu controls until you finish and release held
buttons. Incoming shots and physics continue. Recent text identifies the sender
by their full configured player-profile name. Leaving the match clears chat.

The renderer combines the unchanged 128x64 bitmap (each row doubled vertically)
with a **39-column, six-row 6x8 character panel** underneath. Each text cell uses
one character byte and the existing flash font, rather than another bitmap.
The panel costs 235 bytes of SRAM including the lookahead pad. Persistent hole,
score, angle, power and player text moved out of the course; the aiming line,
graphical power gauge and brief turn banner remain on it.

The renderer stops after the last occupied text row: menus use 128 active
scanlines, the two HUD rows use 144, a closed chat log uses at most 168, and an
open input line uses 176. Completely unused trailing rows return their CPU time
to game/network code. Blank rows inside an occupied panel retain their spacing.
Text scanout uses six clocks per pixel, versus eleven for each bitmap pixel;
234 text pixels span essentially the same width as 128 bitmap pixels. Both
scanline loops keep the 1,820-clock line cadence and service audio/UART. Full
text scanout can reduce course redraw frequency. The game uses fixed
1/60-second input/physics steps with bounded catch-up; expanded testing below
documents the measured all-hole limits and the v1.5 optimizations.
Relative mouse movement is consumed once, even during catch-up.

## v1.5 performance changes

Build 2026121501 keeps the full bitmap and native text panel. Collision handling
first rejects distant walls/circles with conservative integer bounds, then uses
the existing floating-point contact and response calculations for nearby
objects. Bounds are refreshed after each response. Sand/treadmill tests share
the same ball rectangle, avoiding repeated float conversions.

Repeated 8x8 sand and treadmill patterns are painted one visible row at a time.
Circles use 992 bytes of generated flash row data plus a small mask table to
paint their interior and outline together. Diagonal lines advance a framebuffer
byte/mask instead of calling the generic pixel helper at every point. Full-font
names and turn banners use a dedicated clipped 6x8 glyph path.

Static SRAM remains 3,400 bytes; program flash is 54,868 bytes, within the 60 KiB
program area. `MINIGOLF.UZE` still contains all runtime assets, including the
circle tables. It is the only file required on SD.

Differential tests compare the new collision path with v1.4 for 18,000 random
states and 72 ten-second trajectories across all courses, with bit-for-bit
agreement. Pixel tests cover original circle rasterization, repeated textures,
20,000 clipped/reversed diagonal lines and the clipped full-font glyph path.
The circle generator is bundled as `tools/build_circle_rows.py`; its generated
`circle_rows.inc` is included in the compatibility digest.

All 81 camera views, 27 maximum-power shot fixtures and both clients in the
separate nine-hole live round held 60 redraws and 60 game updates per second
with chat open in nominal 60 Hz AVR emulation. The slowest v1.4 moving case,
Plinko, improved from 8.7 to 60 redraws/sec. These measurements cover the listed
fixtures; physical hardware and public Internet play remain untested.

See [v1.5 all-hole chat results](tests/results/chat-all-holes-2026121501.md)
and [per-view/per-client measurements](tests/results/chat-all-holes-2026121501.json).

## Earlier rendering efficiency (v1.4)

The drawing path operates on framebuffer bytes for clipped transparent/masked
sprites, horizontal spans and vertical lines. Axis-aligned walls use those
paths; diagonal walls keep the original pixel rasterization. Off-screen walls
and grid points are skipped. Compact font lookup uses character ranges and a
small flash table. The title background is copied directly after clearing the
buffer; its mask is redundant in that specific draw order.

Measured in CUzeboxEX over 120 frames per stationary scene, compared with v1.3:

| Scene | v1.3 redraws/sec | v1.4 redraws/sec | Drawing clocks/redraw, before → after |
| --- | ---: | ---: | ---: |
| Title | 15 | 60 | 583,338 → 84,243 |
| First-hole aiming, HUD | 60 | 60 | 93,314 → 27,424 |
| First-hole aiming, full chat input | 30 | 60 | 93,387 → 27,492 |

These are deterministic emulator drawing fixtures with the transport idle,
not a guarantee of 60 redraws/sec on every hole or during all network activity.
Both versions ran 120 game updates over the 120 measured frames. The video
scanline path is unchanged. Static SRAM remains 3,400 bytes; program flash is
52,052 bytes (256 bytes less than v1.3). The padded single-file UZE size is
unchanged. Free foreground time can service the UART while waiting for video.

The pixel-reference test covers 88,704 clipped/aligned/partial-byte blits plus
all 8-bit horizontal/vertical line lengths and all three color operations.
It also checks every font lookup against the original linear search and the
background-image/mask invariant. Run `tests/benchmark_rom.py --emulator-root
/path/to/cuzebox-ex --output /tmp/perf.json` to reproduce the current scenes;
its `--rom` and `--elf` options can measure an earlier release.

## Earlier all-hole chat testing (v1.4)

The full v1.4 sweep found drops on every hole during moving-ball play, with
stationary drops on most courses too. Worst measured cases range down to
about 9 redraws/sec on Plinko. Heavy holes also fall to roughly 35–45 game
updates/sec, so fixed-step catch-up could not preserve real-time
simulation everywhere in that version. The earlier 60-fps measurements above cover only their
listed stationary first-hole scenes.

See [all nine-hole results and reproduction steps](tests/results/chat-all-holes-2026121405.md)
and [per-view/per-client JSON](tests/results/chat-all-holes-2026121405.json).
The sweep uses 81 views and 27 shot fixtures with full chat, plus a separate
live TLS/UDP two-console round. Those historical results describe build 2026121405.

## Build

Requires GNU Make, Python 3, a native C++ compiler, AVR GCC, AVR libc, and AVR
binutils. The required Uzebox kernel subset and packrom source are bundled.
No absolute developer-machine paths are required.

```sh
make -j2
make test
```

The deployable output is `build/MINIGOLF.UZE`. `default/Makefile` forwards to this
build and also copies that same image to `default/MiniGolf.uze` for existing
workflows. Build intermediates, including `assets.dat`, remain build inputs.
`packrom` receives `dependency=build/assets.dat` and pads the program to 60 KiB
before concatenating its payload. Graphics/maps are already compiled into flash;
the appended payload records release metadata and the asset checksum.

## Networking

Room identity: `MINIGLF1`; official release build comes from
`official-rom.json`. A generated compatibility digest covers gameplay, map data,
transport, build options, and the video kernel. Room automatching uses the
existing generic two-player protocol; no new server service is required.

The AVR uses reliable game-owned OOB channel `0x47` through UART-v4
CHAT_BEGIN/WRITE/READ/NEXT/STATUS. This reliable carrier transports gameplay,
presentation and player chat as distinct game message types.
Shots carry hole, turn number, owner, angle and integer power. Both consoles
animate the shot. The shooting console quantizes the final positions to 1/64
pixel, sends the scores/completion mask, and waits for the other console's
acknowledgment before handing over the turn. The receiver stores a settlement
that arrives before its animation has stopped. Gameplay messages are checked against
the current hole, turn and sender. Chat is match-scoped, checked for length and
printable text, and remains valid across shot/hole transitions. UART retries retain the transaction tag;
busy/WAIT responses use a fresh transaction. No speculative rollback is used.

The title-return handshake keeps the second console connected until P1 has
actually consumed its acknowledgment. Cancellation uses the shared firmware
helper, with module reset recovery if cancellation fails.

The matchup reads UART-v4 DISPLAY_NAME for both seats after the loading barrier.
These are the ESP's configured player-profile display names, not authenticated
account/login names. Firmware defaults remain Player 1 / Player 2 when profiles
are unavailable. Names use the complete kernel 6x8-cell font (five ink columns);
compact UI glyphs reserve a fifth column for wide letters such as W/w and M/m.
Matchup names show up to twenty ASCII characters. Turn banners shorten long
names with an ellipsis to leave room for the possessive turn label.

Each player explicitly readies with an ordered control message before gameplay.
Shot previews contain the turn/hole/owner, aim, power/direction, cursor and camera.
The transport keeps only the newest unsent preview and sends at most ten per
second. One already-uploading preview remains immutable. A separate control queue
always takes priority over chat and the next preview, preserving shot, settlement
and ready ordering. Chat has its own bounded queue and never overwrites controls.
The receiver animates the power gauge between updates. Previews are
presentation only, never grant a shot, and are ignored after their shot/turn ends.

## Controller reports

`MgControls.c` reads both ports in a single 32-clock transaction, with interrupts
enabled. The first 16 bits carry digital buttons; the extension carries standard
SNES signed-magnitude Y/X movement. A combined report retains the standard
12-button joypad word and consumes the extension in the same update. Legacy
mouse headers translate their left/right buttons to A/B while retaining any
D-pad/Start/Select/B/Y bits. These header slots are inherently shared with
ordinary A/X/sensitivity bits, so combined devices should retain the plain
joypad word rather than advertise a legacy mouse header.

Unmarked all-one extensions are treated as 16-bit-pad trailing data. A marked
legacy mouse can use the full signed range, including `FFFF` (-127 on both
axes). Disconnect/invalid headers clear both buttons and motion; motion is
consumed once, and inactive players' movement is discarded.

The reader uses a 12 us latch, 6 us settling/clock-low, 12 us clock-high and
16 us byte gaps. It sends no software sensitivity commands. Stock kernel
controller/mouse polling is disabled because this reader owns the bus; that
does not disable the game-owned mouse support. After the pad/mouse report, idle-low
adapters are polled once per frame in one shared Uzebus SEND_END transaction.
Clock/latch have a single foreground owner; interrupts remain enabled and each
keyboard bit remains stable until the next clock edge. The PS/2 set-2 decoder
was adapted from the repository's GPL Uzebox/UNTool keyboard implementation.

## Verification

`make test` runs host gameplay and transport regressions under AddressSanitizer
and UndefinedBehaviorSanitizer, plus padded-UZE CRC/identity/payload validation.
The paired integration test runs two actual AVR ROMs with separate accounts,
the real Identity service, mutual TLS, Room matchmaking and authenticated UDP:

```sh
python3 tests/test_pair_rom.py \
  --emulator-root /path/to/cuzebox-ex \
  --server-root /path/to/uzenet-main \
  --work /tmp/new-minigolf-test
```

Build CUzeboxEX with TLS support first. Its `tools/uzenet_local.py` supplies
isolated test services and temporary identities. The first four shots use
normal game controls; short-putt fixtures then position balls near each real
cup to check nine-hole progression, score agreement, final results and exit.
This is not a claim that a complete nine-hole course was played without fixtures.
Physical boards and public Internet gameplay have not been qualified.

`tests/test_mouse_rom.py --emulator-root /path/to/cuzebox-ex --work /tmp/new-mouse-test`
checks actual serial pin reports, mixed D-pad/mouse aiming, one-time motion,
mouse GUI navigation and both local seats. `--mixed-input --shots-only` on
`test_pair_rom.py` tests a legacy mouse and a combined report across Uzenet.
`test_controls_wire.c` checks the shared transaction and conservative timing;
host input/gameplay cases run under the same sanitizers as the other tests.

Add `--presentation-check --cancel-check --mixed-input --shots-only` to the paired
test to check both names from separate ESP profile files, the ready gate, complete
name/banner font pixels, B cancellation/rejoin, live aim/HUD/cursor and power, plus
shot agreement and disconnect. To check actual adapter-wire chat, build an
isolated test emulator (the original emulator sources remain unchanged):

```sh
python3 tools/build_chat_emulator.py /path/to/cuzebox-ex /tmp/new-chat-emulator
python3 tests/test_pair_rom.py \
  --emulator-root /tmp/new-chat-emulator \
  --server-root /path/to/uzenet-main --work /tmp/new-chat-test \
  --presentation-check --cancel-check --mixed-input --shots-only --chat-check
```

The fixture's MG_KEY command only queues raw scan codes inside the emulated
keyboard adapter. The ROM must discover it and clock real GPIO to receive them.
This test checks bounded messages, backspace, Shift, Escape, bidirectional chat
during a shot, scanline cadence and a 128-byte guard above static SRAM.
`tests/test_text_rom.py` profiles the native text renderer to verify zero calls
with a hidden panel and line cadence when showing the HUD/input line.

## Provenance and licenses

The original MiniGolf source/assets retain David (Bennett) Ballentine's MIT
license in `LICENSE.txt`. The Uzebox kernel and packrom retain GPL notices; the
kernel's GPL text is in `kernel/COPYING`. UART-v4 helpers were copied from
`weber21w/uzenet-main` commit `66b6e12` and retain the repository's GPL license
in `network/COPYING`. The bundled video-mode header avoids duplicate geometry
definitions; its scanline loop restores the zero register after UART/audio and
subtracts the same cycle from its wait to preserve video timing.
