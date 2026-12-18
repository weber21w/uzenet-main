# Atari 800 / FujiNet client protocol

A future Atari client can share Crazy Eights tables with Uzebox players through
normal FujiNet HTTP reads. It does not need UzeNet authentication. No Atari
executable has been implemented or tested on physical hardware yet.

1. Configure a service base URL and zero-based table. A later lobby release can
   supply `https://host/?table=N` using an allocated Crazy Eights AppKey.
2. GET `BASE/session`; store its exact 32-byte ASCII token (no newline).
3. Build the 12-byte packet in [PROTOCOL.md](PROTOCOL.md), with local slot 0.
   Convert it to 24 hex characters and GET
   `BASE/request?session=TOKEN&data=HEX`.
4. Read the raw binary body: normally **104 bytes**, an 8-byte envelope and
   96-byte private state. Errors and successful LEAVE use 8 bytes.

First join, table 0, sequence 1:

```text
0B 01 00 01 00 00 00 00 00 00 00 00
```

The hex string is `0b0100010000000000000000`. Do not include UzeNet's serial
`F8 0C` prefix over HTTP. Check the response sequence, status and lengths before
using any state. All multibyte fields and the legal-card mask are little endian.

The full hand can exceed 13 cards, so page or scroll up to 51 cards. Send **card
IDs**, not hand indices. Enable only hand indices marked legal. Playing an eight
requires a suit choice in the same request; a non-eight sends suit 255. DRAW
adds exactly one card and holds the turn. PASS is only legal when stock is empty
and no card can play. READY continues after all humans agree.

Keep polling STATE every 1–2 seconds even on others' turns. After a lost response,
refresh STATE instead of blindly drawing/playing again. HTTP 403 means the token
expired or the service restarted: get a new token and explicitly join. HTTP 400
means malformed input. HTTP 200 with envelope status 1 is a rejected game command.
Tokens identify players; the shared lobby table URL is not a player identity.

Only your hand is transmitted. Opponents have public counts and scores. A thin
client can rely on the server's legal mask rather than porting the entire rules
engine. `tests/test_http.py` demonstrates a full match shared by three direct
HTTP clients and one UzeNet bridge client.
