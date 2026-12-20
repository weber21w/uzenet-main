# Future FujiNet Atari client

No Atari executable is included. A future Atari 800 client can join the same Cribbage authority as Uzebox/UzeNet clients through FujiNet N: HTTP once this service is installed. Existing unrelated game services cannot run these rules automatically.

1. Obtain the installed base URL; this project does not provision a public endpoint.
2. GET `/session`, read exactly 32 ASCII token characters, close. Retain the token across requests.
3. Encode a protocol-18 STATE request with slot 0 and table 0–7 as 24 hexadecimal characters. GET `/request?session=TOKEN&data=HEX`.
4. Read and validate the 8-byte binary header, then its stated payload (128 bytes for a successful state; maximum reply 136). Handle partial reads, status 1, HTTP 400/403 and timeouts.
5. Use the assigned seat in byte 1. Render your original six cards at 29–34 during discarding. DISCARD sends two indices, not IDs. After discarding, PLAY uses stable indices into your four kept cards at 35+4*seat. Used own indices remain in that hand; do not compact it as cards are played.
6. Treat unknown card 255 as a back. Opponent kept/crib cards are not available before the show. The opponent used-card field is anonymous until reveal; use only its popcount, never its bit positions. The public history at 50–65 contains played cards and owners.
7. Display count, starter, scores and both peg positions. GO is legal only when no remaining own card fits under 31. Let the service adjudicate scoring and segment resets.
8. During SHOW, highlight non-dealer, dealer, then crib. Send NEXT after explicit acknowledgment and wait for other humans. Apply scores from the state; events are the last award and must not be added repeatedly. ROUND NEXT starts another deal, WON NEXT requests a new match.
9. Recover a lost mutation reply by polling STATE with a new sequence. Do not blindly resend a fresh DISCARD/PLAY. Exact retry caching only covers the latest request. Refresh and reconfirm after stale rejection.
10. Poll around once a second, including in menus, to preserve the 180-second session. LEAVE on quit. Host CONFIG/FILL_START allows an Atari player against a bot or another Atari/Uzebox human.

Direct HTTP needs no WebSocket, JSON parsing, UzeNet UART framing or AppKey. Use the real platform's binary N: APIs and URL limits. The C scoring/rules header is reference code, not a verified cc65 drop-in. Use HTTPS publicly and avoid logging token-bearing query strings.

Lobby registration is optional and separate: allocate a Cribbage AppKey and publish actual client downloads before enabling `--lobby-config`. The example intentionally has no key or download records.
