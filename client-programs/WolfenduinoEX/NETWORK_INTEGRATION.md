# Build 7 published: enemy priority and menu controls

Published October 28, 2026 at https://uzenet.us/api/roms/10/download.
The anonymous public download exactly matches the tested 56,214,016-byte bundle.
Bundle SHA256:
43b467631ecb2c7c595716f9802d6ea300a47523bcab208634e11a4a002c9a57.
Program SHA256:
e164e1d1e2f06fb9a2ccefb7cc0f4e04739a71d1e0a6d6bb4e5270c845577763.
All assets retain SHA256
153070f67b150d409b4d93925e0ba6de0d64196d051a8628778cf36845e06ed3.
Both consoles must use build 7. Requires provisioned UART-v4 firmware and 4 MiB
SPI RAM. All 60 levels, music and digitized ADPCM SFX remain included.

Living enemies and the co-op partner take slots ahead of ordinary sprites in
the eight-slot queue; nearest actors win when protected actors alone exceed
capacity. Depth still controls draw order. The frame meter is disabled. Menus
have a steady arrow, START confirmation, B BACK, balanced spacing, safe
held-START resume, and audio refill points during UI drawing.

The exact release passes 1.92 million production queue admissions and all enemy
type/state combinations; native menu navigation and four arrow phases; 40-second
gameplay/video stress with two moving doors, 13 observed SFX positions and zero
underruns; four alternating scanout timing/pixel frames; and 864 mixer cases.
All 32 renderer hashes match build 6, including 16 deterministic repeat pairs.
The render fixture uses 732,132 cycles versus 717,248 for build 6; these are
emulator render measurements, not hardware FPS claims. Flash: 60,828 bytes
(612 free). Static SRAM: 3,509 bytes; stack allocation: 587 bytes.

Local UDP, TCP link cable and live uzenet.us each pass 23 matching state
checkpoints, three respawn cases and staggered next-floor loading. The first
live run passed 22 checkpoints and all respawns, then received a protocol
rejection during the 600-field loading stagger. The unchanged binary and test
passed on retry. The cause is unconfirmed; UART, SPI and audio checks stayed
clean. Diagnostics: build/release-v7/live-first-failure.json and
live-first-failure/. The passing live run used UDP relay fallback (direct 0/0,
peer_rx 0/0); public direct routing and physical hardware remain unverified.

The normal catalog validation/history/audit update retained build 6 and took a
private database backup first. No service restart was performed. Server staging:
/home/ubuntu/releases/wolfenduino-20261028-v7.
Local bundle, validation and public-download proof: build/release-v7/.

The candidate entries below are historical records now included in build 7.
Their unpublished labels and hashes describe earlier development stages.

# Historical local steady menu arrow candidate

The selection marker now always draws >, in both the inverse title menu and
normal submenus. Removed the frameCount & 8 branch and alternate * marker.
All coordinates, row spacing, START confirmation and B BACK behavior remain
unchanged. Flash is 60,828 bytes (612 free), saving 36 bytes; static SRAM is
unchanged at 3,509 bytes. The local build retains all earlier enemy-priority,
audio-safe menu drawing, pause debounce and disabled-counter fixes.

A native emulator check compares the marker pixels at frame phases 0, 8, 16
and 24: all four are identical and contain the arrow, with zero music/SFX
underruns. Evidence: build/adpcm/steady-arrow-preview/checks.json and
steady-arrow-build.log. Program SHA256:
19552a859e2fbebe176a451db396dd7984365b5502d59d1cc323db67c50f8342.
This is a menu-only change; the broader gameplay/co-op checks below describe
the preceding binary. Current local bundle: default/WOLFEX.UZE. Public build 6
remains unchanged.

# Local candidate: START confirms and every menu has BACK (unpublished)

START (Input_Btn_C) is the only menu confirmation input. A no longer confirms
menus, difficulty/debug loading, results or the title screen. B BACK appears on
all menus: difficulty returns to game mode; game mode/help/debug return to their
root menu; pause resumes gameplay; floor/game-over/victory results return to the
main menu; main returns to the existing title screen. Connecting and link-lost
screens use the same B BACK wording. START returns from the title screen. Help
also accepts START because its only action is returning.

Removed the unconditional pause-menu START-resume shortcut, which could execute
after selecting a submenu. Gameplay now reuses the menu debounce byte to require
START release before pausing again, so START-confirming CONTINUE does not bounce
straight back into pause. No additional SRAM is used. Results BACK stops the
network session before returning to the main menu.

Other menus now use seven-pixel spacing from y=15, reserving y=57 for the common
START SELECT / B BACK footer. The main menu retains its y=25 seven-pixel rows;
its hints sit to the right at y=49/57 so QUIT retains bottom padding. The two-line
hardest difficulty and portrait remain above the footer. Debug uses START LOAD.
The cached title art is reused when backing out of the main menu, and returning
from it preserves menu music instead of needlessly restarting it.

Extended menu-navigation tests exposed a phase-dependent music/SFX starvation on
the difficulty screen. Menu drawing now refills the resident ADPCM rings between
border segments, menu entries, and portrait columns. This changes no codec,
ISR, audio content or SPI allocation and introduces no SD audio streaming.

The exact current program passes Tools/check_menu_emulator.py with real SNES
START/B/A inputs: main/title round trip; A rejected on all tested screens;
mode/difficulty/help/debug BACK; START on pause NEW GAME opens its submenu rather
than resuming; B and START each resume pause correctly; and B returns from every
result screen. All checks end with zero music/SFX underruns. Captures and the
report are under build/adpcm/menu-controls-preview/. The preceding failed traces
are retained in menu-controls-trace.log; no test assertions were relaxed.

Current flash: 60,864 bytes (576 free). Static SRAM: 3,509 bytes; stack allocation:
587 bytes. Program SHA256:
b3973cc1af7d1f61efe6fb7c1be04b4d61c26459c83bf1c8115d04fbd272c78b.
The exact binary also passes 40 seconds of gameplay and display checks with
zero underruns, four alternating scanout timing/pixel frames, 864 mixer cases,
and local TLS/UDP co-op with 23 matching state checkpoints, three respawn cases
and staggered next-floor loading. Co-op untouched stack bytes: [197, 194].
No fresh live public or hardware test is claimed. Evidence:
build/adpcm/menu-controls-checks.json and menu-controls-*-checks.json.

All assets remain unchanged. The enemy-priority and disabled-frame-meter changes
are retained. Public build 6 is unchanged; default/WOLFEX.UZE is the local candidate.

During verification, C: filled up because other work was also running. Three
identical public-download copies in release-v4/v5/v6 were hash-checked, then
replaced with hardlinks to their matching archived release bundles. All release
paths, bytes, manifests and verification reports were preserved. The current
bundle's program and asset hashes were rechecked before testing resumed.

# Local title-menu padding adjustment (unpublished)

The title menu now uses a seven-pixel row step instead of eight. Its five rows
start at 25, 32, 39, 46 and 53; the last glyph ends at row 57, leaving six clear
rows before the bottom edge instead of two. The selection marker uses the same
step. Other menus retain eight-pixel spacing, and the original title bitmap and
font size are unchanged. The screen already uses all 64 logical rows, so the
extra bottom padding comes from menu spacing rather than a taller video window.

The current bundle also retains the enemy-priority and disabled-meter changes
below. Flash 60,724 bytes (716 free), static SRAM 3,509 bytes. This menu-only
change adds six flash bytes and no SRAM. Emulator captures across all five
selection values are saved in build/adpcm/menu-spacing-preview/; first/last
captures were visually inspected for legibility and bottom spacing. No audio
or SPI fault was observed during these captures. Program SHA256:
bfc9d74de61f5a6d367505de1dc83102652d742f841d8f5102eb80e13f7d1ee1.
The gameplay/co-op regressions below describe the preceding enemy-priority
binary; this padding adjustment was checked with menu previews. Public build 6
remains unchanged. Current local bundle: default/WOLFEX.UZE.

# Local candidate: enemy sprite priority and frame meter disabled (unpublished)

The eight render slots previously kept the closest projected sprites regardless
of type. Nearby scenery or pickups could therefore displace living enemies.
Living enemies (all types, including their dying animation) and the living
co-op partner now take precedence over decorations, pickups/treasure, projectiles
and fully dead corpses. A high-priority incoming sprite evicts the farthest
ordinary sprite even if the actor is farther away. Ordinary sprites cannot
evict a protected actor. Within each priority class, nearer sprites win.
The queue remains sorted far-to-near for drawing; priority changes admission,
not wall occlusion or overlap. More than eight qualifying living actors still
exceed capacity and retain the nearest eight. World simulation lists are unchanged.

