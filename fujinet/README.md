# FujiNet services alongside UzeNet

Original game servers run as separate processes. UzeNet integration belongs in
the surrounding launchers, discovery, monitoring, and future bounded transport
adapters; it must preserve each game's protocol for existing FujiNet clients.

## Layout

* `sources.json`: official repository, exact revision, source path, and patch.
* `upstream/servers/`: original Git checkout, downloaded on demand and ignored
  by the parent repository. Sparse checkout selects the Fujitzee server tree.
* `patches/`: reviewable changes used only in a disposable build copy.
* `integration/`: preparation, foreground launcher, and local protocol test.
* `../build/fujinet/fujitzee/`: generated executable, build metadata, and test log.

The upstream checkout remains unmodified. No Git pull occurs on rebuild. Existing
local edits, a different revision, or a different origin stop preparation.
Update the manifest, review the new upstream diff and patch, and deliberately
update the checkout before upgrading. An interrupted initial fetch may leave an
incomplete checkout; inspect it rather than overwriting it automatically.

## Build and run

Use Linux/WSL with Git, patch, Python 3.10+, and Go 1.20+:

```sh
cd /mnt/c/uzenet-master
python3 fujinet/integration/prepare.py
python3 fujinet/integration/local_test.py
python3 fujinet/integration/run.py --port 8088
```

`prepare.py --go /path/to/go` selects a Go executable. Dependencies are fetched
using upstream's go.mod/go.sum. The foreground launcher prints its address;
Ctrl+C stops it. Old `tools/fujinet/prepare.py` and `local_test.py` commands remain
compatible entry points. No production service or firewall rule is installed.

The local patch forces loopback binding and disables public lobby registration,
including when GO_PROD is set. This development build cannot be reached by a
physical Atari on another machine. A later opt-in hosting configuration must
provide the advertised address, access controls and lobby policy. The original
upstream source retains its normal hosting behavior.

## Validation and limitations

Two Python protocol clients pass table listing, join, ready/start, binary decode,
roll, score, leave and rejoin against the real game server. Binary state is 95
bytes plus 42 bytes per player (179 for two, 431 for eight). This is not yet an
Uzebox ROM or a test against an existing Atari/FujiNet client.

Upstream's broader test suite previously failed `TestBotGamePlayerReadyToggle`
in the local build. That failure has not been fixed or attributed to a particular
cause. The two-human HTTP test passes. The current virtual-FujiNet HTTP/TNFS
service in UzeNet is a stub and is not used by this lab.

The AVR graphical client now builds at `../client-programs/fujinet-fujitzee/`.
The bounded tunnel-8 adapter and protocol are described in
[`integration/ADAPTER.md`](integration/ADAPTER.md). Its two-seat gameplay test
passes. The graphical ROM also passes CUzeboxEX-driven join, ready, keep,
roll, score and leave against the local server using a test UART bridge. Authenticated
Room-to-ROM gameplay and a mixed-client test remain unverified.
UzeNet certificate identities must not be inferred from
upstream player-name parameters. Check upstream code/asset licensing before
redistributing a port or bundled server. Coordinate with operators before adding
public lobby registrations or traffic; this lab contacts only source/dependency
hosts during preparation, not public game servers.

Sources:

* [Pinned server source](https://github.com/FujiNetWIFI/servers/tree/42d1b3344b2ef33a8aa04e9e4a1061501c9d0ecc/fujinet-game-system/fujitzee/server)
* [FujiNet clients](https://github.com/FujiNetWIFI/fujinet-fujitzee)
* [Lobby directory](https://github.com/FujiNetWIFI/fujinet-lobby)

## Battleships

The [Uzebox Battleships client](../client-programs/fujinet-battleship/README.md)
is in `client-programs/fujinet-battleship/`. Use `prepare.py --game battleship`
and `run.py --game battleship --port 8089` for its separate local server.
The [version-2 adapter](integration/BATTLESHIP.md) shares tunnel 8 without
changing Fujitzee version-1 requests. New client folders use `fujinet-` or `FN_`
prefixes; existing recognizable upstream prefixes are retained.

## 5 Card Stud

The [Uzebox poker client](../client-programs/fujinet-5cardstud/README.md)
uses a 40-column color table with paged hands for up to eight players.
Use `prepare.py --game 5cardstud` and `run.py --game 5cardstud --port 8090`.
The [version-3 adapter](integration/STUD.md) shares tunnel 8 alongside the
existing games; enable it with `adapter.py --stud-port 8090`.
Local protocol and actual-ROM tests pass. Build 1 is published on uzenet.us
and passed a public browser guest join, bet and leave through authenticated
Room. Physical hardware validation remains outstanding.

## Fujirkle

The [Uzebox Fujirkle client](../client-programs/fujinet-fujirkle/README.md)
builds as `FN_FARKL.UZE`, with six graphical dice and a 40-column score table.
Use `prepare.py --game fujirkle` and `run.py --game fujirkle --port 8091`.
The [version-4 adapter](integration/FARKLE.md) uses `--farkle-port 8091`.
Upstream tests, a full two-human game and actual-ROM gameplay checks pass.
Build 1 is published on uzenet.us and passed a browser guest run through
joining, readying, scoring selection, banking and leaving.

## Texas Holdem

The [Uzebox Holdem client](../client-programs/fujinet-holdem/README.md)
builds as `FN_HOLDM.UZE`, with hole cards, community cards and paged players.
Use `prepare.py --game texasholdem` and `run.py --game texasholdem --port 8092`.
The [version-5 adapter](integration/HOLDEM.md) uses `--holdem-port 8092`.
Local protocol, upstream server, browser filter and actual-ROM tests pass.
Production deployment and physical hardware validation remain outstanding.

## Connect Four

The [Uzebox Connect Four client](../client-programs/fujinet-connect-four/README.md)
builds as `FN_CONN4.UZE`, preserving FujiNet's 8 x 7 board and red/yellow counters.
Enable [version-6 tables](integration/CONNECT_FOUR.md) with `--connect-four`.
This is a UzeNet adaptation of a direct-TCP game, with a new table authority;
it does not use an upstream HTTP server or interoperate with TCP/6502 clients.
Rules tests and two actual-ROM match/rematch/rejoin tests pass. Not deployed.

## Reversi

The [Uzebox Reversi client](../client-programs/fujinet-reversi/README.md) builds as FN_REVRS.UZE. It includes legal-move hints, automatic passes, scoring and rematches. Enable [version-7 tables](integration/REVERSI.md) with --reversi. Build 2 adds an opt-in Atari lobby TCP bridge via --reversi-server apps.irata.online:1025. Select FUJINET SERVER in the ROM. Local/AI mode is not included. Local rules, browser filter and actual-ROM tests are included. Not deployed to uzenet.us.
