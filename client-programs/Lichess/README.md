# Lichess for Uzebox

This is a dedicated UzeNet/Lichess chess client for Uzebox. It originated from
Martin Sustek's `chess4uzebox` code, with the AVR micro-Max chess engine and
all local CPU-opponent modes removed. The current board, outlined piece set,
purple palette and title artwork are original generated graphics. The board
has no file/rank labels; the move history retains coordinate notation.
Pieces are drawn directly on their final 18x24 pixel grid, with solid one-pixel
outlines, distinct crowns, rook battlements, a bishop slit and a knight's face.
The familiar Staunton silhouettes in Lichess's
[Cburnett set](https://github.com/lichess-org/lila/tree/master/public/piece/cburnett)
provided a visual reference; these sprites are independently drawn and retain
this client's purple palette and outlined style. There is no smoothing or
downsampling in the piece generator.
Historical artwork files remain under `resources/` for attribution and are
not used by the current graphics generator. The generic 6x8 bitmap font is
retained.

Lichess is authoritative for matchmaking, move legality, clocks, and game
results. The ROM retains only a compact 64-square board so it can render moves
received over UzeNet. This avoids recursive AI search and its stack/flash cost.

## Requirements

- Uzebox with stock ESP8266 ESP-AT 2.3.0.0
- UNTool Provisioning V2 completed, with its saved Wi-Fi and mutually
  authenticated TLS passthrough connection to UzeNet
- An active UzeNet account with `lichess.use` (granted by default)
- Your own Lichess account with a personal `board:play` token connected on the
  UzeNet Account page, or the relay's temporary guest AI mode enabled
- An updated UzeNet Lichess relay that sends move acknowledgements (`0x8B`)

The ROM uses the ESP's saved TLS connection to Room on TCP port 34567 at
9600 baud. It waits for authenticated link readiness, identifies the ROM,
and sends raw tunnel-6 frames. UNTool owns the hostname, Wi-Fi, certificates,
and reconnect settings. Run UNTool if the saved link cannot become ready.
No additional router port or second ESP connection is needed.

In the [web emulator](https://uzenet.us/try/), load Lichess from the library,
then click **Play as guest** or **Connect online**, and press Enter/Start in
the game. UNTool is only needed for physical hardware. Start retries the link
if the ROM timed out before the browser connected. Guests use the temporary
AI mode described below; signed-in players can connect their own Lichess token
on the Account page.

The ROM checks the link every five seconds and stops the local game if replies
are missing for fifteen seconds. An interrupted game must be finished on
Lichess before starting a fresh game on Uzebox.

## Controls

- D-pad: menu choice or board cursor
- A/B/X/Y/L/R: select square or promotion piece
- Start: begin matchmaking
- Select while seeking: cancel
- Select during a game: open the game menu
- In the game menu: D-pad selects Resume/Resign, A confirms, B/Select closes
- Resign opens a second confirmation with Cancel selected by default

SNES/Hyperkin mice work on either controller port alongside a joypad on the
other port. Move the pointer and left-click a source square, then a destination;
left-click also chooses a promotion. Right-click opens/closes the game menu.
In the setup menu, click a setting to cycle it or click the Start prompt to play.
Online clocks keep running while the game menu is open. The board redraws with
any moves received during the popup when it closes.

The mouse reader follows UzeVBP's spaced standard/extended-word transaction and
sign-magnitude axis decoding. It polls once per frame with automatic kernel
controller reads disabled, so a VSync cannot relatch the bus halfway through a
mouse packet. Mouse clicks use distinct input bits rather than joypad A/X.
Physical Hyperkin testing remains separate from the decoder/emulator checks.

Choose **AI**, **Human** (random matchmaking), or **Challenge** in the setup menu. AI supports strength 1–8,
Auto/White/Black, unlimited time, and real-time presets 3+0, 3+2, 5+0, 5+3,
10+0, 10+5, 15+10, 30+0 and 30+20. AI games are always unrated.
Human matchmaking supports casual or rated Rapid/Classical presets (10+0 and
slower). Rated games require the player's own connected Lichess account;
operators can temporarily enable casual guest matchmaking through a saved testing account.
Custom clocks offer 1–180 minutes and 0–60 seconds increment. The estimated
clock duration must be at least 3 minutes for AI/direct challenges or 8 minutes for human seeks.
The menu filters incompatible presets and rejects a custom clock that is too fast.

For a direct game, choose **Challenge**, select **Player** and press A (or click)
to enter the opponent's Lichess username with the on-screen keyboard. D-pad moves,
A adds, B deletes, Start finishes and Select cancels. The last username is saved.
Set the clock, side and rated/casual preference, then Start sends the challenge.
For **3+3**, choose Custom, Minutes 3 and Inc secs 3. The opponent accepts on
Lichess; Select or browser Disconnect cancels a pending challenge. Declines and
ended challenges return an explanation. An active human game is not resigned by
Disconnect. Direct challenges require your own connected account.

Lichess estimates duration as starting seconds + 40 times the increment.
Rapid is 480–1499 seconds (8:00–24:59): 3+3 is Blitz, 5+5 and 10+0 are Rapid.
See [Lichess time controls](https://lichess.org/faq#time-controls).

These limits follow the [Board API restrictions](https://github.com/lichess-org/api/blob/master/doc/specs/lichess-api.yaml)
and [AI challenge API](https://lichess.org/api#tag/Challenges/operation/challengeAi).
Bullet is not offered. Correspondence and other variants are not supported:
this client plays a fresh standard game and cannot save/resume an interrupted position.
Untimed AI games show `--:--`; timed clocks support three-digit minute counts
and tick between authoritative server snapshots. Browser Disconnect cancels
a seek or resigns an active AI game; closing a tab also attempts cancellation.
After an abrupt connection loss, finish the game on Lichess. A shared testing
game may require its account owner.

Temporary guest testing uses an operator-selected saved account. It defaults to
unrated AI play; with `LICHESS_GUEST_HUMAN=1`, guests can also select casual random
Human matchmaking at Rapid or slower. Rated play and direct challenges require a
personal connection. The relay clears forged rated flags and rejects guest direct
invitations. When Human access is disabled, the menu displays **AI only**.
Guests can choose AI strength, side and supported clocks. The account owner can
explicitly choose Human/Challenge with their own saved account; old ROMs retain
their existing AI default.
Only one game or pending request may use an account at a time. Removing the saved
connection revokes guest access. Finish any ongoing game on Lichess before starting
another. Lichess's [Terms of Service](https://lichess.org/terms-of-service) apply.

Select castling by moving the king to its final square, such as `e1` to `g1`.
Lichess's king-to-rook castling updates are converted for the local board.

Start a fresh standard game. Existing games and custom starting positions are
not resumed by this client. If a game is interrupted, finish it on the Lichess
website or app before seeking again on Uzebox.

## Build

The build locates the SDK when this project is at `demos/Lichess` inside an
Uzebox source tree or beside the repository's sibling `uzebox-master` tree:

```sh
make -C default
```

For an SDK elsewhere, run `make -C default UZEBOX_ROOT=/path/to/uzebox`.
The SDK must provide AVR kernel sources and `bin/packrom`.
Kernel and packaging-tool paths can also be selected separately with
`KERNEL_DIR=/path/to/kernel` and `PACKROM=/path/to/packrom`.

The build selects the inline sound mixer explicitly: that kernel path services
the UART transmit and receive rings used by the network client. The default
sibling `uzebox-master` SDK and tools are supported.

Copy **only `default/Lichess.uze`** to the SD card to play. This single image
contains all graphics, music, and code and is padded to the full 61,952-byte
Uzebox header/program slot. No separate runtime data files are required.
If asset data is added later, packrom's `dependency=` metadata must append it
to this same image; the padding step preserves that embedded payload.
The `.hex`, `.eep`, `.elf`, `.lss`, and `.map` files are build intermediates.

The editable artwork source is `tools/build_graphics.py`. To regenerate the
checked-in `graphics.inc` and `piece_maps.inc`, install Pillow and run
`make -C default graphics`. An optional preview is available with
`python3 tools/build_graphics.py --preview default/art-preview.png`.
Ordinary AVR builds use the generated includes and do not require Pillow.

Run the host-side board/protocol regression without an AVR toolchain:

```sh
bash tests/run_host_tests.sh
```

The host tests cover board special moves, protocol layouts, and the ROM's
move-confirmation handling, including castling and a fast opponent reply.
They also exercise saved-link startup, raw tunnel fragmentation, transmit
backpressure, oversized-frame rejection, and link-loss timeouts.
The relay's HTTP/Room regression is in `uzenet-lichess/test_lichess_sidecar.py`.

Run the full software transport test with a native CUzeBox API build:

```sh
PYTHONDONTWRITEBYTECODE=1 python3 tests/test_transport_emulator.py \
  --emulator /path/to/cuzebox --api-tools /path/to/cuzebox/tools
```

This runs the actual AVR `.uze` through the emulator UART and a local TLS
bridge, real Identity/Room services, and the real Lichess relay against an
HTTP fixture. It uses temporary certificates/accounts and a fake token;
it never contacts live Lichess or UzeNet. Results and screenshots are written
to `default/transport-verification/`. Physical ESP and Uzebox testing remains
separate from this software check.

Add `--guest-ai` to test that same ROM through the server's shared AI path.
Its results are written under `default/transport-verification/guest-ai/`.

`tests/test_browser_transport.py --assets /path/to/public-emulator-assets`
tests the actual browser WASM through the browser gateway, certificate TLS,
Identity/Room and relay against a local AI fixture. Install the repository's
`requirements-test.txt`, Playwright Chromium, and expose Playwright through
`NODE_PATH`. The assets directory needs the public `index.html`, the emulator
loader as `served-cuzebox.js`, and its matching `.wasm`. This check covers a
late guest connection, a stable title image, moves and confirmed resignation.
Add `--promotion-test` to play 32 plies through the browser, promote both
colors after the move log starts scrolling, and verify that later ordinary
moves clear the promotion glyph and old move number. Screenshots include the
new board, promotion choices, and subsequent move history.
The transport test also checks the popup, live clock updates, cancelling the
resign confirmation, and an explicitly confirmed resignation.

Browser fixture examples: add `--human` for signed-in public matchmaking, or
`--ai-level 8 --unlimited` for a guest AI game without clocks. These use local
fixtures and fake tokens, and never contact the live Lichess API.
