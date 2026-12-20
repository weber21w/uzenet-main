# Zombienator Uzenet

Development copy of `C:/uzebox-master/demos/Zombienator`; the original remains
untouched. The current cartridge is **`default/ZOMBNET.UZE`**.

The 2026-10-26 shared-burst update uses UART BURST (36), source 3, to receive
up to two owner records per transaction alongside the existing roster. A
12-byte record budget fits the unchanged UART payload/rings. Inbound records
are applied even when the outgoing slot is busy; the local record is retired
only after its own OK. The matching burst-capable firmware/emulator is required.
Flash is 61,372 bytes, leaving 68 below the bootloader; static SRAM remains
3,751 bytes. Moving the sound-engine object after the shared transport objects
recovers alignment padding without changing raster instruction timing. Packaging
now rejects a ROM above 60 KiB instead of allowing packrom to truncate it.

Two- and four-ROM AVR fixtures pass with a lost UART reply, asymmetric peer
stalls and staggered late joins. The four-player run also covers host departure.
UART overruns are zero; measured minimum stack clearance is 195 bytes.
Reports are `build/live-network-2/results.json` and
`build/live-network-4/results.json`. No physical console or public deployment
was tested by this update.

Build 12 bounds remote movement corrections to two pixels per axis per frame,
including burst delivery after a long stall. Player records use one in four
transmissions instead of one in two, leaving more bandwidth for zombie updates.
Sprite assignment rotates only when the visible actors exhaust the sprite pool;
scanline overflow can still flicker in dense crowds. Flash use is 61,192 bytes,
leaving 248 bytes below the bootloader. Static SRAM remains 3,751 bytes.
Gas-can snapshots use four transport cache lanes grouped by slot; a removal
replaces an older spawn in the same lane. This avoids all ten pickups competing
for one latest-value entry while leaving the firmware protocol unchanged.
UART servicing skips the interruptible outer VSync epilogue. The non-nestable
sync interrupts remain the only UART reader/writer, preventing a nested reader
from draining a byte between another reader's RXC check and UDR read. No CLI is
added to the video path.

The game offers one **UZENET** option for a persistent room of up to four
players. Wait in the lobby or press Start to play alone. Later players enter the
running game immediately. Leaving removes that player's actors; everyone else
continues. Local death respawns immediately, preserving score. There are no
rounds or respawn votes. All players must use the same ROM build.

Each console owns its player and eight zombies, up to 32 with four players.
Offline solo and local co-op retain their ten-zombie population. Build 10's
video-sync, shared pickup and remote animation fixes remain included.

## Ownership and gameplay

Your console decides your movement, aiming, health, ammo and score immediately.
It runs AI for its own eight zombies, which can chase any living player. Each
victim applies contact damage locally. Remote players and zombies are smoothed
between received positions; each camera and HUD follows only its local player.

Shooting a remote zombie immediately hides it and awards local credit. A hit
message identifies its owner, slot and generation. The owner retires that zombie
and publishes its state. Repeated messages cannot award the same shooter twice;
two players may both earn credit for the same kill. Generation checks prevent
old hits affecting a replacement. Slots publish retirement before reuse and
have a minimum one-second spawn cooldown. The transport limits queued samples.

Ammo is local. The current room host creates shared gas-can slots and publishes their
positions and generations, with periodic refreshes. Collection messages remove
them across clients; simultaneous pickups are allowed. Refreshes cannot revive
a locally collected can until a new generation is spawned. Remote tracers are cosmetic and may be coalesced. Local
bullets determine hits. There is no global deterministic world or rollback.
A slow peer does not stop local simulation. Pickup ownership transfers when the
host leaves. A returning player can reuse a free seat without resetting the room.
An interrupted connection must be rejoined from the menu.

## Controls

- D-pad moves; R fires; L switches weapons; face buttons aim in four directions.
- Solo and online read 32 bits from both ports. An optional SNES-compatible mouse
  in either port provides 64-direction aim; left click fires, right click changes
  weapon. Mouse aiming activates only with the mouse signature. Controller face
  buttons override mouse aim. Two pads merge their buttons in these modes.
- Local two-player mode uses separate pads; mouse aiming is disabled.
- Offline Select pauses. Online play continues independently: death respawns automatically,
  and Start + Select leaves the connection.

## Memory, rendering and transport

SPI RAM holds up to 24 compact remote zombie records and three cosmetic tracers
(330 bytes, within the first 530-byte address range). It is not used for rollback
in production. SD/SPI initialization happens before the title, without a progress
message. Online mode needs working SPI RAM; offline modes remain available.

The second offline player record is reused for online peer/event bookkeeping.
Only eight local zombie records run AI online. Mode 2 renders 200 lines, with an
8-line HUD and 192-line playfield. Cached scenery is retained when stationary;
scrolling redraws newly exposed strips. Crowded views rotate whole actors through
available sprite slots. The five-sprites-per-scanline hardware limit still applies. Hidden sprites use
X=0, inside the scanline buffer clipping margin. Sprite zero stays reserved.
Using the old X=166 sentinel could overwrite adjacent RAM when a previous
scanline list still referenced a newly hidden sprite.

