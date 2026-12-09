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

An administrator may provide one shared fallback token:

```bash
sudo uzenet-account lichess-default set
sudo uzenet-account lichess-default status
sudo uzenet-account lichess-default remove
```

`set` uses a hidden prompt. It also accepts `--token-file PATH` for automated
configuration. Use a dedicated Lichess account. A player's personal token
always takes priority over the fallback. Shared-account games are forced to
casual, and the sidecar allows only one shared seek or live game at a time.
Another player receives `LCH_ERR_SHARED_BUSY` until the shared identity is
free. `LCH_CAP_SHARED_ACCOUNT` in the hello response lets the client explain
that it is using the fallback.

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

`LCH_CL_NEW_GAME` starts real Board API matchmaking:

1. Open `/api/stream/event` first.
2. Open `/api/board/seek` and keep it open.
3. Receive `gameStart` on the event stream.
4. Send `LCH_SV_GAME_START` and open the per-game stream.

The client receives `LCH_SV_SEEKING` while waiting and can cancel with
`LCH_CL_CANCEL_SEEK`. Public Board API seeks must be Rapid or slower; UzeNet
rejects shorter time controls before contacting Lichess.

## Game messages

Client messages include hello, new game, move, resign, abort, ping, chat,
move-history request, chat-history request, and cancel seek. Server messages
include hello, seeking, game start, opponent move, clock, chat, game end,
history information, pong, and errors.

Clock seconds are transmitted big-endian. Square numbers are 0 through 63,
from `a1` through `h8`. Promotions use the constants in the protocol header.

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
server. It verifies encrypted shared-token loading, casual enforcement,
single-user locking, tunnel 6 framing, seek/event ordering, game start,
clock/move feed, and final result without touching Lichess.org.

Lichess Board API rules apply. In particular, engine assistance is forbidden
for ordinary accounts.
