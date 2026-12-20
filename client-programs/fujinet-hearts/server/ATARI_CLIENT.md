# Future Atari 800 / FujiNet client

An Atari client can join the **same service and human tables** as the Uzebox.
It does not need UzeNet authentication or an additional hardware bridge. Use
FujiNet's normal HTTP network reads against the shared service's public URL.
An actual Atari program has not been implemented or hardware-tested yet.

1. Read/configure the base URL and table. A later FujiNet lobby integration can
   supply `https://host/?table=N` through the registered Hearts AppKey. Do not
   reuse Stud's or Backgammon's AppKey.
2. GET `BASE/session`. Save the exact 32-byte lowercase ASCII token, with no
   newline. It identifies this player and resumes its chair within 180 seconds.
3. Build the 12-byte packet in [PROTOCOL.md](PROTOCOL.md), with **localSlot 0**.
   Encode it as 24 hexadecimal characters and GET:
   `BASE/request?session=TOKEN&data=HEX`.
4. Read the HTTP body as raw binary. It is normally **76 bytes**: the 8-byte
   response envelope plus the private 68-byte snapshot. LEAVE/errors use 8 bytes.
   Do not send UzeNet's UART `F8 0C` prefix over HTTP.

First join on table 0, sequence 1:

```text
0A 01 00 01 00 00 00 00 00 00 00 00
```

The hex string is `0a0100010000000000000000`. Use your returned chair for display;
chair numbers and hands remain absolute on the wire even if you rotate the table.

Render all scores, counts and trick cards, but only the hand returned for you.
For PASS select any three distinct cards in that hand. For PLAY, enable only
cards whose hand-index bit is set in the legal-card mask. Send card IDs, not
their indices. The service will independently validate every choice. READY starts
the next hand after all humans agree, or resets scores after the match.

Poll STATE every 1–2 seconds while waiting. All mutating requests except LEAVE
include the current revision. After a lost response, fetch STATE; avoid replaying
an uncertain move. HTTP 403 means the session expired or the service restarted:
get a new token and explicitly join again. HTTP 400 means malformed transport
input. HTTP 200 with envelope status 1 means the game rejected the operation.
Keep session tokens private and distinct from the shared lobby table URL.

The server can be implemented independently on another host as long as the
protocol and ruleset match. The included `tests/test_http.py` demonstrates a
complete match shared by three direct HTTP clients and a UzeNet bridge client.
