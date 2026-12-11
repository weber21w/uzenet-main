# Texas Holdem adapter (version 5)

The pinned original server runs on loopback. A build-copy patch disables
public lobby registration and binds 127.0.0.1 even with GO_PROD enabled.
The upstream checkout stays unchanged. Tests do not contact public game servers.

## Local setup (Linux/WSL)

```sh
python3 fujinet/integration/prepare.py --game texasholdem
python3 fujinet/integration/run.py --game texasholdem --port 8092
```

Use `prepare.py --go /path/to/go` to select a compiler. Add `--holdem-port 8092`
to the existing tunnel-8 adapter alongside the other game ports. Room must
already have its tunnel socket configured; the adapter does not start servers.
The browser bridge recognizes `holdem-v1`, requires gameplay access, and limits
transparent UART commands to the FNHOLDEM bootstrap and six-byte tunnel frames.
The website selects it by catalog Room ID or embedded UZROMID1 identity.

## Wire format

Room envelope: big-endian user ID uint16, tunnel uint8 (8), length uint16.
UART framing: `F8 length payload`.

Request: `05 sequence seat command table argument`.
Seats 0..3 are scoped by authenticated user ID. Tables: 0 Basement, 1 Den,
2 two bots, 3 four bots, 4 six bots. Command 1 joins/reads state, 2 moves,
5 leaves. Move arguments are fixed codes:

| Argument | Move |
| --- | --- |
| 0 | FO fold |
| 1 | CH check |
| 2 | CA call |
| 3 | BL low bet |
| 4 | BH high bet |
| 5 | RL low raise |
| 6 | RH high raise |
| 7 | AI all-in |

The client only sends offered actions; the original server adjudicates them.
Replies: `05 sequence seat status offsetLE16 totalLE16 data...`.
Status 0 succeeds, 1 rejects or reports upstream failure. Each chunk has at
most 240 data bytes. Leave returns total 0. State is 165 + 33 bytes per player,
up to 429 bytes:

| Offset | Field |
| --- | --- |
| 0 | Result string[81] |
| 81 | Round: 0 waiting, 1 pre-flop, 2 flop, 3 turn, 4 river, 5 showdown |
| 82 | Pot uint16 |
| 84 | Active player, 255 none; player 0 is local |
| 85 | Move seconds remaining |
| 86 | Spectating flag |
| 87 | Community cards[11] |
| 98 | Offered move count, at most 5 |
| 99 | Five records: code[3], label[10] |
| 164 | Player count |
| 165 | Players: name[9], status, bet uint16, move[8], purse uint16, hand[11] |

Words are little endian; strings are NUL-padded. Cards are rank/suit pairs;
`??` conceals opponent cards. The client displays two hole cards per player
and five community cards. It assembles a complete validated state before
replacing the screen state, and discards queued actions if betting changes.

The adapter restricts paths, tables and moves, disables redirects/proxies,
bounds HTTP time/size and caps cached identities at 128, expiring after 120s.
It limits each identity to four requests/second and returns the cached result
for the most recent identical request. This is not durable exactly-once
execution: clients refresh rather than retry uncertain moves.

## Tests

```sh
python3 fujinet/integration/test_holdem.py
```

This starts an isolated server and exercises two human seats through each
street, all-in runout, hidden/revealed cards, duplicate moves, next hand,
leave/rejoin, invalid requests and eight-player fragmentation.

With a fresh local server on 8092, run on Windows:

```powershell
python fujinet/integration/test_holdem_rom.py --emulator C:/cuzebox-dev-green-led/cuzebox-ex-main/cuzebox.exe
```

Logs and screenshots are under `build/fujinet/texasholdem/`. The test substitutes
a local UART bridge for Room authentication and checks the actual ROM's join,
betting, community cards, seven-player paging and leave/rejoin controls.
Browser filter tests: `python -m unittest test_holdem_gateway` from
`uzenet-browser/`. The upstream server's `go test -tags purego ./...` also passes.

Production deployment and real-hardware/mixed-FujiNet-client checks remain
outstanding. No live server configuration is changed by this port.
