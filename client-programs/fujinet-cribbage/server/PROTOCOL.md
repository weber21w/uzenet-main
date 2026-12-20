# Cribbage protocol 18

ROM identity `FNCRIBB1`, build 1; default loopback HTTP port 8102. Eight two-player tables numbered 0–7. Seats 0/P1 and 1/P2; active mask 3. Cards are 0–51: suit `card/13` in C,D,H,S order, rank `card%13+1`, Ace=1 through King=13. Ace is low; face cards count ten for pegging/fifteens. Unknown/unused card fields are 255.

## Transport

GET `/session` returns exactly 32 lowercase hexadecimal token characters, no newline. GET `/request?session=TOKEN&data=24HEX` returns binary protocol bytes. GET `/health` identifies the service; `/` and `/?table=N` are informational. Direct HTTP uses slot 0 and no UART prefix. HTTP 403 means expired/unknown session; 400 malformed URL/data. Game-rule rejection uses HTTP 200 with status 1. Sessions/seats expire after 180 seconds, maximum 128; poll roughly once a second, no faster than one new request per 200ms. Use HTTPS publicly and suppress token/query logging.

UzeNet uses Room tunnel 8 (`F8`, one-byte payload length). The bridge maps authenticated `(user, identity slot)` to an HTTP session, rewrites slot to zero and restores it on return. It owns no second game state and never retries mutations. Direct FujiNet HTTP and UzeNet clients share one authority.

## Request: 12 bytes

`[18, seq, slot, op, table, revLo, revHi, count, a, b, c, 0]`

Slot 0–3 identifies the client, not its seat. Sequence is an 8-bit counter. Multibyte fields are little-endian. Zero unused arguments and padding.

| Op | Name | Count | Args |
|---|---|---|---|
| 1 | STATE / join | 0 | Join a free human seat during WAIT, or poll |
| 2 | DISCARD | 2 | Two distinct indices 0–5 into your sorted six-card hand |
| 3 | PLAY | 1 | Index 0–3 into your sorted four-card kept hand |
| 4 | NEXT | 0 | Acknowledge show stage / next deal / rematch |
| 5 | LEAVE | 0 | Release own seat |
| 6 | CONFIG | 3 | Bot seat mask, difficulty 0–2, pacing 0–2; host in WAIT |
| 7 | FILL_START | 0 | Host reserves empty seat as bot and deals |
| 8 | GO | 0 | Only on your pegging turn with no legal card |

Both players may discard independently; once committed, their discard is locked. After both, the starter is exposed and heels scored. PLAY indices stay stable through that deal; a used card cannot be replayed.

Every mutation except LEAVE requires the exact current revision. The most recent exact request/reply per identity is cached; its exact retry does not execute again. A different request replaces that cache. After an uncertain reply, poll STATE with a new sequence to learn the outcome; do not blindly issue a fresh DISCARD or PLAY. Stale/illegal mutations are rejected atomically. Another player or bot may act between your poll and mutation: refresh and reconfirm after rejection.

## Reply: header 8 plus state 128

`[18, seq, slot, status, 0, 0, sizeLo, sizeHi]` then payload. Status 0 success / 1 rejected. Successful non-LEAVE replies carry 128 bytes, total 136. Successful LEAVE and errors have no state, total 8.

| State offset | Meaning |
|---|---|
| 0 | WAIT 0, DISCARDING 1, PEGGING 2, SHOW 3, ROUND 4, WON 5, LEFT 6 |
| 1 | Your assigned seat |
| 2 | Pegging turn, 255 outside pegging |
| 3–4 | Player count 2, active mask 3 |
| 5 | Human acknowledgment mask for the current counting/deal/rematch stage |
| 6 | Winner 0/1, 255 unfinished |
| 7–8 | Revision |
| 9–10 | Human and bot seat masks |
| 11–12 | Difficulty and pacing, each 0–2 |
| 13 | Host seat |
| 14–15 | Current scores, capped at 121 |
| 16–17 | Previous scores for rear peg positions |
| 18 | Dealer seat |
| 19 | Discard-completed seat mask, no opponent discard indices |
| 20–21 | Deal number |
| 22 | Starter card, 255 before both discard |
| 23 | Current pegging count 0–31 |
| 24 | Go-called seat mask for this segment |
| 25 | Last player in this segment, 255 if none |
| 26 | Show stage 0 non-dealer, 1 dealer, 2 crib, 3 done |
| 27 | Public pegging history length, 0–8 |
| 28 | Current segment length, 0–8 |
| 29–34 | Your original sorted six-card hand |
| 35–42 | Four kept cards per seat; only yours until SHOW/ROUND/WON |
| 43–46 | Crib cards, hidden until SHOW/ROUND/WON |
| 47–48 | Used-card fields: own actual four-bit index mask; opponent anonymous prefix mask of equal popcount until reveal |
| 49 | Your six-bit discard-index mask; opponent's mask is never sent |
| 50–57 | Public history card IDs, padded 255 |
| 58–65 | History owners 0/1, padded 255 |
| 66–73 | Current pegging segment cards, padded 255 |
| 74–77 | Last awarded score event: player, kind, points, detail |
| 78–80 | Prospective non-dealer/dealer/crib hand totals, at the show |
| 81–95 | Three five-byte scoring breakdowns, at show or game end: fifteens, pairs, runs, flush, nobs |
| 96–127 | Reserved, zero |

Event kinds: 0 none, 1 heels, 2 pegging, 3 go, 4 hand/crib count, 5 last card. Peg detail is cumulative count; count detail is show stage. Events describe the last nonzero award. Scores determine progress/winner; do not add an event again on every poll. A zero-point hand can advance without replacing the previous event. A game can end from pegging/heels before prospective show totals have been computed; show breakdowns can still be computed from the revealed cards.

WAIT sends unknown card fields and zero scores/history. Online shuffles use SystemRandom; deck order and seed are not sent. Opponent kept/discarded cards and crib are private until the show or game end. Anonymous used-card masks expose only a count, avoiding leakage of sorted hand indices. Only actually played cards, their owners and public scores/counts are exposed during pegging.

## Counting and transitions

Six cards each, two discarded to the dealer's crib; automatic starter cut. Jack starter awards dealer two immediately. Non-dealer leads. Play under or equal to 31; GO only if unable. Go closes a segment once neither player can continue, awards the last player one, resets count and lets the other player lead, skipping an empty hand. Exactly 31 awards two without an extra go/last point. Pegging also scores fifteens, trailing pairs/triples/quads and longest distinct-rank suffix runs in any order.

After all eight cards are played, SHOW reveals both kept hands and crib, with non-dealer highlighted first. Each human sends NEXT; once every human acknowledges, that stage is awarded, then dealer, then crib. Bots need no acknowledgment. After crib, ROUND displays totals; both humans NEXT to alternate dealer and deal again. First to reach 121 wins immediately; further hands/cribs are not awarded. WON NEXT votes for a fresh 0–0 match with a newly chosen dealer. A human leaving/expiring ends the game; the last human leaving resets the table.

Scoring: each subset totaling 15 scores two; pairs score two per combination; only longest runs count, including multiplicity; hand flush is four or five, crib flush only five; a kept Jack of starter suit scores one for nobs. Automatic scoring, no muggins, manual claims, skunk match-point statistics or alternate multiplayer variants.
