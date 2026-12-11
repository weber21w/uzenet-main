# Experimental Fujitzee adapter

The adapter uses the current Room sidecar protocol, not the older virtual-FujiNet
stub. Tunnel 8 is authorized by `gameplay.use` in the local Room source. Existing
sidecars ignore this tunnel. The modified Room binary must be installed in a local
test environment to use it; no production deployment has been performed.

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
