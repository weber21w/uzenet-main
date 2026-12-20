# Future FujiNet Atari client

No Atari executable is included. A future Atari 800 client can use the same service through FujiNet N: HTTP once the service is installed. The UzeNet bridge is only for the Uzebox transport; an Atari HTTP client needs no UzeNet connection or AppKey. Existing unrelated game servers cannot run Dominoes without this game service.

1. Obtain the installed HTTP base URL; this project does not provision a public endpoint.
2. GET `/session`, read exactly 32 ASCII token characters, close. Retain that token across requests.
3. Send protocol-16 STATE with identity slot 0 and chosen table as 24 hexadecimal characters in `/request?session=TOKEN&data=HEX`.
4. Read the 8-byte binary header, then its declared payload (128 bytes for a successful state). Handle status 1, HTTP 400/403, timeouts and partial reads. Do not render an incomplete reply.
5. Use the assigned seat in state byte 1. In a two-player table the other seat is 2, not 1. Compact human-chair masks and seat masks have different layouts; see PROTOCOL.md.
6. Render the public chain from offsets 24–51 and your private hand from 52–79, using the ID and bit-5 orientation mapping. Keep the exposed values at 20/21 visible even if you scroll the chain. Own legal masks at 80/84 simplify highlighting.
7. Preview a tile and chosen end locally, then send PLAY only after confirmation, with the latest revision. Let the service orient the tile. DRAW adds one tile and does not end the turn. PASS is only valid with no match and an empty yard.
8. If a mutation's reply is lost, poll STATE with a new sequence to recover. Do not blindly resend with a new sequence. An exact retry is only cached while it remains the most recent request.
9. Poll roughly once per second, including while waiting or in menus, to preserve the 180-second seat lifetime. LEAVE on quit. READY votes for a fresh scored hand after WON. CONFIG and FILL_START support mixed Atari, Uzebox and bot tables.

Maximum binary reply is 136 bytes; requests are 12 bytes. No JSON parsing or WebSocket is required. The C rules header and Python engine are reference implementations; the C header is not a verified cc65 drop-in. Use the actual FujiNet platform's binary N: I/O interfaces and URL limits when implementing. Hide tokens from logs, use HTTPS publicly, and never infer hidden hands from local placeholders.

Optional lobby registration is separate: allocate a Dominoes AppKey and publish real client download URLs before enabling `--lobby-config`. The example intentionally has no key or downloads.
