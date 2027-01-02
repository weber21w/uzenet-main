# Megatris Uzenet

Copied from `C:/uzebox-master/demos/Megatris` on October 22, 2026. All 99
original files were verified byte-for-byte before editing. The original game,
ColumnsUzenet, BlockAttack and shared Uzebox kernel are unchanged. The import
hashes are recorded in `default/import-manifest.json`.

## Play

Use **`default/MEGATRIS.UZE`** on both consoles. `default/MegatrisNet.uze` is
an identical alias. This ROM offers 1 PLAYER, local 2 PLAYER, UZENET, OPTIONS
and VS CPU. Select VS CPU and use LEFT/RIGHT to choose skill 1–9. The CPU
opponent retains the offline build's full search and evaluation. The attract
demo remains offline-only. Graphics,
flash-streamed music, sound effects, hold, three previews, garbage cancellation,
and local pause remain available. SPI RAM is not required.

Hardware setup matches ColumnsUzenet: custom UART-v4 firmware, provisioned Wi-Fi,
a saved Room connection, and an ESP already configured for **115200 baud, 8N1**.
PA7 connects to ESP GPIO0; PD3 connects to ESP reset. Select UZENET on both
consoles. Startup requests binary entry directly with PA7. It does not send AT
commands, change saved settings or provision/flash the module.

Each console uses controller 1. Matchmaking assigns P1 (left) or P2 (right),
shown above the wells. Both screens keep the same board order. Account names
appear beneath the wells (up to 12 characters, uppercase using the existing
font). Names are drawn directly from the UART reply into row 27 after the
playfield loads; no name buffer or additional static SRAM is allocated. The
matchmaking-ready byte is reused as the name lookup seat. The two optional
lookups share one second, so unavailable names do not block a match. CONTINUE
loads and fetches names again for the next opponent. Online rounds
start at level 20, with ghost enabled, DAS 8 and APR 4 for both players. These
rules are fixed so local options cannot create different simulations; local
preferences are restored afterward. Each console may select its own music.

- SELECT cancels connection or matchmaking.
- A/B rotate, UP hard drops, DOWN soft drops, and SELECT/R holds.
- START is ignored during online play; START+SELECT disconnects.
- After both consoles verify the result, choose CONTINUE or QUIT with Up/Down
  and confirm with A/START after releasing the gameplay controls.
- Connection errors offer START, A or SELECT to return to the menu.

Disconnect releases PA7 and pulses the ESP reset line, as Columns does.

## Networking

`mt_network.c` adapts the Columns UART-v4 connection and independent input stream
through the later BlockAttack adapter. The private mixer comes directly from
ColumnsUzenet and includes its UART=2 transmit-pointer fix. The client uses
`custom-firmware/client/un_minimal_avr.S`, game ID **MEGATR01**,
two seats, a shared Room seed and a load barrier. A fingerprint of game code,
assets and build rules separates incompatible builds.

The current development build advances each player's own well immediately.
The remote well replays recorded inputs behind its owner. Every recorded tick
also contains any newly accepted incoming garbage, so both copies apply it at
the same point in that well's timeline. Independent per-well garbage RNG state
prevents different execution order from changing holes.

Each four-byte record carries input, accepted garbage, final status and half
of the existing 16-bit well hash. The even tick carries its low byte; the next
tick carries its high byte. Neither input waits for the other. Generated attacks
become available after the complete hash verifies. The authenticated ordered
stream delivers each record once, preventing duplicate garbage credit. Cancellation uses
only garbage already accepted by that well; it does not predict future attacks.
Final records stop both owners and must
verify before results are shown. An owner more than 12 ticks ahead of the other
player skips one frame in eight until the lead shrinks, so delay or a paused
peer never stops play outright. A full retained-input buffer applies bounded
backpressure; a long outage can still pause play and eventually disconnect.
This is independent simulation with delayed opponent replay, not rollback.
A round is bounded to 65,535 owner ticks (about 18 minutes at 60 Hz); exhausting
that counter ends the connection rather than silently wrapping packet identity.

After a verified round, release the controls and choose CONTINUE or QUIT with
Up/Down, then A or Start. Navigation plus confirmation on the same frame only
moves the selection. CONTINUE searches for a new online match, as Amoebax does;
it does not reserve the previous opponent. QUIT returns to the main menu. The
result menu remains usable after the other player disconnects.

The new protocol is incompatible with published build 1. Both consoles must
use the same new build. The compatibility fingerprint isolates old clients.
The published build-1 live test below is historical evidence, not validation
of this new protocol. Current test logs use the `default/owner-*` prefix.

## Build and verify (Ubuntu WSL)

