# Future FujiNet Atari client

An Atari executable is not included. A future Atari 800/FujiNet client can join the same service as the Uzebox UzeNet bridge using direct HTTP. The service must be installed first; existing unrelated FujiNet games cannot run these rules automatically.

1. Obtain the installed base URL; no public Stratego endpoint is provisioned here.
2. GET `/session`, read exactly 32 ASCII token characters, close. Keep this token across requests.
3. Send a protocol-17 STATE request with identity slot 0 and table 0–7 as 24 hexadecimal characters in `/request?session=TOKEN&data=HEX`.
4. Read the 8-byte binary header, validate identity/sequence/status/length, then read its 160-byte state payload. Maximum reply is 168 bytes. Handle partial reads, status 1, HTTP 400/403 and timeouts.
5. Use the seat in state byte 1. Render the 10×10 filtered board at offsets 14–113. Owner and moved/revealed bits are public; rank 15 is an anonymous enemy. Never treat it as a real rank or infer a secret rank from a placeholder.
6. During SETUP, select and SWAP two own starting cells or RANDOMIZE, then READY. A ready army cannot be changed. A bot opponent is already ready. Battle starts with Red once both are locked.
7. Compute own legal destinations using public occupancy, lakes and the last-move traversal counters. Enemy hidden ranks are unnecessary for movement legality. Confirm a MOVE explicitly, with the current revision. Do not simulate unknown combat locally; use the returned board and public last-battle record.
8. On a lost mutation reply, poll STATE with a new sequence to recover. Do not resend a new MOVE/SWAP blindly. Exact retry caching only covers the most recent request. Refresh and reconfirm after stale rejection.
9. Poll roughly once a second, including in menus, to preserve the 180-second session. LEAVE on quit, READY after WON for a new private setup. Host CONFIG/FILL_START allows an Atari human against a bot; another Atari or Uzebox human can occupy the other army.

The service needs no JSON parsing, WebSocket or UzeNet UART framing from Atari. Use the real platform's FujiNet binary N: APIs and URL limits; these are not guessed here. The portable C rules header is reference code, not a verified cc65 drop-in. Use HTTPS publicly and exclude token-bearing queries from logs.

Direct HTTP needs no AppKey. Lobby discovery is optional and separately requires an allocated Stratego AppKey plus real client download URLs. `lobby.example.json` intentionally contains neither.
