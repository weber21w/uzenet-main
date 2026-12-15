# Jump'n Bump development handoff

Deployment update (2026-12-15 UTC): **build 76 is live on uzenet.us**.
Server/native arena, browser gateways and rebuilt WASM are deployed. Public
ROM/runtime/source hashes verified; two guest browser players joined the same
arena and the second continued after the first left. Build 62 is retained.
Full-AT ESP application rebuilt and published separately for manual upgrade;
no device flashed, no automatic channel changed, hardware validation pending.
See `../../uzenet-jnb-arena/deployed-build76.json` and that directory's README.
The production merge retains the live Room main and its bot/tunnel/close fixes;
authoritative merged source and rollback state stay server-side under
`/home/ubuntu/releases/jumpnbump-build76-20261215`. Later updates must preserve
this baseline rather than copy local whole shared files. The records below
are historical checkpoints from before publication.

Current local update (2026-12-14): **build 76**, fresh occupant score and KPH.
Native engine ABI 2 resets score/time on ownership transitions while preserving
rabbit motion. Online HUD displays both; local bots/HUD are retained. See the
build-76 README section and `../../uzenet-jnb-arena/README.md` for coordinated
builds, protocol, rate/display bounds and checks. ROM SHA256:
`262fb65a5f6004eb0121cf6a2672a5be70515243f5b8b11c0db1a9b32e08fed0`.
No public deployment or browser/ESP binary rebuild. Deploy only the bundled
`default/JUMPNBMP.UZE`, with packrom `dependency=` appended payload. Current
source is this uzenet-master game; prior sections below are historical.

Previous local update (2026-12-14): **build 75**, native server arenas. All four
online humans are equal input/display clients; Room's native engine owns bots
and physics. Local AVR bots are retained. See the build-75 README section and
`../../uzenet-jnb-arena/README.md` for coordinated deployment and tests.
ROM SHA256: `2600ea3989f36373c59834d4bee20bd673cdad816b08b614ec66e73375d2f72a`.
No public deployment or browser/ESP binary rebuild has been made. The active
source remains this uzenet-master game, not uzebox-master/demos/JumpnBump.
Earlier build-74 and build-73 checkpoints below are historical.

Current local update (2026-12-14): **build 74** starts online play automatically
with four bot-filled rabbit seats; late humans inherit bots through the existing
admission barrier. See the build-74 README section and `tests/build/autostart74-*`.
Aliases: default/JUMPNBMP.UZE, JumpnBump.uze and JumpnBump-uzenet.uze.
SHA256: `234dc57d9a8dd5b8e70b0ba10f83b757d31da5da34a21c0dbd31de1028837bc6`.
Public catalog was checked and still serves build 62. No live deployment made.
The build-73 checkpoint below remains historical evidence.

Prepared 2026-11-01 for moving development from Windows/WSL to Linux.
This is a checkpoint, not a claim that the remaining items have been fixed.

## Start here

- **Working game:** `C:/uzenet-master/client-programs/JumpnBump/`.
  The original `C:/uzebox-master/demos/JumpnBump/` is a reference, not the
  current development copy. Do not resume in that original directory.
- **Copy the actual filesystem.** At handoff, `git status` in
  `C:/uzenet-master` reports `?? client-programs/JumpnBump/`; Git tracks no
  files in this game directory. A clone/pull alone will lose this work.
- Current production is **build 73**, local, with matching ROM aliases:
  `default/JUMPNBMP.UZE`, `default/JumpnBump.uze`,
  `default/JumpnBump-uzenet.uze`.
- SHA256 of all three (rechecked during handoff):
  `d091465a65eba6b974e9ca81a8337ea5db075011d6d5cba955f6161d9552e961`.
  ROM size is **1,127,424 bytes**, including appended SD/audio data.
- Last recorded public release is **62**. Build 73 is marked unpublished.
  Public status was not queried during handoff; verify before publishing.
