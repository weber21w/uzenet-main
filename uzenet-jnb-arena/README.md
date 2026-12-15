# Native Jump'n Bump arenas

Native server counterpart for Jump'n Bump build 76, published on uzenet.us.
The cartridge sources and single bundled ROM are in `../client-programs/JumpnBump`.
Builds made from this checkout are local candidates until explicitly deployed;
retain existing production configuration and any additional production patches.

Like the MegaDoom bot service, this compiles the game's gameplay as native Linux
code without an AVR emulator, renderer or audio engine. Unlike MegaDoom's
input-only bot peers, this module owns the entire online Jump'n Bump world.
Room loads it in its own process, under its existing simulation/network lock.
There is no simulated host console, fifth network peer, bot certificate or
extra player slot. All four seats can belong to humans. Offline cartridges
retain their existing native AVR physics and navigation bots.

With `UZENET_JNB_ENGINE` enabled, Room keeps a four-bot arena ready in each of
its existing public/account and isolated-guest pools. Matchmaking fills an
existing compatible arena first and creates another when necessary. Up to
8 arenas are retained, bounded independently of the 32-room shared capacity.
They remain discoverable and simulate at 60 ticks/second when empty. Membership
changes keep positions, velocities, AI and spawn RNG. Each new occupant starts
with zero kills and a fresh rate timer; this also applies when a bot resumes a
released seat. Other rabbits keep their statistics.
Explicit QUIT releases a seat immediately; an unresponsive lease expires after
3 seconds. Missing input becomes neutral after 250 ms during that grace period.
A bot resumes the rabbit after release, and a later human inherits that seat.

State is in memory. A Room restart ends sessions and creates fresh arenas.
This is not host migration or durable persistence across server failure.
Every online player sends controls to Room and receives authoritative positions;
there is no privileged player-host, interpolation or local prediction.

## Occupant statistics

Score and KPH belong to the current occupant, not the rabbit slot. The server
resets both on bot-to-human and human-to-bot transitions, without respawning or
moving the rabbit. Duplicate roster/lease messages do not reset them. The HUD
shows kills and KPH together beside each rabbit icon, for example `025 KPH00180`.
KPH is the integer average `kills * 3600 / seconds since joining`, using Room's
monotonic clock and a one-second minimum denominator. It is a session average,
not a rolling streak or a rate based on the age of the arena. Menus leave the
online match running, so that time still counts.

Online kills use a saturating 32-bit counter and continue beyond the original
255-kill byte limit. The compact HUD shows `999+` at 1,000 kills and above; KPH
is transmitted/displayed up to 65,535. The endpoint formats text and sends each
rabbit's statistics about once per second, with a fresh update after membership
changes. The AVR draws one scanline of all four blocks per update using the
existing packed 3x5 font, keeping the icon and chat/menu priority. No extra
permanent AVR SRAM is required. Local play retains its original score HUD and
bot logic. Module ABI 2 and cartridge compatibility 76 require matching builds.

## Build

From the repository root:

```sh
make -C client-programs/JumpnBump/default all
make -C uzenet-jnb-arena all manifest
make -C uzenet-room all
```

The native module uses the existing C physics references and the scalar
navigation policy that is checked against AVR assembly, reading the maintained
AVR route-table bytes. It keeps independent contexts for each arena. Changes
to gameplay must bump compatibility and ship a corresponding cartridge. The
release manifest records source, module and complete cartridge hashes.

The cartridge production target remains native assembly. If intentionally
changing `JnbUzeNet.c`, explicitly refresh its native transport import:

```sh
python3 client-programs/JumpnBump/tools/build_arena_client.py \
  --output client-programs/JumpnBump/assembly/arena_net.s
```

Normal builds only assemble that source and check its provenance. The full
original kernel, local bot code, raster SPI timing and audio payload remain.
Deploy only `client-programs/JumpnBump/default/JUMPNBMP.UZE` to an SD card or
browser ROM loader. Assets are concatenated and appended by packrom's
`dependency=` support; there are no separate runtime data files on SD.

