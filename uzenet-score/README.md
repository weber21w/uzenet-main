# uzenet-score — authenticated high scores and per-game Elo

`uzenet-score` is UzeNet's authoritative score sidecar. It supports two independent
models under the same authenticated Room tunnel:

- **High-score boards** for single-player records, times, moves, points, etc.
- **Elo ratings** for mutually confirmed two-player competitive results.

In both cases Room supplies the authenticated account and eight-byte ROM ID. A
game never transmits a username, UID or ROM ID.

## High-score boards

The simplest possible game-side submission is board 0 plus one unsigned 32-bit
score. With normal Room tunnel framing the payload is:

```text
[F7][05][10][score:u32]
```

That is all a one-board game needs to send. Room injects the authenticated UID
and connected ROM ID before forwarding the record to this sidecar. The shared
`uzenet_compact_protocol.h` also provides zero-allocation helpers:

```c
uint8_t payload[5];
uint8_t length = UzenetScoreBuildSubmit(payload, score);
/* send payload on tunnel UN_TUNNEL_ELO (7) */
```

A game with multiple categories adds one byte:

```text
[F7][06][11][board:u8][score:u32]
```

For example Solitaire could reserve board 0 for Normal Time and board 1 for
Expert Time. Board IDs are 0..255. A board is lazily created as enabled,
`higher is better`, with a generic name when first used, so board 0 requires no
server setup at all. An administrator can rename it or change it to `lower is
better` before release for completion-time/move-count boards.

Scores are raw unsigned 32-bit integers. The optional board `unit` is display
metadata only (`points`, `ms`, `frames`, etc.); it does not change wire format.

### Exact duplicate rule

The storage uniqueness key is exactly:

```text
(room_rom_id, board_id, user_id, score)
```

Therefore:

- the same user submitting the exact same score again creates **no new row**;
- that retry returns `DUPLICATE` and the original score/rank;
- the same user may submit a different score;
- another user may submit the exact same numeric score and gets their own row;
- equal values are displayed as tied ranks.

This makes score submission naturally idempotent while preserving legitimate
ties and a user's distinct-score history.

A client may request the top 1..8 entries for a board with:

```text
[12][board:u8][count:u8]
```

Persisted submission responses are:

```text
[90][status][board][score:u32][rank:u16]
```

where status is `0 OK`, `1 DUPLICATE`, `2 DISABLED`, `3 INVALID`, or `4 ERROR`.
The game is free to ignore this response if it only wants fire-and-forget score
submission.


## Rating model

Defaults for a game that has never been configured are:

- starting Elo: **1200**
- K-factor: **32**
- enabled: yes

The administrator may change the starting rating and K-factor independently for
each ROM ID. The starting value is prospective: players who already have a
rating are not reset when it changes. K-factor changes affect future matches.

The normal Elo expectation is used:

```
E = 1 / (1 + 10 ^ ((opponent - player) / 400))
new = old + round(K * (score - E))
```

where score is `1` for a win, `0.5` for a draw and `0` for a loss. One common
K-factor is applied to both players, and player two receives the inverse delta,
so every rated match is zero-sum.

A fresh 1200-vs-1200 decisive match with K=32 therefore produces **1216 / 1184**.

## What is rated

The initial protocol deliberately rates only **two authenticated human players**
in one running RSVP. The following are not rated:

- CPU matches;
- the same account playing itself;
- three- or four-player rooms;
- games where only one player reports a result;
- contradictory result reports.

This keeps the model conventional and prevents the server from silently
inventing a multiplayer-Elo policy for games that were not designed for one.

## Trust boundary

The AVR never submits a username, opponent UID, game ID or rating.

Each player reports only its own result to Room tunnel 7:

```
[F7][03][01][rsvp_id][result]
```

where result is:

- `0` loss
- `1` draw
- `2` win

Room obtains both UIDs, the eight-byte ROM ID and the running-match identity
from the authenticated RSVP. It waits for compatible reports (`WIN/LOSS`,
`LOSS/WIN` or `DRAW/DRAW`) and then emits one authoritative sidecar record.
Two incompatible claims are returned as a conflict and nothing is persisted.

Every match/rematch receives a random eight-byte match key. `elo_matches` has a
UNIQUE constraint on that key, making a retry idempotent instead of rating the
same match twice.

## AVR tunnel protocol

Tunnel: **7** (`0xF7` with normal Room tunnel framing).

Client commands:

| Command | Payload | Meaning |
|---|---|---|
| REPORT `01` | `[01][rsvp][result]` | Report only this player's result |
| SELF `02` | `[02]` | Current user's rating for the connected ROM |
| TOP `03` | `[03][count]` | Top 1–8 players for the connected ROM |

Immediate Room state response is `[80][state]`:

- `0` submitted to persistent score service
- `1` waiting for opponent report
- `2` invalid match/report
- `3` match is not rateable
- `4` conflicting reports

After persistence, each player receives:

```
[81][status][my_rating:u16][delta:s16][opponent_rating:u16][games:u16]
```

A SELF response is:

```
[82][status][rating:u16][games:u16][wins:u16][losses:u16][draws:u16]
```

TOP responses begin `[83][status]...` and contain compact UID/rating/game/name
records. See `protocol.py` and `../uzenet-room/uzenet_compact_protocol.h` for the
canonical constants.

Games should report the final result **before** sending `MATCH_DONE`. They may
show the immediate WAITING/SUBMITTED state and update their result screen when
the persisted `81` response arrives. A network failure before mutual agreement
simply leaves the match unrated.

## Persistence

All state lives in the normal `/var/lib/uzenet/accounts.db` and is therefore
covered by UzeNet's existing coherent backup/restore process:

- `highscore_boards` — per-ROM/per-category name, direction, unit and enabled policy;
- `highscores` — immutable distinct user/score submissions;
- `elo_game_config` — per-ROM starting rating/K/enabled policy;
- `elo_ratings` — current/peak rating and W/L/D counters;
- `elo_matches` — immutable before/after/delta ledger.

The high-score uniqueness constraint suppresses exact per-user duplicates at
the database boundary, and the Elo ledger makes every rating change auditable.

## Web/API

- `/api/scores` — public Elo summaries plus high-score boards/top entries
- `/api/highscores/<ROMID>/<board>` — public board details
- `/api/elo/<ROMID>` — public Elo standings
- `/api/account/highscores` — signed-in user's per-board best/distinct count
- `/api/account/elo` — signed-in user's ratings
- `/api/admin/highscores` — board name/direction/unit/enabled policy
- `/api/admin/elo` — Elo configuration and standings
- `/scores.html` — public high-score and Elo scoreboards

The admin page can configure each high-score board independently and set the
starting Elo, K-factor and enabled state per ROM ID.

## Service integration

Production uses Room's private Unix sidecar socket `/run/uzenet/room.sock`.
`UZENET_ROOM_TCP=127.0.0.1:<port>` exists only for software integration tests
against Room's loopback test listener; non-loopback values are rejected.

Run tests with:

```sh
make test
```

The Room integration test additionally starts real Identity, Room and score
processes and verifies authenticated high-score submission as well as a 1200-vs-1200 Elo match becoming 1216/1184.

## Custom firmware clients

The asynchronous custom firmware path uses correlated sidecar RPCs alongside the
legacy tunnel formats. See [the shared score contract](../custom-firmware/SCORES.md).
Room and this service must be updated together; no database migration removes
existing scores. Development Joust boards 16..23 are separate from release boards.