The priority bit reuses the existing source byte, adding no SRAM. SPI sprite
rendering masks this bit when checking the source. Actor_draw selects priority
for every enemy type and demotes only ActorState_Dead to ordinary priority.
The frame/vsync meter defaults off, eliminating its display and accounting.
Flash: 60,718 bytes (722 free). Static SRAM: 3,509 bytes, 24 fewer than build 6;
stack allocation: 587 bytes. All level/music/SFX assets are unchanged.

Tools/test_sprite_priority.py extracts the production queue helpers and
Actor_draw. It checks 640,000 admissions apiece at capacities 1, 8 and 12,
against an independent priority/depth ranking, including arbitrary source/order,
linked-list integrity, rejected off-screen sprites, complete scenery eviction,
all-enemy saturation, and all 56 enemy-type/state combinations per capacity.
Evidence: build/sprite-priority-test/checks.json. Gameplay stress passes with
two moving doors, 12 observed SFX positions, zero audio underruns, 197 untouched
stack bytes, and all buffer-swap/automap/pause/death-palette checks. Four-frame
alternating scanout timing and all 864 mixer cases pass.
Program SHA256:
131c20ceef474f830a778061aad4e0c71d9252f0295ee2ece99f117d7400356d.
Current local bundle: default/WOLFEX.UZE. Public build 6 remains unchanged.
Local TLS/UDP co-op also passes all 23 matching canonical checkpoints, three
respawn cases and staggered next-floor loading. Untouched stack bytes: [197, 197].
Evidence: build/adpcm/sprite-priority-checks.json and
build/adpcm/sprite-priority-uzenet-emulator-checks.json.

# Build 6 published: alternating scanlines and faster HUD

Published October 27, 2026 at https://uzenet.us/api/roms/10/download.
The anonymous public download exactly matches the tested 56,214,016-byte bundle.
Bundle SHA256:
48311d59c7b1704ff46f8f42cce4ba0f01155f2097eb0ce2158556068a5f35fa.
Program SHA256:
8c8011697270d6e1c3e3e846e9503930c0f257f278e0526120eca964600905e4.
All level, music and SFX assets are unchanged. Both consoles must use build 6.

Fast gameplay alternates the lit and black TV-line positions on each video
frame, preserving all 64 source rows and the half-line scanout approach. HUD
font drawing uses direct page writes. All 32 renderer views match the preceding
HUD candidate, published build 5 and the original C fixture. Combined scene and
raster time is 717,248 cycles, about 32.66% less than the original C fixture and
1.41% less than build 5. These are emulator render measurements, not hardware
FPS claims. The physical line shift can shimmer; physical hardware remains unverified.

The exact release passed four alternating video-frame timing/pixel tests,
40 seconds of gameplay, display swaps, automap/pause/death palette checks and
864 mixer cases, with zero audio underruns. Local UDP, TCP link cable and live
uzenet.us each passed 23 canonical state checkpoints, three respawn cases and
staggered next-floor loading. The live test used UDP relay fallback; public
direct-peer routing remains unverified. Stack untouched bytes: gameplay 173,
local UDP 173/173, link cable 172/172, live 173/173. Flash 60,688 bytes (752 free),
static SRAM 3,533 bytes, stack allocation 563 bytes.

The normal catalog update retained build 5 in release history and took a private
database backup first. No services were restarted. Server staging:
/home/ubuntu/releases/wolfenduino-20261027-v6.
Evidence and public-download verification: build/release-v6/.
Historical candidate and preceding-release results follow.

# Build 6 HUD optimization (included in the published release)

HUD glyphs now merge their three packed font columns and spacing column into
the top five bits of framebuffer page 7. The fixed HUD coordinates eliminate
per-pixel clipping and variable bit shifts. The original font data, general
text renderer, number formatting, health/ammo flashes and XOR crosshair are
unchanged. Other geometries and --reference-hud-font retain per-pixel drawing.

The production HUD glyph and number helpers matched the original renderer in
1,214,464 host comparisons: all 64 glyphs, every supported in-bounds x position,
the full signed-byte number range at every supported number anchor, both output polarities and
zero/nonzero color combinations. Guards, other pages and the lower three bits
of the HUD page remain intact. All 32 native renderer views match published
build 5 and the original C baseline.

The HUD stage fell from 26,812 to 4,093 emulator cycles (84.74%). Combined scene
and raster time fell from 727,539 to 717,384 cycles (1.40%). These are fixed-view
emulator measurements, not whole-game FPS claims. Two broader candidates were
discarded: merged wall patterns had negligible full-render benefit, and generic
page glyphs made the complete renderer slower despite a faster HUD stage.

Flash is 60,632 bytes with 808 free, 254 bytes more than build 5. Static SRAM
remains 3,533 bytes, with 563 allocated to stack. All level/music/SFX assets and
audio/networking code are unchanged. The published build 5 bundle remains intact
under build/release-v5/ as the preceding release. Gameplay stress passed with two moving
doors, 14 observed SFX positions and zero audio underruns. Twelve display swaps,
automap, pause, cumulative death static and red palette restoration passed.
Local UDP co-op passed 23 canonical checkpoints, three respawn cases and
staggered floor loading, with final direct masks 2/1. Gameplay and both peers
retained 173 untouched stack bytes. The mixer passed 864 timing cases.
Program SHA256:
b33395f9580298447d6d1704a0f8daadb4ec26047f55db5fa778052384034c9e.
Evidence: build/hud-font-test/checks.json,
build/render-bench/hud-font.json and build/adpcm/hud-font-optimization-checks.json.
The HUD-only measurements above precede the final alternating-scanline release described at the top.

# Build 5 published: rendering and SPI optimizations

Published October 27, 2026. The public download at
https://uzenet.us/api/roms/10/download was downloaded and verified against the
staged release: 56,214,016 bytes, bundle SHA256
be1128eae3e882c23f99dde6af4da2ff55d74f4b6e0df116293fdebd5edc515f.
Program SHA256:
7a28be3dab848c1a541230bb6c67b28c4ab0dade713232686385594d86a0e6db.
Only the two build-number bytes differ from the final optimized candidate;
all assets are unchanged. The release reproduces all 32 pixel hashes and the
31.70% render-time reduction against the original C fixture. This is an emulator
render-workload measurement, not a hardware FPS claim.

The exact release passed gameplay stress, display/automap/pause/death checks and
864 mixer timing cases. Local UzeNet, native TCP Link Cable and live uzenet.us
co-op each passed 23 matching canonical checkpoints, three respawn cases and
staggered next-floor loading. The live test used UDP relay fallback; public
direct-peer routing and physical hardware remain unverified. An initial live run
failed during checkpoint alignment while other tests were running. Its diagnostics
are retained; an isolated rerun passed. The cause of the first failure is unconfirmed.

The catalog was updated through its normal validation/history/audit methods,
with the previous release retained and a private database backup taken first.
No services were restarted. Server staging:
/home/ubuntu/releases/wolfenduino-20261027-v5.
Local release evidence is under build/release-v5/, including manifest.json,
network-respawn-validation.json, identity-delta.json and
public-download-verification.json. Both consoles must use build 5.

The sections below retain individual candidate measurements and hashes; current
release identity and public-download verification are given above.

# Local map-access optimization (October 27; included in build 5)

Map_beginRenderSnapshot fetches only visibility rows visited by the existing
16x16 map window plus its four-cell border. Depending on map-edge clipping,
20-24 rows require 160-192 bytes in three SPI reads, instead of all 64 rows
(512 bytes in eight reads). The 256-byte map-window fetch remains unchanged.
Global PVS row offsets are preserved; the renderer never consults untouched
rows. Render range, visibility data and traversal order are unchanged.

Map_getTileFast also forms its toroidal 16x16 cache index from the coordinate
nibbles in one byte, avoiding wider intermediate shifts. Both its snapshot-RAM
and SPI fallback paths use the same index. --reference-map-access restores the
preceding full PVS fetch and wider tile-index arithmetic for A/B builds.

Production snapshot tests passed all 1,024 PVS regions at all 49 vertical map
window positions: 50,176 snapshots, including transfers ending at a bank edge.
An instrumented production traversal passed 19,208 scenes across all horizontal
and vertical window positions and eight view orientations. Every one of its
10,690,688 visibility lookups referenced a row recorded as actually fetched by
the SPI stub. All 131,072 signed-byte coordinate queries matched the reference
tile index in both RAM and SPI modes. The seen-byte cache's 55,379 cases also
passed after adapting its snapshot harness.

