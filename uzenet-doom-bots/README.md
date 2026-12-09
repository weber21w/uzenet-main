# Native MegaDoom bots

This Linux C program joins existing MegaDoom UzeNet games and controls up to
three player seats. Each match uses one worker process running the cartridge's
gameplay source as native code. It does not emulate an AVR, render frames, load
music, or generate audio. Its UDP transport is the same authenticated relay and
peer-punching implementation used by the custom firmware.

Players still simulate movement, combat, doors, lifts, pickups and projectiles.
They skip bot decisions for seats owned by this service. The worker keeps a
confirmed copy of the world and sends its decisions as normal delayed player
inputs. Bot decision state is private to the worker and never changes the
shared state while choosing an input.

Online clients leave empty seats inactive and perform no local bot decisions.
If this service is unavailable, a match can still run with its human players.
Offline and wired games retain their existing local bots.

Bots join rooms that already have a human host. They never create an empty
room or occupy the host seat. A human joining a full room replaces a native
bot, preserving that slot's position, health, ammunition and score through the
existing host snapshot boundary. The other bots keep playing. This is not
host migration or a general disconnected-player reconnect feature.

## Build

Install a C compiler, GNU Make, Python 3 and the OpenSSL development headers.
The game distribution must include its packaged `MEGADOOM.UZE`, sources and
`doom_native_build.json` descriptor. To create that descriptor while developing,
build `client-programs/DoomNew/default/MEGADOOM.UZE` first. On the server, run:

```sh
cd uzenet-doom-bots
make
```

The descriptor records each map's build options, source hashes, ROM hash and
asset offsets. The native build asks the game's Makefile for those exact
preprocessor options, then compiles the existing
`DoomWireframe.c`, with host replacements for program-memory and SPI access.
Unreachable renderer and front-end functions are discarded by the linker.
There is no separately maintained copy of the gameplay or bot algorithms.
An AVR compiler, FFmpeg, source audio and cached AVR object files are not
required on the server. Changed game sources require a newly packed descriptor.

Outputs are `build/uzenet-doom-bots` and six map libraries. Rebuild them after
changing the game. Match discovery checks the complete game configuration,
including the source compatibility hash, map and frag limit. An incompatible
ROM is skipped.

## Server configuration

Use a dedicated device certificate linked to an ordinary UzeNet account with
Room and gameplay permissions. The service accepts certificate/key paths; it
does not create an administrator identity or bypass normal certificate login.
Keep the private key readable only by the service user.

Room additionally requires an allowlist of bot certificate public-key hashes.
Compute the public pin without reading the private key:

```sh
openssl x509 -in doom-bot.crt -pubkey -noout |
  openssl pkey -pubin -outform DER |
  openssl dgst -sha256
```

Put the 64 hexadecimal digits alone on a line in, for example,
`/etc/uzenet/doom-bot-pins`. Configure Room with:

```ini
UZENET_DOOM_BOT_PINS=/etc/uzenet/doom-bot-pins
```

The file contains public pins, not credentials. Without this setting, bot
discovery and targeted bot joins are disabled. An ordinary player cannot mark
their session as a preemptible bot. One pinned identity can own separate
control sessions for multiple seats and rooms; its connections cannot read
one another's peer records accidentally.

Install the updated Room server and compatible firmware/network clients
before enabling native bots. Human replacement uses a new replacement mask in
the drop-in roster, resets the old occupant's reliable-message lanes, and
rotates pair keys with a newer lease generation. Older clients do not support
this handoff. Ordinary rooms without native bots retain the existing flow.
The browser endpoint, native emulator's vendored firmware and physical ESP
firmware must include the corresponding `un_client.c` / `un_direct.c` updates.
The ROM refreshes player names after each snapshot so a replaced bot's name
does not remain on the scoreboard.

## Run

```sh
build/uzenet-doom-bots \
  --server uzenet.us --port 34567 \
  --cert /etc/uzenet/doom-bot.crt \
  --key /etc/uzenet/doom-bot.key \
  --bundle ../client-programs/DoomNew/default/MEGADOOM.UZE \
  --modules build
```

The executable verifies the complete ROM hash before contacting the server.
TLS validates the server's hostname and certificate. `--ca FILE` selects a
private CA for a local server; there is no insecure verification option.
UDP uses an ordinary outbound socket, address challenges and the existing
peer-punch protocol. Relay recovery remains available when a direct path
cannot be established. External NAT behavior depends on the participating
networks, just as it does for a normal client.

`--list` prints compatible rooms without joining. `--max-bots 1..3` limits
seats per match, and `--max-games 1..32` limits worker processes (default 8).
`--once` performs one discovery pass and waits for its workers to finish.
Normal mode checks for available rooms once per second. Logs show simulation
progress, owned seats, direct peer paths and network failures without traffic
keys or certificate contents.

SIGTERM/SIGINT stops discovery and new bot joins. Existing workers drain until
their matches finish; forcibly killing them behaves like losing a player and
can end the match. For a systemd service, use `KillMode=process` and allow
enough stop time to drain. Do not restart the service forcibly during play.

An optional systemd unit, environment-file example and launcher are included.
`sudo make install` installs the executable, libraries and ROM under
`/opt/uzenet/doom-bots`; it does not enable the service or copy private keys.
Install `uzenet-doom-bots.service` in `/etc/systemd/system/`, copy and edit
`doom-bots.env.example` as `/etc/uzenet/doom-bots.env`, and make the dedicated
certificate/key readable by the `uzenet` service user before enabling it.

`--trace-dir DIRECTORY` optionally writes confirmed state records for debugging
to a new file named after the match. Each little-endian record contains epoch
`u16`, wire frame `u32`, payload length `u16`, then the normal logical snapshot.
Trace output stops at 32 MiB per worker. It is disabled by default.

## Validation

```sh
python3 tests/test_simulation.py
python3 tests/test_clean_build.py
python3 tests/test_network.py --map E1M1
python3 tests/test_network.py --map MAP01
cd ../custom-firmware
python3 tools/check.py
python3 tests/test_dropin_four_e2e.py
```

The network test starts a temporary local TLS/UDP Room server, joins three
native bots, replaces one with a human, and compares the worker's confirmed
state with the host before and after replacement. It also checks that UDP
peer punching establishes direct paths. Local tests do not establish behavior
across every Internet NAT or on physical hardware.

Native-versus-AVR comparisons passed on all six maps. Local network runs on
E1M1 and MAP01 exercised three bot admissions, direct UDP paths, human
replacement and at least 100 matching updates after replacement. The six-map
simulation check also runs 1,000 updates per map and confirms that choosing
bot inputs does not mutate the shared world. Source and ROM mismatch checks
fail before a bot joins a room.

`client-programs/DoomNew/tools/test_uzenet.py --native-sim PATH` compares native
gameplay steps with real AVR instructions in CUzeboxEX. For example:

```sh
python3 tools/test_uzenet.py --map E1M1 --steps 90 \
  --native-sim ../../uzenet-doom-bots/build/e1m1.so \
  --emulator /path/to/cuzebox-with-uart-test-fixture
```
