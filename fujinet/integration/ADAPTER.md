# Experimental Fujitzee adapter

The adapter uses the current Room sidecar protocol, not the older virtual-FujiNet
stub. Tunnel 8 is authorized by `gameplay.use` in the Room server. Existing
sidecars ignore this tunnel. The adapter is deployed on uzenet.us; see
`../PUBLISHED-20261024.md` for the public release and its validation limits.

Start the game server and adapter in separate terminals:

```sh
python3 fujinet/integration/run.py --port 8088
python3 fujinet/integration/adapter.py --room-socket /run/uzenet/room.sock --game-port 8088
```

The adapter connects only to 127.0.0.1, ignores proxy settings, rejects HTTP
redirects, and exposes five fixed operations. Clients cannot supply URLs, paths,
hostnames, table strings or other player names. It uses the authenticated Room
user ID plus an explicit 0–3 seat to identify players within this adapter. An
upstream player-name parameter is not a proof of federated identity.

Requests are six bytes: version=1, sequence, seat, operation, table, argument.
Operations: 1 state/join, 2 ready toggle, 3 roll, 4 score, 5 leave.
Tables: 0 bar, 1 kitchen, 2 AI2, 3 AI4. Roll argument is a five-bit mask where
1 rerolls the corresponding die; score argument is category 0–14.

Replies: version, sequence, seat, status (0 success/1 failure), byte offset LE16,
total bytes LE16, then up to 240 bytes. Each reply fits one Room tunnel frame.
Leave returns a successful zero-byte response. State is upstream binary data.
The client checks sequence, seat, offsets, lengths and player counts.

Identical requests are answered from the last cached reply to avoid repeated
side effects. New requests are limited to four per second per user/seat, at most
128 active entries, with a two-minute idle cache lifetime. HTTP requests have a
two-second timeout and responses are bounded. This is a serial local-lab adapter,
not yet a production scheduler. It exits if Room disconnects. Upstream handles
idle-player expiry; no Room disconnect-to-leave notification exists here yet.
Different instances must choose distinct seats. Avoid switching tables without
leaving the previous table.

Run `python3 fujinet/integration/test_adapter.py` for a socket-pair Room-frame test
against the actual local upstream server: two seats, ready/start, roll/score,
duplicate suppression, leave/rejoin, invalid operations. This test does not cover
Room authentication, hardware UART, or real FujiNet-client cross-play.
# Player names

The HTTP game adapters and Atari Reversi gateway use eight-character names.
The automatic name is `UZE_XXXX`, where `XXXX` is the zero-padded base-36
encoding of `user_id * 4 + player_slot`. For example, user 101 uses `UZE_00B8`
through `UZE_00BB`. These names are unique across users and slots on this
UzeNet server, including temporary guest IDs. They are not globally reserved
on independent FujiNet servers. Names are display identifiers, not credentials.

Account → Game display names includes an optional eight-character FujiNet
override. A blank value restores the automatic name. Overrides are unique
case-insensitively within this UzeNet server; the `UZE_` prefix is reserved.
The override applies to slot zero. Additional slots retain automatic names
so two clients cannot accidentally share the same upstream identity.

The sidecar reads overrides through `/run/uzenet/identity.sock`, using the
bounded `UZFNAM01` query, without access to the account database. Run it with
permission to connect to that socket (the `uzenet` group). A missing daemon,
older daemon, empty override or invalid reply falls back to the automatic name.
Names stay pinned for the cached HTTP session (120-second idle expiry) or
the lifetime of a Reversi TCP connection. Leave the current game before changing
names. The local board-only adapters do not transmit player names.

Deploy the account schema/API, identity daemon, sidecar and account page together.
Existing databases gain an empty override column automatically. Existing clients
that omit the new account field preserve its saved value.

