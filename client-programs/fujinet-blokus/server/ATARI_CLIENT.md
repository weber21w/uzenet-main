# Future Atari 800 / FujiNet client

This project includes a working Uzebox client and platform-neutral HTTP service, not an Atari executable. An Atari implementation can use FujiNet N: HTTP and join the same tables as UzeNet clients once the service and UzeNet bridge are installed. Existing unrelated FujiNet game servers cannot execute Blokus without this service.

1. Obtain the installed service's base URL; no public Blokus URL is provisioned here.
2. Open `BASE/session`, read exactly 32 ASCII token characters, close.
3. Encode a protocol-15 STATE request for the selected table with slot 0. Open `BASE/request?session=TOKEN&data=24HEX`, read the 8-byte header then its stated data length, close. Keep the session token across requests.
4. Read your actual assigned color from state byte 1; it is not the identity slot or table number. Render all 400 squares from 200 packed bytes, inventory masks from offsets 214–225, and scores as signed bytes.
5. Implement the shape data in `pieces.json` or port `make_pieces.py` output to cc65 assembly/C tables. The portable C rules header uses GCC/AVR conditionals and is reference code, not a verified cc65 drop-in library.
6. Normalize rotated/reflected coordinates exactly as documented. Preview locally, then send PLACE only after explicit confirmation with the latest revision. A legal preview can become stale while another player acts.
7. On timeout, poll STATE to recover; do not resend a mutation with a new sequence. On status 1, refresh and let the user choose again. On HTTP 403, obtain a fresh session; its old seat may have expired.
8. Keep polling around once per second while waiting or in a menu, or the seat expires. Send LEAVE when quitting. Host CONFIG and FILL_START support mixed Atari/Uzebox/bot tables. READY is only for humans after completion.

Requests are 12 bytes, hex encoded; maximum reply is 248 bytes. No JSON parsing, WebSocket, UzeNet UART framing, or AppKey is needed for direct HTTP play. Check the actual FujiNet platform's URL and binary I/O APIs when implementing; those are deliberately not guessed here. Token-containing URLs should not be logged. A public lobby entry requires a separately allocated AppKey and real client download URLs; the HTTP service can be used directly without that registration.
