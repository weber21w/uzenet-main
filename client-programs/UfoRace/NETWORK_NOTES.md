# UFO Race Grand Prix, AI and Uzenet

Choose **GRAND PRIX** for local racing against three AI drivers, or
**LINK → UZENET** for one to four online humans. **LINK CABLE** supports two
humans plus two AI drivers. Time Attack and Vs Ghost retain the original course.

## Events and match flow

The event structure follows RCF1's four-driver race series:

1. The first online console starts as host with three CPU seats. The host
   chooses **GP / single race**, **Easy / Normal / Hard AI**, and **1 / 3 / 5
   laps**. A opens the course/cup preview; left/right changes the course and
   A confirms it. Other humans wait for the shared configuration.
2. All humans press A on the race-ready screen. CPUs ready automatically.
   A three-second local countdown follows the shared loading/ready barrier.
3. A player connecting during countdown or racing sees **WAITING NEXT RACE**.
   Their reserved slot stays CPU-controlled for the current race. Pending
   consoles do not supply inputs, slow the race, or alter its human roster.
4. Each current human presses A at results. After all have continued, Room
   opens intermission and admits the waiting consoles. The host starts the next
   setup epoch and sends the event, round and all four cumulative GP scores.
   Newcomers take their CPU slots and inherit those points. Configuration is
   applied completely before showing readiness; every human presses A again.
5. Race three shows final standings. After all current humans continue, the
   host selects a new event. Starting it resets everyone's points normally.
   B leaves the event; START leaves a race. A connection after the setup cutoff
   waits until the following intermission.

| Cup | Race 1 | Race 2 | Race 3 |
| --- | --- | --- | --- |
| Orbit Cup | Orbit Oval | Dust Chicane | Ice Switchback |
| Mirror Cup | Mirrored Dust Chicane | Mirrored Ice Switchback | Mirrored Orbit Oval |
| Nova Cup | Ice Switchback | Mirrored Orbit Oval | Dust Chicane |

The three new circuits have ordered lap checkpoints. Crossing the start area
without completing the circuit cannot count a lap. AI drivers steer and brake
through the same fixed-point physics as humans, with difficulty controlling their
pace. Online, the host alone runs AI in empty seats. Local/cable play retains the
canonical four-car simulation.

Places award **10 / 6 / 4 / 2 points**. Championship ties use player-slot order.
After the first finisher, the remaining drivers have 30 simulation seconds to
finish; otherwise they receive DNF places by checkpoint progress. A race also
has a five-minute simulation limit. Results are awarded once. Round-tagged
commands prevent buffered throttle/ready inputs from confirming a later screen.
Online races exchange owner state rather than a shared input timeline. The
host ranks finishers by their owner-reported simulation ticks, with slot order
breaking ties. The authoritative final record supplies times and places; each
console awards points exactly once. DNFs rank by checkpoint progress then slot.

Admission is capped at four humans. Active disconnects end the match;
reconnection, host migration and RCF1's car-upgrade shop are not implemented.

## Custom Uzenet firmware and profile 8

Use existing **custom UART-v4 firmware**, saved Wi-Fi and authenticated Room
configuration, at **57600 baud, 8N1**. The game sends no AT commands and does not
provision credentials or read device codes from EEPROM. This release uses the
existing profile-8 API, with no firmware extension or admission-gate dependency.

PA7 connects to ESP GPIO0 with the module-side 3.3 V pull-up; PD3 controls reset
and PA6 enable. PA7 is open drain, with the AVR pull-up disabled. Cold connection
holds reset for two video frames, waits about one second, and negotiates entry
with both ACK edges. Clean CANCEL permits warm reuse; failed cancellation or
switching to cable mode forces cold entry.

The ROM identity is **UFORACE2**. START uses one local human, four available
slots, width/options **0x21** (profile 8), zero delay and zero rollback. Racing
never submits EXCHANGE inputs or JOIN/admission-gate commands. RCF1's round flow
is retained: LOBBY action 1 starts setup and a fresh epoch, action 2 confirms
loaded/readied humans, and action 3 opens intermission after every current
human has continued. Pending players do not participate in the current race.

SNAPSHOT sends the firmware's existing **generic 14-byte records**, supported
for arbitrary game IDs. It does not use RCF1's game-specific compact codec or
snapshot push stream. Reliable OOB delivery retains the latest bounded record
per car; the epoch fences old traffic. Its ownership checks authorize humans
only for their car and the host for CPU cars and round configuration.

| Kind | Owner | Contents |
| --- | --- | --- |
| `0x00..03` | Car owner | Pixel X/Y, signed VX/VY, heading, waypoint/lap, finish ticks |
| `0x40` | Host | Immutable event, AI difficulty, laps, round, four inherited GP scores |
| `0x80` | Host/P1 | Committed finish mask, places, all finish ticks and host clock |

Each human integrates their own full fixed-point car state every game update;
only the host integrates CPUs. Remote cars display received pixel snapshots.
UART waits never gate racing physics. Quantized remote states are never fed
back into the owner's physics. Finalized times, places and points must agree;
whole-world byte identity during racing is neither expected nor tested.

Matching builds use a generated 32-bit compatibility fingerprint of code,
physics, series, track assets, transport and kernel settings. Retries preserve
their exact tag and bytes, even as the next local capture changes. RX/TX rings
have 63/15 usable bytes. No extra whole-world handoff buffer or SPI RAM is
needed for networking; ghosts still use SPI RAM.