```sh
cd /mnt/c/uzenet-master/client-programs/Megatris
make -j4
make test
python3 tools/check_network_avr.py
python3 tools/check_visual.py
```

Requires AVR GCC/binutils, make, Python 3 and the adjacent Uzebox checkout.
The makefile accepts `UZEBOX_ROOT`, `KERNEL_DIR`, `UZEBIN_DIR` and
`UZENET_FIRMWARE` overrides. Missing music assets are regenerated from the
copied MIDI sources. Network objects use `default/net`, avoiding imported
trainer objects/dependencies. `default/legacy.mk` preserves the original asset
and trainer recipes with paths adjusted for this checkout.

Host endpoint tests require a C compiler and OpenSSL development headers.
The paired AVR test reuses SFA2's private timed-UART emulator and debug helper
under `C:/uzebox-master/demos/SFA2/build/network-stack`; build its
`tools/check_network_stack.py` fixture if absent. A local `default/probe-emulator`
is preferred when present; `UZEBOX_NETWORK_EMULATOR` overrides either path.
Visual tests use the current
adjacent CUzeboxEX binary; override `UZEBOX_EMULATOR` to choose another.

## Memory and CPU build

The combined Uzenet/CPU ROM uses **61,332 flash bytes and 3,693 static SRAM
bytes**, leaving 108 bytes below the bootloader boundary and 403 bytes for the
stack. The build reserves at least 384 bytes for the stack and must fit below
the **61,440-byte bootloader boundary**. Builds check these limits before
packaging. Current build and test evidence uses the `default/owner-*` prefix.
Earlier stack measurements in `default/combined-cpu-stack.json` and
`default/network-test/results.json` belong to published build 1.

The typed union in `mt_storage.h` shares the 320-byte AI beam with the smaller
online session. CPU search and network transport never use it concurrently.
Network entry initializes transport state; local game startup resets both
planners and releases beam ownership before searching. No beam entries, search
plies, HOLD choices, evaluation weights, or skill levels were removed.
Build the offline CPU ROM with:

```sh
make offline -j4
python3 tools/check_visual.py MegatrisOffline
python3 tools/compact_audio.py --kernel /mnt/c/uzebox-master/kernel --check
```

`default/MegatrisOffline.uze` uses **61,050 flash bytes**, leaving **390 bytes**
below the bootloader boundary, and **3,601 static SRAM bytes** (495 bytes left
for the stack). The offline audio bank removes four unused 256-byte waveforms,
saving 1,024 flash bytes from the former 62,074-byte build. Used waveforms are
byte-for-byte identical; patch IDs, commands and timing are preserved, with
wave indices adjusted at build time. There is no runtime decompression cost.
The AI search, eight-wide beam, evaluation, skill levels and attract mode are
unchanged. See `data/offline-audio.json` for the retained assets.

The separate `MegatrisOffline` name avoids overwriting `MEGATRIS.UZE` on
Windows, where filenames are case-insensitive. Imported trainer outputs are
historical files, not results of this port's verification.

## Validation and limits

Current independent-owner host and UART endpoint checks pass; see
`default/immediate-queue-tests.log`. The combined build uses 61,110 flash bytes and
3,693 static SRAM bytes. The offline CPU build remains 61,050 flash bytes and
3,601 static SRAM bytes. AI equivalence is recorded with a nonempty source
range in `default/owner-ai-equivalence.json`. Two actual-ROM rounds passed with owner tick totals 234/248 and 242/247,
verified garbage, matching final boards, CONTINUE, QUIT after waiting through
the peer-timeout interval, and CPU/online/CPU transitions. A lost reply was
recovered with zero UART overruns; network stack clearances were 214 and 225
bytes. See `default/owner-network-test/results.json` for the current results.
The server-root `tools/check_puzzle_input_stream_local.py` exercises the real
Room TLS/UDP path using isolated temporary identities. Both clients advance
120 updates in 120 video fields and continue locally while the peer is paused.
The CRC16 uses a byte update equivalent to the original bitwise calculation;
`tools/verify_network_hash.py` checks all 16,777,216 seed/byte combinations.
Two received records can wait for replay without blocking the next local send;
the existing CPU/online storage union accommodates this without added static SRAM.
Endpoint tests also advance the clock during reply reception; timeout comparisons
refresh their timestamp after processing incoming data.
No physical hardware or
Internet latency result is implied. The following lockstep results describe
the previously published build 1.


The existing AI, collision, gameplay-rule and music-timing checks pass. The new
host lockstep test covers over 410,000 combined ticks, including counter wrap,
asymmetric delivery, duplicate inputs/checkpoints, desyncs and stalled peers.
The actual firmware endpoint test verifies over 3,200 input pairs, immediate delivery,
lost UART reply recovery, malformed packets, and entry/barrier/peer timeouts.

