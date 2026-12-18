# Stratego-style protocol 17

ROM identity `FNSTRAT1`, build 1. Default HTTP loopback port 8101. Eight tables 0–7, each with Red seat 0 and Blue seat 1. Active mask 3. Red deploys on rows 6–9; Blue on rows 0–3. Red moves first. Coordinates are row-major `row*10+column`, 0–99. Lakes occupy rows 4 and 5, columns 2,3,6,7.

## Transport

GET `/session` returns exactly 32 lowercase hexadecimal token characters without a newline. GET `/request?session=TOKEN&data=24HEX` returns binary data. GET `/health` identifies the service. `/` and `/?table=N` are informational. Direct HTTP uses slot 0 and no UART prefix. Tokens and seats expire after 180 seconds; capacity 128. Poll roughly once a second, not faster than one new request per 200ms. HTTP 403 means expired/unknown session, 400 malformed data; game rejections use HTTP 200 with status 1. Use HTTPS publicly and keep tokens/query strings out of access logs.

UzeNet uses Room tunnel 8 (`F8`, one-byte payload length). The bridge maps authenticated `(user, identity slot)` to an HTTP session, rewrites/restores slot, and does not maintain game state or retry mutations. FujiNet HTTP and UzeNet clients therefore share one authority.

## Request: 12 bytes

`[17, seq, slot, op, table, revLo, revHi, count, a, b, c, 0]`

Slots 0–3 are identities, not army seats. All unused arguments and padding must be zero. Sequence is an 8-bit counter. Multibyte fields are little-endian.

| Op | Name | Count | Args |
|---|---|---|---|
| 1 | STATE / join | 0 | Join empty non-bot seat during WAIT, or poll |
| 2 | MOVE | 2 | Source, destination; your battle turn only |
| 3 | SWAP | 2 | Two own deployment squares, own setup unlocked |
| 4 | READY | 0 | Lock own setup, or vote for rematch after WON |
| 5 | LEAVE | 0 | Release own seat |
| 6 | CONFIG | 3 | Bot seat mask, level 0–2, pacing 0–2; host during WAIT |
| 7 | FILL_START | 0 | Host reserves remaining seat as bot and starts SETUP |
| 8 | RANDOMIZE | 0 | Shuffle own unlocked setup only |

All mutations except LEAVE require an exact current revision. Every accepted mutation/readiness/seat change increments it. The most recent exact request per identity is cached; retrying it returns the previous reply without executing again. A different request replaces that cache. Recover an uncertain mutation by polling STATE with a new sequence; do not blindly resend a new MOVE or SWAP. A stale or illegal request is rejected atomically. A bot may act between a poll and a new mutation, so refresh and ask for confirmation after stale rejection.

## Reply: header 8 + state 160

`[17, seq, slot, status, 0, 0, sizeLo, sizeHi]` followed by payload. Status 0 success / 1 rejected. Successful non-LEAVE replies carry 160 bytes (total 168). Successful LEAVE and errors carry none (total 8).

| State offset | Meaning |
|---|---|
| 0 | WAIT 0, SETUP 1, PLAYING 2, WON 3, LEFT 4 |
| 1 | Your army seat 0–1 |
| 2 | Current battle turn |
| 3–4 | Player count 2, active mask 3 |
| 5 | Setup-locked mask during SETUP; rematch-ready mask otherwise |
| 6 | Winner 0 Red, 1 Blue, 2 draw, 255 unfinished |
| 7–8 | Revision |
| 9 | Human seat mask |
| 10 | Bot seat mask |
| 11–12 | Bot difficulty and pacing, each 0–2 |
| 13 | Host seat |
| 14–113 | Filtered 100-square board |
| 114–115 | Last source for each army, 255 before first move |
| 116–117 | Last destination for each army, 255 before first move |
| 118–119 | Same-pair traversal counts, maximum 3 |
| 120–125 | Last battle: source, destination, attacking rank, defending rank, outcome, attacker seat; all 255 before first combat |
| 126–127 | Move count |
| 128–129 | Consecutive non-combat moves, draw at 200 |
| 130–159 | Reserved, zero |

WAIT sends an empty board. Starting a game creates two fresh SystemRandom armies; bot armies are locked automatically. Humans may swap or randomize only their own unlocked army, independently of the battle turn. Both READY bits start battle, with Red first; Red having no legal move loses immediately. READY after game end votes for a fresh SETUP. A human leaving ends the game (LEFT); the last leaving resets the table.

## Piece encoding and secrecy

Zero is empty. Nonempty bytes use bits 0–3 rank, bit 4 owner (0 Red / 1 Blue), bit 5 publicly revealed, bit 6 has moved; bit 7 is zero. Ranks 1 Spy, 2 Scout, 3 Miner, 4 Sergeant, 5 Lieutenant, 6 Captain, 7 Major, 8 Colonel, 9 General, 10 Marshal, 11 Bomb, 12 Flag. Rank 15 means an anonymous enemy, never a movable local piece. Ranks 13/14 are invalid.

Army counts by rank 1–12 are `[1,8,5,4,4,4,3,2,1,1,6,1]`. Generated flags start on the back row; human swaps may move them anywhere in their four deployment rows.

Own pieces have actual ranks. Unrevealed enemy pieces replace rank with 15; owner, public revealed/moved bits remain. One-step movement does not reveal rank; a longer Scout move does. Both combat ranks are public, and surviving ranks remain revealed as a memory aid. WON reveals all surviving pieces; LEFT retains normal filtering. Neither seeds nor hidden ranks are transmitted. Opponent setup permutations produce identical snapshots except public revision/readiness metadata.

## Movement and combat

Orthogonal movement only. Scouts move/attack any distance along a clear line; other movable pieces move one square. Bombs/flags are immobile. No jumping, own occupied target or lake entry. Three consecutive traversals of the same pair on an army's own turns are permitted; a fourth reversal is rejected. A different move resets that army's sequence. General tournament chasing restrictions are not implemented.

Combat outcome 0: attacker removed, defender stays; 1: attacker occupies target, defender removed; 2: both removed. Higher rank wins, equals remove both. Miner attacking Bomb wins; other attackers lose to Bombs. Spy attacking Marshal wins; Marshal attacking Spy wins. Any movable piece captures Flag. Capturing Flag or leaving the next player without legal moves wins. After 200 consecutive non-combat moves, draw; any combat resets that count.

Bots use only own ranks, anonymous enemy occupancy/public moved state and publicly revealed ranks. Easy randomizes legal moves; Normal favors progress and favorable attacks; Hard also avoids adjacent known threats. Pacing delays are .2/.75/2 seconds plus computation/queue time. There is no voluntary pass, takeback, clock, save/resume or tournament pursuit adjudication.
