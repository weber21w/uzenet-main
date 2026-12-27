# KittyBros multiplayer

The title offers **1 PLAYER**, **2 PLAYERS**, **UZELINK**, and **UZENET**.
All modes use the same deterministic four-cat simulation. Tabby, cream, gray
and dusk correspond to P1 through P4. Unclaimed cats are teammate bots. Four-cat
play uses 60 Hz simulation/video and alternating sprite visibility.

## Uzenet: start now, join later

Load the same new ROM everywhere. Select UZENET, select **1 PLAYER** or
**2 PLAYERS** on LOCAL PLAYERS, then select a room type:

| Room type | Start behavior | More machines |
| --- | --- | --- |
| **BOTS + JOIN** | Opens the player roster with your local humans and bots | May join before or during play |
| **4 PLAYERS** | Waits for four declared human seats, then opens the roster | All join before play starts |

Before play, **UZENET PLAYERS** shows P1–P4, saved Uzenet names, local paw marks,
and **CPU / BOT** for unclaimed cats. Names use up to ten uppercase characters;
unsupported font characters appear as dashes. A missing name displays PLAYER N.
Each connected machine must release Start, then press Start to mark itself READY.
Gameplay waits until all machines are ready; there is no player-readiness deadline.
Two local humans share their machine's readiness. B leaves the roster.

For BOTS + JOIN, launch the same option on another machine whenever you want to
join. Matchmaking automatically finds a compatible running room. Play briefly
freezes with **SYNCING PLAYERS...**, the new machine receives the current world,
then everyone reviews the updated roster and presses Start to resume.
Scores, lives, enemies, positions, velocities, wave state,
pause state and bot behavior carry over. Joining never starts a replacement game.

Each machine may provide one or two local controllers. Controller 1 owns that
machine's primary cat; controller 2 owns its secondary cat if one is available.
A new primary claims an available bot before a secondary request is processed.
Existing humans keep their cats. Living bots are preferred; claiming a dead bot
does not revive it. With one local human, controller 2 Start can claim another
available bot. Both Start buttons then share pause. Release Start before pressing
it again after menus or synchronization.

There are at most four machines and four human cats. If all cats are already
human-controlled, another admitted machine watches with **ROOM FULL** on its HUD;
it cannot displace an existing human. Paw marks identify local humans, and
**C** identifies a computer-controlled cat. Assignments depend on arrival and
available cats, so use the paw marks rather than assuming a fixed cat number.

The 4 PLAYERS room supports two machines with two humans each, four machines
with one each, or mixed 1+2+1 groups. Every machine selects that room type and its
own local count. Its initial player wait has no game-imposed deadline: B cancels.
An expired backend while matching is retried. B goes back in menus; Start+Select
exits a connected session. A lost established peer still ends/stalls the session;
bots do not silently replace disconnected network peers or migrate the host.

## Module and protocol requirements

The ESP needs custom UART v4 firmware and saved Wi-Fi/Room provisioning.
KittyBros enters PA7 binary mode at 9600 baud, requests the saved link while
switching to exact 149148 baud with a twelve-byte burst cap, and falls back to
the five-byte 115200-baud request when the newer command is rejected. It uses
no AT or transparent-mode escape bootstrap. An entry pulse that receives no
ACK is retried up to five times. Initial player matching has no game deadline.

A completed binary CANCEL keeps the entered UART link and baud for a warm
rejoin, preserving the Wi-Fi connection. Failed cancellation releases PA7,
resets the module and restores the cold 9600-baud entry path. Saved provisioning
is unchanged. The pinned AVR client comes from
`weber21w/uzenet-main@68aac37a20727ca1359b12779c7e404caea49979` and is included
under `vendor/uzenet`, with exact file hashes in `SOURCE.json`.
The compatibility fingerprint normalizes source line endings so equivalent
Windows and Linux checkouts identify the same rules and assets.

