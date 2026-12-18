# FujiNet Bridge for Uzebox

Four-human contract bridge: North-South against East-West over four deals.
The shared service handles private hands, the auction, declarer/dummy control,
legal plays and scoring. Uzebox connects through UzeNet; a later Atari 800/FujiNet
client can share these tables through the same HTTP service.

Reuses the Hearts/5 Card Stud Mode 5 card tiles, renderer, font, UART bootstrap,
current Radio RX ring/mixer, and the shared card-game transport. Bridge's auction,
privacy/control rules, scoring breakdown, history and two-hand interface are new.
There are no production bidding or playing bots; all eight tables require four
humans. The scripted players in the tests are test fixtures only.

## Rules and scoring

Seats are North 0, East 1, South 2, West 3, assigned in join order. North-South
are partners; East-West are partners. The dealer opens the auction. Bids ascend
from 1C through 7NT. Passes, doubles and redoubles are validated by the server.
Three passes after a bid end the auction; four initial passes pass out the deal.
The first member of the winning partnership to bid the final strain declares.

The defender to declarer's left makes the opening lead. Dummy stays private
until that card is played, then becomes visible to everyone. Declarer alone
plays both their own and dummy's cards. Follow suit if possible; trump beats
non-trump, otherwise the highest card of the led suit wins. No-trump has no
trump suit. All thirteen tricks must be played; claims are not implemented.

This version uses **four-deal Chicago with duplicate-style scoring**, rather
than rubber scoring or Chicago part-score accumulation:

| Deal | Dealer | Vulnerability |
|---:|---|---|
| 1 | North | Neither |
| 2 | East | North-South |
| 3 | South | East-West |
| 4 | West | Both |

Each deal scores independently: contract points, part-score/game bonus, slam
bonus, double/redouble bonus, overtricks, or undertrick penalties. A passed-out
auction counts as a zero-score deal. There are no honor bonuses or part-score
carry-over. After four deals, the higher partnership total wins; ties are shared.
The score screen shows all six components plus the four-deal scorecard.

Contract scoring follows the documented
[Chicago-with-duplicate-scoring variant](https://www.pagat.com/auctionwhist/bridge.html#chicago)
and [standard contract scoring](https://www.acbl.org/learn/). This is casual
bridge, with no convention enforcement, alerts, explanations, undo, claims,
tournament directors or irregularity adjudication. Agree bidding conventions
with your partner outside the game. Illegal bids/cards are blocked rather than
accepted and penalized.

## Controls

- Picker: Left/Right table, Up/Down local identity slot, A joins.
- Auction: Left/Right cycles legal calls; Up/Down changes level while retaining
  the strain when possible. **A confirms** the selected call. Pass is the safe
  default. Your hand and high-card-point count remain visible while bidding.
- Play: Left/Right selects a card, A plays, X selects the next legal card.
  Markers show legal choices. On dummy's turn, declarer selects from the upper
  hand; on their own turn, from the lower hand. Other players cannot play dummy.
- Y opens/closes auction history. In history, X shows older calls and B newer
  calls, eight per page. The full auction is retained through the deal result.
- A readies the next deal/rematch after a result. All four humans must agree.
- Start refreshes after an uncertain reply. Select leaves.

The four-card trick and previous trick are displayed with seat labels. Your
partner's hand is hidden unless it is exposed dummy. Use separate local slots
when devices share a UzeNet identity; a slot is not a chair selection. Arrange
the join order if you want specific people partnered. Leaving during a match
ends that table's match; remaining players must leave before resetting it.
Waiting tables can replace departed players. The client currently uses gamepad
controls and the silent Stud mixer; no mouse or sound effects are added.

## Build and run

Expected directory: `uzenet-master/client-programs/fujinet-bridge/`.

```powershell
.\build.ps1 -Python C:/path/to/python.exe
```

Or from `default/` on Linux, `make UZEBOX_ROOT=/path/to/uzebox-master`.
Needs AVR GCC, make, packrom, Python 3.10+ and the adjacent UzeNet dependencies.
Output: `default/FN_BRIDG.UZE`, Room ID `FNBRIDG1`, build 1. Graphics are checked
in; `make_tiles.py --font PATH` regenerates the shared tiles.

```sh
python server/bridge_service.py --port 8096
python server/install_uzenet.py --uzenet-root /path/to/uzenet-master --browser
# Review default/bridge-integration.patch; add --apply to install locally.
```

Add `--bridge --bridge-port 8096` to the sidecar while preserving all existing
game flags and the Room socket. The installer does not restart services or
publish the ROM. [Protocol and setup](server/PROTOCOL.md) ·
[Atari 800 client guide](server/ATARI_CLIENT.md).

## Validation and limits

```sh
python tests/test_rules.py
python tests/test_http.py
python tests/test_integration.py
python tests/test_rom.py --emulator /path/to/cuzebox-timer1
```

Tests cover scoring examples and all undertrick counts, auction ownership,
passed-out deals, long-auction paging, dummy privacy and control, complete deals
and four-deal matches. HTTP tests share a match between one UzeNet bridge client
and three direct clients. The AVR test uses three scripted HTTP players and
substitutes Room authentication; hardware, public authentication and an Atari
executable remain separate checks. No public deployment, FujiNet lobby listing
or AppKey reservation is included. Matches are in memory with a 180-second
inactivity lease, maintained by normal polling.

Original shared graphics/rendering: adjacent UzeNet Stud/Hearts projects.
Uzebox kernel/mixer: Alec Bourque and contributors. Source notices and GPLv3
are retained in `stud_shared.inc` and `LICENSE.txt`.