- Flash **61,428 / 61,440 bytes: only 12 free**. Static SRAM **3,876 bytes**,
  leaving 220 bytes for stack. Measured whole-game stack peaks: host/local
  160, client 170 bytes; measured client headroom is 49 bytes.
- Latest evidence: `tests/butterfly_motion_measurement.json` and the build-73
  section at the top of `README.md`. Older README sections are history, not
  current status.
- Latest user request is only to leave migration notes. No new gameplay,
  deployment, or emulator change was made during this handoff.

## User intent and constraints

The goal is original Jump'n Bump graphical variety on Uzebox, Uzenet waiting
area with START to play with bots, and late humans replacing bots. User wants
60 Hz updates and continued assembly optimization, with measurements focused
on the worst rendering load and whether preparation met its deadline.

- Preserve original background/foreground art after RGB332 conversion. Do not
  simplify scenery to a tiny reusable tile set just to reduce resource use.
- Preserve foreground occlusion, springs, BTN_B as jump, and rapid blinking
  respawn invincibility. These are implemented.
- User explicitly requested only the original full-size title lettering,
  omitting the forest under it, with LOCAL / UZENET on separate spaced lines
  and a walking rabbit cursor. Failed online entry must allow returning local.
- Initial loading uses a one-line display with white/red progress and emulator
  speed hints. Keep that approach.
- **Hardware-safe SPI spacing is 17 CPU cycles.** User explicitly rejected
  16-cycle transfers. Emulation passing does not make an early IN safe.
  Earlier interrupt-sensitive read-ahead was discarded too.
- Do not reduce music to 5 kHz. Current audio is **15,180 Hz**. SPI RAM is probed
  at boot: minimum 128 KiB gives SFX; music requires 32 x 64 KiB banks (2 MiB).
  ADPCM assets are loaded/expanded into SPI RAM; keep the current audio quality.
- The butterfly is optional and last to draw, skipped whole when rabbits need
  the tiles/time. One butterfly is implemented; two were discussed, not promised.
- Chat follows Joust's incoming-message interface. There is no controller text
  entry/send UI. Do not describe incoming chat as a full chat composer.
- No further subagent/delegation request is active.

## Linux migration and first build

Preserve the game directory, including `data/`, `assembly/`, private `kernel/`,
`kernel-reference/`, `legacy/`, `tests/build/`, and all reference snapshots.
The old test records, ELF files and baseline sources are used by audit tools;
they are not all disposable build trash.

Also transfer the corresponding external trees, including local changes:

- `C:/uzenet-master/custom-firmware/` (client headers, endpoint/relay code).
- `C:/uzenet-master/uzenet-uzebox-client/` (ROM metadata tooling).
- `C:/uzebox-master/` (notably Linux `bin/packrom`; kernel remains private).
- **Current CUEX:** `C:/cuzebox-dev-green-led/cuzebox-ex-main/`.
  Do not substitute an old copied emulator. Test reports record source hashes.
- Any Uzenet browser/Room sources needed for live integration; matching
  cartridge and endpoint protocol implementations are required.

The expected relative layout is:

```text
<parent>/uzenet-master/client-programs/JumpnBump/
<parent>/uzenet-master/custom-firmware/
<parent>/uzenet-master/uzenet-uzebox-client/
<parent>/uzebox-master/
```

Use AVR GCC **7.3.0** first, matching the previous toolchain at
`/home/datastream/toolchains/avr-gcc-7.3/bin`. Also need GNU make, AVR binutils,
avr-libc, Python 3 (3.8+ syntax; use a current version), Pillow, a native C
compiler, and OpenSSL development libraries for endpoint tests. Browser checks
use Node, Playwright and currently launch the `msedge` channel.

From the game directory, after installing/transferring tools:

```sh
export PATH="$HOME/toolchains/avr-gcc-7.3/bin:$PATH"  # adjust installation path
sha256sum default/JUMPNBMP.UZE default/JumpnBump.uze default/JumpnBump-uzenet.uze
make -C default all
```