All 32 renderer views match the preceding build and original C baseline. Mean
scene time fell from 340,078 to 307,050 cycles (9.71%). Combined scene/raster
time fell from 762,563 to 727,539 cycles (4.59%), now 31.70% below the original
C fixture. These are fixed-workload emulator measurements, not whole-game FPS.

Flash is 60,378 bytes with 1,062 free, 80 bytes more than the preceding build.
Static SRAM remains 3,533 bytes, with 563 allocated to stack. All assets and
audio code are unchanged. A fresh 40-second gameplay run passed with two moving
doors, 17 observed SFX positions and zero audio underruns. Twelve safe display
swaps, automap, pause, cumulative death static and red palette restoration passed.
UDP co-op passed 23 matching canonical checkpoints, three respawn cases and
staggered floor loading, exercising direct routing with final masks 2/1. Gameplay
retained 173 untouched stack bytes; the peers retained 170/173. The mixer passed
864 instruction timing cases. Program SHA256:
7c5e791ea18a1d4dc6f81be4f770f6b1c47451288f546a459b5d8a5dc1d42421.
Evidence: build/map-access-test/checks.json, build/render-bench/map-access.json
and build/adpcm/map-access-optimization-checks.json. These changes are included in published build 5.

# Local RAM-only wall descriptors (October 27; included in build 5)

The default Mode 23 renderer no longer copies wall descriptors through SPI RAM.
Projection stores texture coordinates in framebuffer page 2 and texture IDs in
page 3. A partial background fill preserves those two planes. The wall loop
reads both descriptor bytes for x, restores that column's background in pages
2/3, then draws only x. This consumes each descriptor before its pixel writes
can replace it; zero-width columns also receive their background. The displayed
front buffer is separate throughout. No extra descriptor buffer is allocated.

The wall loop services audio every eight columns. Other geometries and builds
without render batching keep the SPI path; --reference-spi-descriptors restores
it for A/B checks. The change removes four descriptor writes and up to sixteen
descriptor reads, up to 512 payload bytes per full-width frame. Music and SFX
remain fully resident in SPI RAM, with the same mixer and refill code.

All 32 renderer views match the preceding build and original C fixture. Mean
scene time fell from 368,920 to 340,078 cycles (7.82%); raster time fell from
442,048 to 422,485. Combined time fell from 810,968 to 762,563 cycles (5.97%),
now 28.41% below the original C baseline. These are fixed-workload emulator
measurements rather than whole-game FPS claims.

The compiled partial-background assembly passed all eight ceiling/floor-dither
and polarity configurations, preserving both descriptor planes and memory
guards. The production deferred-loop harness passed 2,048 synthetic frames
plus 2,048 automap bypasses, covering all columns, blank/full/mixed widths,
descriptor lifetimes and the 16 audio service points per frame.

The final 40-second gameplay run passed with two moving doors, 20 observed SFX
positions and zero audio underruns. Twelve safe display swaps, automap, pause,
cumulative death static and red palette restoration passed. UDP co-op passed
23 matching canonical checkpoints, three respawns and staggered floor loading;
both peers exercised direct routing, with final route masks 2/1. The mixer
passed 864 instruction timing cases.

Flash is 60,298 bytes with 1,142 free, a saving of 176 bytes. Static SRAM remains
3,533 bytes, with 563 allocated to stack. Gameplay and both peers retained 173
untouched stack bytes, 17 more than the preceding build. All assets are unchanged.
Program SHA256:
08a974d3e51689fbb8348308a21a419a5440149e728693037e848f3bdeb0e47e.
Evidence: build/ram-descriptors-test/checks.json,
build/render-bench/ram-descriptors.json and
build/adpcm/ram-descriptors-optimization-checks.json. These changes are included in published build 5.

# Local seen-wall byte cache (October 27; included in build 5)

Map_markSeenWall reuses the last automap bitmap byte instead of rereading it
from SPI RAM for every adjacent wall. Its two uint8_t cache fields are private
to Map.c. Changes are still written to SPI immediately; Map_isWallSeen reads
the current SPI bitmap. Clearing seen walls and starting each render snapshot
invalidate the cache, including after debugger restores of SPI fixtures. Builds
with bitmaps of 256 bytes or more fall back to the original path;
--reference-seen-cache restores that path explicitly for A/B checks.

Production marking, clearing, queries and snapshot invalidation passed 55,379
host cases against immediate expected SPI contents after every mark. The test
covers both traversal orders, all map cells, invalid coordinates, repeated
marks, cleared levels and random snapshot restores. Cached and reference paths
made the same 4,588 writes; mark reads fell from 49,796 to 6,696 in that workload.
All 32 renderer views match the preceding build and original C baseline. Mean
scene time fell from 373,784 to 368,920 cycles (1.30%). Combined scene/raster time
fell from 818,813 to 810,968 cycles (0.96%), now 23.86% below the original C
fixture. These are fixed-workload emulator measurements, not whole-game FPS.

Flash is 60,474 bytes with 966 free, 48 bytes more than the preceding build.
The two cache fields use two bytes; linker layout makes the net static SRAM
increase one byte, to 3,533, leaving 563 bytes allocated to stack. Assets, audio
and networking code are unchanged. A fresh 40-second gameplay run passed with
two moving doors, 26 observed SFX positions and zero audio underruns. UDP co-op
passed 23 matching canonical checkpoints, all three respawns and staggered floor
loading. Both peers exercised direct routing and relay fallback; the final route
masks were 2/0, so this was not a continuously direct-only run. Gameplay and both
peers retained 156 untouched stack bytes. The mixer passed 864 timing cases.
Program SHA256:
a9e92bd6294c37249d5ab17623fae950bb0e137c099f4bbcd16c53b41a534b3f.
Evidence: build/seen-cache-test/checks.json, build/render-bench/seen-cache.json
and build/adpcm/seen-cache-optimization-checks.json. These changes are included in published build 5.

# Local visibility-bit addressing (October 27; included in build 5)

Renderer_potentiallyVisible now uses a fixed AVR multiply for the visibility
row offset and an eight-byte PROGMEM table for bit selection. This replaces
two small variable-shift loops for each candidate cell without changing the
PVS data, cell order or 24x24 render range. There is no additional SRAM.
Host builds retain C offset multiplication; --reference-visibility-bits restores
the preceding row/bit shifts for A/B builds. The inline assembly restores r1,
declares its clobbers and leaves interrupts enabled.

Tools/test_visibility_bits.py executes compiled production-helper code against
the original shifts in 6,144 cases, covering all 64x64 map cells, every byte value
for each selected bit, SRAM page carries, unchanged memory and the AVR ABI.
The helper takes a constant 35 cycles versus an average 64.5 in that test.
All 32 renderer views match the preceding build and original C baseline. Mean
scene time fell from 383,602 to 373,784 cycles (2.56%). Combined scene/raster time
fell from 823,116 to 818,813 cycles (0.52%), now 23.13% below the original C
fixture. Interrupt/audio servicing changes the timing distribution between
stages; these figures describe the fixed renderer workload, not whole-game FPS.

Flash is 60,426 bytes, 1,014 free: a net saving of 58 bytes including the table.
Static SRAM remains 3,532 bytes, leaving 564 bytes allocated to stack. Assets,
music, SFX and networking code are unchanged. A fresh 40-second gameplay run
passed with two moving doors, 25 observed SFX positions, zero audio underruns
and 157 untouched stack bytes. Direct UDP co-op passed 23 matching canonical
checkpoints, three respawn cases and staggered floor loading, retaining 154/157
untouched stack bytes. The mixer passed 864 timing cases.
Program SHA256:
d35b964ed016ec225683dcc41f89cb3b6786320be8c04856b6b5587c673addbc.
Evidence: build/visibility-bits-test/checks.json,
build/render-bench/visibility-bits.json and
build/adpcm/visibility-bits-optimization-checks.json. These changes are included in published build 5.

# Local exact height divider (October 27; included in build 5)

FixedMath_height3552 replaces general signed division in wall/sprite height
projection and the conservative far-cell depth bound. Callers establish positive
depths before using it. The exact integer quotient uses 12, eight or four bits
according to depth, with a zero shortcut beyond 3552. Other build geometries and
host builds retain C; --reference-height restores C for A/B builds. Interrupts
remain enabled, r1 is untouched, and only call-clobbered registers are used.