BOTS + JOIN checks JOIN v2 support before START, then uses the existing four-seat
Room drop-in profile. Each machine reserves one transport seat, with primary
left/right/jump/pause, secondary left/right/jump and secondary-ownership request
packed into one byte. The four transport records are mapped to human cat owners;
unused cats run deterministic AI. No KittyBros-specific server profile or live
service deployment is required. Unsupported firmware fails the capability check.

The roster reads the module's saved player profiles. In BOTS + JOIN it exchanges
both local display names through confirmed transport grants while the world is
frozen. Saved names and provisioning are unchanged.
The roster uses the last two hidden VRAM rows as temporary workspace, with a
192-line display while it is open, and restores the normal 208-line game view.

This mode uses a fixed **two-frame input delay (about 33 ms)**. That avoids
waiting for automatic-delay measurement while a new peer is frozen for admission.
Internet jitter can still stall play. The fixed 4 PLAYERS room retains the
existing automatic delay policy, capped at four frames.

Every RUN executes exactly one confirmed simulation step, including returned
local input. CHECK every 64 grants compares the game state, previous input,
bot cache and human/console ownership. The two order-sensitive 16-bit sums are
packed into 32 bits. They detect disagreement and do not repair it. No speculative
remote controls, rollback or invented human input are used.

## Frozen admission and memory

The first console remains the authoritative snapshot sender. Room freezes an
admission epoch and supplies the agreed active mask. The host assigns newly
arrived primary humans, then streams its frozen state to every other console,
including previously connected consoles. This rebases everyone to the same host
state even if their video/transport clocks reached the freeze at different times.

Snapshots carry a magic/schema marker, exact source/assets compatibility
fingerprint, size and a final checksum. The AVR image is **320 bytes**, transferred
in 16-byte JOIN chunks. The native test image is 352 bytes because host C structs
have different padding; size checks prevent mixing ABIs. Snapshots include
simulation globals, cat/enemy state, previous controls, AI cache and ownership.
Transient audio and display caches are excluded.

Receivers apply bytes only while frozen. Incomplete or corrupt images cannot
commit or render as gameplay. Every module must finish the joint commit before
play resumes with a fresh neutral prefix. Display prediction and smoothing are
cleared; held Start is suppressed until release. Retried requests keep the same
tag and bytes until both reply and retained serialization complete. A handoff
with no progress times out after 30 seconds rather than resuming partial state.

There is no second AVR world image, heap allocation or SPI RAM requirement.
The snapshot workspace reuses preview/TX storage in the existing 72-byte
transport union. Kernel UART rings remain 32 bytes RX and eight bytes TX. A short
status raster lets foreground drain snapshot/metadata replies safely. START
borrows 25 bytes from inactive enemy storage until its reply and TX complete.

The build uses **3580 static SRAM bytes**, leaving **516 bytes** for stack/runtime,
and retains 56 packed RAM tiles. Compiler stack reports are not a physical stack
high-water measurement. Make and PowerShell build the same ROM using the pinned
`vendor/uzenet` client.

## UzeLink: two consoles, four controllers

Use the same ROM on both consoles. Connect crossed UART TX/RX and common ground,
with board-appropriate voltage/interface wiring. Choose UZELINK, then HOST on one
console and JOIN on the other. Host owns P1/P2; join owns P3/P4. Each console uses
its two normal controller ports. Paw marks identify its local cats.

The cable uses 9600 baud, 8N1, kernel UART rings and a fixed two-simulation-frame
pipeline. An installed ESP is held in reset while the cable owns the bus. The
protocol validates compatibility and CRC, retains numbered input history, retries
missing/corrupt packets and handles 16-bit counter rollover. B cancels while
connecting. Start+Select exits. A disconnected cable times out; B returns from
the error screen. A running peer can wait until timeout if the other exits.

Exit releases ESP reset and restores 9600 baud. Disconnect the cable before
using Uzenet so the other console does not drive the ESP UART. Saved credentials
are unchanged. CUzeBox supports explicit TCP serial endpoints or LOCAL AUTO;
the ROM emits the corresponding UzeLink/ESP hints when changing transport.

## Teammate bots and local takeover

