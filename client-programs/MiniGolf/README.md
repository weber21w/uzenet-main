# MiniGolf for Uzebox / Uzenet

Nine holes with solo play, local two-controller play, and two-console Uzenet
play. Multiplayer uses alternating shots and **ghost balls only**: a resting
ball stays visible but never blocks or moves another player's ball. A player
who has finished is skipped. The starting player rotates each hole. The lowest
total wins; equal totals are a draw. Multiplayer holes have a 12-stroke limit.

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
camera view and changing power bar before the shot. A brief named turn banner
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
CHAT_BEGIN/WRITE/READ/NEXT/STATUS. These are protocol operations, not player chat.
Shots carry hole, turn number, owner, angle and integer power. Both consoles
animate the shot. The shooting console quantizes the final positions to 1/64
pixel, sends the scores/completion mask, and waits for the other console's
acknowledgment before handing over the turn. The receiver stores a settlement
that arrives before its animation has stopped. Every message is checked against
the current hole, turn and sender. UART retries retain the transaction tag;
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
always takes priority over the next preview, preserving shot, settlement and ready
ordering. The receiver animates the power gauge between updates. Previews are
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
does not disable the game-owned mouse support.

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
shot agreement and disconnect. Keyboard chat and a new text-area renderer are
deferred; this release keeps the existing course display.

## Provenance and licenses

The original MiniGolf source/assets retain David (Bennett) Ballentine's MIT
license in `LICENSE.txt`. The Uzebox kernel and packrom retain GPL notices; the
kernel's GPL text is in `kernel/COPYING`. UART-v4 helpers were copied from
`weber21w/uzenet-main` commit `66b6e12` and retain the repository's GPL license
in `network/COPYING`. The bundled video-mode header avoids duplicate geometry
definitions; its scanline loop restores the zero register after UART/audio and
subtracts the same cycle from its wait to preserve video timing.
