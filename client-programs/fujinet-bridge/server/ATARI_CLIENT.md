# Atari 800 / FujiNet Bridge client

The Atari can be a thin client: the server owns bidding legality, hidden hands,
tricks, declarer/dummy control and scores. Use the same HTTP service as Uzebox
players. No production Atari executable or physical Atari test is included yet.

1. Configure the service base URL and table, or later read the selected table
   URL from the game's allocated FujiNet lobby AppKey.
2. GET `BASE/session`; save the exact 32-character ASCII token (no newline).
3. Build the 12-byte request in [PROTOCOL.md](PROTOCOL.md), local slot 0. Encode
   it as 24 hex characters and GET `BASE/request?session=TOKEN&data=HEX`.
4. Read the binary HTTP body: normally **152 bytes**, the 8-byte envelope plus
   144-byte private state. LEAVE/errors have an 8-byte envelope only.

First join, table 0, sequence 1:

```text
0C 01 00 01 00 00 00 00 00 00 00 00
```

Hex: `0c0100010000000000000000`. Do not send UzeNet's UART `F8 0C` prefix over HTTP.
Validate sequence, status and lengths. Fields and masks are little endian.

During bidding, show your 13 cards, partnership/vulnerability, recent calls and
a selector containing only bits set in the 38-call mask. Send CALL with the code
(pass 0, contracts 1–35, double 36, redouble 37). Page the full auction in blocks
of eight using STATE's optional page argument; no large history buffer is needed.

During play, distinguish **active hand** (state byte 2) from **controlling
player** (byte 3). If you control dummy, select cards from bytes 79–91 using the
dummy legal mask. Otherwise use your hand at 65–77 and its mask. Send the selected
card ID; the server chooses the hand. Dummy stays absent until the opening lead.
The dummy player's own controls must not play for declarer.

For a 40-column Atari display, use overlapping cards or compact suit lists to
fit both hands, the contract, trick and turn prompt. Use a separate auction page
and result page. The server supplies every scoring component and the four-deal
scorecard, so no full bridge scoring engine is required in the client.

Poll every 1–2 seconds. Include the current revision on CALL/PLAY/READY. After an
uncertain response, fetch STATE instead of repeating the mutation. HTTP 403 means
the session expired or the service restarted: get a new token and explicitly
join again. HTTP 400 means malformed input; HTTP 200 with envelope status 1 is a
game rejection. The selected lobby URL and the private session token are distinct.

No AppKey has been reserved. Manual URL/table entry works before lobby support.
Do not reuse Stud's, Hearts' or another game's registered AppKey.
