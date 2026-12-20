# UzeSpy

UzeSpy is the UzeNet chat/game-setup front-end for Uzebox. This checkpoint
includes **Radio**, live **Rooms**, and the official **ROMs** update/play catalog.
All use the same UzeNet room connection.

- `RADIO_INTEGRATION.md` — radio controls, mixer, UART and SPI layout.
- `GLOBAL_ROM_UPDATER.md` — tunnel-5 official catalog, fixed SD slots and journaled recovery-safe update flow.
- `VALIDATION-20261021.md` — current build, native emulator evidence and hardware-test bundle.

Build from this checkout (kernel defaults to `C:/uzebox-master/kernel`):

```sh
cd client-programs/UzeSpy/default
make clean && make
```

To prepare UzeSpy's installed slot, bootable recovery copy and updater journal after Packrom succeeds:

```sh
make updater-sd
```

The combined build requires at least 128 KiB SPI RAM and an ESP8266 running the
current UzeNet firmware provisioned by UNTool, with a linked device certificate
and saved server tunnel. The account needs Radio and updater permissions.

The updater uses the current 32-bit transfer format, including the complete
8,514,048-byte UN_TOOL.UZE. Radio uses protocol v5. The two feature documents
above describe current behavior; the pass notes below are historical.

## Current matchmaking and official ROM launcher (build 7)

Rooms now queries the shared UART-v4/relay matches used by SFA2, Barbarian,
MegaDoom, Joust, KittyBros, Gauntlet and other current games. The legacy RSVP
list/join protocol has been removed from UzeSpy. There is no fallback to it.
The matching server changes in `custom-firmware/server/un_browser.inc` and
`uzenet-room` must be deployed with this ROM; an older server cannot answer the
new versioned discovery requests. No live service was changed by this update.

The list shows WAITING, JOINABLE, RUNNING, FULL or SYNCING according to the
current match's admission policy. Two-player fighting sessions cannot be joined
once running. Drop-in games remain joinable while there is room; MegaDoom can
also replace server bots. KittyBros still requires all four participants.
Only public matches in the caller's browser pool are listed. Private room codes,
gameplay tickets, keys and peer addresses are never sent to UzeSpy.

- Rooms: Up/Down selects a row; Start asks the server to select that exact
  match; Start again on the marked row verifies and flashes its official SD ROM.
- Selecting is a launch choice, **not a seat reservation**. The real game claims
  its seat on entry. A room may fill, close or change state before then.
- The choice follows the console's certificate across ROM/TLS reload. The next
  game OPEN is constrained to the selected match and matching game build,
  difficulty/map and room settings. Incompatible settings, a full/closed match,
  or expiration fail instead of joining or creating another match. Choose the
  matching online mode/settings in the launched game. No game ROM was changed.
- Choices last 120 seconds on the server. UzeSpy expires its play shortcut after
  100 seconds. Select again if needed. Booting a different game clears the hint.
- Y refreshes, clearing the local choice marker. Room lists refresh every five
  seconds until a match is selected. All 32 current server match slots fit.
- Keyboard: Up/Down selects, Enter selects/plays, R/F5 refreshes, Tab changes tabs.
- ROMs: shows the shared official catalog's names and filenames. Start checks/
  updates a preallocated SD slot, A plays it, Y refreshes. Keyboard: Enter/P/R.
  Launch requires a matching catalog ROM identity; no filename is guessed from
  a matchmaking identifier. Missing/unmapped files stop with a status message.

Discovery uses tunnel 3 with `un_browser.h` version 1: LIST/SELECT `20`/`21`,
replies `A0`/`A1`, echoed request IDs, paged lists and full eight-byte match IDs.
The 20-byte public record is match[8], game[8], state, humans, slots, bots.
Old opcodes `01`/`03` and replies `81`/`83` are not used or accepted by Rooms.
The server keeps its old handler for the separately scheduled removal review.