Tools/test_height_asm.py --linked exhausted all 32,767 positive signed-16 depths
against C, both in a standalone assembly build and the actual linked game, with
ABI checks. Representative depth 32 takes 123 versus 229 cycles; depth 512 takes
71 versus 225. All 32 fixed renderer views match the preceding build and original
C baseline. Mean scene time fell from 390,279 to 383,602 cycles (1.71%). Combined
scene/raster time fell from 828,890 to 823,116 cycles (0.70%), now 22.72% below
the original C fixture. These are render-workload measurements, not whole-game
FPS claims. The earlier 12/8-bit numerator divider was correct but slower; its
fixture is retained as height-asm.json.

Flash is 60,484 bytes with 956 free, 90 bytes more than the preceding build.
Static SRAM remains 3,532 bytes, leaving 564 bytes allocated to stack. Assets,
music, SFX and networking code are unchanged. The final 40-second gameplay run
passed with two moving doors, 29 observed SFX positions, zero audio underruns
and 157 untouched stack bytes. Direct UDP co-op passed 23 matching canonical
checkpoints, all three respawns and staggered next-floor loading, retaining
154/157 untouched stack bytes. The mixer passed 864 timing cases.
Program SHA256:
936d71042067ce3d95cb0feb4084fe77893bb64698928471409a40a4bd1a28b6.
Evidence: build/height-test/checks.json, build/render-bench/height-short.json and
build/adpcm/height-optimization-checks.json. These changes are included in published build 5.

# Local wall setup wrapper optimization (October 27; included in build 5)

The packed-wall assembly worker already isolates the raster loop's register
lifetimes. Renderer_drawStrip now allows LTO to inline its C setup wrapper for
that path, removing an extra call boundary. The C rasterizer retains noinline;
--isolate-wall-strip restores the preceding assembly-wrapper behavior for A/B
checks. --inline-wall-strip still permits inlining the reference C path.

Both the prototype and final default build produced identical program bytes and
the same 32 pixel-identical fixed views. Mean scene plus raster time fell from
853,838 to 828,890 emulator cycles, 2.92% less than the cache build and 22.18%
less than the original C baseline. These are render-only workload measurements,
including audio/video interrupt servicing, rather than whole-game FPS figures.
The wall stage fell from 379,216 to 368,505 cycles (2.82%).

Flash is 60,394 bytes, with 1,046 free: 76 bytes more than the preceding build.
Static SRAM remains 3,532 bytes, leaving 564 bytes allocated to stack. No assets
or audio implementation changed. A fresh 40-second gameplay run passed with
two moving doors, 29 observed SFX positions and zero music/SFX underruns. Direct
UDP co-op passed 23 matching state checkpoints, all three respawn cases and
staggered next-floor loading. Both peers and single-player stress retained 157
untouched stack bytes, eight fewer than the preceding build. The compiled wall
worker passed 2,032 cases and the mixer passed 864 timing cases.
Program SHA256:
31599abb2ad192689271341849355383c09f7ea8e7db29b2572c152e03e9ead8.
Evidence: build/render-bench/strip-{inline,wrapper}.json and
build/adpcm/strip-wrapper-optimization-checks.json. These changes are included in published build 5.

# Local selective frame-list cache (October 27; included in build 5)

World_buildFrameLists reuses its existing sorted ID arrays while their inputs
are unchanged. A five-byte private cache tracks confirmed player cells, remote
activation and separate actor/item/door invalidation bits. World_writeCellMap
invalidates the affected list; primary-player cell changes invalidate all lists,
and remote activation or cell changes invalidate actor lists. Moving-door union
changes and World_init also invalidate the necessary lists. Object state is
still read live; camera prediction does not select activation lists.
--reference-world-cache restores unconditional rebuilding.

The production cache matched full rebuilds in 10,006 host mutation scenarios,
including overflow, duplicate IDs, map edges, pickups, subcell/cell movement,
co-op activation, moving/idle doors and world resets. Every unchanged repeat
used zero list-scan SPI reads. The native fixture matched all 16 list snapshots
and all 32 renderer views. Warm list builds fell from 42,668 to 666 emulator
cycles (98.44%). Cold builds were comparable: 41,989 versus 41,374 cycles.
One cold plus seven unchanged repeats averaged 5,754 versus 42,583 cycles,
an 86.49% reduction for that list-building workload. The benefit depends on
movement and occupancy changes; these are not whole-game FPS measurements.

The current render-only fixture, measured with the cache build, remains
pixel-identical and costs 19.84% less than the original C fixture. Stage timings
include interrupt/audio servicing and should be assessed separately from the
list-reuse figures above. A fresh 40-second walking/firing/door run passed,
including two moving doors, 27 observed SFX positions and zero underruns.
Direct UDP co-op passed 23 matching state checkpoints, all three respawn cases,
and staggered loading. The mixer passed 864 instruction timing cases.

Flash is 60,318 bytes, 1,122 free: 202 bytes more than the preceding build.
Static SRAM is 3,532 bytes, five more, leaving 564 bytes for stack. Both peers
left 163 bytes untouched; single-player stress left 165. All level/music/SFX
assets are unchanged. Program SHA256:
1add9251dcc49b49a5c4c9a41ad623eec2557f4b68b3bdd55cb6c160393a49ba.
Evidence: build/adpcm/world-cache-optimization-checks.json,
build/adpcm/world-cache-unit-checks.json, build/render-bench/world-{before,cached}.json,
build/render-bench/world-cache.json, build/adpcm/game-emulator-checks.json,
build/adpcm/three-mixer-checks.json and build/adpcm/uzenet-emulator-checks.json.
These changes are included in published build 5.

# Fourth local pass: packed-wall assembly (October 27; included in build 5)

Kernel/wolf_wall.s now implements the packed-texture sampling, clipped-top
skip, texel runs, page masks and masked framebuffer writes. Renderer_drawStrip
retains its clipping/setup and forced edge pixel. The worker accepts the byte
widths from the existing depth buffer, preserves the AVR ABI and r1, uses no
SPI access and never masks interrupts. A 64-byte flash mask table replaces
variable shifts and the C loop's SRAM mask table. --reference-wall-strip selects
the previous C implementation for comparison; other unsupported configurations
also retain the C path.

The compiled worker passed 2,032 comparisons with an independent per-pixel
sampler: all drawable widths 2..255, all eight page offsets, clipped tops,
partial-page preservation, texture packing, flash/RAM address carries and ABI
preservation. Width one remains the wrapper's original edge-only case.
All 32 scene framebuffers match the preceding pass and original C fixture.
Wall-stage cycles fell from 457,637 to 379,875 (16.99%). Combined render cost
fell from 912,569 to 831,820 cycles (8.85%). Across four passes the reduction is
21.91%, equivalent to 28.05% renderer-only throughput versus the C fixture.
These emulator timings include interrupts and are not whole-game FPS claims.

The final program passed direct UDP co-op, 23 matching state checkpoints,
all three respawn cases, staggered loading, audio/SPI checks and the mixer's
864 timing cases. Flash is 60,116 bytes, 1,324 free (82 more bytes than the
previous pass). Static SRAM is 3,527 bytes, another 8 saved, leaving 569 bytes
for stack. The peers left 165/162 bytes untouched in the stack test.
All level/music/SFX payloads are unchanged. Final program SHA256:
92a919dbf3920a6f995a4b360c0424adb17226d82f0b68a11bb5e530428589cb.
Evidence: build/adpcm/wall-strip-optimization-checks.json,
build/wall-strip-test/checks.json, build/render-bench/wall-strip-asm.json,
build/adpcm/three-mixer-checks.json and build/adpcm/uzenet-emulator-checks.json.
The updated local default/WOLFEX.UZE has not been published; the public
download remains the previously published build 4.

# Third local pass: wall patterns and isolation (October 27; included in build 5)

Game/WallPatterns.h stores finished alternating wall bytes in a 16-byte SRAM
table. It replaces the packed-wall renderer's two physical-bit lookups and
pattern-expansion branches per texel run. Renderer_drawStrip is kept out of
the large raster loop with noinline so its register lifetimes are independent
of descriptor batching, sprite rendering and HUD state. The inlined prototype
was slower in full scenes; the isolated version below is the retained result.
Tools/build.py --reference-wall-patterns --inline-wall-strip restores the
previous pattern-building/inlining choices for comparisons.

All 128 table cases across eight shading/polarity/vertical-offset combinations
passed against the existing physical-bit LUT. All 32 framebuffer views match
both previous assembly passes and the original C fixture. Wall-stage time fell
from 568,819 to 457,637 emulator cycles (19.55%). Combined scene preparation and
rasterization fell from 1,024,614 to 912,569 cycles (10.94%). Across all three
passes the reduction is 14.33% against C, corresponding to 16.72% renderer-only
throughput. This is a fixed emulator fixture, not a whole-game FPS measurement.

