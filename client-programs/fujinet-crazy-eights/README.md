# FujiNet Crazy Eights for Uzebox

Four-player Crazy Eights, with human tables and practice against three bots.
Reuses the Hearts/5 Card Stud Mode 5 card tiles, font, card renderer, UART
bootstrap, current Radio RX ring/mixer, and shared HTTP/UzeNet architecture.
The authoritative server keeps private hands and supports a future Atari
800/FujiNet client on the same tables.

## Rules

Five cards each from a 52-card deck. Match the top card's suit or rank, or play
an eight and declare any suit. The next player must match that suit or play
another eight. No skip, reverse, draw-two, stacking or last-card call penalties.

Draw one card at a time until you can play; drawing is also allowed voluntarily.
Drawing keeps your turn. When the stock is empty, pass only if you have no legal
card. The stock is not recycled. Four consecutive passes end a blocked round
without awarding points. A starter eight is buried before play begins.

Empty your hand to win the round and collect the value of the opponents'
remaining cards: eights 50, tens/faces 10, aces 1, others pip value. First to
200 ends the match; highest score wins. A readies the next round or a fresh match,
and every human must agree. Dealer and opening player rotate each round.
The base rules follow [Bicycle's Crazy Eights](https://bicyclecards.com/how-to-play/crazy-eights);
the 200-point match and blocked-round handling are explicit project choices.

## Controls

- Picker: Left/Right chooses table, Up/Down chooses local identity slot, A joins.
- Tables **1–4** need four humans; **5–8** are one human plus three bots.
- Left/Right selects a card and pages automatically beyond 13 cards.
- A plays a marked card. An eight opens a suit picker: Left/Right chooses,
  A confirms, B cancels. No card is sent until the suit is confirmed.
- X draws one card, or passes when stock is empty and no play is available.
- Y selects the next legal card. A `+` marks legal cards.
- A readies after a round/match. Start refreshes after a network error.
- Select leaves. Leaving during play ends the table's match; remaining humans
  must leave before resetting it. Waiting tables can replace departed players.

Use separate local slots if clients share a UzeNet identity. Slots are not chairs;
chairs are assigned in join order. Your full hand and everyone else's counts
are shown, but opponents' cards are never sent to you. The stock and discard,
declared suit, scores and current player are displayed. Gamepad input only;
the shared Stud mixer is silent, with no mouse or sound effects added yet.

## Build and run

Expected path: `uzenet-master/client-programs/fujinet-crazy-eights/`.

```powershell
.\build.ps1 -Python C:/path/to/python.exe
```

Or, from `default/` on Linux, `make UZEBOX_ROOT=/path/to/uzebox-master`.
AVR GCC, make, packrom, Python 3.10+ and the adjacent UzeNet dependencies are
required. Output: **default/FN_CRAZY.UZE**, Room ID **FNCRAZY1**, build 1.
Generated card tiles are checked in; use `make_tiles.py --font PATH` to regenerate.

```sh
python server/crazy_service.py --port 8095
python server/install_uzenet.py --uzenet-root /path/to/uzenet-master --browser
# Inspect default/crazy-integration.patch; add --apply to install locally.
```

Retain all existing sidecar flags and add `--crazy --crazy-port 8095` when
starting it. The installer never restarts services or publishes a ROM.
The client uses the saved UNTool connection; no extra FujiNet hardware bridge
is required for Uzebox. [Protocol/setup](server/PROTOCOL.md) ·
[Atari client guide](server/ATARI_CLIENT.md).

## Verification and limits

```sh
python tests/test_rules.py
python tests/test_http.py
python tests/test_integration.py
python tests/test_rom.py --emulator /path/to/cuzebox-timer1
```

Rules tests include 500 complete rounds, card conservation, wilds, drawing,
passing, blocked stock, scoring, full practice matches and retry privacy.
The HTTP suite plays a full mixed UzeNet/direct-client match and rematch.
The ROM harness exercises real AVR code with a local Room authentication
substitute. Hardware, public authentication and an actual Atari executable
require separate validation. Not deployed publicly, with no AppKey or FujiNet
lobby listing claimed. Sessions are in memory with a 180-second inactivity lease.

Original shared graphics/rendering: adjacent UzeNet 5 Card Stud and Hearts
projects. Uzebox kernel/mixer: Alec Bourque and contributors. Source notices
and GPLv3 license are retained in `stud_shared.inc` and `LICENSE.txt`.
