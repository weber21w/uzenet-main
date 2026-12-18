# Chinese Checkers build 3 published on uzenet.us

Published October 28, 2026. Catalog ID **35**, Room ROM ID **FNCHNCK1**.

- [Play in the browser](https://uzenet.us/try/) (choose **Chinese Checkers**).
- [Download FN_CHNCK.UZE](https://uzenet.us/api/roms/35/download).
- [Download build-3 source](https://uzenet.us/try/chinese-checkers-source-build3.tar.gz).
- Shared HTTP base: `https://uzenet.us/chinese-checkers/`.
- Health: `https://uzenet.us/chinese-checkers/health`.

ROM SHA-256: `6ce4a6aaefcd1c3c4b1c507109821a5b289d56de6dcfdf642d774831b470780c`.
Program 26,210 bytes; static SRAM 3,333 bytes. The published ROM is the exact
build that passed local AVR gameplay, bot menu and mixed-transport tests.

The standalone service runs as `uzenet-chinese-checkers.service`, listening only
on loopback port 8097. Caddy exposes it under `/chinese-checkers/`. The existing
FujiNet sidecar adds `--chinese-checkers --chinese-checkers-port 8097` and keeps
the prior game flags. The browser allowlist accepts only protocol 13, fixed
130-byte requests for this ROM. Room, identity and radio binaries were untouched.
Existing service and game-server health checks passed after activation.

The live smoke test verified the public ROM/source downloads and normal guest
authentication through browser WebSocket, TLS and Room. A direct HTTPS host
reserved P2 for a bot, a UzeNet guest joined as P3, and the host started a table
with bots P2/P4/P5/P6. Both human turns and all four scheduled bot turns passed;
the clients observed the same board at each human turn, then left cleanly.

Server release and restricted rollback backups:
`/home/ubuntu/releases/chinese-checkers-build2-20261028-193028`.
Local receipts are under `default/deploy/release/`. The source archive was staged
before publication; this document records the final public URLs and status.

For local games, choose BOT OPTIONS before starting. Online hosts press Y or
click BOTS while waiting, then Start or FILL to fill empty seats and begin.
Only the host can configure bots; human seats are locked. Levels are Easy,
Normal and Hard, with Fast/Normal/Slow pauses. Rematches require only humans
to ready. The game remains silent; physical SNES mouse/Atari tests are pending.

No FujiNet AppKey or public FujiNet lobby listing has been registered. A future
Atari client can connect directly to this HTTP base using [ATARI_CLIENT.md](ATARI_CLIENT.md);
there is no Atari executable yet. Sessions and seats expire after 180 seconds
without requests; state is held in memory and resets on service restart.

## Client update in build 3

Cursor flashes white at 5 Hz; legal landings remain gold. Select or the right-panel
MENU button opens a rounded gold frame with BACK and QUIT. BACK preserves the
draft. Local games and bot delays pause; online polling and server play continue.
QUIT returns to the title and sends LEAVE online, after any in-flight request.

The direct input reader uses conservative latch/clock/byte delays targeting
Nintendo and Hyperkin SNES-port mice. It validates the full mouse signature and
decodes signed-magnitude movement, without software sensitivity commands or kernel
mouse code. Physical Hyperkin hardware still needs verification.

This client-only publication updates catalog entry 35 and retains build 2 in
release history. No game service, gateway, browser service or Caddy restart is
required. The original server deployment and rollback backups remain at the
build-2 release path above.

Build-3 client publication and database backup: `/home/ubuntu/releases/chinese-checkers-build3-20261028-231029`.
Public build-3 receipts: `default/deploy-build3/`. Both the new ROM/source hashes
and ordinary guest Room + direct HTTPS + four-bot shared play passed publicly.