The final ROM passed direct UDP co-op, 23 matching state checkpoints, all three
respawn cases, staggered level loading and audio/SPI error checks. The linked
mixer passed 864 instruction timing cases. A prior diagnostic trace export hit
the test host's 15-second socket deadline; the final run used
WOLF_EMULATOR_API_TIMEOUT=60. This changes only the test API's wall-clock deadline,
not game timeouts or assertions. Asset payload SHA256 remains
153070f67b150d409b4d93925e0ba6de0d64196d051a8628778cf36845e06ed3.

Flash: 60,034 bytes, 1,406 free; 202 bytes saved against the preceding pass.
Static SRAM: 3,535 bytes, 16 saved; 561 bytes are available for stack, with
155/152 untouched in the two co-op test instances. Program SHA256:
57c04ebe63b7d82a37fb625245378d9ff60f18776d343feac63bb63ac699468e.
Evidence: build/adpcm/wall-pattern-optimization-checks.json,
build/render-bench/wall-patterns.json, build/wall-pattern-test/checks.json,
build/adpcm/three-mixer-checks.json and build/adpcm/uzenet-emulator-checks.json.
These changes are included in published build 5.

# Second local assembly pass: perspective projection (October 27; included in build 5)

Kernel/wolf_math.s now replaces the renderer's signed coordinate*111/depth
calculation with an exact AVR divider. It uses a 24-bit numerator, usually
skips its leading eight bits, and returns the full signed 32-bit quotient.
Near-plane depths remain valid, including depth one and results outside the
16-bit range. Division still truncates toward zero, matching C. The renderer's
wall casts and sprite clipping are unchanged. All registers used are
call-clobbered; r1 is restored and interrupts remain enabled. The saved sign
uses SREG.T, which the existing kernel interrupt prologue/epilogue preserves.
Tools/build.py --reference-projection restores the C projector. Use it together
with --reference-math to compare both passes against C implementations.

The compiled projector passed 54,413 arithmetic/ABI cases, covering positive
depths, signed coordinates, near-plane extremes and its 16/24-bit loop boundary.
It takes 227..357 cycles including RET; representative ordinary cases take
239..249 cycles versus 658..701 for the compiled C reference.

All 32 framebuffer views match both the preceding assembly pass and C reference.
Mean scene preparation is now 382,345 cycles, and rasterization 642,270 cycles.
Combined rendering cost is 1.88% below the first assembly pass and 3.81% below
the C reference; cumulative scene-preparation reduction is 11.63%. These fixed
emulator-fixture results include interrupts and do not establish whole-game FPS.
The final ROM passed 23 matching co-op state checkpoints, all three respawn
cases, staggered level loading, direct UDP and audio/SPI error checks. The mixer
also passed 864 instruction timing cases. Music and asset data are unchanged.

Flash: 60,236 bytes, 1,204 free (74 bytes more than the first assembly pass,
110 fewer than the current C reference). Static SRAM remains 3,551 bytes,
with 545 bytes for stack and 138 untouched in each tested peer.
Program SHA256:
2e00d716a798eb837840979fec5b87fdf42f61ea40a68df00b4d24e0d298614d.
Evidence: build/adpcm/projection-optimization-checks.json,
build/projection-test/checks.json, build/render-bench/assembly-projection.json,
build/adpcm/three-mixer-checks.json and build/adpcm/uzenet-emulator-checks.json.
The local bundle default/WOLFEX.UZE contains both assembly passes. It has not
been published; uzenet.us still serves the previously published build 4.

# First local assembly pass (October 27; included in build 5)

Wall, door and sprite coordinate transforms now use FixedMath_mulShift7 in
Game/FixedMath.h. Its AVR implementation computes only signed-product bits
7..22, retaining the original per-product arithmetic rounding and 16-bit result.
The isolated compiled helper takes 25 cycles including RET versus 99 for the
C reference. It preserves the AVR calling convention and restores r1 to zero.
No interrupt masking is added. Host builds retain the C implementation;
Tools/build.py --reference-math selects it for native AVR comparisons.

The final 32-view emulator fixture is byte-for-byte identical to the C reference.
Mean scene preparation fell from 432,675 to 404,114 emulator cycles (6.60%).
Combined scene preparation and rasterization fell from 1,065,167 to 1,044,241
cycles (1.96%, about 2.00% renderer throughput gain). These figures include
interrupt costs and cover this fixed fixture, not whole-game FPS or hardware.
The fixture now restores the crosshair's separate render-phase byte so its
animation cannot cause false pixel differences between builds.

Two native emulators passed 23 matching world-state checkpoints, individual and
simultaneous respawns, staggered level loading and direct UDP routing. Audio/SPI
error and underrun checks passed. The linked ADPCM mixer passed 864 timing cases;
UART and scanout timing regressions also passed during this optimization pass.
The arithmetic instruction test covers 155,441 signed cases and ABI preservation.

Flash is 60,162 bytes, leaving 1,278 bytes; this saves 184 bytes against the
current C reference. Static SRAM remains 3,551 bytes, with 545 bytes allocated
for stack and 138 untouched in each tested peer. Existing networking changes
since the published release are included in both reference and assembly builds.
The wall-span mask assembly experiments were discarded because their register
pressure increased full-scene cost despite faster isolated instruction tests.

Evidence: build/adpcm/assembly-optimization-checks.json,
build/render-bench/{baseline,assembly-final}.json,
build/fixed-math-test/checks.json and build/adpcm/uzenet-emulator-checks.json.
Final program SHA256:
bbb250ed89efc70a575a1c479de1b34829a6318d97c7694cedda1fa76679505d.
These changes are included in published build 5.

# Build 4 published: camera prediction and XOR crosshair

Published October 26, 2026, including the final plain 5x5 XOR crosshair that
alternates every rendered gameplay frame without a glyph background. The exact
release passed local UzeNet, live uzenet.us and link-cable regressions, each with
23 matching state checkpoints, all three respawn cases and next-floor loading.
Audio and SPI error checks passed. Assets are unchanged.

The public download was downloaded again and matched all 56,214,016 bytes by
SHA256: 90f9753cd1e841ac8bffba9e01178eaf7288ef2a52955e0d1c27c36cb955c9b3.
Program SHA256: 58df632dbdc0f878d51a06e70fc68cad8e039e6ca9dbc2342a5d970b6907df43.
Flash: 59,918 bytes, 1,522 free. Static SRAM: 3,550 bytes, 546 stack allocation.
Release evidence is under build/release-v4/, including public-download-verification.json.
Both consoles must use build 4.

## Earlier build 4 development validation (before the crosshair change)

Ported the responsiveness approach from CatacombsOfTheDamned/UzeNet.c and its
main loop: replay pending local movement on a temporary player copy, render
while the shared simulation waits, and consume a late grant during the remaining
frame interval. The camera previews at most the fixed two-step delay, one
outstanding sample and one current sample. It never accumulates speculative
movement indefinitely during a stall. Weapons, pickups, doors, RNG and world
updates still run only on confirmed inputs. Local/remote canonical player state
is never replaced with the camera copy.

The input queue uses spare bytes in the existing shared network workspace.
Retries finish encoding before a reply is consumed or retired at a level fence.
The existing build 3 startup, 115200 runtime baud, direct/relay UDP transport,
respawns and two-step delay are retained. No audio or asset payload was changed.

Two real emulators and a local Room TLS/UDP server passed direct peer routing,
matching canonical state, all three respawn cases, and staggered next-floor
loading. Camera-state turn response was first detected at 6 video fields in all
three trials (about 100 ms at 60 Hz), sampled every two fields. This measures
renderer view state, not displayed pixels or network RTT; no 100 ms preview
timer exists. Controller state is sampled once per main-loop iteration before
simulation and scene preparation, so rendering/input cadence still matters.
Confirmed response measured 16, 14, 14 fields. Build 3's saved
baseline measured confirmed response at 16, 16, 14 fields. This is an improvement
to visible input response, not a claim of increased shared simulation throughput.
The final 120-second single-player stress test had no audio underruns or faults.
The two-emulator link-cable regression also passed, including respawns and
next-floor loading.