After login UzeSpy automatically loads the official catalog, supporting all 512
entries and the current 16-bit catalog indices. Before flashing it requires a
complete catalog, Bootlib 5.0.06+, exact file size and full-file CRC32, and a valid
UZE program header within the 61,440-byte application area. Radio is stopped and
its muted mixer buffer supplies SD scratch space. The resident loader initializes
its own FAT state and starts at the resolved file cluster, retaining fragmented
file support. Appended dependencies remain on SD. GET uses the current server's
25-byte offset/window/rate request with bounded 64 KiB windows.

The catalog occupies bank 0 `0x6800..0xE7FF`; completion is at `0x5840`. Current
match records/state occupy `0x5900..0x5B8A`. Radio/update staging stays in bank 1.
Build 7 uses 61,296 bytes of flash with 655 bytes of linked SRAM headroom. The
640-byte SRAM reserve and resident-bootloader flash limit are enforced.

Validation:

- `make host-test` in `default/`: current wire version/request IDs, state checks,
  stale/legacy replies, paging, expiry, timeout, reconnect, official catalog,
  updater and Radio regression tests.
- `make test-un-browser` in `uzenet-room`: discovery of six current game profiles,
  pagination, authorization, guest pool/private-room isolation, exact-match real
  OPEN handoff, idempotent retry, and full/closed/expired/incompatible failures.
- `python3 tests/test_rooms_ui.py EMULATOR EMULATOR_SOURCE`: AVR room rendering,
  controllers, official names, and real resident bootlib flash/restart with SD
  fixtures. Evidence is in `build/uzespy-rooms-ui/`.

Discovery/handoff policy tests use the actual server implementation with isolated
client/match fixtures. Emulator tests inject public records; they do not exercise
live authenticated networking. Physical hardware and a full live UzeSpy-to-game
session remain unvalidated.

## Pass 2 build result and network pump

Measured linked usage from the first AVR build:

```text
Program: 54596 bytes
Data:     3392 bytes
```

The Makefile now runs `tools/verify_sram.py` and requires at least 640 bytes of
linked SRAM headroom. Override only for diagnostics with `make SRAM_RESERVE=...`.

The main wait uses `Uzenet_WaitVsyncPump()` so UART/ESP traffic is serviced
continuously until VSync instead of only once per frame.

## Pass 3 hardware joypad fix

The hardware test exposed that `CONTROLLERS_VSYNC_READ=0` had disabled the
kernel's normal controller scan while UzeSpy still used cached `ReadJoypad(0)`
state. The build now uses `CONTROLLERS_VSYNC_READ=1`, restoring the standard
VSync controller update. Player 1 remains `ReadJoypad(0)`.


## Pass 4 joypad virtual keyboard

The virtual keyboard is now designed for controller-first use. Press `Select` on
text-capable tabs to open it. The key grid is compact QWERTY with no blank
selectable cells, cursor movement wraps at every edge, and holding a D-pad
direction repeats after a short delay.

Joypad shortcuts while the keyboard is open:

```text
D-pad   move selection; hold to repeat
A       type selected key
B       backspace
X       space
Y       one-shot Shift
Start   Enter/send and close keyboard
Select  close keyboard without submitting
```

Caps Lock, Shift, Space, Enter and Backspace also remain selectable in the
bottom key row. Shifted/capital characters are previewed directly on the key
grid. The repeat implementation adds only two bytes of persistent AVR state.

## Pass 5 radio completion

The Radio tab now covers the full server-side station workflow: up to 32
curated name/genre search results, scrolling selection with a position/total
indicator, favorite playback, saving a selected search result, deleting a
selected favorite, pause/resume, stop, current station, ICY metadata, and
jitter-buffer diagnostics.

With the virtual keyboard closed, `X` saves the selected search result or
deletes the selected favorite. A physical keyboard uses `Ctrl+S` and `Ctrl+D`.
Radio commands now change local playback/pause state only after entering the
outgoing queue, while Stop replaces any unsent command so an obsolete Play
cannot start a stream after the local UI has stopped.

The host suite covers the complete radio command workflow, packet-local ADPCM
decode, both 262-sample mixer banks, SPI RAM separation, updater interaction,
and strict `-Werror` syntax checks. The Makefile also supports this repository's `client-programs/UzeSpy` location
and accepts `KERNEL_DIR`/`UZEBOX_ROOT` overrides.

