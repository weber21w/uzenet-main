# BoneShakers

Uzebox skeleton racing and battle, based on James Howard's Arduboy game and
ported by Lee Weber (D3thAdd3r). Includes eight tracks, eight battle arenas,
Grand Prix, two-console UzeLink, and four-seat UzeNet online play with bots
and players joining during a race.

**[Download the latest BONESHKR.UZE](https://github.com/weber21w/uzenet-main/releases/download/boneshakers-latest/BONESHKR.UZE)**

Copy only this file to your SD card. The padded UZE contains the complete game
and appended data; no separate runtime files are needed.

## Playing

| Screen | Controls |
|---|---|
| Title / menus | UP/DOWN moves the cursor; A/START confirms; B goes back. |
| Track / arena selection | UP/DOWN selects a course; LEFT/RIGHT toggles race mirror. Multiplayer hosts use SELECT to switch RACE/BATTLE. |
| Racing / battle | LEFT/RIGHT steers, B accelerates, A uses a weapon. |
| Powerslide | Steer at speed and hold L, R, or SELECT. Countersteer to adjust the slide; release on pavement for a charged mini/super turbo. |
| Race menu | START opens; UP/DOWN selects CONTINUE/QUIT; A/START confirms. |
| Statistics | LEFT/RIGHT changes pages; A/START continues. |
| Link lost | START returns to the title. |

QUICK RACE and GRAND PRIX pause while the race menu is open. Multiplayer keeps
running with neutral input for the local car. Confirming QUIT RACE ends the
cable match. Online QUIT RACE leaves your seat to a bot while the other players
continue. Closing the menu with A does not also fire a weapon.

### Races and Grand Prix

Races have three laps, with normal and mirrored variants of every track:
BONE YARD, GRAVE CIRCUIT, DEADMAN CURVE, CRYPT RUN, TOMBSTONE GP, BONE CANYON,
SKULL VALLEY, and GRIM SWITCHBACK. A rotating course preview precedes the start.

Grand Prix runs BONE YARD, GRAVE CIRCUIT, TOMBSTONE GP, SKULL VALLEY, CRYPT RUN,
DEADMAN CURVE, BONE CANYON, and GRIM SWITCHBACK in that order. Points are
9/6/3/1; ties use wins, second places, then the most recent race result.
Difficulty tightens CPU steering and throttle discipline. CPUs use the same
speed limits and pickup rules as humans, without rank-based catch-up boosts.

Normal road speed reaches 85 MPH; off-road speed is capped at 32. Zip strips
and charged turbos can reach 110. Drafting closely behind an aligned moving
racer at 48+ MPH adds a 7 MPH speed-envelope bonus and faster acceleration.
Powersliding breaks the wake; drafting cannot pass through barriers.

After all human racers finish, AI completes the remaining field at twice the
simulation rate, with a bounded fallback for stuck racers. Results show finish
order and times, followed by two statistics pages:

- MPH / HIT / DFT / TRB: top speed, weapon hits, drafting seconds, charged turbos.
- TAK / BLK / PUP / ZIP: hits taken, shield blocks, pickups, zip activations.

### Weapons

Each course has four fixed pickups. A different pickup replaces the held
weapon; the same weapon stays available for another racer. Race pickups return
after 150 simulation ticks; battle pickups return after 120, flashing during
the last 30 ticks. At the nominal 30 Hz simulation rate these are five and four
seconds. CPU racers collect and use the same weapons.

| Weapon | Effect |
|---|---|
| BONE SHOT | Straight projectile; speed loss and a short spin on impact. |
| SKULL MINE | Dropped behind the racer; stronger impact. One active mine per racer, with a brief owner-safe arming period. |
| HEX | Slows the nearest valid racer ahead and cancels boost. Kept if no target is available. |
| SHIELD | Blocks one attack, expires after 60 ticks, and clears an existing HEX. |

Hit recovery prevents repeated attacks from permanently stunning a racer.

### Battle

Arenas are CRANIUM, CLAVICLE, RADIUS, MANDIBLE, STERNUM, SCAPULA, FEMUR, and
TIBIA. Each racer starts with three balloons. Weapon hits remove one balloon;
SHIELD prevents the loss and reflects BONE SHOT back in Battle. Eliminated
racers leave play, and the local camera/HUD follows a surviving racer.

The last survivor wins. At the 180-second simulation limit, ties use remaining
balloons, knockouts, hits, best hit chain, fewer hits taken, then racer ID.
Successful hits within 90 ticks build a chain; hitting the last attacker back
produces REVENGE. Four phased trap plates per arena warn before activating;
they slow racers and cancel boost/drift without removing balloons. Their
sequence varies deterministically by arena.

Battle statistics show HIT/KO/TAK/BLK, PUP/MPH/TRB/TIM, then awards for hits,
blocks, pickups, speed, and best chain. Racer collisions use closing velocity;
CPUs avoid walls and active trap plates.

## Multiplayer

Choose MULTIPLAYER, then LINK GAME for a two-console UzeLink cable, or ONLINE
GAME for up to four consoles with one human per console. The first player can
start immediately with three bots. Players joining later take over a bot in
place, keeping its position, speed, weapons, laps, balloons, and statistics.
Everyone briefly freezes while the host transfers the current world, then
continues the same race or battle. No player-count selection is needed.

Every online player must use the same ROM build. Player 1 chooses the course
and race/battle mode; other players wait for that selection or join the ongoing
match. B cancels setup. If a player disconnects, the survivors briefly resync
and a bot takes over that same car. Silence is detected after about three
seconds. The Room reserves the original seat for that device for 60 seconds;
choose ONLINE GAME again with the same device certificate to reclaim it. The
car keeps driving under AI during the absence, so its position and progress
will have advanced when the player returns. After the reservation expires,
the seat becomes available to anyone. The web emulator retains a short-lived
reconnect token in that tab's session storage, so a dropped WebSocket and
reconnection can reuse the original temporary device identity. Tokens expire
after 60 seconds offline; certificate bytes stay on the server.

If the host leaves during ordinary play, the lowest remaining human slot
becomes host and the race continues. The last human leaving ends the match:
there is then no console left to simulate the world. Losing the host partway
through a frozen state upload also ends the match if no complete authoritative
world is guaranteed; partially restored worlds never resume.

Online play requires an already-provisioned ESP8266 and an authenticated Room
connection. Both the Room and UART-v4 firmware (or CUzeBox endpoint) must support
the reconnect-capable four-seat drop-in extension, profile 9 with two-byte
inputs and the explicit `RJ01` room key. Those runtime changes are part of this
repository: Room (`custom-firmware/server/un_room_rejoin.inc`), the UART-v4
firmware and the browser gateway's opt-in identity lease
(`uzenet-browser/browser_rejoin.py`). Rebuild Room and the ESP firmware/web
emulator from it. [`tools/uzenet-rejoin.patch`](tools/uzenet-rejoin.patch) is the
original change against the 2026-12-15 uzenet.us revision, kept for reference.
Other games retain their existing
protocol behavior. The ROM rejects an older endpoint rather than using an
ambiguous roster. Installing the ROM alone does not update these runtimes. The game uses
57600 baud, PA7 wired to ESP GPIO0 for flow control, and PD3 reset. Cable play uses 9600
baud and holds the ESP in reset. A gameplay connection loss produces LINK LOST
after approximately six seconds of waiting for confirmed inputs.

Online humans are labeled PLAYER1 through PLAYER4. Single-player and cable
modes use PLAYER/PLAYER2 and CPU labels; result markers follow the local racer.
Finished humans switch to AI while the remaining humans complete the race.
Online play waits for complete confirmed input frames; network latency can
reduce the simulation rate. Input exchange overlaps rendering, and stalled
exchanges do not redraw the world. Room display names are not currently fetched.

## Building and releases

This directory bundles the kernel and packrom sources used by this game.
From `client-programs/BoneShakers` on Ubuntu/Debian:

```sh
sudo apt-get install make g++ gcc-avr binutils-avr avr-libc python3
python3 tools/build_release.py
```

The deployable file is `dist/BONESHKR.UZE`. The script builds packrom and the
AVR ROM, runs the native transport/gameplay and AddressSanitizer checks, then
verifies CRC, padding, embedded identity, and appended data. It also works from
`demos/BoneShakers` inside a complete Uzebox checkout.

The root `.github/workflows/boneshakers.yml` builds and tests changes to this
directory. Successful pushes to `main` update the `boneshakers-latest` release
with a single `BONESHKR.UZE`; pull requests build and test without publishing.
The download link above always selects the latest successful BoneShakers build.
Release notes record its source commit and SHA-256. The original
[standalone download](https://github.com/weber21w/BoneShakers/releases/latest/download/BONESHKR.UZE)
remains available.

## Source and maintenance

- `BoneShakers.c/.h` implement the game, renderer, menus, and simulation.
- `SerialLink.c/.h` implement cable lockstep; `BoneNet.c/.h` implement UzeNet.
- `*.inc` hold artwork and generated track, arena, and racer-view tables.
- Racer angles are hand-authored in `tools/generate_racer_views.py` at all four
  sizes. The original animated rear sprites stay in `BoneShakers.inc`.
  `python3 tools/preview_racer_views.py` renders the packed artwork for review
  (requires Pillow); `--before old-RacerViews.inc` adds a comparison row.
- `kernel/` contains the kernel subset required for this Mode 22 build.
- `vendor/uzenet/` contains the shared UART-v4 transport.
- `tools/` contains build, packaging, and asset generators; `tests/` contains
  native and emulator test harnesses.

Edit `tools/generate_tracks.py` to change tracks. Each `TrackDef` supplies a
closed center-line of cardinal/45-degree segments, optional blocking cells,
zip locations, and four weapon pickups. The first path cell must be a
north/south straight for the start-line artwork. The generator derives road
textures/masks, diagonal side-fill wedges, eight-way AI headings, lap-progress
fields, minimap glyphs, and pickup/zip tables. Race mirror is applied at runtime.

```sh
make -C default tracks         # TrackData.inc
make -C default racer-views    # RacerViews.inc
make -C default battle-arenas  # BattleData.inc
make -C default assets         # All three
```

There are only three course-ID bits: eight tracks or eight arenas. Adding a
ninth requires a setup-protocol change. Bit 11 selects battle, bits 12–14 select
the course, and bit 15 selects race mirror. Online's first confirmed exchange
carries that setup word; subsequent exchanges carry the controller byte.
Online departures are carried by Room's roster changes; the obsolete shared
quit bit is ignored. Weapons, hazards, AI, and statistics derive from synchronized state.

Cable and online transports share a 118-byte workspace. Packed maps/textures,
eight-direction racer views, and reused battle statistics keep flash/SRAM
small. Keep simulation independent of camera/UI and local timing. The build
hashes simulation, asset, protocol, and build inputs into the Room compatibility
identifier. The generated `BoneNetCompat.h` also supplies the ROM release
identity, using the increasing number in `tools/rom_build.txt`. Increment that
number when publishing a changed program. Room matching keeps its independent
content hash, so incompatible development builds still cannot race together.

Mode 22 requires AVR r1 to be zero after the nested inline-mixer HSYNC call.
`tools/patch_mode22_inline_mixer.py` creates an r1-safe UART=2 mixer shadow with
the same 28-cycle budget. Assembly link relaxation is disabled to preserve
raster timing. Unused VSYNC music processing is disabled; scanline mixing and
UART service stay active.

## Validation

```sh
make -C default test
python3 tests/test_gameplay_net.py --sanitize
python3 tests/test_gameplay_net.py --capture /tmp/boneshakers-menus
```

The transport suite tests all player counts/slots, escaping, WAIT, dropped
replies/retries, solo play, frozen state upload/download/commit, quit,
cancellation/rejoin, malformed packets, timeout, and clock wrap. Gameplay tests
run the actual state machine and compare canonical physics across all
tracks/arenas, player viewpoints, and different waits, including bot handoff, AI takeover after departure, returning host setup,
controls, weapons, finishing, pause, quit, and errors. Optional menu captures
require Python Pillow.

Actual AVR execution can be checked with an existing CUzeBox source checkout:

```sh
python3 tests/emulator_smoke.py --emulator-root /path/to/cuzebox --pair
python3 tests/test_online_pair.py --emulator-root /path/to/cuzebox \
  --uzenet-root /path/to/uzenet-master --players 4 --join-interval 12
python3 tests/emulator_smoke.py --emulator-root /path/to/cuzebox --profile
python3 tests/test_room_rejoin.py --uzenet-root /path/to/uzenet-master
python3 tests/test_browser_rejoin.py --uzenet-root /path/to/uzenet-master
python3 tests/test_online_rejoin.py --emulator-root /path/to/cuzebox \
  --uzenet-root /path/to/uzenet-master
python3 tests/test_online_rejoin.py --emulator-root /path/to/cuzebox \
  --uzenet-root /path/to/uzenet-master --solo-takeover
```

Online tests accept 2/3/4 players, require OpenSSL development tools and local
socket access, and start a temporary TLS/UDP Room with test certificates and
the Room's identity authorization test hook. UART/GPIO, firmware adapter,
matchmaking, relay, and AVR game use their actual implementations. Logs go in
`default/online-test/` or `default/online-test-4p/`; `--output` overrides this.

The staggered four-console test starts with three bots, admits three humans
during the race, compares state at every handoff, and checks all four consoles
at simulation tick 1,024. The shorter simultaneous test checks tick 200. Both
require distinct human slots, acceleration, matching physics, and clean
video/zero-register checks. Cable peers matched at tick 1,000.

The reconnect test kills a guest, verifies continued bot-filled play, leaves
through the host's actual menu, elects another host, and starts fresh emulator
processes using the two original device certificates. Both reclaim their
original slots and match the survivors at tick 1,024. The two-console variant
checks a lone human with three bots, then rejoining at tick 512. Sanitized Room
tests check key rotation, stale CLOSE/UDP rejection, reservation expiry,
transfer restart, host election, and safe terminal cases. The unchanged
four-seat profile also passes its existing loss/duplicate-packet test.

Local native CUzeBox measurements improved online racing from about 6.3 to
14.4 simulation ticks per second, close to offline racing at 14.5. The renderer
still limits actual speed below the nominal 30 Hz target, and public-network
latency may lower it further. Physical hardware remains untested.

The matching Room, browser endpoint and web emulator are deployed on
[uzenet.us](https://uzenet.us/try/). Public testing used two real browser
instances and the released ROM: each WebSocket was closed, AI kept the race
running, the surviving player became host, and both original device identities
reclaimed their original cars. The browsers then reached matching physics
checkpoints. Deployment keeps rollback copies of the previous service binaries
and web assets.

Four-browser public testing on December 15, 2026 also exercised every seat:
all three guests disconnected and rejoined, then the host left and reclaimed
its car after another player became host. A complete repeat passed all nine
roster phases with matching world checkpoints across the active browsers.
The first run returned all three survivors to the title menu after host
departure, at race tick 633. The online gameplay path still honored a legacy
shared quit bit, which could send every survivor to the title. That handler
and its outgoing flag were removed; Room's roster fence handles departures.
The regression test injects the obsolete flag into a four-human roster and
the three-survivor roster after host election. It fails on the previous code
and passes on the fix while normal controller buttons continue to work.
The fixed ROM passed a fresh four-browser run with 150 race ticks of AI
control during each absence, original-seat reclaims, host migration and
matching physical-state checkpoints. A second run loaded the fixed ROM from
the public library and passed six disconnect/rejoin cycles, including a
replacement host leaving and the original host leaving again. Across both
runs, ten seat reclaims and four host migrations passed. Hardware remains untested.
See [the public test record](tests/public-four-player-20261215.json).

The optional `tests/test_online_public.js` uses Playwright and creates two or
four short-lived public guest sessions. Run it explicitly with Playwright available
on `NODE_PATH`; it uses `dist/BONESHKR.UZE` and `default/BoneShakers.elf`, closes
each browser's actual WebSocket, and checks rejoining and matching world state.
Set `BONE_PUBLIC_LIBRARY=1` to load the published BoneShakers library entry
instead of uploading the local ROM, and `BONE_PUBLIC_PLAYERS=4` to exercise
all four seats. `BONE_PUBLIC_HOST_ONLY=1` limits departures to the host for
diagnosis. `BONE_PUBLIC_DEPARTURES=3,2,1,0,1,0` also exercises replacement-host
departure and repeated host returns. `BONE_PUBLIC_ABSENT_TICKS=150` keeps each
departed seat under AI control for a longer interval. `BONE_PUBLIC_OUTPUT` selects the directory for results, transitions,
packet metadata and screenshots; credentials and reconnect tokens are omitted.

## Credits and license

Uzebox kernel and packrom: Alec Bourque and Uzebox contributors,
GPL-3.0-or-later. The bundled kernel includes the Mode 22 implementation used
for this port. Original copyright notices are retained; see [LICENSE](LICENSE).

The UART-v4 sources were copied from UzeNet on 2026-12-13:
`custom-firmware/client/un_minimal.{c,h}`, `un_minimal_avr.S`, `un_cancel.h`;
`custom-firmware/include/un_wire.h`, `un_diagnostics.h`;
`custom-firmware/src/un_wire.c`; and
`uzenet-uzebox-client/uzenet_rom_identity.h`. AVR builds use the assembly
minimal client; native tests use its C counterpart and wire codec. Never link
both minimal implementations. Board connection/cancellation follows RCF1;
BoneShakers uses deterministic input exchange rather than car snapshots.