The game uses UART v4, PA7 entry, and 115200 baud (AVR U2X=1, UBRR=30). Provision
Wi-Fi and Room access in the module first. Firmware must advertise SERVICE_INFO
version 5 for the persistent-room extension. The browser emulator needs the same
extension. Older firmware is rejected with error 30. Physical modules are not
flashed by building or publishing this ROM.

Room identity is `ZOMBNET1`, with a generated code/asset compatibility fingerprint.
START requests one local seat, four-seat capacity, live-room profile 11, width two
and deferred replies. The lobby can wait or start with any active population.
UART live bursts submit one complete 32-bit record and return up to two records
with the current roster. Latest
records are cached per source/key; old roster epochs are discarded. Retries reuse
transaction tags. State is periodically republished; hit and pickup events repeat
until acknowledged by owner state. No input barrier or rollback occurs.
See `../../custom-firmware/LIVE_ROOMS.md` for the wire protocol.

## Code and checks

| File | Responsibility |
| --- | --- |
| `zgame.c` | Local/offline simulation and independent online tick |
| `zauthority.c` | Owner records, generation-tagged hits, packet codec and smoothing |
| `znetwork.c` | Session setup and nonblocking UART transactions |
| `zrender.c` | Local camera/HUD, map cache and physical sprite allocation |
| `zinput.c` | Controller polling, signature-gated mouse and input decoding |
| `zstate.c` | RNG, immutable map collision and state helpers |
| `zsnapshot.c` | Storage initialization; unused legacy snapshot helpers |

Build with AVR GCC, make and Python on Linux:

```sh
make -j2 all
make test
make test-network
python3 tools/check_play_avr.py
make build/PERF.UZE
python3 tools/profile_avr.py authority32
```

`UZEBOX_ROOT`, `KERNEL_DIR`, `UZEBIN_DIR`, and `FIRMWARE` are overridable.
`ZOMBIE_EMULATOR` selects the private instrumented CUzeBox test binary. Host
endpoint tests need OpenSSL development libraries. The legacy-named ROLLBACK
fixture now tests input, 51,200 map cells, cache restoration, independent cameras,
quotas, hit generations, smoothing, walking-tile bounds, shared pickup generations
and fair rendering of 32 actors.

`tools/check_live_network.py` runs two real AVR ROMs with real firmware
endpoints; `PLAYERS=4` runs four. It checks dropped replies, a stalled peer link,
continued local simulation, staggered joins, host departure, UART overruns and
stack clearance. `tools/check_live_respawn.py` checks automatic respawn and score
preservation in a solo online room. Website tests use
`tools/check_browser_live_room.js`, also with `PLAYERS=4`, and guest matchmaking through
uzenet.us. It compares shared pickups and samples every browser frame for black
flashes. Set `PUBLIC=1` explicitly to test the catalog release (Windows also has
a built-in PUBLIC path variable). These tests do not substitute for physical console/Wi-Fi measurements.

Release measurements and test results are saved under `build/release-11/`.
They are emulator measurements, not a worst-case stack or physical timing guarantee.

## Historical builds (superseded network design)

Build 8 reserves eight zombie slots per UzeNet player (16 total). The slot's
range records its spawning player; the next spawn serves a living player with
the smaller active quota, randomizing ties. A full quota cannot consume the
other player's slots. Dying/rising zombies count until their slot is retired;
dead players receive no new spawns. Targets and damage remain unrestricted:
either player can attract, fight or kill any zombie. Zombies remain alive while
near either player, so a group can follow the other player away from its spawn
owner; the quota controls births, not a guaranteed on-screen count.

Zombie records are 12 bytes rather than the 17-byte projectile records. Local
camera rebasing uses one shared offset. Logical animation tiles are separate
from Mode 2's 32 hardware sprites: visible zombies borrow unused player/shot
slots, slot 31 remains available for the mouse cursor, and crowded views rotate
whole actors fairly when the pool fills. Mode 2's five-sprites-per-scanline
limit still applies. Local solo/co-op keeps the previous ten-zombie cap.
The fixture checks separated-player quotas, full/dead/refilled quotas,
cross-player attacks and shooting, all 16 actors receiving rendering turns,
offscreen culling, local rebasing, and replay determinism. Snapshots are 500
bytes; the wider fixture measures 97 bytes of stack clearance in the emulator,
not a worst-case or physical-hardware guarantee.

Build 7 removes duplicate sprite coordinates from rollback state (527 to 463
bytes), saving 57 bytes of static SRAM after adding a seven-byte HUD cache.
It replaces the collision tile search with range checks, computes player pickup
coordinates once per pass, avoids online camera rebasing, and uses a flash CRC
table. Map strips copy predecoded tiles from flash; stationary views retain the
map, and unchanged online HUD values do not redraw. Rollback loads preserve the
display cache: camera origins and pickup cells are reconciled against the next
presented state, including backward movement and large jumps.