## Network setup and recovery

Network provisioning belongs to **UNTool**. UNTool owns Wi-Fi, the preferred
UzeNet host, the ESP TLS client certificate, automatic SSL connection at boot,
and the persistent/default **9600 baud** UART setting. UzeSpy does not read a
host or eight-digit device code and does not issue `CIPSTART`.

UzeSpy starts at 9600 in the saved transparent TLS connection, verifies the
server with the raw `37`/`38` ping exchange, then sends its certificate-only
Room identity. After the RSVP response (including an unreserved lobby), it uses
guarded `+++` and `UART_CUR=115200`, verifies the new baud and resumes the same
transparent connection with `AT+CIPSEND`. It never writes `UART_DEF`.
Timeouts advance once per video frame while UART traffic is pumped continuously.
See `TLS_SERVER_SELECTION.md` for the complete startup contract.

Run UNTool if Wi-Fi, preferred-server auto-link or certificate provisioning
needs repair. During a healthy session Radio continues to use its tunneled
Ping/PONG liveness traffic.

After each authenticated connection UzeSpy sends one compact updater CHECK for
`UZESPY00` and its compiled build. This feeds the server dashboard's client-build
visibility; if a newer official UzeSpy exists, ROMs reports that an update is
available.

The ROMs updater uses official Room tunnel 5 and the same catalog
managed by the UzeNet admin website. `make updater-sd` creates `UZESPY.UZE`,
`UZRECOVR.UZE`, and `UZUPD.JRN`; keep all three on the card so an interrupted
install can finish forward without network access.


### Shared official ROM identity

The client uses `uzenet_rom_identity.h` plus `tools/uzenet_rom_metadata.py`.
`official-rom.json` supplies the build number and the compiled UZE carries the
canonical 20-byte `UZROMID1 + Room ID + little-endian build` marker verified by
the server uploader.

## Current local build and connection test

This copy builds from `client-programs/UzeSpy/default` using the adjacent
Uzebox kernel. The custom PCM mixer replaces the stock Track-based music engine;
the Makefile omits that unused C object. Packrom waits for the completed HEX file
and its errors fail the build. The UART mixer preserves its cycle count while
forming transmit addresses without assuming interrupted register r1 is zero.

The local cartridge test uses the real Room and Identity services, a temporary
client certificate/account, and the emulator's normal UART path. It requires
five seconds continuously network-ready at 115200, an open TLS link, no UART
overrun/framing errors, and server identification as UZESPY00/account 1001.
It also verifies that the packaged ROM matches the ELF used for inspection.

```sh
python3 tests/test_local_room.py /path/to/cuzebox /path/to/cuzebox-ex-main
```

Evidence is saved under the server checkout's `build/uzespy-room/`, including
`result.json`, serial trace, server status and `connected.png`. This verifies
local connection; radio/updater services and physical hardware are not covered.

Validated 2026-10-20: `build/uzespy-room/20261020-124211/result.json` in the
server checkout records successful certificate authentication as account 1001,
300 consecutive ready frames, 115200-baud transparent operation and no UART
errors. The screenshot shows `NET online`. Final linked sizes: 59,928 bytes of
program and 3,428 bytes of static SRAM (668 bytes headroom). The Linux/WSL test
used the current emulator; hardware connectivity has not been retested.

Build 6 refreshes the monochrome interface: a simpler navigation bar, spaced
game rows, aligned library headings, and station-focused radio favorites.
Radio buffer counters remain internal; the main screen shows station and track
instead of transport diagnostics.

Control hints use parentheses for joypad buttons, such as `(A)`, and square
brackets for physical keyboard keys, such as `[P]`. The compact on-screen
keyboard legend abbreviates Start/Select as `(ST)` / `(SEL)`.

Keyboard shortcut hints stay hidden until a keyboard poll supplies a decoded key
or modifier. Detection lasts until the app restarts; joypad hints remain visible.