`UZEBOX_ROOT` is overridable if the sibling Uzebox directory differs. Keep
`KERNEL_DIR=../kernel` and the canonical native profile. Don't start by running
`make clean`, regenerating assets, or importing assembly: first preserve the
known-good ROM/ELF and test baselines. Transferred dependency files may contain
Windows/WSL absolute paths; rebuild after correcting local paths. Use a full
forced rebuild and save its log once the Linux toolchain is ready, for example:

```sh
set -o pipefail
make -B -C default all 2>&1 | tee tests/build/linux-build73.log
sha256sum default/JUMPNBMP.UZE
```

Canonical production is `JNB_ALL_ASM=1`: **46 native assembly objects**, no
project C frontend or link LTO. AVR runtime archives still exist. Many routines
were imported from compiler emission and then optimized; all-assembly does not
mean every routine has been hand optimized. C sources remain references for
tests/variants/provenance. **Never regenerate over maintained assembly edits.**

### Known portability traps to fix deliberately

- `tools/cuex_source.py` hardcodes the old Windows/WSL current-checkout paths.
  `CUZEBOX_SOURCE` alone with a new location is rejected unless
  `CUZEBOX_ALLOW_SNAPSHOT=1`. For ongoing Linux work, adapt the current-checkout
  selection to the actual current source; do not silently bless an old snapshot.
- `tools/summarize_butterfly_motion.py` verifies old report source paths using
  `Path(cuex['source_path'])`, compares source hashes, and hardcodes build 73
  and `uses_current_checkout`. Moving the same sources is not itself a failure
  of the ROM, but this verifier needs an explicit relocation solution. Keep
  historical evidence intact and record new local measurements separately.
- `tools/audit_assembly_link.py` replays the compiler commands in
  `tests/build/assembly73-build.log`, including the old absolute compiler path.
  Regenerate an equivalent full log on Linux (preserving the original first),
  or provide an explicit toolchain path mapping before replay.
- `tools/check_private_kernel.py` reads that same canonical build log and
  `default/dep/`. Its shared-kernel comparison path is historical too. Do not
  confuse missing reference paths/shared drift with using shared kernel code.
- Browser scripts launch `channel: 'msedge'`. Install that channel or adapt
  explicitly to installed Chromium and record which browser was tested.
  They read `tests/build/release-symbols.txt`; regenerate via
  `avr-nm default/JumpnBump.elf > tests/build/release-symbols.txt` after relinking.
- `tests/validate_mode18_assets.py` still asserts **2872 rows**, but current
  assets have **3107 rows**. This stale assertion is known, not a new corruption.
  The latest read-only independent check reconstructed all **90,112 arena
  pixels** from the current row dictionary/map and matched the original RGB332
  background. Fix validator assumptions rather than changing the art to pass.
- `server/README.md` describes an obsolete fixed-slot/no-late-join checkpoint.
  Current `network/STREAM.md` describes JB/1 with admission/roster events.
  Inspect active code and matching endpoint before proposing server changes.
- Historical `publish_*.py` scripts have hardcoded remote paths, release/build
  assumptions and concurrency guards. Read/adapt them; do not run them blindly.

## Current implementation map

Read `assembly/README.md` and `assembly/BASELINE.json` before native changes.

| Location | Role |
| --- | --- |
| `assembly/game.s` | Main loop, boot/title, game/HUD orchestration and linked assets |
| `assembly/mode.s`, `assembly/video.s` | Mode setup and utility/orchestration bodies |
| `assembly/audio.s`, `audio/jnb_mix.s` | Audio load/refill and exact SFX mixing |
| `assembly/support.s`, `kernel/` | Private startup, SD/FAT, UART and kernel support |
| `videoModeRcProAm/` | Native sprite collector, allocator, blitter, frame and raster code |
| `gameplay/jnb_bot*.S` | Bot decisions, waypoint navigation and recovery |
| `gameplay/jnb_ui.S`, `jnb_text.S`, `jnb_leave.inc` | START menu, incoming HUD chat, quit/cancel |
| `gameplay/jnb_butterfly.s`, `jnb_butterfly_motion.s` | Optional composition and SDL-style flight |
| `network/`, `default/jnb_transport.S` | JB/1 state stream, memory layout and transport |

