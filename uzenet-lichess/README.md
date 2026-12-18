# UzeNet Lichess sidecar

`uzenet-lichess` lets a dedicated Uzebox chess ROM play ordinary Lichess
games through UzeNet. It is a private sidecar, not a public listener.

## Account setup

1. Sign in to the UzeNet account page.
2. Create a Lichess personal access token with only `board:play`.
3. Paste it into the Lichess section of the account page.

The API verifies the token with Lichess, verifies the connected account, and
stores an authenticated encrypted value in the shared SQLite account database.
The plaintext token is never returned or displayed later. Removing the
connection deletes the stored token.

Personal connections support normal public matchmaking and direct invitations.
Shared fallbacks are rejected with `LCH_ERR_NO_TOKEN` except for the explicit
temporary guest modes below. Legacy fallback storage is still recognized in the
hello capability so the ROM can explain that a personal connection is required. Lichess generally
prohibits account sharing; its exceptions require disclosure and arranged
activities rather than ordinary lobby seeks. See the
[Lichess Terms of Service](https://lichess.org/terms-of-service).

## Temporary guest AI testing

An operator can enable unrated Lichess AI games for UzeNet users who
have no personal Lichess connection. Set `LICHESS_GUEST_AI_USER_ID` to the
UzeNet user ID whose saved Lichess account is being offered for testing:

```ini
# /etc/systemd/system/uzenet-lichess.service.d/guest-ai.conf
[Service]
Environment=LICHESS_GUEST_AI_USER_ID=YOUR_UZENET_USER_ID
```

Run `sudo systemctl daemon-reload` and restart `uzenet-lichess` after changing
this override. The setting contains an account reference, not a token. The
relay reads the existing encrypted row at runtime; removing that Lichess
connection disables guest access. With the setting absent, guest AI is disabled.
Remove the override and reload/restart the service to turn temporary access off.

Guest requests default to `/api/challenge/ai` and force casual play. New ROMs
select strength 1–8, color and clocks. For temporary guest human testing, set
`Environment=LICHESS_GUEST_HUMAN=1` alongside the selected account reference and
restart the sidecar when idle. Guests can then explicitly seek random humans
at Rapid or slower. The relay always clears the rated flag for fallback accounts
and rejects guest direct challenges. Personal connections take precedence;
their owner retains normal Human/Challenge and rated options. Without this
opt-in, fallback Human requests are rejected.
Legacy requests without explicit mode flags keep their previous routing,
including level-1 AI for guests and the selected account owner.

Only one game or pending request can use a Lichess account at once. Before
creating an AI game or a guest human seek the relay checks ongoing games, including games left active
after a disconnect or restart. Finish those on Lichess before trying again.
Cancelling an AI request that has already created a game resigns it. The browser
page sends cancellation on Disconnect, ROM change and pagehide; an active AI
game is resigned, while an already-started human game remains on Lichess.
An abrupt network loss still requires finishing the game on Lichess.

Hello capabilities are additive: `0x01` denotes an unusable legacy shared
fallback, `0x02` denotes an AI-only guest fallback, and `0x04` advertises opponent,
strength and clock options. New ROMs require `0x04` before sending those options,
so an older relay cannot silently route AI requests into human matchmaking.
`0x08` advertises outgoing direct challenges. It is a protocol capability;
an AI-only fallback still cannot send challenges.
`0x10` permits casual random Human matchmaking for a guest fallback. The older
`0x02` bit still identifies fallback guests, keeping older ROMs in their AI-only flow.

## Network path

The Uzebox logs into the normal TLS UzeNet Room connection and sends Lichess
messages through tunnel 6:

```text
Uzebox chess ROM -> TLS Room connection -> tunnel 6 -> uzenet-lichess -> HTTPS Lichess API
```

Room requires `lichess.use` before forwarding tunnel 6. That permission is one
of the safe defaults for active users. No additional router port is needed.

The Room sidecar envelope is:

```text
[user_id big-endian:2][tunnel_id:1][length big-endian:2][payload]
```

The compact client payloads are defined in `uzenet-lichess.h`.

## Matchmaking

`LCH_CL_NEW_GAME` with Human selected starts Board API matchmaking:

1. Open `/api/stream/event` first.
2. Open `/api/board/seek` and keep it open.
3. Receive `gameStart` on the event stream.
4. Send `LCH_SV_GAME_START` and open the per-game stream.

The client receives `LCH_SV_SEEKING` while waiting and can cancel with
`LCH_CL_CANCEL_SEEK`. Public Board API seeks must be Rapid or slower; UzeNet
rejects shorter time controls before contacting Lichess.

AI requests use `/api/challenge/ai` after checking `/api/account/playing`.
They accept Blitz-or-slower clocks or unlimited time (omit both clock fields
and days); human seeks accept Rapid-or-slower clocks. Bullet and correspondence
are not exposed. The server validates these limits before contacting Lichess.

The four-byte NEW_GAME format remains `[type, flags, minutes, increment]`.
Flags: rated `0x01`, color `0x06`, AI `0x08`, Human `0x10`, AI level-minus-one
in bits 5–7. AI and Human are mutually exclusive; AI always clears rated.
A request without either mode bit keeps legacy routing. Minutes/increment
`0/0` means unlimited AI. Other clocks are limited to 180 minutes and 60 seconds
increment. `LCH_ERR_TIME_CONTROL` (`9`) reports an unsupported clock.

Outgoing direct challenges use `LCH_CL_CHALLENGE` (`0x0B`), a 25-byte payload:
`[type, flags, minutes, increment, username_length, username[20]]`. Usernames are
2–20 ASCII letters, digits, underscores or hyphens. The Human flag is required.
The relay enforces personal-account ownership, shared-account locks and ongoing
game checks before creating a challenge. Clocks are timed Blitz or slower,
including 3+3; color and rated/casual settings are forwarded.

The account event stream opens before `POST /api/challenge/{username}` with
`keepAliveStream=true`, so invitations stay available while waiting. Accepted
game IDs must match the created challenge ID. A decline or ended stream produces
errors 10/11; invalid usernames produce error 12. Cancellation calls the challenge
cancel endpoint and handles acceptance racing with cancellation before exposing
GAME_START. Once an active human board is exposed, Disconnect never resigns it.
Existing `board:play` connections support this route; no extra scope is required.

Only fresh standard games are supported. Finish any existing game on Lichess
before starting another on Uzebox. The relay rejects already-played positions,
custom initial positions, and other variants instead of rendering an incorrect
board. Automatic reconnection and resuming interrupted games are not supported;
finish an interrupted game on the Lichess website or app.

## Game messages

Client messages include hello, new game, move, resign, abort, ping, chat,
move-history request, chat-history request, direct challenge, and cancel seek. Server messages
include hello, seeking, game start, opponent move, clock, chat, game end,
history information, pong, and errors.

`LCH_SV_MOVE_ACCEPTED` (`0x8B`) has the same four-byte layout as a move and is
sent once when the game stream confirms the local player's move. The mover is
identified by ply parity, so an update arriving before the HTTP response is
handled correctly. Repeated snapshots do not repeat a move, and a snapshot
containing both the local move and an immediate reply forwards both in order.
The ROM handles Lichess's king-to-rook castling notation using its board state.

Clock seconds are transmitted big-endian. Square numbers are 0 through 63,
from `a1` through `h8`. Promotions use the constants in the protocol header.

HTTP 429 responses pause new Lichess API requests for at least one minute
using a monotonic clock. Room traffic and established streams continue during
that pause. Do not retry API operations repeatedly during a rate limit.

## Operations

The supported full installation is:

```bash
sudo ./install-uzenet-core.sh --domain YOUR_DOMAIN --cert-email YOUR_EMAIL
```

It builds and tests this sidecar, installs its systemd unit, and starts it
after `uzenet-room`. Useful checks:

```bash
systemctl status uzenet-lichess --no-pager
journalctl -u uzenet-lichess -n 100 --no-pager
make -C uzenet-lichess test
```

The deterministic test uses a fake Room connection and fake Lichess HTTP
server. It verifies personal-account selection, rejection of shared seeks,
tunnel 6 framing, seek/event ordering, illegal-move rejection, early and late
move confirmations, duplicate and coalesced updates, clock/move feed, and final
result without touching Lichess.org. Additional callback checks cover both
colors, castling-compatible packet layouts, unsupported positions, game IDs,
timeout/draw results, and rate-limit backoff.

`test_guest_ai.py` additionally covers saved-account references and revocation,
personal precedence, shared-account locking, unrated AI creation, move/reply
streaming, resignation, cancellation races, ongoing-game checks, HTTP failures,
and rate-limit cooldowns. Both suites run with `make -C uzenet-lichess test`
using fake tokens and local fixtures.

Lichess Board API rules apply. In particular, engine assistance is forbidden
for ordinary accounts.
