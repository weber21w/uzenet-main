# FujiNet Hearts for Uzebox

Four-player Hearts with private hands, passing, legal-card hints, scoring,
match results, and practice against three server bots. The service is shared:
Uzebox uses the existing UzeNet Room connection, while a future Atari 800/FujiNet
client can use the same HTTP endpoints and tables directly.

This project reuses the adjacent `fujinet-5cardstud` client's original card tiles,
font, 40x28 Mode 5 display, number/card drawing functions, UART bootstrap and Room
reply envelope. `stud_shared.inc` identifies the reused functions. Networking uses
the current UzenetRadio interrupt-safe RX ring and custom silent mixer. The
transport/session design follows the shared Backgammon service. Hearts rules,
private snapshots, bots and UI are new. No upstream poker server was modified.

## Play

Start the shared service and enable the UzeNet bridge as described in
[server/PROTOCOL.md](server/PROTOCOL.md). The game uses your existing UNTool saved
connection. There are eight tables: **1–4 need four human players; 5–8 are you
against three bots**. Each player selects a separate local identity slot when
multiple clients share one UzeNet identity. The slot does not select your chair.

- Table picker: Left/Right selects a table, Up/Down selects identity slot, A joins.
- Passing: Left/Right selects a card, A toggles its star, B clears the selection,
  and **X sends all three selected cards**. Nothing passes until X is pressed.
- Playing: Left/Right selects a card, **A plays**, Y selects the next legal card.
  A `+` below a card means it can be played. Illegal cards are blocked locally
  and independently rejected by the server.
- Hand/match results: A readies the next hand or a fresh match. Every human must
  be ready; practice bots are automatically ready.
- Start refreshes authoritative state after an uncertain reply; Select leaves.
  Leaving or expiring during play ends that table's match; the other humans
  must leave before starting a new table session.

The screen displays all four scores and card counts, current/previous tricks,
your full 13-card hand, passing direction and legal choices. It reveals no
opponent hand. It currently uses gamepad controls and the silent Stud mixer;
mouse input and music/sound effects have not been added.

## Rules

Four players, 52 cards, 13 cards each, ace high. Pass left/right/across/hold on
successive hands. The two of clubs leads the first trick; follow suit if possible.
On the first trick, a void player cannot discard hearts or the queen of spades
unless only penalty cards remain. Hearts cannot lead until a heart has been
played, unless the leader has only hearts. **The queen does not break hearts.**

Each heart scores 1 and the queen of spades scores 13. Shooting the moon gives
the shooter 0 and each other player 26. At the end of a hand, any score reaching
100 ends the match; lowest score wins, with shared winners on a tie. No diamond
jack bonus, subtract-26 choice, or other house rules. These choices are explicit
because [Hearts has several common variants](https://www.pagat.com/reverse/hearts.html).

## Build

The expected location is `uzenet-master/client-programs/fujinet-hearts/`.
From `default/` on Linux:

```sh
make UZEBOX_ROOT=/path/to/uzebox-master
```

On Windows PowerShell:

```powershell
.\build.ps1 -Python C:/path/to/python.exe
```

The output is `default/FN_HEART.UZE`, Room ID `FNHEART1`, build 1. Python 3.10+
and the surrounding Uzebox/UzeNet toolchain are required. `official-rom.json`
supplies the embedded catalog identity. Generated Stud graphics are checked in;
`make_tiles.py --font /path/to/font-6x8.inc` regenerates them. The shared mixer,
UART, bootstrap and release-identity header stay in their existing UzeNet folders.

## Server, tests and Atari port

```sh
python server/hearts_service.py --port 8094
python tests/test_hearts.py
python tests/test_http.py
python tests/test_rom.py --emulator /path/to/cuzebox-timer1
```

[Protocol and local UzeNet installation](server/PROTOCOL.md) ·
[Atari 800 client guide](server/ATARI_CLIENT.md).

The service is standard-library Python and holds matches in memory. The rules
suite tests passing, restrictions, scoring and full matches; the HTTP suite plays
a match shared by one UzeNet bridge client and three direct clients. The ROM
test substitutes Room authentication and drives the real AVR game through its
HTTP bridge. Physical hardware, live public authentication and an Atari binary
require separate validation. This game has not been deployed or registered in
the public FujiNet lobby. No Hearts AppKey is claimed.

## Attribution

Stud client/card renderer and UzeNet transport: the adjacent UzeNet projects;
Uzebox kernel/mixer: Alec Bourque and contributors. See the included GPLv3 license
and the original source notices. This is an independent Hearts implementation;
it does not claim compatibility with an unrelated existing Hearts client.
