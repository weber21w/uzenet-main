# Dominoes protocol 16

Identity `FNDOMIN1`, build 1; loopback HTTP port 8100. Tables 0–3 have two players (active seat mask 5: seats 0 and 2); tables 4–7 have four (mask 15). Seat numbers are zero-based on the wire, P1–P4 on screen. Human occupancy and ready masks use compact chair bits, unlike bot masks which use seat bits.

## HTTP and transport

GET `/session` returns 32 lowercase hexadecimal token characters with no newline. GET `/request?session=TOKEN&data=24HEX` returns a binary reply. GET `/health` identifies protocol 16. `/` and `/?table=N` are informational. Direct HTTP uses identity slot 0 and no UART frame prefix. Poll about once a second; new requests are limited to one per 200 ms. Session and seat lifetime is 180 seconds, capacity 128. HTTP 403 means expired/unknown session; 400 malformed URL/data. Rule rejection uses HTTP 200 with reply status 1. Keep tokens and query strings out of access logs and use HTTPS for a public service.

UzeNet wraps requests and replies with Room tunnel 8 (`F8`, byte payload length). The bridge owns only `(authenticated user, slot)` to HTTP-session mappings, rewrites the slot to zero, restores it on return, and never retries mutations. Direct FujiNet HTTP and UzeNet players share the same authority.

## Requests: 12 bytes

`[16, seq, slot, op, table, revLo, revHi, count, a, b, c, 0]`

All unused arguments and the last byte must be zero. Slots 0–3 identify clients, not seats. Sequence is an 8-bit counter. All multibyte values are little-endian.

| Op | Meaning | Count | Arguments |
|---|---|---|---|
| 1 | STATE / join | 0 | Join a free human chair during WAIT, or poll |
| 2 | PLAY | 2 | Domino ID 0–27, end 0 left / 1 right |
| 3 | DRAW | 0 | Draw exactly one, only when no tile fits; turn stays |
| 4 | READY | 0 | Human vote for a new hand after WON |
| 5 | LEAVE | 0 | Release seat |
| 6 | CONFIG | 3 | Bot seat mask, difficulty 0–2, pacing 0–2; WAIT host only |
| 7 | FILL_START | 0 | Host fills empty chairs with bots and starts |
| 8 | PASS | 0 | Only if no tile fits and yard is empty |

All mutations except LEAVE require the exact latest revision. Every accepted draw, play, pass, seat/configuration change and readiness vote increments it. The latest exact request per identity is cached: retrying that same request returns the same response without another action. A different request replaces the cache. After an uncertain reply, poll STATE with a new sequence to discover the outcome; do not blindly send a new PLAY/DRAW. Stale revision or illegal action is rejected atomically.

## Reply: header 8 plus state 128

`[16, seq, slot, status, 0, 0, sizeLo, sizeHi]` then data. Status 0 success / 1 rejected. Successful STATE and mutations other than LEAVE return 128 bytes, total 136. Successful LEAVE and errors return no data, total 8.

| State offset | Meaning |
|---|---|
| 0 | WAIT 0, PLAYING 1, WON 2, LEFT 3 |
| 1 | Your actual seat |
| 2 | Seat whose turn it is |
| 3 | Number of players 2 or 4 |
| 4 | Active seat mask 5 or 15 |
| 5 | Ready human chair mask |
| 6 | Winner seat mask; 255 unfinished, 0 drawn hand |
| 7–8 | Revision |
| 9 | Occupied human chair mask |
| 10 | Bot seat mask |
| 11–12 | Difficulty and pacing: Easy/Fast 0, Normal 1, Hard/Slow 2 |
| 13 | Host seat |
| 14–17 | Hand counts for seats 0–3 |
| 18 | Boneyard count |
| 19 | Chain length |
| 20–21 | Exposed left/right values 0–6, or 255 on an empty chain |
| 22 | Consecutive passes |
| 23 | Starting seat |
| 24–51 | Ordered oriented chain, 255 padding |
| 52–79 | Only your own tile IDs, 255 padding; hand count at 14+your seat |
| 80–83 | Left-playable tile-ID mask, only on your live turn |
| 84–87 | Right-playable tile-ID mask |
| 88–91 | Remaining pip totals per active seat after WON, otherwise 255 |
| 92 | Winner's awarded points, 0 for a drawn hand |
| 93–94 | Accepted action count, including individual draws and passes |
| 95 | Last action op, 0 before first action |
| 96–98 | Last action args, zero padding; draws do not reveal drawn tile |
| 99 | Required opening tile, 255 during WAIT |
| 100–127 | Reserved, zero |

WAIT sends no deal: counts zero, yard 28, empty chain/hand, no opening. Starting shuffles a fresh deal using SystemRandom. No opponent tiles, boneyard order, shuffle seed, future draws or in-play opponent pip totals are sent. All hands remain private even after completion except for their pip totals.

## Domino encoding and house rules

IDs enumerate `(a,b)` with `0 <= a <= b <= 6`, sorted by a then b: 0=(0,0), 1=(0,1), … 6=(0,6), 7=(1,1), … 27=(6,6). In a chain entry, bits 0–4 are the ID and bit 5 reverses the faces. Bits 6–7 are zero. Normal orientation has a on the left, b on the right. Adjacent faces always match. The authority automatically orients a PLAY and either prepends or appends it. Doubles do not branch.

Two players get seven each, four get six. Highest dealt double must open; without doubles, highest pip sum opens, with deal order resolving ties. The opening tile is public. Draw one at a time only while unable to play, keeping the turn; all yard tiles can be drawn. Pass only when unable to play with an empty yard. A play resets consecutive passes. Emptying a hand wins immediately, including if another player holds double blank. Everyone passing blocks the hand; unique lowest pips wins, a tie draws. Award is sum of opponents' pips minus winner's pips. No cumulative match, partners, voluntary draw/pass, takeback, clock or spinner rules.

Rematches keep humans/bots/settings and require all humans ready. A departing/expired human ends the current hand (LEFT). Once all humans leave, the table resets. The host is the lowest occupied human chair. Bots act at .2/.75/2 seconds plus computation/queue time and use no hidden opponent data.
