# MegaDoom browser release, 2026-10-22

Published as `MEGADOOM`, catalog build 1, alongside the unchanged SFA2NET1
build 3. The complete `client-programs/MEGADOOM.UZE` is 6,424,064 bytes:

`0c1d79669f68fa31278cce29df1ebac80c09d89ec221f2aff9bd1bf5b4deea5f`

This comes from `C:/uzebox-master/demos/DoomNew/default/MEGADOOM.UZE`, hash
`7fc84c3b4063580a565a8bf76bc63f07d9dda529024464d269be1190cda475b1`.
Only header byte 0x19A changed from 0 to 3 (`sd=fast`). All 13 ROM records and
shared assets are preserved. `client-programs/DoomNew/` was subsequently refreshed
from the current development source. Future current-source builds use
the new `sd=fast` line in `flash_gameinfo.properties`.

The browser embeds the supplied Bootloader 5.0.13 source build. This resolves
the observed map handoff failure with the previous bundled image; the 50 ms
fast SD initialization also avoids the launcher's ACMD41 retry timeout.
The emulator JavaScript hash is unchanged. The new WASM SHA-256 is
`c4d9e3591d6163ef156a2d019f1d6d19aabdf7411ffb9b58447add071860bbec`.

## Play

Refresh `/try/`, load MegaDoom, connect online or as a guest, then choose
`MODE > UZENET 2 PLAYER` and press Enter. Both consoles must select the same
map and frag limit. There are two human players and no online bots.
The game retains its binary `DOOMNET\x01` matchmaking ID; `MEGADOOM` is the
printable catalog ID, not a patch to the protocol.

## Validation and remaining work

Two separate guest browser contexts downloaded the public library release,
matched on E1M1, occupied opposite player slots, and advanced in sync. That
release check sent input but did not assert movement. Both sustained 19.99 simulation updates/sec
with 60 Hz video and two frames of negotiated delay. The game targets 30 Hz;
network pacing still needs investigation. This is not a full-speed claim or
a physical hardware/intercontinental networking test. Other maps were not
retested through the public browser relay in this release.

A subsequent local two-browser test with fresh profiles observed changes to
both player positions and angles and replicated inputs on the other console.
The reported failure to move in existing browser profiles remains unresolved;
the fresh-profile result does not rule out a browser/configuration-specific bug.

An unpublished candidate in `client-programs/DoomNew/default/MEGADOOM.UZE`
accepts joypads on either port in JOYPAD mode and excludes mouse packets.
Its SHA-256 is `262a16a3e27b85c79991ce2ee6c501c50f355e537e6ebc0a0cd2a805e97f7b89`.
All 13 ROM records rebuilt and passed bundle validation. Two fresh local browser
clients passed E1M1 matchmaking and turning assertions, with observed movement
and approximately 19.9 simulation updates/second. This is not a confirmed fix
for the reported input failure; the public MegaDoom ROM remains build 1.

SFA2 with the rebuilt browser passed guest matchmaking, character selection,
combat, and peer-disconnect recovery. It sustained 56.8 updates/sec with 60 Hz
video and no game network error during combat. Its published bytes and catalog
entry are unchanged. The public MegaDoom download hash matches the local file.

Deployment backups, source and result manifest are under
`/home/ubuntu/releases/megadoom-20261022`. Only the WASM, source archive, build
manifest, build-overlay sources and new catalog ROM were installed. No service
restart was required. To roll back, unpublish MegaDoom and restore the three
`.before` browser files; preserve subsequent account/database activity.
