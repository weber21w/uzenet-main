# uzenet.us live server vs. this repository (2026-12-11)

This records a file-by-file comparison of what uzenet.us runs with `main`
(f2f5a04), and what was copied from the server into the repository so that
no deployed feature exists only on the server.

## How the comparison was made

* Every deployed script, page and unit was copied from the server:
  `/opt/uzenet/*` (except published downloads and compiled browser
  emulators), `/usr/local/bin`, `/usr/local/sbin`, `/usr/local/lib/uzenet-*`,
  `/etc/systemd/system/uzenet-*` and `/etc/caddy/Caddyfile`.
* Each running binary was hashed and matched to the build tree in
  `~/releases` that produced it:

  | Live binary | Built from (server `~/releases/…`) |
  |---|---|
  | uzenet-room-server `09f96e42` | `bot-push-20261210/room-candidate` |
  | uzenet-doom-bots `850e627b` | `bot-push-20261210/bot-candidate` |
  | uzenet-radio-server `e57cbf18` | `radio-quality-reserve-20261130/source` |
  | uzenet-roms-server `36884733` | `uzespy-20261021` |
  | uzenet-lichess `ed4abbf3` | `audit-20261024` |
  | uzenet-identity-server `73c9f9ef` | `guests-20261021/stage` |
  | uzenet-uzespy `00e98268` | `web-uzespy-20261210` |
  | uzenet-relay `a753666e` | `emu-lobby-67f6955-…` (uzenet-main 67f6955) |
  | packet-frontend, endpoint.so | `doom-enable-20261026/candidate` |
  | FujiNet game binaries | `fn-ports-20261024/uzenet-master` |

* For every differing file, the lines present only on the live side were
  checked against every version of that file in this repository's history.

## Result: running services

For every service above, plus the API, browser bridge, score service, audit,
UNFS and UNOS libraries, and site scripts, the repository holds the same or a
**newer** version. Every live-only line found was an older form of code that
`main` has since rewritten or extended. Nothing in these components has to
come back from the server.

`main` is therefore well **ahead** of the server. A few examples that are in
`main` but have never been deployed:

* Room: browser lobby commands (`UB_LIST`/`UB_SELECT`), the raw boot service,
  score RPC control, `UZID1` certificate identity, snapshot recovery and
  Jump'n'Bump snapshots, encoded Radio refill pacing.
* API: `fujinet_name` column, device renaming, console accounts (`UZACCOUNT2`),
  pairing invites (`UZPAIR2`), UNTool e-mail verification codes.
* Browser bridge: shared browser chat; packet front end session recovery.
* ROMs: receiver-paced GET windows (requests grew from 21 to 25 bytes).
* Score: high-score RPC operations.

Some of these change the database schema or wire formats. Deploy `main`
one component at a time, with that component's tests, and keep the
per-release backup/rollback scripts the server already uses. Do not replace
the whole server from `main` in one step.

## Imported from the server in this change

These existed only on the server:

| Repository path | Source on the server |
|---|---|
| `uzenet-fujinet/backgammon/` | `/opt/uzenet/backgammon` (uzenet-backgammon.service) |
| `uzenet-fujinet/chinese-checkers/` | `/opt/uzenet/chinese-checkers` (uzenet-chinese-checkers.service) |
| `uzenet-fujinet/adapter/` | `/opt/uzenet/fujinet/*.py` (uzenet-fujinet.service) |
| `uzenet-fujinet/integration/`, `uzenet-fujinet/patches/` | `fn-ports-20261024/uzenet-master/fujinet` (how the FujiNet game servers are built) |
| `client-programs/Backgammon/` | published `/try/backgammon-source-build1.tar.gz` |
| `client-programs/fujinet-chinese-checkers/` | published `/try/chinese-checkers-source-build3.tar.gz` |
| `client-programs/fujinet-*` (8 games) | `fn-ports-20261024/uzenet-master/client-programs` |
| `client-programs/DoomNew/` | MegaDoom UzeNet client used by the Doom bots (`bot-push-20261210/bot-candidate`) |
| `client-programs/UzenetRadio/` | Radio client (`radio-quality-reserve-20261130/source`); the two files already here were identical |
| `uzenet-browser/fujinet_gateway.py` | adds Chinese Checkers (`FNCHNCK1`) to the browser gateway's game table |
| `uzenet-site/index.html`, `uzenet-site/roms.html` | "Downloads" link and QuadraPong entry (live copies were strict supersets) |
| `uzenet-site/try/unos/` | UNOS remote desktop page scripts |
| `deploy/uzenet-us/` | systemd units, drop-ins and Caddyfile as deployed |

The service code in `uzenet-fujinet/backgammon` and `uzenet-fujinet/chinese-checkers`
is byte-for-byte identical to each game's `server/` directory under
`client-programs/`.

Checked with Python 3.12 (the server's version):
`Backgammon/tests/test_http_game.py`, `test_online_server.py`,
`fujinet-chinese-checkers/tests/test_http.py`, `test_integration.py`,
`uzenet-browser/test_fujinet_gateway.py`, `uzenet-site/test_rom_ui.py`,
`uzenet-site/test_registration_ui.py`. They do not pass on Python 3.10.
`test_bots.py` needs its compiled helper, and `uzenet-fujinet/adapter/test_adapter.py`
needs the built FujiNet game servers. Neither was run.

The Doom bot PIN list in `deploy/uzenet-us/systemd/uzenet-room.service.d/doom-bots.conf`
is redacted. The real value stays on the server.

## Left on the server on purpose

* Compiled browser emulators (`/try/cuzebox*.js|wasm`, `/emu_lobby/cuzebox.js`,
  `emulator.json`) and published ROM downloads (`/downloads/…`). They are build
  outputs; `uzenet-site/try/build.json` pins their checksums.
* `/try/uzenet.js`: an older client script that no page loads any more.
* Source archives published for other games (Barbarian, Golden Axe Warrior,
  Jump'n'Bump, Joust, Gauntlet, Kitty Bros, Mole Mania, SFA2, Punch-Out,
  QuadraPong, GEOS128/Lynx/SymbOS for UNOS). Those are separate game projects
  and are still downloadable from the site. Moving them into a repository is a
  separate decision.
* `/usr/local/sbin/uzenet-firmware` is an older copy of `uzenet-firmware/uzenet-firmware.py`.

Radio validation notes mention a development tree at
`/home/datastream/dev/uzenet-master` on another machine. It was not available
for this comparison.