## Coordinated deployment

Build 76 uses `JNBBOT01`, compatibility 76, `JB 2 0`, one controller, four seats
and width flag 33. It cannot match older JB/1 player-hosted rooms. Existing
unrelated profiles and player-hosted Jump'n Bump are retained in Room and the
portable endpoint; this new cartridge selects only server arenas.

Deploy the rebuilt Room server and `build/jnb-engine.so`, with the existing
Room service's `UZENET_JNB_ENGINE` environment variable pointing to that module.
`room-service.conf.example` shows an optional systemd drop-in. The module must
be readable by Room's existing service user. An unavailable or incompatible
module rejects arena matchmaking rather than silently using a player host.
Room reads the module at startup; enabling/replacing it requires a restart.

Both the native and Python browser packet gateways need the included updates:
`uzenet-browser/native_gateway.c` and `uzenet-browser/packet_gateway.py`.
They admit the new authenticated server-state packet only for this exact
configuration and never sign it as a browser upload.

Rebuild browser/native emulator and ESP endpoints with the updated portable
firmware. For the current web emulator source, for example:

```sh
python3 custom-firmware/tools/sync_emulator.py /path/to/cuzebox-ex-web-merge-20261208
```

Then run that checkout's normal Emscripten build and deploy its browser assets.
The merged web adapter already supports snapshot writes and graceful cancel;
use that adapter, not an older request-only browser endpoint. Rebuild physical
ESP firmware using the existing firmware build/package workflow. No Emscripten
or physical ESP image was built in this environment. Publish the cartridge
only after these companion components are ready and live browser checks pass.

## Validation

```sh
make -C uzenet-jnb-arena test
make -C uzenet-room test-jnb-arena test-doom-bots test-un-browser
python3 client-programs/JumpnBump/tests/test_online_e2e.py
python3 uzenet-browser/test_jnb_arena_gateway.py
python3 uzenet-browser/test_packet_gateway.py
python3 uzenet-browser/test_wide_gateway.py
bash client-programs/JumpnBump/tests/run_host_tests.sh
```

Loopback socket tests need network permission. The integration test drives the
actual C game adapter, portable endpoint, native engine and TLS/UDP Room through
four humans, the first player's departure/return, abrupt loss, all players
leaving and a later arrival to the same still-running arena.

For native cartridge checks, set `CUZEBOX_SOURCE` to the recorded local CUEX
checkout; the historical selector also requires `CUZEBOX_ALLOW_SNAPSHOT=1` on
this Linux layout. Reports record its exact source hashes:

```sh
python3 client-programs/JumpnBump/tests/run_avr_arena.py
python3 client-programs/JumpnBump/tests/run_avr_queue_input.py --consume
```

The render oracle also checks all four framed stats packets through the actual
AVR UART parser into SPI storage, paired glyph pixels/pointers, preserved icons
and other HUD rows, including overflow `+` and five-digit KPH.

The first check executes the linked ROM's actual game step for all four online
seats and proves that no local rabbit state or simulation clock advances. The
second checks four-seat UART input, every epoch, FIFO guards, AVR ABI and atomic
publication with a modeled interrupt consumer.

Recorded render fixtures each passed 2,000 updates: client minimum headroom
5,615 cycles; local with three bots 22,910 cycles. These are emulated deadlines,
not Internet latency, browser wall-clock FPS or physical hardware certification.
An additional 2,000 full-load client/chat updates passed with 7,992 cycles of
minimum headroom, all ten chunk acknowledgements and five chat pages checked.
The full shared firmware checker stops at a pre-existing
`tests/test_net_bridge.c:219` assertion; recompiling unchanged source reproduces
that failure. Earlier shared relay/direct/OOB/snapshot tests and the focused
new arena checks pass. No broad-suite pass is claimed.