Flash is 59,798 bytes (1,642 free); static SRAM remains 3,549 bytes (547 stack
allocation). The network test left 141/143 stack bytes untouched. Evidence is in
build/adpcm/uzenet-emulator-checks.json and game-emulator-checks.json. The full
bundle is default/WOLFEX.UZE. At this point build 4 was unpublished. On October 26 the
four existing development identities were downloaded from the account page,
and two emulator profiles were restored outside the repository under
C:/Users/lwebe/.uzenet-test-profiles. The previous missing-certificate failure is
resolved. The live uzenet.us regression passed matching state, all three respawn
cases, staggered next-floor loading, and audio/SPI error checks. This run used
UDP relay fallback (direct=0, peer_rx=0); it does not verify public direct-peer
routing. Camera-state response remained 6/6/6 fields, while confirmed response
was 18/22/20 fields. Evidence: build/adpcm/uzenet-live-checks.json, program SHA256
cb84dec283aed901177e79a3f7a282654b6fe83a9a1151b500b6239ed5d437bd.
The published build at that point was 3; the final build 4 release is recorded above.

# Build 3: connection recovery, input pacing and co-op respawn

Build 3 resets the ESP with PA7 released before restoring its saved connection.
It checks AT replies at 9600, retries at 115200 if necessary, verifies the runtime
baud and waits for the transparent-send prompt. A failed baud check or tunnel
startup reports an error instead of proceeding into binary matchmaking.

Inputs use a fixed two-step delay and no prediction. After a granted simulation
step completes, the next sample is submitted before rendering. While waiting for
an input reply, the main loop services audio/UART once per video field without
redrawing the unchanged scene. Loading/results still fence the same agreed frame;
no speculative step or acknowledgement crosses a level boundary.

Dead co-op players respawn independently after 45 agreed simulation steps, at
their canonical starting positions. Their health and weapon loadout reset, keys
and progress remain, and lives decrement without wrapping below zero. The world,
network frame counter, survivor and music are not reset. Simultaneous deaths use
the same canonical player order on both peers. Both players' per-level statistics
reset when entering a new level, preventing a camera-dependent mismatch after
either has earned kills, secrets or treasure. Single-player behavior is unchanged.

The full bundled asset payload and emulator loading-speed hints are retained.
The current output is `default/WOLFEX.UZE`; both peers need build 3.
Published on 2026-10-24 as catalog entry 10:
https://uzenet.us/api/roms/10/download. The complete 56,214,016-byte public download
matched SHA256 `afb4da387df475e53114779574b131c479e19ea85c5f0fe61e455cbe3898800b`.
Builds 1 and 2 remain in release history. The staging files and database backup
are in `/home/ubuntu/releases/wolfenduino-20261024-v3`.
No server service restart was required. Verification is recorded in
`build/release-v3/public-download-verification.json`.

Run `Tools/check_uzenet_local.py` under Linux/WSL with `CUZEBOX` set to an
API-enabled native emulator. It compiles the current Room server with isolated
test identities and temporary TLS certificates, exercises both startup baud
rates, checks equal canonical state, measures input response in video fields,
and tests individual/simultaneous respawns and staggered level loading.
No production credentials or public server are used. `Tools/check_link_emulator.py`
also runs the link-cable regression when `WOLF_UZENET_TEST` is unset.

Validation: both transports passed 23 matching canonical player/world checkpoints,
all three respawn cases, and next-floor loading. UzeNet also passed a ten-second
stagger at the results screen and mixed 9600/115200 startup rates. Both UARTs
finished at 115200 with no overruns or receive errors; audio and SPI checks passed.
The three local UzeNet turn-response probes took 16, 16 and 14 video fields
(about 233–267 ms at 60 Hz). These are native-emulator loopback measurements,
not a browser, hardware or Internet latency guarantee. The observed untouched
stack was 193 bytes for UzeNet and 195 bytes for Link Cable.
The 192 linked-instruction UART cases and gameplay/campaign/pacing checks passed.
Evidence: `build/adpcm/network-respawn-validation.json` and the per-transport
reports beside it. Flash is 59,374 bytes; static SRAM is 3,549 bytes.

Earlier published-release evidence follows.

# UDP firmware migration — 2026-10-24, build 2

Published as catalog entry 10, build 2: https://uzenet.us/api/roms/10/download. The full anonymous public download matched the tested SHA256. Build 1 remains in release history; staging and database backup are in /home/ubuntu/releases/wolfenduino-20261024-v2. No server service restart was required. Link-cable regression and the final 120-second single-player audio stress test also passed.

The AVR uses the custom firmware UART-v4 endpoint. The ESP owns certificate-authenticated Room setup, authenticated UDP peer discovery, redundancy and relay fallback. Both consoles require provisioned UART-v4 firmware and build 2. Legacy AT/TCP game transport is no longer supported by this build; link-cable mode remains separate.

Boot baud is exactly 9600. After fixed transparent-mode escape guards, the game issues a volatile AT+UART_CUR switch to 115200 and resumes the provisioned connection with AT+CIPSEND before PA7 entry. There is no baud detection, alternate boot rate, or persistent baud write. Startup validates the UART-v4 ENTERED response and its 13-byte PA7 tail; the existing 64-byte RX and 16-byte TX rings are reused.

Each simulation exchange carries two input bytes per player. A normal UART request is 8 bytes and its two-player reply is 10 bytes including framing/CRC, before escaping. Delay is four frames, redundancy is enabled, and prediction is disabled. Loading uses firmware barriers, including retirement of replies already in flight at a level boundary. Firmware barrier deadlines apply while waiting for the other player's results/loading screen.

Live verification against uzenet.us: 336 gameplay steps, 12 matching state checkpoints, then floor 2 at tick 14. One player waited 600 VSync fields on results before proceeding. Both UARTs reported 115200 and zero overruns/errors; music/SFX and SPI checks passed. Observed untouched stack was 203 bytes on both consoles. This connection used UDP relay fallback: peer probes were transmitted but no direct peer replies arrived. No direct Internet latency improvement is claimed.

Separately, custom-firmware/tests/test_direct_e2e.py passed all eight real loopback TLS/UDP scenarios: direct, mixed, blocked/relay, multi-local, redundancy, packet loss, route recovery and source-port rebinding. These simulate filtering and latency; they do not establish physical-device or Internet NAT coverage. Ubuntu's OpenSSL 1.1 build needed the compile alias SSL_get1_peer_certificate=SSL_get_peer_certificate.

Flash: 58,584 bytes (2,856 free); static SRAM: 3,544 bytes (552 stack allocation). Compared with build 1 this saves 2,826 flash bytes and 12 static SRAM bytes. The full asset payload is unchanged: 60 levels, 23 music slots and digitized ADPCM effects. No streaming audio was added.

Release SHA256: 38471c940eb914896cd0b0a8262c4914807d55631525e0c3943c30b8f1a4ba49.
Evidence: build/adpcm/uzenet-live-checks.json, udp-direct-tests.log, game-emulator-checks.json and memory.json. Reproduce live tests with Tools/build_uzenet_emulator.py and the environment described below; use the resulting build/uzenet-v4-emulator/cuzebox. Emulator diagnostics report actual direct/relay routing. Physical hardware and direct sessions across separate Internet connections remain unverified.

The earlier build 1 verification and development history follow.

# Published release verification — 2026-10-23

Published in the uzenet.us official catalog as entry 10, build 1:
https://uzenet.us/api/roms/10/download
The anonymous public download was fetched and its full SHA256 matched the tested
release. Server staging and database backup remain in
/home/ubuntu/releases/wolfenduino-20261023-v1. No service restart was needed.

Build 1 changes the default hostname to uzenet.us and uses certificate-only
login when no legacy EEPROM code is configured. Boot baud stays strictly 9600;
runtime is 38400. The normal probe is now 14 bytes; a saved legacy code makes
it 22 bytes. Gameplay inputs remain 3 bytes upstream and 4 downstream.

The release WOLFEX.UZE bundles the unchanged full PAK at byte 65536. Keep that
filename in the SD root. Header dependency length and FF program padding follow
the official catalog format. No separate PAK is needed on the card.

Two AVR emulators connected directly to uzenet.us with provisioned client
certificates and server certificate verification. Both completed 574 simulation
ticks and 12 matching state checkpoints, then started floor 2 after one player
waited on results for 600 VSync fields. The completion event was injected in
both emulators; ordinary menu input and loading barriers handled the transition.
No UART overruns, audio underruns, network errors, or SPI faults were detected.
Observed untouched stack: 137/132 bytes. The test uses debugger state inspection
and sustained scripted movement/firing, not a complete human playthrough.

Let the emulators run through TLS setup without pausing for debugger inspection:
the server handshake deadline can expire while a debugger holds a peer stopped.
No TLS verification was disabled and no network packets were proxied/injected.