The paired AVR test compares both complete fields at matching simulation ticks,
injects an authored four-line clear through the real scoring/garbage code,
forces a real spawn-collision loss, and verifies the final hash handshake. It
also checks UART overruns and stack clearance under asymmetric transport stalls.
Both consoles play a CPU round before entering the online match and return to
CPU afterward without rebooting. The visual test exercises skill 9 and repeated
connection-error returns; it measures stack clearance when the selected emulator
supports STACK_PROBE. For the headless SFA2 probe fixture (which does not render),
run this separate stack check:

```sh
UZEBOX_EMULATOR=/mnt/c/uzebox-master/demos/SFA2/build/network-stack/emulator/cuzebox \
  python3 tools/check_visual.py MegatrisNet --stack-only
```

Its reports are saved separately under `default/visual-test/MegatrisNet-stack/`.
The historical lockstep reports live in `default/network-test/`. Current owner-timeline AVR evidence is in `default/owner-network-test/`.

Physical consoles and real Wi-Fi remain untested. Public uzenet.us matchmaking
and a complete live emulator match passed; see the live-test evidence below. The timed-UART fixture services radio at display-frame
intervals and measures correctness under congestion, not real-time performance.
Original copyright and license notices are retained.

## Combined build savings

The earlier CPU + network experiment needed 65,428 flash bytes and 3,915 SRAM
bytes. Shared storage saves 224 SRAM bytes. In addition to the shared audio
bank, the network build now packs tile/font pixels into overlapping contiguous
sequences and shares compact map rows. Encoded map rows also overlap byte
substrings, with every original row checked against its packed slice. Keeping
the owner/replay board-step adapter out of line avoids duplicated AVR code and
makes room for name lookup without changing the AI. Unused punctuation glyphs point to the
blank glyph; all letters, digits, literal UI characters and the copyright glyph
remain. Used pixels and decoded map tile IDs are checked against the originals.
The scanline rasterizer is unchanged; pointer lookup occurs when setting a tile.

`tools/compact_graphics.py --check` verifies generated graphics. The AI search
and evaluation source is identical to the pre-change version, recorded in
`default/owner-ai-equivalence.json`. Build size, regression and runtime logs
are under `default/combined-*`; the older `cpu-network-fit` directory is retained
only as the historical over-limit experiment.


## Live uzenet.us test

`tools/check_live_uzenet.py` launches two TLS-enabled emulator instances using
separate, already-provisioned player configurations. Use distinct unused
emulator certificate slots; do not share slots with another running test.
The script requires server verification plus client authentication, reads only
credential paths from the configs, and creates isolated local settings with
UART at 115200 baud. Private keys are never embedded in test reports.

```sh
python3 tools/check_live_uzenet.py --config /absolute/player3.cfg /absolute/player4.cfg
```

The harness uses normal controller inputs, compares complete fields at matching
simulation ticks, and requires a natural game-over, matching final result and
menu return. Evidence is written to `default/live-test/<timestamp>/`. It needs
a TLS-enabled current CUzeboxEX binary (`--emulator` overrides the default).
Live validation passed on October 23, 2026 using emulator certificate slots
3 and 4: 475 matching simulation ticks, distinct P1/P2 roles, a natural game-over,
matching final-result handshake, and return to the menu on both clients. TLS
server verification remained enabled. Evidence, screenshots and ROM/emulator
SHA-256 hashes are in `default/live-test/20261023-130738/results.json`.
This debugger-stepped test validates correctness over the real service; it is
not a latency, frame-rate or physical-hardware benchmark.

## Published release

Build 1 was published to the uzenet.us official ROM catalog on October 24,
2026. The downloaded MEGATRIS.UZE was verified byte-for-byte by SHA-256 against
 the live-tested combined CPU/network build. Release metadata and publishing
script are retained in `default/release-build1/`. No server service restart
was required.

## Player-name validation

`default/names-build.log` and `default/names-tests.log` record the name-enabled
build and regression checks. Endpoint tests cover truncation, case conversion,
empty names, invalid font bytes, malformed replies and missing-name timeouts.
`tools/check_owner_avr.py` checks both names against their actual font pointers
in the AVR tilemap throughout both rounds, including after CONTINUE. This local
build has not replaced the published build 1 or been retested on uzenet.us.

Inputs use `INPUT_SEND`/`INPUT_READ` (UART operations 32/33), with no
application batch or stop-and-wait CHAT exchange. UART send completion confirms
firmware storage; relay acknowledgment and retransmission happen asynchronously.
Use current firmware/emulator support for SERVICE_INFO version 4 capability bit 7.
