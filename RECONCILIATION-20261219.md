# Branch and deployment reconciliation, 2026-12-19

This tree combines `main`, `import/uzenet-master-20261218` (which already
contains the Lichess and UFO Race 60 Hz branches) and `esp-flash-tools`
(PR 29), then adds what was running on uzenet.us but missing here.

## What uzenet.us runs, and where its source is

The source of every running service was hashed on the server on
2026-12-19. Compiled services were matched to the release folder that holds a
byte-identical binary:

| Service | Built from (on the server) |
| --- | --- |
| Room, Identity | `~/releases/room-ghost-seats-20261217/room-candidate` |
| Packet frontend | `~/releases/ufo-race-2026121602-test/gateway-candidate` |
| Radio | `~/releases/radio-quality-20261218/new` |
| Relay | `~/releases/emu-lobby-819ac0b-20261216-141915/candidate` |
| Lichess | `~/lichess-direct-b6-20261214` |
| ROMs | `~/releases/uzespy-20261021` |
| UzeSpy | `~/releases/web-uzespy-20261210/post` |

Python services, the API and the site run from `/opt/uzenet`.

## Added here from production

- **RJ01 room-key rejoin.** It covers departure fences, host election and
  60-second seat reservations. The changes are in Room
  (`custom-firmware/server/un_room.inc` and the new `un_room_rejoin.inc`),
  the UART-v4 firmware (`un_relay.h`, `un_client.[ch]`, `un_endpoint.[ch]`,
  `un_oob.c`) and the browser gateway's opt-in 60-second identity lease
  (`uzenet-browser/bridge.py` and the new `browser_rejoin.py`). Before this
  it existed only as `client-programs/BoneShakers/tools/uzenet-rejoin.patch`.
- **Drop-in seat handling in Room.** An unadmitted drop-in seat that closes
  frees itself instead of ending the room. Relay and release floors count
  only admitted drop-in seats.
- **Application-gated four-seat admission and pending drop-in isolation** in
  `un_endpoint.[ch]`. These existed only in CUzeBoxEX's vendored firmware
  copy, which now matches `custom-firmware` file for file.
- **`uzenet-site/roms.html`**, the live catalog as of 2026-12-20 00:07 UTC.

Where this repository is newer, it was kept. The bot-list push layout and
the `last_seen` refresh on challenge are two examples.

## Live files that are older than this repository

These were checked and left alone. The live copies predate the repository's
versions, for example the earlier "ESPSETUP" naming, fewer data
directories, missing tests and an older radio batch. Merging them would
undo later work:

- `uzenet-api/*`
- `uzenet-browser/browser_uart.inc`, `package_web.py`, `prepare_emulator.py`,
  `native_control.py`, `README.md`
- `uzenet-roms/*`
- `uzenet-room/uzenet-room-server.c` and its helpers
- `uzenet-site/account.*`, `app.css`, `try/index.html`, `try/build.json`

The next deploy from this tree updates them.

## Not tracked here on purpose

These are deploy-time artifacts:

- Compiled web emulator builds (`uzenet-site/**/cuzebox*.js`, `.wasm`).
- `emu_lobby/emulator.json`.
- Old `try.before-*` backups.
- `try/uzenet-merged-20261214.js`, which no page loads.

RCF1's game-derived assets are kept only in local `uzenet-master` history.