Evidence: build/adpcm/uzenet-live-checks.json. Reproduce under WSL Ubuntu with
WOLF_UZENET_TEST=1, WOLF_UZENET_LIVE=1, WOLF_UZENET_STAGGER=1,
WOLF_UZENET_PROFILES pointing to a directory containing player-1/config.cfg and
player-2/config.cfg with separately provisioned TLS profiles, and CUZEBOX pointing
to the private Linux emulator, then run Tools/check_link_emulator.py.

Flash: 61,410 bytes (30 free). Static SRAM: 3,556 bytes (540 allocated to stack).
Application SHA256: b1dc1a3054349f42e22534d23bc3806fa63f7969108cf7629ff64b7a4bf73cb6
Release SHA256: b9d5a951db4235e34289880fa793b316ee1693b85e17bf2ad0cdfcaaa43ebc5a
Release size: 56,214,016 bytes. Asset SHA256 remains
153070f67b150d409b4d93925e0ba6de0d64196d051a8628778cf36845e06ed3.
Physical hardware, separate networks, and extended sessions remain unverified.

Earlier development notes follow (their sizes/status refer to older builds).

# WolfenduinoFX link cable and UzeNet integration

This branch ports the compact Catacombs of the Damned lockstep transports into
WolfenduinoFX and connects them to WolfenduinoFX's existing two-player world
simulation.

## Game menu

`NEW GAME` now opens:

- `LOCAL GAME`
- `LINK CABLE` when `WITH_SERIAL_LINK=1`
- `UZENET` when `WITH_UZENET=1`

After choosing the transport, each player chooses a difficulty from the normal
skill menu. During matchmaking the selection is exchanged through a temporary
lockstep barrier; canonical player 1's selection becomes the shared difficulty
on both consoles. The match also negotiates canonical player slots and a shared
random seed before loading floor 1.

## Build profiles

The normal configuration enables both transports:

```sh
cd default
make clean
make
```

Convenience targets always clean first so stale objects cannot retain another
transport configuration:

```sh
make network-link    # direct link only
make network-uzenet  # UzeNet only
make network-both    # both menu choices
```

Equivalent explicit options are:

```sh
make clean && make WITH_SERIAL_LINK=1 WITH_UZENET=0
make clean && make WITH_SERIAL_LINK=0 WITH_UZENET=1
make clean && make WITH_SERIAL_LINK=1 WITH_UZENET=1
```

Game sources use `-fshort-enums`; kernel sources do not. The direct-link input
ring defaults to four entries with one frame of input delay, reducing its shared
workspace from CotD's 118 bytes to 86 bytes.

WolfenduinoFX was already close to the ATmega644 flash/SRAM limits before this
integration. Measure the actual `avr-size` result in the full Uzebox tree. If the
combined build is too large, the transport-specific targets retain both source
implementations while producing a smaller ROM with only the requested transport.

## Direct link behavior

The direct cable path uses CotD's UART lockstep protocol:

- automatic peer discovery and player-slot election
- shared 16-bit RNG seed exchange
- pre-level difficulty exchange with canonical player 1 authoritative
- explicit synchronization and connection-settle phases
- one-frame delayed input exchange
- level-ready barrier after each floor load
- packet checksum, framing recovery, acknowledgements, and retransmission
- gameplay timeout to a `LINK LOST` screen

WolfenduinoFX controller input is 16 bits. It is carried without changing the
CotD wire packet: the low controller byte uses the protocol's `input` field and
the high controller byte uses its signed `turn` byte. Reconstruction casts the
turn byte back to `uint8_t`, preserving all 16 controller bits.

The four-entry ring was regression-tested between two host copies for 70,000
synchronized ticks, including 16-bit frame wrap, dropped packets, dropped bytes,
corruption, duplicates, staggered reconnect, and staggered level loading.

## UzeNet behavior

The UzeNet path retains CotD's compact ESP8266 client and server protocol:

- SSL connection to TCP port 34567
- default host `uzenet.ddns.net`
- ROM identifier `WOLF3DFX`
- automatic room matchmaking
- server-assigned canonical slot and shared seed
- pre-level difficulty exchange with canonical player 1 authoritative
- four-frame online input delay and compact batching
- level-ready barrier and shutdown handling

UzeNet requires SPI RAM and an ESP8266 using the UzeNet-compatible AT setup.
Persistent settings use the same EEPROM blocks as CotD:

- block `0x1001`: hostname, up to 29 printable bytes plus terminator
- block `0x1002`: eight ASCII digits for the UzeNet device code

An absent/invalid hostname falls back to `uzenet.ddns.net`. An absent/invalid
code becomes `00000000`.

The transient queues use SPI RAM bank 0 at:

```text
0xbf00  30-byte hostname slot
0xbf20  outgoing input queue
0xbf30  remote input queue
0xbf40  local-delay input queue
```

These addresses sit below WolfenduinoFX's music allocation. SPI accesses use
`WolfSpi_readEx()` / `WolfSpi_writeEx()` with dedicated network diagnostic IDs.

## Deterministic simulation changes

Both machines now process the same canonical player order regardless of which
player is local:

1. canonical player 0
2. canonical player 1
3. map, actors, projectiles, and doors

The local camera still follows the locally owned player. Actor target ties,
projectile-player collision order, actor score ownership, and generic actor door
opening now use canonical slots so local/remote identity cannot change gameplay.
A shared seed initializes WolfenduinoFX's RNG before level generation.

The existing stable object-ID ordering and union-of-both-players activation model
remain in use. These are required for lockstep when players occupy different map
regions.

## Current network rules and limitations

- Either player can finish a floor.
- Death/restart is currently a shared-match event using canonical player 0's
  life counter; both life counters are mirrored on restart.
- Local pause is disabled during network play because synchronized pause/resume
  messages have not been added.
- The dedicated automap remains local UI state and is not transmitted.
- There is no periodic state checksum, state dump, or mid-match resynchronizer.
  A peer that stops producing synchronized input eventually reaches `LINK LOST`.
- This sandbox did not contain the Uzebox kernel or AVR GCC toolchain, so the
  final AVR link, cycle timing, `.uze` size, and static SRAM/stack margin must be
  verified in the normal `/mnt/c/uzebox-master` build tree.

## EX TCP cable emulator test (2026-10-23)

The current EX ROM was tested using two separate CUzeBox processes, a localhost
TCP server/client serial cable, and the normal LINK CABLE menu callbacks.
The harness explicitly selects SERIAL_SET ROUTE 5 after loading the ROM because
the emulator's per-game UZE-hint route otherwise resolves to disconnected.
Run `python Tools/check_link_emulator.py` to reproduce.

Result: **blocked before matchmaking; not a working co-op validation**. Both TCP
endpoints connect, but both game UART transmit rings reach head 15 / tail 0;
receive heads and tails remain zero. Socket transmit/receive byte counts remain
zero, and both games stay in connection phase 0 with network tick 0. The full
initial attempt remained there for 3,600 video fields; a repeat detects the
same no-transmission condition after six seconds. SPI/audio diagnostics remain
clear.

The stock kernel services UART rings inside `soundMixerInline.s` and
`soundMixerVsync.s`. EX's replacement `Kernel/mixer/wolf_adpcm.s` does not include
that UART service. The foreground SerialLink code queues bytes but enables no
UART interrupt to drain them. The transport-only host tests above therefore do
not establish that this ADPCM firmware can communicate.

Restoring bounded UART TX/RX servicing without disturbing the scanline/audio
cycle contract is required before testing shared gameplay, determinism, and
floor transitions. Neither hardware co-op nor those later emulator stages
passed this test. No firmware or PAK changes were made during this investigation.
Report: `build/adpcm/link-emulator-checks.json`.
ROM payload SHA-256:
`cc687c14bbab7b2bdf1cf018d9dfdfb8ab7b6005e72c4cce6a1bdac7a245a320`.


## UART restoration and linked EX verification

The subsequent EX build restores UART service independently of the ADPCM
mixer. `WolfUart_poll` uses the stock RX-priority UART2 ring logic: 29 cycles
plus a four-cycle return. Its 37-cycle CALL/return cost replaces blank-time
padding after each visible line in both solid and alternating-line modes.
The common ISR tail also polls during non-rendering lines and vertical blank,
preserving the interrupted registers. The audio decoder remains 240 cycles,
with its sync edge unchanged. Pixel positions and 1,820-cycle line periods
remain unchanged.

Connection startup now mixes the VSync counter into peer-election entropy to
avoid identical emulator power-on seeds repeatedly selecting the same token.
The two-instance test deliberately staggers power-on/menu timing by 17 fields.
The test also found and fixed a pre-existing spawn mismatch: canonical player
2 now takes the adjacent spawn on both peers, regardless of the local camera.

