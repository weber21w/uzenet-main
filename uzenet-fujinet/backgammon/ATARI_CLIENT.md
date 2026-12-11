# Building an Atari/FujiNet Backgammon client

An Atari client using this protocol can play against an Uzebox on the same
service. FujiNet supplies HTTP through its network device; it needs no new
FujiNet firmware command. This document defines a new Backgammon client protocol,
not compatibility with an existing Atari Backgammon program.

## Connect directly first

1. Configure the service base URL, for example `http://host:8093`. Use HTTPS at
   a public reverse proxy when supported by your FujiNet version.
2. HTTP GET `/session`. The body is exactly **32 lowercase ASCII hex bytes**,
   no newline. Save this bearer session token for reconnecting; never use a
   player name or an IP address as identity. Each running player needs a token.
3. Build the 20-byte request defined in [PROTOCOL.md](PROTOCOL.md), using local
   seat **0**, protocol **9**, and table **0–15** (screen tables 1–16).
4. Encode those 20 bytes as **40 hex characters** and GET:
   `/request?session=TOKEN&data=HEX`.
5. Read the binary HTTP body. Success is normally **79 bytes**: the same 8-byte
   envelope and 71-byte state as UzeNet. Leave returns 8 bytes. Check the envelope
   status, sequence and lengths before using the state. Do not include UzeNet's
   `F8,length` serial framing in HTTP requests or responses.

Joining table 0, sequence 1, is this exact request:

```text
09 01 00 01 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00
```

GET `/request?session=TOKEN&data=0901000100000000000000000000000000000000`.
The returned state byte 1 is your assigned color. The first player waits; the
second player starts the game, including the opening roll. The HTTP body contains
raw bytes, so use the FujiNet network library's binary read operation, not a
line-oriented text read. No JSON parser, cookies or custom HTTP headers are needed.

Poll STATE about every 1.5 seconds even while the opponent is playing. Inactive
sessions expire after 120 seconds. A valid token resumes the same seat. HTTP 403
means the session has expired or the service restarted: discard it, get a new
token, and join again. HTTP 400 means malformed transport input. HTTP 200 with
envelope status 1 means a rejected game operation (stale revision, full table,
wrong turn, rate limit, etc.); fetch STATE to recover.

## Implement the board and turns

The complete state layout is in PROTOCOL.md. Blue moves 24 toward 1; White moves
1 toward 24. Both use index 25 for bar and index 0 for borne-off pieces. Each
color has 26 one-byte counts, always totaling 15. You can rotate the displayed
board for White, but keep these absolute indices on the wire.

Keep an unchanged server snapshot plus a local draft. Submit the entire turn
with TURN, the snapshot's 16-bit revision, and up to four `(source,destination,
dieIndex)` triplets. The die index is 0 or 1, not the die's value. Pad unused
bytes with zero. Undo changes only the draft. The server validates hits, bar
priority, bearing off, maximum dice usage and the higher-die rule atomically.
A forced pass is TURN with zero moves. Offer/accept/drop and rematch use the
same command numbers as the Uzebox.

Increment the one-byte sequence for each new request. Identical retries can
reuse the server's last reply, but after an uncertain roll or turn, **fetch STATE
instead of repeating the mutation**. Do not replace a local draft with a
same-revision background snapshot. A new revision replaces it.

## Join from the FujiNet lobby

The lobby launches the appropriate client image and writes a selected table URL
such as `https://game-host/?table=0` into the game's allocated AppKey. Read that
AppKey, separate the base URL and the validated decimal table 0–15, then perform
the session handshake above. Keep the session token separately; the shared table
AppKey is not a player credential.

Backgammon still needs an allocated AppKey and an actual Atari client download
before public auto-launch registration. Do not reuse Battleship's AppKey 5.
Manual URL/table entry works without lobby registration.

The implementation follows the [FujiNet lobby's service/client model](https://github.com/FujiNetWIFI/fujinet-lobby/blob/main/server/README.md).
No Atari client has been built or tested on hardware yet. The mixed-client
test uses a direct HTTP test client against the exact production HTTP handler.