The fixed 256-step, ten-zombie AVR workload preserves build 6's gameplay trace
hash (1444868343). Checksum instruction cycles fall from 4,057,030 to about
2,615,000 (36%), and the collision classifier's own cycles from 850,092 to about
182,500 (79%; excludes coordinate conversion/map lookup). These are scoped
instruction counts, not an FPS claim. The profiler includes hashing overhead
and raster interrupts; its total falls from 220,712,363 to 176,428,449 cycles
(20.1%) for the same workload. This does not measure live netplay frame rate.
The paired endpoint test matches 300 confirmed frames with full four-frame
rollback, dropped-reply recovery, zero UART overruns and 163 bytes of minimum
observed stack clearance. The broader AVR regression fixture measures 138
bytes; neither measurement is a worst-case guarantee.
Build with `make build/PERF.UZE` and run
`python3 tools/profile_avr.py <tag>` using the instrumented emulator.
The AVR fixture additionally checks 24 cache restorations through SPI snapshots,
the CRC against avr-libc, and collision results for 51,200 map cells.

Build 6 gives UzeNet players independent cameras and only their own HUD stats.
Online player coordinates are 16-bit world coordinates; collision, projectiles,
zombie targeting, spawning and pickup validation are independent of the viewing
seat. Each client projects and clips actors into its own view before converting
to Mode 2 byte sprite coordinates. Local shared-screen play retains its camera.
Kill messages occupy columns 3-10, separated from ammo at 11-14 and score at 16-21.
Online shots use a negative inactive sentinel so world coordinate 166 is valid.
Zombies spawn around either living player, and are retired only when distant
from both. The shared cap remains 10 zombies; no extra sprite or rollback slots
are needed just for separate cameras. Snapshots now contain 527 bytes, still
inside the existing eight 1 KiB slots. Build uses 55,668 flash bytes and 3,834
static SRAM bytes. Camera tests cover movement beyond 255, peer exit/re-entry,
stable local scrolling, view-independent state hashes and replay equivalence.

Build 5 removes the startup SD/SPI RAM progress text but retains initialization
and rollback snapshots. Presentation caches the last map origin and ten pickup
positions (20 bytes). Ordinary vertical/horizontal chunk crossings shift cached
VRAM and decode only 4/8 new chunks rather than all 32; diagonal crossings use
two ordered shifts. Pickup removal restores its previous cell. New games,
large camera jumps and rollback loads still invalidate the map cache.
Full redraw marker 127 is excluded from partial-scroll branches, preventing
wrong-position chunks from being drawn and then overwritten during a full redraw.
AVR tests cover all eight scroll directions, large jumps, stationary views and
pickup changes for both player counts (24 cache checks), in addition to the
51,200 map comparisons and 384 replay steps. Build uses 53,364 flash bytes and
3,826 bytes of static SRAM; physical hardware remains untested.

Build 4 renders 200 rather than 208 scanlines. The local Mode 2 overlay uses
`FRAME_LINES` for both raster length and sync accounting; changing only section
heights would not free CPU time. Eight lines free about 0.508 ms of raster time
per field before blanking interrupt overhead (14,560 clocks at 28.63636 MHz).
The co-op HUD is one row: four score digits (display capped at 9999), three life
hats, weapon icon and three ammo digits per player. Scenery and physical sprites
move up eight pixels together, preserving the 192-line co-op playfield and
simulation coordinates; mouse aiming compensates for that display offset.
Solo uses the same 200-line raster with its existing one-row HUD.

Build 3 requires the complete mouse device ID (`raw & 0xf000 == 0x8000`)
on each port before enabling aim or accepting axes/clicks. Invalid IDs, including
`0xffff`, cannot enable mouse aiming. The AVR input fixture checks all 16 IDs,
cursor movement gating and removal of the signature.

Build 2 checks SD/SPI RAM once at boot, before the title menu; local play remains
available when storage is missing. Connection screens reset both video sections,
sprites and VRAM. The PA7 entry pulse spans at least three VSync timer ticks,
avoiding a sub-30 ms pulse caused by timer quantization and blanking-window polling.
Two website emulators passed 603 simulation frames each through uzenet.us on
2026-10-24, including startup storage readiness and cancellation/menu return.
Run `node tools/check_browser_live.js` with Playwright and Edge installed;
evidence is in `build/browser-live/`. This is a connection/gameplay smoke test,
not a comparison of confirmed snapshots or a physical hardware test.

`client-programs/SFA1/` was absent. The available reference was
`C:/uzebox-master/demos/SFA2/fifo_display/network.c` and its UART assembly.
This game uses the shared transport from the custom firmware directly:

- [UART v4 protocol](../../custom-firmware/PROTOCOL_V4.md)
- [Minimal AVR integration](../../custom-firmware/client/MINIMAL.md)
- [Transport API](../../custom-firmware/client/un_minimal.h)
- [98-byte UART adapter](../../custom-firmware/client/un_uart_avr.h)
- [PA7 entry/flow contract](../../custom-firmware/client/un_pa7.h)
