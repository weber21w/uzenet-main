# FujiNet Dominoes for Uzebox

Double-six draw dominoes for two or four individual players, with local practice, hotseat play, three bot levels, direct SNES mouse controls, flashing white tile selection, matching hints, a paged hand, a complete snake layout for all 28 tiles, and a bordered Back/Quit menu.

This is a local project with a working Uzebox ROM and shared HTTP service. It is **not publicly deployed**. No Atari executable, allocated AppKey, or public FujiNet lobby registration is included. Future FujiNet clients can join the same service as UzeNet clients once it is installed.

## House rules

This implements one explicit draw variant; dominoes has many regional rules. Two players receive seven tiles each; four receive six each. The rest form the boneyard. The highest dealt double must open; if no one has a double, the largest pip sum opens, with deal order breaking a tie. Player numbers are persistent seats: two-player games use P1 and P3; four-player games use P1–P4.

Match either exposed end. Tile orientation is automatic. Doubles are ordinary links, not spinners, and are displayed horizontally to keep the full chain visible. If you can play, you must play. If no tile fits, draw one tile at a time, keeping the same turn until you can play or the yard is empty. All boneyard tiles are drawable; none are reserved. Pass only with an empty yard and no playable tile. A play clears the consecutive-pass count. Everyone passing ends a blocked hand.

Emptying your hand wins immediately. A blocked hand goes to the unique player with the fewest remaining pips; a tie draws the hand. The winner receives the other players' pip totals minus their own total. No one scores a tied hand. Each game is one scored hand; DEAL AGAIN starts a fresh hand, without an accumulated match total. No partnerships, All Fives or spinner rules are implemented. [Pagat's draw rules and variations](https://www.pagat.com/domino/line/draw.html) describe the broader family; its reserved-boneyard and optional-draw rules differ from this version.

## Controls

| Action | Controller | Mouse |
|---|---|---|
| Choose a tile | Left / right | Move over the visible hand |
| Change hand page | L / R shoulder | PREV / NEXT |
| Choose left / right chain end | Up / down; Y toggles | Click LEFT END / RIGHT END |
| Pick a legal tile | A | Click tile or A PICK |
| Play picked tile | Start | Click START PLAY |
| Cancel | B | Right-click |
| Draw / forced pass | X | Click DRAW/PASS or the NO MATCH prompt |
| Back / Quit | Select, then A | MENU, then BACK / QUIT |

Matching tiles have gold borders. The selected tile rapidly blinks white and returns to gold or red according to the selected end. Picking and playing are separate actions. Changing tile or end cancels the pick. X explains when a playable tile prevents drawing. The opening double is shown in the middle of an empty table. The chain wraps in alternating directions; its exposed values are always shown under ENDS.

Practice defaults to one human and bots in the other active seats. Hotseat defaults to humans. Local Bot Options changes each seat, difficulty and pacing. After a human handoff the screen hides the next hand until A; bot hands remain hidden. Local bots pause in the Back/Quit menu. Online games continue in menus.

The direct mouse reader follows UzeVBP rather than kernel mouse code. It uses conservative timing, strict signatures, both buttons and signed-magnitude motion. Nintendo and Hyperkin-style SNES mice are intended targets; physical Hyperkin testing remains outstanding. Use the mouse's hardware sensitivity button. There is no music or sound effect playback.

## Online tables

Tables 1–4 are two-player, 5–8 four-player. Join ONLINE with a table and identity slot. The slot is an identity, not a seat. While waiting, the host can use Y BOT OPTIONS to reserve empty seats and set difficulty/pacing. Human seats are locked. START fills remaining seats with bots and starts; a full table of humans starts automatically. Only humans vote for DEAL AGAIN. A human leaving ends that hand; the last human leaving resets the table.

The service sends only your hand, opponent tile counts, the public chain, and public turn metadata. Opponent pip totals are revealed after the hand. Neither the shuffled boneyard nor future tiles are transmitted. Online shuffles use SystemRandom; local shuffles use a small deterministic AVR generator. Bots consult their own hand and the public chain, not opponent hands or future draws. Easy chooses its first legal move; Normal favors shedding high pips and doubles; Hard places more weight on preserving suit coverage. SPEED changes the delay, not difficulty.

On a network error, Start refreshes the table. Mutations are not automatically resent. Exact request retries are idempotent, and new mutations require the current revision. The recovery tests drop a successful play reply and verify that refreshing does not play it twice.

## Build and service

```powershell
python make_graphics.py
./build.ps1 -Python python
python -m unittest discover -s tests -p 'test_*.py' -v
python tests/test_rom.py
python server/dominoes_service.py --bind 127.0.0.1 --port 8100
```

Graphics are checked in; only regenerating them requires Pillow. The build uses the existing Atmel AVR toolchain and MSYS make; paths are configurable in build.ps1. Tests use `C:/mingw32/bin/gcc.exe` and the emulator test uses `C:/cuzebox-dev-green-led/cuzebox-timer1.exe`. Screenshots are retained as PNGs; temporary raw BMPs are removed after conversion.

ROM `default/FN_DOMIN.UZE`, identity `FNDOMIN1`, build 1. Final build/hash/test evidence lives in `default/validation.json`.

Run `python server/install_uzenet.py --uzenet-root C:/uzenet-master --browser` to prepare a dry-run integration diff. Add `--apply` to install opt-in `--dominoes --dominoes-port 8100` dispatch, gateway mapping `(16,12)`, and browser ROM classification. This never restarts a service, publishes a ROM, registers a lobby or opens a port. Public installation requires its own service and reverse proxy. Direct HTTP needs no AppKey; optional lobby publishing requires a separately allocated key and real downloadable clients.

See [PROTOCOL.md](server/PROTOCOL.md) and [ATARI_CLIENT.md](server/ATARI_CLIENT.md). Networking, menu frame and direct mouse code reuse the existing FujiNet Blokus/Quoridor/Chinese Checkers clients and UzenetRadio. Original tile art and domino rules are included under GPLv3 with the reused code.
