# Bridge: Room tunnel 8, protocol 12, shared HTTP service

Run `python server/bridge_service.py --port 8096`. All eight tables require four
humans. UzeNet maps authenticated UID/local slot pairs to private HTTP sessions;
direct FujiNet clients connect to the same service without UzeNet credentials.

## Requests

UART framing: `F8 0C`, then exactly 12 bytes:

```text
[12, sequence, localSlot, command, table, revisionLo, revisionHi,
 count, argument, 0, 0, 0]
```

| Command | Number | Count / argument |
|---|---:|---|
| STATE / join | 1 | 0/0, or count 1 and auction page 0–39 |
| CALL | 2 | Count 1, call code 0–37 |
| PLAY | 3 | Count 1, card ID 0–51 from the active hand |
| READY | 4 | 0/0, next deal/rematch |
| LEAVE | 5 | 0/0 |

Three trailing bytes must be zero. Tables and local slots are zero-based (0–7
and 0–3 respectively). Local slot distinguishes devices under one Room identity;
actual North/East/South/West chairs 0/1/2/3 are assigned in join order. Mutations
except LEAVE require the current revision; STATE ignores it. Calls and cards
cannot be supplied for a different player by changing packet fields.

**Calls:** 0 pass, 1–35 contracts ascending by level then C,D,H,S,NT, 36 double,
37 redouble. Contract code is `1 + (level-1)*5 + strain`, strain 0–4. A new bid
must exceed the previous bid. Only the opponents of the current bidder's team
may double an undoubled contract; only that bidder's team may redouble a doubled
one. Passes retain the current bid/doubling; a higher bid clears doubling.

**Cards:** `suit*13 + rank`, suits clubs/diamonds/hearts/spades 0–3, ranks two 0
through ace 12. 255 means no card/chair. PLAY always acts on the active hand;
the server checks that the session controls it. Declarer controls dummy.

## Replies

`[12, sequence, localSlot, status, offsetLE16, totalLE16, data...]`.
Status 0 succeeds, 1 rejects an operation. Offset is zero. Success other than
LEAVE returns exactly **144 state bytes**; LEAVE and errors return zero bytes.
Invalid bids/cards do not change the auction, hands or scores. Lease expiration
can still occur while processing any request.

| State offset | Size | Value |
|---|---:|---|
| 0 | 1 | WAIT 0, AUCTION 1, PLAYING 2, DEAL_OVER 3, MATCH_OVER 4, LEFT 5 |
| 1 | 1 | Your actual chair 0–3 |
| 2 | 1 | Active auction bidder or active hand, or 255 |
| 3 | 1 | Controlling actor; declarer when active hand is dummy, otherwise active chair |
| 4–6 | 3 | Dealer, deal number 0–4, vulnerability bits (NS=1, EW=2) |
| 7–8 | 2 | Final/current contract code 0–35, doubling 0/1/2 |
| 9 | 2 | Revision, little endian |
| 11–13 | 3 | Declarer, dummy (255 until assigned), dummy-exposed flag |
| 14–15 | 2 | Ready bitmask, occupied-chair bitmask |
| 16–18 | 3 | NS tricks, EW tricks, current trick length 0–3 |
| 19 | 1 | Last completed trick winner or 255 |
| 20 | 4 | Cumulative NS/EW uint16 scores |
| 24 | 4 | Last deal's NS/EW uint16 awards |
| 28 | 12 | Six uint16 components: contract, game/part-score bonus, slam, insult, overtricks, undertrick penalty |
| 40 | 1 | Award recipient team 0 NS / 1 EW, or 255 before result/passout |
| 41–43 | 3 | Declarer's partnership tricks, contract target tricks, made flag 0/1 or 255 before result/passout |
| 44 | 4 | Remaining hand counts, N/E/S/W |
| 48 | 4 | Current trick chairs, padded 255 |
| 52 | 4 | Current trick cards, padded 255 |
| 56 | 4 | Last completed trick chairs, padded 255 |
| 60 | 4 | Last completed trick cards, padded 255 |
| 64 | 1 | Your hand count |
| 65 | 13 | Your sorted cards, padded 255 |
| 78 | 1 | Exposed dummy hand count; zero before opening lead |
| 79 | 13 | Exposed dummy cards, otherwise all 255 |
| 92 | 2 | Legal mask over your hand indices |
| 94 | 2 | Legal mask over dummy indices, nonzero only for controlling declarer |
| 96 | 5 | Legal auction-call mask, bit = call code |
| 101 | 2 | Total calls in auction, including passes/doubles/redoubles |
| 103–104 | 2 | Returned auction page index, number of entries 0–8 |
| 105 | 16 | Up to eight chronological (chair,call) pairs, padded 255 |
| 121 | 16 | Four deals' NS/EW uint16 awards, four bytes per deal |
| 137–139 | 3 | Match winner team mask (NS=1,EW=2,tie=3), passed-out flag, consecutive passes |
| 140 | 4 | Reserved zero |

All multibyte fields and masks are little endian. Legal masks are zero for
players who cannot act. Dummy appears to everyone only after the opening lead;
the other hidden hands are never included. Dummy's own session cannot play its
cards: it is declarer's turn to act when byte 2 is dummy and byte 3 is declarer.

Auction page 0 is the latest eight calls, page 1 the preceding eight, etc. Entries
within a page are chronological. The requested page is clamped to the oldest
available; byte 103 reports the actual page. Legal auctions fit within 320 calls.
Scores use the exact four-deal variant described in the project README, including
zero-point passed-out deals and no part-score carry-over or honors.

## Installation and recovery

`install_uzenet.py --uzenet-root PATH --browser` creates
`default/bridge-integration.patch`. `--apply` preserves `.before-bridge` backups,
adds opt-in `--bridge --bridge-port 8096` dispatch, copies `bridge_adapter.py`,
and optionally adds FNBRIDG1 to the bounded browser gateway. Protocol 12 collisions
are rejected. Keep all existing sidecar flags/socket settings. Nothing is
restarted or published by this installer.

The HTTP bridge always connects to loopback. For direct FujiNet access, publish
the service through an HTTP(S) reverse proxy at a fixed base URL and forward
`/session`, `/request`, `/health` and `/` relative to that base. Disable caching
and query-string logging for `/request`, whose URL contains a bearer token.
Apply the host's normal public connection/rate limits.

Poll STATE every 1–2 seconds. The client waits 0.3 seconds between commands; the
server limits new requests to five/second per session. An exact last request can
reuse its cached reply within 180 seconds. After a lost CALL/PLAY/READY, fetch
STATE rather than automatically repeating the mutation. Queued actions retain
their original revision; stale actions require explicit refresh and selection.

Sessions expire after 180 inactive seconds. There is no decision clock while
clients continue polling. Leaving during a match ends the table for remaining
humans; everyone leaves to reset it. Waiting tables can replace departures.
At most 128 sessions are retained. State is in memory. Game service restart loses
matches; bridge restart loses private UID/slot-to-token mappings.

The optional `--lobby-config` publisher advertises all eight human tables using
the [FujiNet registry schema](https://github.com/FujiNetWIFI/fujinet-lobby/blob/main/server/README.md).
Supply an allocated Bridge AppKey, public URL and real client downloads. The
example is intentionally incomplete; no public registration has been made.
