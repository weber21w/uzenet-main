# Fujirkle for Uzebox

A FujiNet Farkle client using Mode 5: 40 x 28 color tiles, six graphical dice,
a separate row for dice already scored, turn and selected-dice totals, player
scores, ready states, and an in-game rules page. No sprites or SPI RAM are
required. The original server owns the rolls, scoring, turn timers, busts,
hot dice, final round and game results. The client previews selected points
and prevents submitting incomplete scoring combinations.

## Build

From `default/`:

```sh
make UZEBOX_ROOT=/mnt/c/uzebox-master
```

Output: `default/FN_FARKL.UZE`. Requires AVR GCC, make, Python 3 for release
metadata, the Uzebox kernel, packrom, and the adjacent UzenetRadio bootstrap
and silent UART-capable mixer. `official-rom.json` supplies the embedded
UZROMID1 build number; the Room ID is `FNFARKL1`.

## Controls

| Screen | Control | Action |
| --- | --- | --- |
| Table selection | Left/Right | Choose human or bot table |
| Table selection | Up/Down | Choose local identity slot |
| Table selection | A | Join |
| Lobby | Start | Ready/unready |
| Game | Left/Right | Select a die |
| Game | A | Keep/unkeep a selectable die |
| Game | Y | Select all scoring dice |
| Game | B | Score the selection and reroll the remaining dice |
| Game | X | Score the selection and bank the turn |
| Any connected screen | L | Show/hide rules; the game clock continues |
| At a table | Select | Leave |
| After an error | Start | Refresh state |

The server's full scoring selection is preselected when a new roll arrives.
Nothing is committed until B or X is pressed. Unlike Fujitzee, a selected die
is kept and scored rather than rerolled. A partial triple is not a legal pick
unless its individual dice also score. Busts lose the unbanked turn score;
scoring all six dice permits rolling a fresh six. Reaching 10,000 starts the
final round. After game over, players return to the ready lobby.

## Server and validation

See [local setup and protocol](../../fujinet/integration/FARKLE.md).
The original pinned Go server's tests pass. The Room-frame integration test
passes a complete two-human game, final round, next lobby, duplicate commands,
and leave/rejoin. The actual ROM passes joining, readying, rules display,
selecting scoring dice, rolling, banking and leaving in CUzeboxEX.

Build 1 is published on uzenet.us as `FN_FARKL.UZE`. The bounded `farkle-v1`
browser path passed command-filter tests and a live guest run through library
loading, AVR bootstrap, joining, readying, selecting scoring dice, banking,
and leaving. The public download matches the local build byte-for-byte.
Physical hardware and original-client cross-play remain unverified. This
client currently has no music or sound effects and uses one local seat at a
time; the four identity slots do not implement simultaneous hot-seat play.

References: [original client](https://github.com/RichStephens/fujinet-fujirkle)
and [original server](https://github.com/FujiNetWIFI/servers/tree/42d1b3344b2ef33a8aa04e9e4a1061501c9d0ecc/fujinet-game-system/fujirkle/server).
The AVR implementation uses the existing Uzebox FujiNet dice/font tiles;
it does not copy the original client's platform code or music.
