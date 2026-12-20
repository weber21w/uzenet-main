# FujiNet ports published October 24, 2026

All eight ports are available in https://uzenet.us/try/ and the official ROM
catalog. Source is under `client-programs/fujinet-*` in `C:/uzenet-master`.

| Game | Room ID | Catalog ID | Build | Flash | Static SRAM |
|---|---|---:|---:|---:|---:|
| 5 Card Stud | FN5STUD1 | 8 | 1 (existing) | 14472* | 3090* |
| Fujirkle | FNFARKL1 | 9 | 1 (existing) | 16490* | 2648* |
| Fujitzee | FUJITZEE | 12 | 1 | 15520 | 3103 |
| Battleships | FNBATTLE | 13 | 1 | 11782 | 3357 |
| Texas Holdem | FNHOLDEM | 14 | 1 | 14626 | 3112 |
| Connect Four | FNCONN41 | 15 | 1 | 9934 | 2114 |
| Reversi | FNREVRS1 | 16 | 3 | 12338 | 2150 |
| Checkers | FNCHECK1 | 17 | 1 | 13872 | 2143 |

Sizes are bytes. *Stud and Fujirkle sizes are the current-source verification
builds; their already-published binaries were preserved. Public SHA-256 hashes
are recorded in `build/fn-release/verified-publication.json`. All downloads
were fetched and matched against the catalog. Six new release binaries,
ELFs, HEX files and symbol files were copied back into their local `default/`
directories.

Checkers completes the unfinished FujiNet Atari example with new artwork,
an Uzebox interface and authoritative English-draughts rules. Connect Four,
Reversi and Checkers use UzeNet tables; they do not offer public cross-play
with original FujiNet clients. The optional Reversi Atari endpoint is not
enabled. The other five games run pinned upstream FujiNet servers patched
to bind loopback and disable public lobby registration. No arbitrary host,
URL, TCP or UDP connection is accepted from a browser game.

The new web gateway permits only FUJITZEE/version 1/6 bytes,
FNBATTLE/version 2/10 bytes and FNCHECK1/version 8/8 bytes on Room tunnel 8.
Existing per-game gateways remain compatible. Guest and registered users
must have gameplay access; session audits and rate limits remain enabled.
The new Go services are additionally restricted to loopback by systemd.
The Room binary, emulator WASM and radio service were not changed.

Validation includes AVR builds for all eight, command-filter rejection and
fragmentation tests, actual upstream-server tests for all five Go games,
complete game simulations for the three board games, public guest relay
join/state/leave for all eight, and live AVR emulator bootstrap/join/leave.
Two public AVR Checkers clients also passed both players' turns, board
synchronization and opponent departure. Screenshots and browser scripts are
under `build/fn-release`. Physical
Uzebox hardware and original FujiNet-client interoperability remain unverified.

The deployment directory on the server is
`/home/ubuntu/releases/fn-ports-20261024`; it includes previous service/browser
files and a restricted database backup taken before publication. The first
deployment health check was rolled back because Holdem needed more startup
time; the second waited for readiness and passed. Public guest limits were
not changed during verification. Temporary gameplay-only test identities
were used when the test IP exhausted its guest-start allowance, then disabled;
their credentials were removed and audit history retained.

[Download the client source archive](https://uzenet.us/try/fujinet-ports-source-20261024.tar.gz).
