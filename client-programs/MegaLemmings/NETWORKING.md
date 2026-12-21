# MegaLemmings multiplayer

The UZENET entry uses the current UzeNet UART v4 game endpoint. LINK CABLE
retains the direct UzeLink transport. Both run the same deterministic game.

## How competition works

The bundled two-player arena is Hyperlodge's **Invertislands**: two hatches,
two exits, 30 lemmings per hatch, and a 60-second simulation timer. Each player
has a separate inventory of 99 blockers, builders, and miners.

Both players can assign skills to **any** lemming and alter the shared terrain.
A rescue scores for the **exit owner**, regardless of the lemming's original
hatch. Redirect the other stream toward your exit, help your stream through,
or interfere with the other route. P1 owns exit 1 and the left score counter;
P2 owns exit 2 and the right counter. Most rescues wins; equal scores tie.
The match also ends if all lemmings have been resolved before time runs out.

The camera, cursor, and chosen skill stay local. Left click/A assigns the
current skill, right click/B cycles skills, and L/R changes the shared release
rate. Start requests an agreed quit. Online play has no local pause or 4X mode.
Actions for a shared tick execute P1 first, then P2, then physics.

## Running UzeNet

Both consoles need the same rebuilt ROM, the current custom UzeNet firmware
with UART v4, and its provisioned Room connection. CUzeboxEX needs the matching
ESP endpoint enabled and configured. Stock ESP-AT alone does not implement
this game API. This change does not flash hardware or provision a connection.

Choose UZENET on both title screens. The ESP performs automatic matchmaking,
assigns P1/P2, and waits for both games to finish loading before granting play.
B cancels matchmaking; a connection error remains visible until B or Start
returns to the title. Session cancellation uses the shared client; an ESP reset
is the fallback if cancellation cannot complete.

## Lockstep implementation

Physics runs at 15 Hz. Each EXCHANGE sends one two-byte command and receives
both players' inputs, including the delayed local input. Only a validated RUN
reply permits a simulation tick, and that tick must finish before its next
exchange. Retries retain the same transaction tag and bytes. Neutral delayed
inputs are zero commands. The ESP negotiates up to two ticks of input delay;
the AVR keeps its cursor responsive while waiting for a grant.

UART commands are little-endian values: 0 NONE, 1 QUIT, 2/3 release rate -/+,
and `4 + lemming_index * 14 + skill_index` for assignments. Cable Pair14 framing
is separate; the former speculative Room control-byte stub has been removed.
The UART v4 endpoint handles real Room/direct/relay networking and recovery.
The game uses lockstep without prediction or rollback.

Matchmaking uses game ID `MEGALEM1` and a generated 32-bit compatibility digest
of the game sources and dependency pack. The ROM does not currently submit
periodic state checksums; the two-instance regression compares canonical state,
lemming records, terrain and world pixels externally.

## Bounded visual prediction

Connected play previews ordinary walkers by one pixel on flat, clear terrain.
Both streams contain shared actors, so either stream can be previewed. Every
draw starts from the confirmed render record and modifies only its temporary
draw copy. Preview is limited to ages 2..7 VSYNC fields after the last confirmed
tick and expires at eight fields, including skipped fields. It never accumulates
movement across draws. Short one-pixel corrections or actor overlap can occur.

Falls, work actions, runners, bombers, held walkers, terrain edges/seams, pause,
disconnection and long waits use confirmed positions. Commands, terrain edits,
scores, deaths, exits, cooldowns, timers and sounds stay confirmed-only. This
does not predict skill success or perform rollback. Cursor/camera and skill
selection retain their existing immediate local response; hit testing uses
confirmed positions. No additional SPI RAM is reserved; one byte of static
SRAM tracks the bounded display age.

The final Pass 101 checkpoint exercises previews on both actual AVR consoles
and compares 347 confirmed ticks through natural results and session closure.
See [PASS101_VALIDATION.txt](PASS101_VALIDATION.txt) for memory and test scope.

## UART, memory and validation

UART RX is serviced every active scanline in a fixed 91-clock slot, replacing
the same number of idle clocks. Blanking interrupts also service RX/TX. The
32-byte receive ring reserves the negotiated 13-byte trailing burst and two
hardware bytes; it remains active while the ESP is paused.

The shared minimal client comes from `C:/uzenet-master/custom-firmware/client`
and `include/un_wire.h`; cancellation and constant-time UART pieces follow
MegaBomber and SFA2. Its GPL license is retained in `network/v4/LICENSE`.
Local adaptations make TX/request capacities configurable and put the UART
object after ordinary BSS. The two-byte TX ring is sufficient for these small
requests. Ordinary requests borrow six unused cable-state bytes; START borrows
the inactive render workspace until reply and serialization both finish.
An explicit enable flag keeps the UART object inactive and available to the
offline stack outside network sessions.

Loading reuses that render workspace for header/decompressor temporaries.
SD/audio transfers borrow the unscanned HUD page before physics begins; public
SD operations invalidate the transient FAT cache before reusing that space.
Terrain edits reuse the collision-cache portion of the same page, followed by
cache invalidation. Trigger pixels are preserved with batched row reads.
On AVR, `world_critical.s` implements the terrain painter and collision cache;
cache hits need no saved registers, while the painter saves twelve bytes and
allocates no local stack array. The host C paths remain available for regression.
The shared mask worker also runs in assembly without using the stack; C retains
tile batching and wrap handling. It clips partial edge tiles and reports steel
hits separately from the changed-pixel count.
Circular explosion masks also use a stack-free assembly worker. C retains
radius clamping, tile batching, wrap handling and saturated return counts.
Trigger lookup and wrapped collision entry points also use assembly. They
preserve the shared occupancy/exact cache fields, normalize loaded-level wrap
coordinates, and tail-jump into the common one/four-entry solid-cache core.
EEPROM blocks and gadget buffers are kept out of unrelated callers' permanent
stack frames. Constant lookup tables remain in flash. No gameplay rules or
level assets were removed to fit networking.

Build with AVR GCC 7.3.0 on PATH: `make -C default`. Use a clean rebuild after
changing compiler options. The linker enforces the 60 KiB application limit.

Regression tools:

- `sh host/run_tests.sh`: gameplay, cable scheduling, level pack and SPI ownership.
- `python3 tools/verify_network_scanout.py`: 25,600 linked UART timing/buffer cases.
- `python3 tools/verify_world_assembly.py`: linked AVR terrain/cache semantics
  and ABI preservation, with deliberately clobbering SPI-call test doubles.
- `python3 tools/verify_network_game.py`: two actual AVR games against the real
  ESP endpoint and a timed UART/PA7 fixture, including a lost reply, escaped
  burst, slower loader, state comparison and measured stack margin.

The native integration test requires SFA2's private NET_PROBE/STACK_PROBE
emulator and the local shared firmware tree; its paths can be overridden.
It uses an in-process peer link. It does not establish physical Wi-Fi, public
Room connectivity, or an all-path hardware stack bound.
See [PASS108_VALIDATION.txt](PASS108_VALIDATION.txt) for the current ROM and
paired-network/disconnect checks: 347 matched ticks, 45/47 observed gameplay
stack margins and 29-byte startup/loading minimum. Skill descriptions are local
display feedback and never enter the lockstep command stream.
Pass 108 is published as development build 2:
[download MEGALEMM.UZE](https://uzenet.us/api/roms/30/download).
The downloaded bytes/hash match the tested ROM. Both consoles should update;
the earlier build 1 / Pass 90 remains in retained release history.