## Build and deploy

```sh
make -C default -j4
python3 Tools/test_network.py
python3 Tools/check_rom.py default/UfoRace.uze
```

Deploy **only `default/UfoRace.uze`**. Packrom pads the application area to
60 KiB and appends the build/data manifest using `dependency=`. Courses, tiles,
font and AI paths are resident program assets. Generated `romdata.bin`,
`network_compat.h` and `gameinfo.properties` are build intermediates and must not
be copied separately. A cable/local-only build uses `WITH_UZENET=0`; switching
that flag rebuilds the objects without requiring `clean`.

`UfoRaceTracks.inc` is generated by `python3 Tools/gen_series_tracks.py`.
Changes to tracks and rules change the network compatibility identity.

## Verification and limits

Native regressions cover 280,000 UART-v4 generic snapshots across all four
local seats, round gates and epochs, tag/time wrap, corrupt/lost replies,
cancellation and warm rejoin. Game tests run every circuit/mirror/difficulty,
all three cups with three laps and one through four humans, plus independent
owner replicas with delayed snapshots, CPU point inheritance, finish-tick
ranking and idempotent final results. Cable recovery and rendering tests remain.

`Tools/test_round_endpoint.py` tests a real TLS/UDP Room with `UFORACE2`, generic
profile-8 records, pending late joins, all-racer intermission, ready barriers,
new epochs and inherited configuration. It uses this repository's
`custom-firmware`; set `UFO_FIRMWARE_DIR` for another tree. It needs no game registration or gate command.

`Tools/test_public_profile8.js` runs independent browser AVR cartridges on the
public service. It starts solo, connects player two during race one and players
three/four during race two, verifies waiting, then checks inherited GP points,
matching final times/places/points and all four finishers in every race. It also
matches received remote car states to owner snapshots and starts a fresh event
to check score reset. Inputs are ordinary controller events and diagnostics are
read-only. The report records the exact tested ROM hash and lap count.
Physical ESP multiplayer and whole-ROM hardware timing remain unqualified.

Earlier profile-9 gate patches are retained only as historical source material;
UfoRace 1.2 does not use or require them. Existing Room pending-client isolation
and native browser gateway bounded UDP-drain fixes remain deployed. This release
does not replace firmware, Room or gateway binaries.

## Alternating minimap overlay

Version 1.2.1 alternates the `(x+y)&1` checkerboard each completed render, rather
than tying it to VSync parity (which can stick when frames span two VSyncs).
Only the selected half is cleared and drawn; the other half retains the world
rendered that frame. Driver markers remain solid. The overlay keeps its 18x18
bounds, needs one extra SRAM byte and no cached map, and samples 128 rather than
256 tiles per draw. Background clearing uses packed page masks.

An isolated AVR benchmark with video interrupts enabled measured 4,000 minimap
draws: 952 VSync ticks before and 308 after, approximately 3.97 ms versus 1.28 ms
per draw. A 600-frame starting-grid benchmark including WaitVsync, full drawing
and Display measured 724 versus 623 VSync ticks, about 49.7 versus 57.8 frames
per emulated second. These are representative emulator measurements, not a
physical-hardware guarantee or a promise of 60 Hz in every scene. Networking,
physics and camera/track content also consume time. At 60 completed frames per
second, each checkerboard half would be refreshed at 30 Hz.

`Tools/minimap_host_regression.c` verifies complementary halves against a pixel
reference, unchanged world/background pixels, solid markers, borders, world
edges and mirrored courses. `Tools/benchmark_minimap.py` builds isolated timing
cartridges from this source and a supplied pre-change source, using a fresh local
emulator config. Those benchmark cartridges are never distributed as releases.

## Version 1.3.0 renderer and 60 Hz verification

Rectangles now clip once and fill masked vertical-page bytes. The HUD's full
128x8 background is a 128-byte fill instead of 1,024 clipped pixel calls.
The unchanged 5x7 font is transposed in flash; each glyph writes six byte
columns (including its blank spacing column), with two-page masks for unaligned
Y and full clipping. No per-pixel text loop, glyph RAM cache or extra framebuffer
is needed. Driver, tile and font graphics are unchanged; pixel-reference tests
cover all glyphs and clipping offsets, 15,000 rectangles and existing tile blits.

The starting-grid render loop completed 600 frames in 600 VSync ticks. A sweep
of all 16x16 camera alignments, six circuit variants and four local views,
including four-car physics, recorded zero missed scanouts in 6,144 frames.
The public three-race, three-lap GP then measured 32,740 complete client frames
(update, transport, drawing and Display), with zero missed scanout deadlines.
Two initial humans raced two CPUs; both newcomers inherited CPU scores between
races, and every client matched results, points and the fresh-event score reset.

Volatile diagnostic counters occupy five SRAM bytes and reset before each race.
A missed frame uses GetVsyncFlag after Display: WaitVsync consumes this flag at
the end of active video, whereas the kernel increments its VSync counter at a
different blanking point. Crossing that counter alone is normal and is not a
miss. Frame timing is measured in emulated AVR/video time, independently of host
wall-clock slowdown when running four browser emulators. Physical ESP and
whole-ROM hardware timing remain unqualified.