The private kernel retains 16 files; 306 unused upstream files are archived
under `kernel-reference/unused-upstream.tar.gz`. Existing shared-kernel drift
was unrelated and must not be reverted. `kernel/spiram.s` SHA256 must remain
`785d9a4654b424faae7ac7af702f577aac16938143d827b3126398dcbb01a42b`
unless intentionally changing the hardware-safe implementation with evidence.

### Renderer in brief

- CPU 28.63636 MHz; 240x160 arena + 240x8 HUD, 168 active lines. View scrolls
  within the original 352x256 level.
- RGB332 background is deduplicated into **3107 unique 8x1 pixel rows**,
  **24,856 flash bytes**, rather than simplifying whole 8x8 tiles.
- SPI holds a scanline-major map of 16-bit flash-row pointers:
  44 cells x 264 source lines x 2 = **23,232 bytes**. Packaged map entries are
  offsets relocated to linked flash addresses at boot. The live renderer is
  not a raw full-color SPI framebuffer.
- Output is six CPU cycles per pixel. While flash pixels are output, SPI
  fetches the next row address. Flash/RAM transitions are cycle-balanced.
- Fine-scroll edge pointer cache: 168 x 3 = 504 internal SRAM bytes.
  Packed pointers depend on row addresses remaining representable; verify
  linked constraints when relocating graphics.
- Four 16x16 unaligned rabbits can require **36 distinct RAM background tiles**.
  Restore background, composite opaque rabbit pixels, reuse overlapping cells,
  and suppress pixels behind foreground. Sparse scanout selects RAM or flash.
- Production uses rectangular allocation (`M18_OPAQUE_CELLS=0`). Opaque-cell
  and per-piece packing were considered/measured; do not claim them enabled.
- Spring frames are baked into background rows and switched by pointer patches,
  consuming no additional primary sprite RAM tiles. HUD updates similarly patch
  pointers. Optional butterfly is last and skipped whole when resources run out.
- Boot/preparation uses a loading guard to avoid raster SPI conflicts. A missed
  preparation can cause a blank/fallback field. Optimize deadlines, not merely
  average instruction count or browser wall-clock speed.
- Source header comments describing 240x192, 8-bit tile IDs or old raw-SPI
  framebuffer strategies are historical. Active canonical flags/code govern.
- The original copied project already contained the custom Mode-18 row-pointer
  foundation (Pass17/18). Do not claim this thread invented it or prove a
  world-first; it combines established techniques in a custom implementation.

### Recent features

Build 72: bots hold combat heading for 16-31 tick intentions instead of perfect
repeated countersteering; random combat hopping reduced from 50% to 25%.
Waypoint routing is retained. Navigation still has 88 timeouts in its frozen
23,520-trial set; do not claim perfect navigation.

START opens BACK/QUIT: UP/DOWN select, B confirms, START backs out. Held confirm
is consumed so returning does not jump. Local play pauses; online sends neutral
input while the host continues, leaving the player vulnerable. QUIT cancels
the actual session, handles in-flight requests/timeouts, then returns to title.

Incoming chat uses 28 characters/page over the score strip, about 3 seconds per
page. Menu has priority and retains hidden chat. Text/restoration writes one
of eight HUD scanlines per update; first two cells retain edge pointers.
128-byte messages arrive in chunks on channel zero. No new Joust firmware
patch is needed: the current lobby profile already preserves unread messages.

Build 73: butterfly flight adapts original SDL random acceleration, capped
velocity, obstacle/boundary rebound, direction and 0,1,2,3,4,5,4,3,2,1 wings
(two updates per pose). Upstream pinned source:
https://github.com/fabiangreffrath/jumpnbump/blob/f5e7ae9a388fd085d9277230e2f12bf9c99c5619/main.c#L1634

