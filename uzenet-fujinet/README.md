# UzeNet FujiNet game services

Server-side pieces of the FujiNet games as deployed on uzenet.us.

* `adapter/`: `adapter.py` and the per-game adapters
  (`/opt/uzenet/fujinet`, run by `uzenet-fujinet.service`). They connect Room
  tunnel 8 to each game's server.
* `backgammon/`: shared Backgammon HTTP service on 127.0.0.1:8093
  (`uzenet-backgammon.service`).
* `chinese-checkers/`: shared Chinese Checkers HTTP service on 127.0.0.1:8097
  (`uzenet-chinese-checkers.service`).
* `integration/`: local tests and helpers used when the FujiNet game servers
  (5 Card Stud, Battleship, Farkle, Fujitzee, Texas Hold'em) were built and
  checked.
* `patches/`: local-only patches applied to the upstream FujiNet game servers
  before building them.

The Uzebox clients are in `client-programs/fujinet-*`, `client-programs/Backgammon`
and `client-programs/fujinet-chinese-checkers`. The unit files are in
`deploy/uzenet-us/systemd/`.