To make room in flash, six repeated weapon-resource loading blocks became a
small PROGMEM destination/capacity table and loop; all six resources and their
bounds checks remain. Redundant serial queue checks were removed where the
following read/send function already checks emptiness/fullness.

Two independent CUzeBox processes connected through localhost TCP serial,
using ordinary link/skill menu callbacks. They negotiated complementary player
slots and the same seed, then ran moving/firing gameplay through tick 391.
Twelve aligned checkpoints matched both canonical player structures and the
20 KiB SPI world-state region covering actors, items, doors and cell maps.
The test injected a shared floor-completion event, then used normal menu
inputs and level loading to verify the next-floor ready barrier and another
matching checkpoint at tick 11. This tests transition handling, not navigation
to a physical exit switch. Endpoints exchanged 3,999 and 4,339 bytes respectively.
No SPI faults, audio underruns or network errors occurred.

The linked-instruction UART tests cover 192 combinations of data readiness,
ring positions and queue lengths, including wrapping, RX priority and entry
with a nonzero AVR zero register. The ISR-tail checks also verify register
restoration. Audio and video timing tests remain required; physical hardware,
long sessions, Internet TCP impairments and ESP/UzeNet have not been verified.

Current ROM: 61,402 bytes (38 free), 3,556 bytes static SRAM. PAK v4 is unchanged.
ROM payload SHA-256:
`db63b864aa7691ae0c4ea05cbd569dbaabe56e76045dc92a2f2d11c3f6d3ac08`.
Reproduce with `Tools/test_uart.py`, `Tools/test_scanout.py`, `Tools/test_audio.py`
and `Tools/check_link_emulator.py`. The two-instance harness selects TCP serial
explicitly after ROM load; it does not use a host-side input-exchange proxy.

Final single-player regression on this ROM passed 3,706 gameplay video fields,
all 102 SFX lane cases, both gun cadence checks (29/58 shots per five seconds),
safe display swaps, solid automap/pause, death palette/effect, and far-wall
fixtures. No SPI faults or audio underruns occurred; observed untouched stack
margin was 139 bytes. The 192-case UART instruction test also passed ISR-tail
register restoration, and full/fast scanout still starts pixels at cycle 2,151
with 11-cycle pixel spacing and 1,820-cycle scanlines.
# EX UzeNet ESP/TLS verification (2026-10-23)

This supersedes the earlier UzeNet status notes in this file. The game boots the ESP at
**9600 baud only**, then explicitly requests **38400 baud, 8N1** with
`AT+UART_CUR`. It does not guess or fall back to other boot rates. Configure the
module's saved boot baud and Wi-Fi before launching the game.

The 64-byte AVR RX ring is unchanged. At 115200, combined ESP acknowledgements
and input relays produced bursts of at least 76 bytes, losing `SEND OK` while the
foreground was occupied. The lower runtime rate, networking in frame waits and
renderer service points, and networking between asset-copy chunks prevent the
observed stalls without enlarging SRAM buffers or changing the audio ISR.
UART configuration now follows release of the ESP reset pin.

Binary payload sizes remain: login/probe 22 bytes; ready request 3; match-start
reply 6; input 3 upstream / 4 downstream; input batches up to 21 upstream;
level-ready 1 upstream / 2 downstream. AT commands, acknowledgements and `+IPD`
headers are additional UART traffic. The ROM header now advertises ESP8266 and
selects the ESP route for automatic emulator hints; select TCP SERIAL explicitly
when testing a cable.

**Server update required:** `C:/uzenet-server-pass54/uzenet-room/uzenet-room-server.c`
now switches accepted TLS sessions to nonblocking I/O after the handshake and
serializes SSL operations/error queries per connection. The previous blocking
read timeout could become fatal `SSL_ERROR_SYSCALL` / `EAGAIN` during loading;
simply retrying that failed SSL operation did not restore traffic. Reads now
normalize retryable TLS results to EAGAIN for the existing polling loops.
These changes have only been run locally, not deployed to the public service.

Tests use two real CUzeBox AVR instances, their ESP-AT interfaces, and the actual
room server compiled from that source. `Tools/local_uzenet_server.py` changes only
the test server's port, bind addresses and runtime paths, and supplies two
synthetic identities; it does not install a service or use account credentials.
`Tools/test_uzenet_server.py` checks TLS matchmaking, a two-second idle pause,
2,000 input relays, split commands, and disconnect notification.

The two-console test checks canonical players plus 20 KiB of world state at 12
checkpoints, moving/firing, and next-floor loading. Setting
`WOLF_UZENET_STAGGER=1` leaves one console on the results screen while the other
loads and waits on the next floor. Completion is injected on both consoles to
exercise results/loading; the test does not walk to the exit switch.
Audio/music underruns, SPI faults and network errors must remain zero.

Reproduce in WSL (the available working distribution for this run was Ubuntu):

```sh
python3 Tools/build_uzenet_emulator.py
# Keep this running in a separate terminal:
python3 Tools/local_uzenet_server.py
# In the game directory:
python3 Tools/test_uzenet_server.py
WOLF_UZENET_TEST=1 WOLF_UZENET_STAGGER=1 \
CUZEBOX="$PWD/build/uzenet-emulator/cuzebox" \
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
python3 Tools/check_link_emulator.py
```

The private emulator build honors the configured `Baud` divisor, includes the
current source's TLS handshake timing fix, and applies two headless build fixes
for older SDL. Shared emulator source is untouched. Reports are written to
`build/adpcm/uzenet-emulator-checks.json` and `build/adpcm/uzenet-check/`.
Physical ESP hardware, public-server deployment, Internet jitter and extended
campaign sessions remain unverified.


Final UzeNet-tested payload SHA256:
`d75513a3ccd1c427967563aec9921beab6b1c327f2c1aaa0cdaf432ab1c79d64`.
Flash: 61,356 bytes (84 free); static SRAM: 3,556 bytes (540 allocated to stack).
The two peers retained 137/133 untouched stack bytes through boot, connection,
gameplay and staggered next-floor loading. The final run reached common tick
437, then common tick 26 on the next floor, with 12 matching state checkpoints.
Single-player stress retained 135 untouched stack bytes; all 102 SFX cases and
the 864-case three-lane mixer timing test passed. PAK v4 is unchanged.
The final TCP cable regression also passed all gameplay/state/next-floor checks,
with 133 untouched stack bytes on each peer.
# Public Room TLS deployment (2026-10-24 UTC)

The relevant TLS correction is now deployed on uzenet.us. Its newer Room server
already had nonblocking I/O and serialized SSL access; the deployed change clears
the OpenSSL error queue before each read/write. The old pass54 server was not
uploaded. Certificate/revocation and multiplayer relay regressions passed, and
the public health endpoint reports services online. A previous-binary rollback
copy is retained in /home/ubuntu/releases/wolf-tls-20261024/room-before.

This does not establish Wolfenduino public-server compatibility: its prior
emulator tests used pass54, and its default hostname is still uzenet.ddns.net
(overridable through EEPROM). No ROM or game assets were published by this
server-only deployment. See ../../build/wolf-tls-deploy/DEPLOYMENT.md.



### Build 6: alternating black scanlines (published)

Fast gameplay shifts all 64 lit rows down one physical TV line on alternate
video frames, using the existing FIELD bit. A leading blank-line sentinel and
129-line hook window preserve the final logical row. The fast row setup saves
exactly the five cycles spent testing that sentinel, preserving horizontal
pixel alignment, 11-cycle pixels, and 1820-cycle HSYNC/audio cadence. The trailing
black line still returns CPU time to gameplay. Full scanout and the one-line
loading display are unchanged. No extra SRAM; 60,688 flash bytes (752 free).

Tools/test_scanout.py checks four consecutive alternating video frames against
the full renderer: every source pixel, both vertical phases, all foreground
registers, empty stack, field toggling, pixel and sync timing, buffer swaps,
and the one-line loader. The three-channel audio mixer passes all 864 cases.
This retains the half-line scanout approach; it adds no logical resolution and
may show vertical shimmer on a physical display.

The current binary (program SHA256
`8c8011697270d6e1c3e3e846e9503930c0f257f278e0526120eca964600905e4`)
also passes 40 seconds of gameplay with two doors, 14 observed SFX positions,
zero music/SFX underruns, and 173 untouched stack bytes. Video checks pass 12
safe buffer swaps, solid automap/pause, death palette fading, and palette restore.
Evidence: build/adpcm/scanout-checks.json, game-emulator-checks.json, and
three-mixer-checks.json. No new hardware or network validation is claimed.