One yellow butterfly; fixed safe spawn (72,104), independent visual RNG,
1/256-pixel positions and signed velocity/acceleration scaled by 65536.
Positive velocity cap is 32767 (one below original). State occupies 20 SPI
bytes at bank 0 **D0B0..D0C3**, after chat **D090..D0AB**, before audio.
No new persistent AVR SRAM. It pauses with local menu, and hidden motion
freezes while primary sprites exhaust all 36 RAM tiles. Whole optional draw
can be skipped for time/capacity.

Space was recovered losslessly: status font 210 -> 84 bytes (15 bits/glyph),
rabbit material IDs packed to 1152 bytes, duplicate spring frames shared,
unused pink butterfly palette omitted. SFX FMULS replaces the old scaling
table with exactly identical PCM output. An ordinary-MUL candidate missed
2/20,000 host deadlines and was rejected; do not restore it for code size.

## Validation checkpoint and commands

No full stress rerun during handoff; the recorded tests below passed the exact
build-73 SHA. ROM aliases were rehashed during handoff and remain identical.
After fixing Linux path handling, the current release verifier is:

```sh
python3 tools/summarize_butterfly_motion.py
python3 tools/check_private_kernel.py
```

Unit runners (some retain older build numbers in output directory names):

```sh
python3 tests/run_avr_butterfly_motion.py
python3 tests/run_avr_butterflies.py
python3 tests/run_avr_ui.py
python3 tests/run_avr_sfx_mix.py --interrupts
sh tests/run_jnb_stream_endpoint.sh
```

The endpoint shell script changes to the game root and uses
`../../custom-firmware`; the production Makefile runs from `default/` and uses
`../../../custom-firmware`. Both resolve to the same external firmware tree.

Recorded units: 100,000 motion/ABI cases; 42,752 butterfly composition/HUD;
280,898 UI/chat/glyph; 65,536 PCM sample pairs and 587,776 actual emulated SPI
samples with timer interrupts; 330,816 bot functional/ABI cases. Motion's
50,000-update continuous trace spans x=16..350, y=0..239.

Full-ROM rendering: **32,000 updates, zero misses**, exact pixel, edge and
foreground checks. All use search suite/seed 1:

| Fixture | Updates | Minimum margin, cycles |
| --- | ---: | ---: |
| host | 20,000 | 2,013 |
| host-footer | 2,000 | 5,515 |
| local-footer | 2,000 | 25,457 |
| client | 2,000 | 5,233 |
| client-footer | 2,000 | 4,628 |
| client-chat | 2,000 | 5,266 |
| host-chat | 2,000 | 3,810 |

Results/logs: `tests/build/butterfly73-<fixture>/`; unit results in
`butterfly73-motion/`, `butterfly59-unit/`, `features72-ui-unit/`,
`assembly58-mix-unit-irq/`. Browser JSON/PNGs:
`butterfly73-browser`, `features72-menu-browser`, `motion-browser`,
`respawn-browser`, all under `tests/build/`.

Example new-Linux timing runs (use new output names to preserve old evidence):

```sh
python3 tools/run_render_deadline.py --suite search --seed 1 --network host \
  --attempts 20000 --profile --bot-budget --output tests/build/linux73-host
python3 tools/run_render_deadline.py --suite search --seed 1 --network client \
  --attempts 2000 --decorations --network-drain-audit --input-latency \
  --output tests/build/linux73-client
```

Add `--footer-load` for forced text-row work, or `--chat-flow` for delivered
UART chat (mutually exclusive). Run `--network off --bot-budget --footer-load`
for the local three-bot case. Use the full report/configuration to match prior
fixtures exactly; new source/browser/toolchain environments need new records.

