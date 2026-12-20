# Future FujiNet Atari client

No Atari executable is included. A future Atari 800/FujiNet client can join the same Spades service as Uzebox/UzeNet clients through direct HTTP once the service is installed. Existing unrelated game servers cannot execute these rules automatically.

1. Obtain the installed base URL; no public Spades endpoint is provisioned here.
2. GET `/session`, read exactly 32 ASCII token characters and retain them across requests.
3. Send a protocol-19 STATE request with identity slot 0 and table 0–7 as 24 hexadecimal characters in `/request?session=TOKEN&data=HEX`.
4. Read/validate the 8-byte binary header and stated payload: successful state 192 bytes, maximum reply 200. Handle partial reads, status 1, HTTP 400/403 and timeouts.
5. Use assigned seat byte 1. Your partner is `(seat+2)%4`; team is `seat%2`. Scores and hand changes are signed little-endian 16-bit values. Do not display negative scores as unsigned integers.
6. Render your remaining hand at 60–72. Card 255 means unused. Card IDs use C,D,H,S with Ace at suit index 0; Ace is high for trick comparison. PLAY sends an ID, not a compact hand index. The legal-index mask at 182–183 can highlight the current hand.
7. On your bidding turn send BID 0–13 after confirmation; 0 means nil, not pass. During play, follow suit and respect locked spade leads. Display both current trick and retained last trick so players can follow play without pausing every trick.
8. Never infer partner/opponent cards from placeholders; only own cards, public bids/counts/history/voids are available. A same-network Atari client can take P3 and partner with a P1 Uzebox player against bots P2/P4.
9. Recover uncertain mutations with a new-sequence STATE poll, never a blind fresh BID/PLAY. Exact retry caching only covers the latest request. Refresh and reconfirm on stale rejection.
10. Poll about once per second, including in menus, to retain the 180-second seat. LEAVE on quit. NEXT votes for another deal or rematch and waits for all humans. Host CONFIG/FILL_START handles mixed human/bot tables.

Direct HTTP requires no AppKey, WebSocket, JSON parsing or UzeNet UART framing. Use the actual FujiNet binary N: APIs and URL limits. The C rules header is reference code, not a verified cc65 drop-in. Use HTTPS publicly and exclude token-bearing queries from logs.

Optional lobby discovery requires a separately allocated Spades AppKey and actual client download URLs. The example intentionally contains neither.
