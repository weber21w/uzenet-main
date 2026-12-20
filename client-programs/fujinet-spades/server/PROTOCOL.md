# Spades protocol 19

Identity `FNSPADE1`, build 1; default HTTP loopback port 8103. Eight four-seat tables 0–7. Seats 0/2 form team 0, seats 1/3 team 1. Cards 0–51 use suits C,D,H,S (`card/13`) and rank Ace,2,…,King (`card%13`). Ace ranks highest; spades are permanent trump.

## Transport and requests

GET `/session` returns exactly 32 lowercase hexadecimal token characters, no newline. GET `/request?session=TOKEN&data=24HEX` returns a binary reply. `/health` identifies the service; `/` and `/?table=N` are informational. Direct HTTP uses identity slot 0, no UART framing. UzeNet uses Room tunnel 8 (`F8`, byte payload length). Its bridge maps authenticated `(user, slot)` to HTTP sessions, rewrites/restores slot and never owns another game state or retries mutations.

Sessions and occupied seats expire after 180 seconds, maximum 128 sessions. Poll roughly once per second; new requests are limited to one per 200ms. HTTP 403 means expired/unknown session; 400 malformed URL/data. Rule rejection is HTTP 200 with status 1. Use HTTPS publicly and suppress session tokens and query strings from access logs.

Request 12 bytes: `[19, seq, slot, op, table, revLo, revHi, count, a, b, c, 0]`. Slots 0–3 identify clients, not seats. Sequence is an 8-bit counter. All multibyte fields are little-endian; zero unused arguments/padding.

| Op | Meaning | Count | Args |
|---|---|---|---|
| 1 | STATE / join | 0 | Join free non-bot seat during WAIT, or poll |
| 2 | BID | 1 | 0 nil or 1–13 tricks, on your bidding turn |
| 3 | PLAY | 1 | Owned legal card ID, not hand index |
| 4 | NEXT | 0 | Human next-deal/rematch vote |
| 5 | LEAVE | 0 | Release own seat |
| 6 | CONFIG | 3 | Bot seat mask, level 0–2, pacing 0–2; WAIT host only |
| 7 | FILL_START | 0 | Host fills empty seats with bots and deals |

Every mutation except LEAVE requires the exact current revision. Rule errors are atomic. The latest exact request/reply per identity is cached; exact retry returns the same response without execution. A different request replaces that cache. After an uncertain reply, poll STATE with a new sequence; do not blindly send a fresh BID/PLAY. After stale rejection, refresh and ask for confirmation again.

## Reply and filtered state

Header `[19, seq, slot, status, 0, 0, sizeLo, sizeHi]`. Status 0 success / 1 rejected. Successful non-LEAVE replies have 192 state bytes, total 200. LEAVE success/errors have no data, total 8.

| State offset | Meaning |
|---|---|
| 0 | WAIT 0, BIDDING 1, PLAYING 2, ROUND 4, WON 5, LEFT 6; 3 unused |
| 1 | Your seat |
| 2 | Current turn, 255 at hand/match end |
| 3–4 | Seat count 4, active mask 15 |
| 5 | Human next-deal/rematch vote mask |
| 6 | Winning team 0/1, 255 unfinished |
| 7–8 | Revision |
| 9–10 | Occupied human / reserved bot seat masks |
| 11–12 | Bot difficulty and pacing 0–2 |
| 13 | Host seat |
| 14–17 | Two signed 16-bit partnership scores |
| 18–21 | Two signed 16-bit last-hand changes |
| 22–23 | Bag remainders 0–9 |
| 24 | Dealer |
| 25 | Current trick leader |
| 26 | Spades broken flag |
| 27 | Completed tricks 0–13 |
| 28–29 | Deal number |
| 30–33 | Cards remaining per seat |
| 34–37 | Bids 0–13 or 255 unbid |
| 38–41 | Tricks taken per seat |
| 42 | Current trick length 0–3 |
| 43–46 | Current ordered trick cards, 255 padding |
| 47–50 | Current trick owners 0–3, 255 padding |
| 51–54 | Last complete trick cards, 255 before first trick |
| 55–58 | Last complete trick owners |
| 59 | Last trick winner, 255 if none |
| 60–72 | Only your sorted remaining hand, 255 padding |
| 73–76 | Public proven-void suit masks per seat, bits C,D,H,S |
| 77 | Public played-card count 0–52 |
| 78–129 | Public ordered played-card history, 255 padding |
| 130–181 | History owners 0–3, 255 padding |
| 182–183 | Legal own hand-index mask on your play turn, otherwise zero |
| 184–191 | Reserved, zero |

WAIT sends unknown private cards and empty public history/counts. No other hand, deck order or shuffle seed is transmitted. Cards are removed from your hand after play, so indices shift; send card IDs. Opponent/partner counts and inferred voids are public. Round end has empty hands; the full public history allows review of the played deal. Bots use only own cards and public information.

## Rules and lifecycle

P1/P3 versus P2/P4, 500 points, 52 cards, thirteen each. First dealer chosen randomly online; bidding and first lead begin left of dealer. Dealer rotates clockwise. Bid once, 0 nil or 1–13; no minimum partnership bid or combined-bid cap. Follow suit if able; otherwise any card. Highest spade wins or highest led suit. Spades cannot lead until broken unless only spades remain. No required first card or first-trick trump prohibition.

Combine non-nil bids. A made contract gives 10×bid plus one per regular overtrick; a set loses 10×bid. Nil independently gives +100 for zero tricks or −100 otherwise. Failed-nil tricks do not help the contract: they add one-point bags even when the partner is set. Add all bags to previous remainder; each ten deducts 100 and leaves the remainder. Score both teams after thirteen tricks, then compare: if either is at least 500, higher score wins; ties continue. There is no negative-score cutoff or blind nil. Signed score storage saturates at ±30,000.

The last trick is retained while the next one begins; no separate trick-acknowledgment operation is needed. At ROUND, every human NEXT votes for a new deal; bots need no votes. At WON, NEXT votes for a fresh 0–0 match. A leaving/expired human ends the current game; once all humans leave the table resets. The host is the lowest occupied human seat. Bot delays .2/.75/2 seconds are additional to processing/queue time.