Local 1 PLAYER starts four cats with three bots; 2 PLAYERS starts four cats with
two bots. In local one-player play, controller 2 Start takes over P2. Lives,
score, position, death and respawn state are preserved. There is no automatic
switch back to AI when a human stops moving.

Bots pursue flipped enemies and tokens, bump active enemies from below, climb
beside ledges, descend by walking off edges, collect bonus coins and react to
nearby hazards. They obey ordinary physics and can make mistakes or lose lives.
Only agreed simulation state and integer calculations drive AI. At most one cat
thinks per simulation tick; video prediction never runs AI. The three movement
bits per cat fit in two bytes; unused upper bits identify secondary ownership.
Human masks and console ownership add two bytes and participate in checksums.

## Responsive local display

Connected play previews only the console's owned cats, on disposable copies.
Each drawing pass rebases on confirmed state, replays up to two queued local
samples and previews one unsent sample. The display replay is bounded to three
movement steps. Remote cats remain on the confirmed timeline.

After eight fields without a confirmed step, drawing falls back to confirmed
positions. Pause, phase clearing, death, respawn and a pending pause input also
suppress preview. Prediction cannot bump platforms, kick enemies, collect coins,
change lives/scores/timers or play sounds. It never enters game state or checksums.

Small horizontal grounded corrections decay across three appearances. Vertical
changes, large errors, arena seams, unsupported ledges and long stalls clear
smoothing. Local walking animation can use the video clock; confirmed remote
animation uses the simulation clock. This hides some local delay, not network
latency. A five-byte queue retains exact submitted samples; retry and CHECK
transactions never add samples. The queue is reset at each frozen admission.

## Validation

Run `test.ps1` for gameplay/reference checks, renderer/blitter/sprite allocation,
legacy network bootstrap/retry/failure cases, snapshot format/CRC/ownership,
state-preserving takeover, bot behavior and deterministic timer wrap. Bot soak
checks 5000 identical frames despite extra render calls and verifies that bots
clear the first wave. ASan/UBSan cover the host frontend. The cable codec test
runs 66000 matching frames and another 1200 with loss/corruption/retries.

For the complete drop-in path on Linux/WSL:

```
python3 tools/dropin_integration_test.py --drop-every 97
python3 tools/dropin_integration_test.py --locals 2,2,1,1 --join-paused
python3 tools/dropin_integration_test.py --corrupt-snapshot
python3 tools/dropin_integration_test.py --overlap --drop-every 97
```

These use the production frontend, actual portable UART adapter/codec and ESP
endpoint through a temporary TLS/UDP Room server. UART rings, video service gaps
and PA7 backpressure are modeled. Tests start solo, admit three more machines,
compare resumed hashes, exercise checksum rounds, lose a UART write acknowledgement,
and cover packet loss, paused state, secondary humans, spectators, overlapping
arrivals and deliberately corrupted state. Temporary certificates and isolated
sockets are used; live services and saved credentials are untouched. Reports are
in `build/room-integration/dropin-*-results.json`.

`tools/room_integration_test.py` retains fixed-room frontend/ESP/Room tests. Add
`--locals 1,2,1` for a mixed four-human group. Cable AVR pairs can be tested with
`tools/cable_emulator_test.py`.

AVR frame-budget measurement uses `tools/frame_timing_test.py` with the CUzeBox
executable, `--players 4 --humans 1 --dropin-check --prediction --both-parities
--pcm-events`. The drop-in fixture combines three bots, a due checksum, maximum
local replay and busy rendering. Results are in `build/frame-timing/dropin`.
These native/socket/emulator checks do not validate physical ESP/Internet timing.

## Single-file deployment

Copy only `default/KittyBros.uze` to each console's SD card. Both Make and
PowerShell use packrom's `dependency=` support to pad the program area to 60 KiB
and append the concatenated graphics/audio asset payload. The build checks the
program CRC, padding, dependency length and exact appended bytes. Assets also
remain in flash for gameplay. `.assets.bin` and `.properties` are intermediates;
no separate runtime data file is required. All consoles must use this same ROM.