The host fixture has four human slots and **no bots**; local runs three bots;
client receives authoritative state and runs no local physics. Client records
all drain; chat fixtures receive 128 bytes, ACK ten chunks and show five pages.
These are **emulated rendering deadlines**, not proof of 60 Hz complete game
updates, physical SPI behavior, real Internet startup, or late-join success.

Native audit passed 46 objects, no C frontend/LTO, and replays the complete
original build-54 flash byte-for-byte. After addressing old compiler paths,
the build-73 replay command is:

```sh
python3 tools/audit_assembly_link.py --build 73 \
  --baseline-mix-source tests/build/assembly58-reference57/jnb_mix.s \
  --baseline-render-directory tests/build/butterfly59-reference58 \
  --baseline-support-source tests/build/kernel60-reference59/support.s \
  --baseline-blit-source tests/build/asm61-reference60/m18_blit.s \
  --baseline-native-source m18_collect.o=tests/build/collect62-reference61/m18_collect.s \
  --baseline-native-source jnb_bot.o=tests/build/bot-nav63-reference62/jnb_bot.S \
  --baseline-native-source un_minimal_avr.o=tests/build/features72-reference71/jnb_transport.S \
  --exclude-native-object jnb_bot_nav.o \
  --exclude-native-object jnb_ui.o \
  --exclude-native-object jnb_text.o \
  --exclude-native-object jnb_butterfly_motion.o \
  --output tests/build/linux73-assembly-audit
```

## Remaining work, in recommended order

1. Establish the transferred Linux baseline, adapt paths without changing ROM
   semantics, reproduce the build/hash and focused tests before optimizing.
2. Reproduce the unresolved live Uzenet **E1 / LINK ERROR** on current code.
   Validate title -> waiting area -> solo START with bots -> late human takes
   a bot -> continued play -> QUIT -> local/rejoin. Current render tests start
   established synthetic sessions. Admission code exists; don't assume either
   absence or correctness from the obsolete server README. Trace cartridge,
   browser/ESP endpoint and Room together. Current protocol identity is
   `JNBBOT01`, compatibility 1, profile 8 / width flag 33, config `JB1\0`;
   read `network/STREAM.md` for eleven-byte stream records and roster sentinel.
3. Real Uzebox/ESP hardware tests: 17-cycle SPI constraints, 128 KiB SFX-only,
   large-RAM music, input latency, audio underruns and worst rendering loads.
   A separate hardware-capable agent was mentioned earlier; no new hardware
   results were provided here. Do not invent certification.
4. Recover flash and worst-case cycle/stack headroom before adding features.
   Preserve pixel/ABI/interrupt behavior and compare the same worst fixtures.
5. Original-effect completeness: gibs/particles are disabled (`M18_PARTICLES=0`),
   only one butterfly is optional. Decide/budget restoring missing effects.
   Main background detail is retained; title forest removal was intentional.
6. Playtest softened combat bots. Navigation has known trial timeouts; further
   improvements should preserve fixed-location before/after evidence.
7. Refresh stale validator/docs, then publish a new reviewed release when
   requested. Do not assume build 73 is already on uzenet.us.

## Cleanup already completed

User requested removal of unnecessary material. Two passes removed
**17,727 files / 643,639,830 bytes (~614 MiB)**. Production ROM unchanged;
build, current verifier and private-kernel audit passed afterward. No further
disposable targets remained at that checkpoint.

`tools/cleanup_workspace.ps1` previews; `-Apply` deletes only checked generated
outputs with boundary/reparse/tracked-file/reference protection. Audit record:
`tests/cleanup_report.json`. It is PowerShell-specific; do not replace it with
a blanket `rm -rf tests/build` on Linux. Retained baselines, historical source,
raw assets, GPL release archives and proof records are intentional. Deleted
private emulator copies/runners/temporary duplicate SD ROMs are regenerated by
the runners. No useful `/tmp` artifacts are required or expected to survive.

The user's earlier question about the background looking fake / running out
of edges was explicitly withdrawn as the wrong thread. No bug diagnosis or
graphics change is pending from that message.
