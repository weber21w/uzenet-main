# Future Atari 800 / FujiNet client

The game is ready for a separate client on an Atari 800. No Atari binary is included. The Uzebox C file depends on its kernel and cannot be compiled unchanged with cc65. Reuse the point numbers, rules, protocol, and server, and write a native display/input layer.

1. Connect FujiNet's HTTP-capable N: interface using the established API/library for your Atari project. Fetch `BASE/session`, retaining the 32-character token.
2. Send a 12-byte STATE request encoded as 24 hex characters to `BASE/request?session=TOKEN&data=HEX`. Use slot 0. Read the complete binary response, validate its 8-byte header, then load the 64-byte payload.
3. Draw three nested squares with four midpoint spokes and 24 selectable points. Board values directly identify the two players. Keep the selected cursor distinct from legal destinations.
4. If capture=1, select a legal enemy target and send TAKE. Otherwise place while your reserve is nonzero; after all reserves are empty, select source/destination and send MOVE. Flying is allowed for exactly three on-board pieces after placement, reflected in state byte 47.
5. Store the latest revision and increment sequence for each new request. Use one request in flight. Poll while waiting. Refresh after uncertain replies before allowing another action; never automatically reissue a mutation with a new sequence.
6. Show human/bot occupancy, rematch votes, winner/draw, and LEFT. Host CONFIG and FILL_START are optional interface additions. Send LEAVE on exit and keep polling at least every few seconds while a menu is open.

Example initial STATE for table 0: `14 01 00 01 00 00 00 00 00 00 00 00`. Here `14` is hexadecimal protocol 20. After receiving revision R, PLACE at point 0 is `[20, nextSequence, 0, 2, 0, R&255, R>>8, 1, 0, 0, 0, 0]`, encoded as hex for the URL. Do not add the UzeNet F8 wrapper to direct HTTP requests.

The server validates every move, capture, mill restriction, win, and draw. There are no hidden hands or private board data. Online state requires only 64 bytes plus a 72-byte receive buffer, so the Atari client has ample room for a readable board, help, sound, and mouse/joystick support. The local reference rules are small except for the optional 708-byte exact repetition tracker.

Hosting this service is required before an Atari and Uzebox can share a public game. AppKey is for optional lobby discovery; it is not an authentication credential or a prerequisite for direct HTTP play. Choose an allocated AppKey and real download links only when registering a deployed game.
