# UzeDuke

## Pass 53: renderer hot-path + flash cleanup

Pass 53 keeps Pass 52 rendering behavior but removes avoidable AVR work. E1L1's 178 inner-loop ordering hints are now represented as 22 contiguous runs instead of a 233-byte per-wall bitset. The runs cost 66 bytes, and each complex sector's run-start offset is folded into the otherwise-unused high bits of `build_complex_sector_ids`, so there is no separate offset table. This saves 167 bytes of generated gameplay/projection data versus Pass 52.

While preparing a visible sector, INNER status is expanded sequentially and cached in the spare high bit of each existing depth-list link byte. Same-bin overlap ordering therefore no longer rereads a PROGMEM bitset for every comparison and uses no additional SRAM.

The Build wall hot path now reuses the wall metadata already loaded for rendering, uses a constant-time closing vertex for ordinary one-loop sectors, reads a back sector's floor/ceiling directly from its two packed height bytes, and reads its mover nibble once for either door or elevator behavior. This removes a duplicate two-byte wall-meta read per rendered wall and three unnecessary PROGMEM-byte reads from the common two-sided-wall height/mover path.

Impact/explosion puffs are stationary. Their sector is now resolved once when spawned and cleared when the effect expires instead of running up to six Build point-in-sector searches on every rendered frame. This particularly reduces the residual cost immediately after shotgun/plasma/rocket impacts.

Pass 52's exact overlapping-inner-loop depth comparison, Pass 49 camera/viewscreen/SFX work, Pass 50 empty-weapon fallback, fast portal-walk hitscan, elevators, vertical doors, jetpack/medipack inventory, and normal AVR Program/Data size output remain.

## Pass 45: mirror entities, tighter window/vent tuck, Jetpack + Medipack inventory

Pass 45 corrects a Pass 44 map interpretation error: Duke tile 560 is MIRROR, not a bathroom vent texture. Both E1L1 mirror wall pairs remain portal-connected to Duke's prebuilt mirrored dummy rooms for rendering, but the mirror plane is solid to player collision and hitscan again. When a mirror dummy sector is visible, UzeDuke reflects the small runtime entity lists (players, projectiles and impact puffs) across the mirror plane and draws the reflected copies. This does not rerender the world a second time and adds no mirror framebuffer. Static Duke actor sprites are still not imported, so only entities that UzeDuke already simulates can currently appear in a mirror.

The Build collision tuck is made more permissive for the outside-theater window and low passages: airborne height is 4, automatic low-clearance height is 3, and airborne/low-room collision radius is 4 world units while normal standing radius remains 8. The theater sill transition sector is only four world units deep in the original E1L1 geometry, so retaining the standing-radius circle while airborne could reject the route even when the jump was vertically high enough. The low-room camera is lowered accordingly.

Solo START now opens a deliberately minimal inventory. It contains only JETPACK and MEDIPACK. UP/DOWN chooses an item, A toggles the jetpack or applies as much portable medipack charge as needed, and B or START closes the menu. In the current TEST_LOADOUT build both begin full. With the jetpack active, X rises and Y descends; Y does not cycle weapons while flying. Fuel drains slowly while active. This inventory is currently practice/solo-only so it does not disturb the two-byte deterministic link protocol.

The E1L1 exit-switch approach was also checked in the source map. Its final walkway/bridge sectors (110/111/112/113) are ordinary static geometry (lotag 0), so this level does not require a general Build moving/stretching bridge implementation to reach the finish. If that bridge is visually absent, it is another wireframe ordering/visibility issue rather than an unsupported moving-sector mechanic; the jetpack also provides a useful temporary route for testing.

Pass 44's simple lotag-17 elevators, verticalized swing doors, removed bathroom stall leaves, fast Pass 37/38 renderer/hitscan, SRAM reductions, and normal AVR Program/Data size output remain.

## Pass 44: simple elevators, auto-crouch, bathroom cleanup

Pass 44 keeps the fast Pass 37/38 sector renderer and Pass 43's 4-world-unit gameplay geometry. E1L1's two sector-lotag-17 movers are now supported as deliberately simple floor elevators. USE toggles each floor between the lowest and highest adjacent floor level; a player standing on the sector rides it. Sector 55 travels -4 ↔ 12 and sector 302 travels -4 ↔ 16. No arbitrary Build moving-sector system is added.

SE11 swing doors remain simplified as fixed-XY Doom-style vertical up doors, except the bathroom stall leaves (hitags 193 and 194). Those two are removed entirely for gameplay: their floor and ceiling are matched to the surrounding bathroom sector so they cannot leave short raised blockers.

Pass 44 introduced the first automatic low-clearance crouch. Pass 45 supersedes its exact capsule dimensions after hardware testing.

Historical note: Pass 44 incorrectly identified tile 560 as a vent cover. Pass 45 corrects this: tile 560 is MIRROR and the mirror is solid to gameplay while its dummy room is retained for reflected rendering.

All other Pass 43 behavior remains, including the higher theater-window jump, one-way start-shaft transporter, max test loadout, bots-off default, fast portal-walk hitscan, and normal AVR Program/Data size output.

## Pass 43: high-precision Build collision, vertical Duke doors, air tuck

Pass 43 keeps the fast Pass 37/38 sector renderer. The slower render-only BSP experiment is disabled for E1L1. The Build wall record remains four bytes, but slope/sky state now comes solely from the existing sector table, allowing wall coordinates to use signed X11/Y11. Gameplay collision and point-location therefore use a 4-world-unit grid while rendering stays on the faster 8-unit grid. This is important for E1L1's very thin theater door/window structures.

All 11 SE11 swing-door leaves are converted to seven shared Doom-style vertical door groups. Leaves sharing a Duke hitag share one ceiling state; theater sectors 145/146 therefore rise together instead of rotating or meeting in the middle. All groups remain open after activation.

Duke's standing collision height is 7 units and its automatic airborne collision height is 5 units. The jump velocity remains 704. This makes the outside-theater route practical: sector 301 is 20 units below the 8-unit-high sector-243 sill, then sector 244 provides a floor at 16 and sector 245 is an ordinary +3 step. Point-location now tests full world coordinates rather than quantizing the player point down to the compact geometry cell.

The renderer also skips traversal into 25 terminal island sectors whose walls all return to one containing sector. The containing loop already draws their physical boundaries, so re-entering those sectors only redrew the same edges in reverse order. This specifically covers crate sector 261, dumpster-center sector 184, and the SE11 leaf sectors while preserving entity rendering for those sectors.

Pass 42's SRAM reductions and normal `avr-size -C --mcu=atmega644` Program/Data summary remain.


## Pass 42 SRAM-safe test build

Pass 42 keeps the fast Pass 38 sector renderer and reduces permanent SRAM pressure.
Botless builds allocate two player slots (local + direct-link peer), Build view-cache
coordinates are packed 12+12 bits into three bytes, the portal queue is 24 entries,
Build puffs are reduced to six, and the redundant projectile-sector cache is gone.
The direct-link input ring defaults to four entries and the kernel UART RX buffer to
32 bytes; use `LINK_RING=8` when deliberately stress-testing the older larger retry
window.

Every successful ELF link now immediately prints the standard Uzebox `avr-size -C`
Program/Data report. This happens before the 61,440-byte `.uze` packing guard, so an
over-size ROM still reports its real flash and SRAM figures. A warning is also printed
when static Data exceeds 3584 bytes, leaving less than 512 bytes for the AVR stack.

# UzeDuke Pass 41

Pass 41 restores the fast sector/portal renderer as the default (`BSP=0`).
The experimental render BSP remains available with `BSP=1`.

Build-only player physics now use an 8-world-unit collision radius (matching
E1L1 APLAYER `clipdist=32` after the project's scale), a 7-unit collision
height, and jump velocity 704.  This makes the converted theater swing doors
traversable and gives enough vertical reach for the original outside-theater
window route into the room behind the movie screen.

The Pass 38 portal-walk hitscan remains enabled.
# UzeDuke — Uzebox Mode 23 wireframe Duke prototype, pass 40


Pass 40 fixes Pass 39's ATmega644 SRAM overflow without removing the render-only BSP. Pass 39 permanently reserved a 64-entry PVS sector-state array (320 bytes), a 61-vertex transformed-sector cache (244 bytes), and a 64-entry 16-bit BSP traversal stack (128 bytes). The PVS and its transformed-vertex cache are only needed before the new frame is cleared, so Pass 40 borrows 628 bytes of the already-allocated 1 KiB Mode 23 draw buffer before `ArduboyClear()`, exactly like the existing bot-navigation scratch technique. Only the compact sector/range/node visibility bitsets survive into rendering.

The generated E1L1 BSP has a conservative worst-case iterative traversal stack requirement of 22 entries, so the permanent traversal stack is reduced from 64 to 24 entries (128 -> 48 bytes). Together these changes remove **644 bytes of permanent `.bss`** from the default BSP build. A host-object comparison of the same `UzeDuke.c` configuration measures the UzeDuke object's BSS dropping by exactly 644 bytes. From the reported Pass 39 AVR link end (`0x801120`) and the ATmega644 data-region end (`0x801100`), Pass 39 was actually 32 bytes over the linker boundary; Pass 40 therefore targets roughly 612 bytes of static SRAM headroom instead of merely making the link succeed. The exact final AVR `Data:` figure still depends on the user's Uzebox kernel/toolchain build.

Pass 40 also removes the permanent vertex cache from the fast Build hitscan path. Ray tracing now streams each Build loop's shared endpoint, retaining approximately one PROGMEM vertex load per wall without consuming the 244-byte renderer cache. The Pass 38 sector-to-sector hitscan algorithm and its large speed improvement are otherwise unchanged.


Pass 39 replaces only the **world draw order** with a PC-generated render-only BSP. Native Build sectors remain authoritative for collision, the simplified vertical doors, the one-way shaft transporter, player-sector tracking, and Pass 38's fast portal-walk hitscan. The purpose of the second representation is narrow: give the 128-column hidden-line aperture a true global front-to-back edge order so nested/overlapping constructions such as E1L1's iconic crate and dumpster/fire area no longer depend on sector-queue order. `BSP=0` retains the Pass 38 renderer for direct A/B testing.

The BSP is generated from 1,166 unique physical edges after Pass 37 simplification. Host generation produces 96 nodes, 92 leaves, 1,248 ordered segment references and 158 split fragments. Artificial BSP split endpoints do **not** draw vertical wire seams. A conservative horizontal portal-window PVS runs first and activates only the BSP ranges belonging to potentially visible sectors; sector windows are unioned and relaxed until stable rather than using a first-portal-wins visited bit. A generated sector-to-range table and range-parent table also let runtime skip inactive BSP subtrees. Representative host geometry tests around the main outdoor/crate/dumpster/theater areas select roughly 118–171 segment references and about 19–24 splitter nodes on average instead of scanning all 1,248 references.

The render BSP and its owner/PVS metadata currently add about **5,786 bytes of PROGMEM data**. The pre-BSP E1L1 gameplay/projection constants remain about 10,925 bytes, for roughly 16.7 KiB of generated Duke map/render constants in the default BSP build. BSP mode trades about 186 bytes of additional renderer scratch SRAM versus Pass 38 for the 64-sector PVS state table, active-range/node masks and traversal stack. This is intentionally a flash/RAM-for-CPU trade while bots are disabled for testing. Ordinary wall data is still not moved to SPI RAM because random reads would be counterproductive; if flash pressure becomes important, the best SPI candidate is a separately packed sequential render stream rather than random per-wall storage.

Pass 38 focuses on the two issues exposed by hardware/emulator testing after Pass 37.  The fast cached-sector renderer remains intact, but walls that land in the same one of its 16 coarse depth bins are now linked in exact clamped near-depth order.  This costs only a small byte-key array and a few comparisons among walls that were already in the same bin; it targets the residual crate/dumpster edge swaps without restoring a full sector sort or Pass 35's repeated transforms.

Build hitscan is also replaced.  The old Doom-derived long-shot routine sampled a 2048-unit ray every 1/64 of its length and performed sector location work at each sample.  The SSG fires nine pellets, so one shot could perform up to **576 sampled sector lookups** before the ordinary wall tests.  E1L1 now traces directly from sector to sector: find the nearest crossed wall in the current sector, test the flat floor/ceiling over that interval, stop if the wall/height blocks the shot, otherwise enter the neighboring sector.  A deterministic E1L1 host-side workload from the seven deathmatch starts averages about **3.25 sector visits / 33.4 wall tests per 2048-unit ray** (maximum 10 sector visits / 81 wall tests in that workload), so the SSG should no longer produce the large firing stall.


Pass 37 is a CPU/data optimization pass for the native Build renderer. Each visible sector now transforms each local wall vertex only once and reuses the cached view-space endpoint for adjacent walls. Pass 36's insertion sort is removed; walls are linked into 16 coarse near-to-far depth lists in O(n). The Build render hot path also receives the front sector floor/ceiling once, uses packed direct lookup tables for back-sector sky/slope flags and door roles, and bypasses vertical projection/tightening entirely for geometry-transparent coplanar portals. E1L1 has 223 such portal wall sides.

The 128-column aperture now has a parallel 16-byte open-column bitset, making span visibility tests byte-granular and full-screen closure O(1). Line interpolation spans use a precomputed reciprocal table in the Build target instead of a general divide/mod pair. The PC packer also removes compact-space zero-length walls and safe collinear same-neighbor walls without changing any sector IDs: E1L1 drops from **1,937 source walls to 1,789 renderer walls** while keeping all 317 sectors, the crate/dumpster inner loops, theater door sectors 145/146 and transporter sectors 272/259. Generated Build constants are about **10,925 bytes including the existing 547-byte trig/projection tables**.

SPI RAM is intentionally not used for ordinary walls in this pass because those accesses are small and random. The intended SPI optimization is a later precomputed visibility/order database organized for one seek followed by a sequential record read, rather than random per-wall SPI seeks.


Pass 36 backs out Pass 35's expensive 16-bucket continuation walk. The Build renderer now visits a sector once, computes one cheap map-space midpoint-distance key per wall, sorts that sector's usually small wall list near-to-far, and projects each wall only once. A visible portal is published directly by `doom_render_seg()` using the projection it already calculated, eliminating the old second portal transform. The renderer keeps one global column aperture for hidden-line removal and merges duplicate pending portals to raised inner-loop sectors such as the E1L1 crate. Renderer scratch is about 314 bytes versus roughly 336 bytes in Pass 35, but the larger gain is eliminating repeated per-wall view transforms.

Pass 36 also fixes the converted SE11 vertical doors. A collapsed two-sided door was marked `SOLID` at load time; that stale bit remained set even after its dynamic ceiling rose, so USE played the mover sound but the doorway remained blocked and rendered closed. Build two-sided solidity is now recomputed after applying dynamic door heights. The theater pair (sectors 145/146, hitag 221) therefore changes from a closed wall into an open portal as intended. Jump velocity is increased from 512 to 576 in 8.8 units, raising the no-obstruction jump apex from about 11.6 to 14.6 compact Z units.


Pass 34 changes the Build renderer to a conservative **completeness-first portal mode**. Each wall is clipped from the portal window that exposed its sector, but sibling walls no longer destructively narrow one another's aperture. This is less aggressive than Doom BSP hidden-line removal and can expose a few extra wire edges, but it avoids dropping real geometry in E1L1's concave sectors, reversed inner loops, raised islands and nested constructions such as the post-shaft crate and dumpster/fire area. The obsolete per-sector midpoint wall sort is removed, saving 124 bytes of renderer scratch SRAM.

Build player-sector identity is now tracked separately from the global point-location hint used by rays/effects. That prevents unrelated searches and Build room-over-room tricks from changing the sector used for player movement and as the renderer root. The E1L1 SE7 pair is deliberately **one-way** in this simplified engine: the isolated roof/start shaft (sector 272) transfers downward to main-level sector 259, but the sector-259 endpoint never fires in reverse. General room-over-room transporter behavior is intentionally omitted.

The SE11 conversion is also tightened. A two-sided Build wall with no current vertical opening is renderer-solid, so the collapsed door-leaf sectors actually form a closed wall until their dynamic ceiling rises. E1L1's movie-theater pair remains sectors 145/146 on channel 221, and the simplified vertical doors now open briskly and stay open. E1L1 defaults to `BOTS=0` and `TEST_LOADOUT=1`, giving all four implemented weapons and maximum shells/rockets/cells/bullets for renderer testing. Static E1L1 map data remains **10,481 bytes**; the shared Build projection tables remain 547 bytes.

Pass 30 improves the flattened-slope approximation without adding runtime slope math. Build floor slopes are flattened at the midpoint of their original plane instead of at the first-wall pivot height. In E1L1 this specifically raises the two former ramps in the isolated start courtyard (sectors 234 and 235) from compact floor Z 75 to 76 while the surrounding sector 309 remains at 73, making their raised footprint easier to read in wireframe. A packed `was floor slope` marker also forces a structural floor boundary when flattening would otherwise make a former ramp coplanar with its neighbour.

The slope marker costs no additional map bytes. UzeDuke already treats a Build `cstat` blocking wall as completely solid, so the generator now encodes such walls with the existing solid-neighbour sentinel and reuses that wall bit for the floor-slope marker. Sky remains on the other high wall bit. The E1L1 static payload therefore remains **10,349 bytes** and the known generated constant total remains **10,896 bytes**. Collision and rendering still use flat planes only; this is not runtime Build slope support.


Pass 29 makes the Duke E1L1 path usable from its isolated single-player start area and improves renderer testing. The actual E1L1 silent shaft transition is retained as a tiny static Sector Effector 7 transporter pair (sectors 272 and 259, hitag 252). Crossing the effector Z plane transfers the player silently to the paired shaft while preserving view angle, falling velocity and relative Z; lateral position is preserved when it is valid in the destination sector, otherwise the destination effector center is used as a safe fallback. General moving-sector/effector emulation remains intentionally omitted.

The default build is now a true solo renderer test (`BOTS=0`). Bot state and AI code are compiled out rather than merely setting the spawn count to zero; `make BOTS=1` restores the previous bot-deathmatch test path. The title shows `SOLO TEST` in the default configuration.

E1L1 parallax ceilings are also retained during packing. Duke marks these on the sector (`ceilingstat` parallax bit), not as a special wall texture. E1L1 contains 38 such sky-ceiling sectors covering 236 wall sides. The renderer suppresses ceiling outlines in those sectors and suppresses the upper portal seam when both adjoining sectors share parallax sky. Such portals remain visually open upward; collision and ordinary portal traversal are unchanged. The sky marker consumes a previously unused packed-wall bit, so it costs no additional map bytes.

Pass 28's compact Build layout remains: 4-byte wall records, 4-byte sector records, compact conservative sector bounds, and split-width reciprocal tables. The two static transporter endpoints add only 16 bytes, bringing E1L1 static geometry/start/transport data from 10,333 to **10,349 bytes**. Including the 547-byte projection tables, known generated constant data is **10,896 bytes**, still **3,153 bytes smaller** than Pass 27's 14,049-byte representation. All 35 sloped ceilings and 34 sloped floors remain flattened at conversion time; floor slopes use their original plane midpoint for the flat approximation.

The older Doom map targets remain available as regression and renderer benchmarks, but a plain `make` builds E1L1 and emits `UzeDuke.uze`.

## Build-time maps

Only one map is linked into a ROM. The generated geometry headers are under
`maps/`; the original WADs are not required at runtime.

```sh
cd /mnt/c/uzebox-master/demos/UzeDuke/default
make clean && make

# Optional retained Doom regression targets:
make clean && make MAP=E1M1
make clean && make MAP=E1M2
make clean && make MAP=E1M3
make clean && make MAP=MAP01
make clean && make MAP=MAP07
make clean && make MAP=MAP32
make clean && make MAP=E1L1
```

Convenience targets are also available:

```sh
make e1m1
make e1m2
make e1m3
make map01
make map07
make map32
make e1l1
```

Current source geometry:

| Build | Source | Vertices | Subsectors | BSP nodes | DM starts |
|---|---|---:|---:|---:|---:|
| E1M1 | Atari Jaguar Doom MAP01 | 399 | 204 | 203 | 5 |
| E1M2 | Atari Jaguar Doom MAP02 | 842 | 397 | 396 | 10 |
| E1M3 | Atari Jaguar Doom MAP03 | 804 | 377 | 376 | 9 |
| E3M8 | user-supplied registered/Ultimate DOOM.WAD | generated at build time | generated | generated | generated |
| MAP01 | supplied Doom II IWAD native BSP | 383 | 194 | 193 | 4 |
| MAP07 | supplied Doom II IWAD native BSP | 195 | 97 | 96 | 6 |
| MAP32 | supplied Doom II IWAD native BSP | 229 | 91 | 90 | 5 |
| E1L1 | Duke 3D E1L1 Build gameplay + render BSP | 1,789 gameplay walls / 1,166 unique render edges | 317 sectors | 96 render nodes | 7 |

With the Jaguar geometry, E1M2 is about 26.0 KiB of compact map/table data and E1M3 about 23.6 KiB. The same packer produces about 28.5 KiB and 27.1 KiB respectively from the PC Doom 1 maps. Pass 21 intentionally spends part of that budget on the subsector-to-sector map and compact portal routing graph. This environment still lacks
`avr-gcc`, so the final packed AVR result must be measured on the normal
toolchain.

E3M8 is not included as generated map data because the project inputs only contain the shareware Episode 1 IWAD. Put a legally owned registered/Ultimate Doom IWAD at `iwads/DOOM.WAD` (or set `E3M8_WAD=/path/to/DOOM.WAD`) and run `make e3m8`; the normal IWAD generator creates `maps/doom_map_e3m8.h` automatically.

### Duke E1L1 / Build gameplay and pass-39 render BSP

`MAP=E1L1` (the default build) keeps Build's native sector/wall adjacency for gameplay, but Pass 39 also generates a separate **render-only BSP** from the simplified physical edges. A cheap portal-window pass determines potentially visible Build sectors; those sectors activate precomputed BSP ranges, and the world is then drawn globally front-to-back through the existing 128-column hidden-line aperture. The BSP never participates in collision, doors, teleporters or shot tracing. Use `make BSP=0` to build the Pass 38 sector renderer for comparison.

The generated E1L1 data contains 317 sectors and 1,937 walls. The original
102,806-byte `E1L1.MAP` becomes **10,481 bytes** of static wall/sector/bounds/start/
transport/door data before the shared projection tables. The Build-only reciprocal/
projection representation remains 547 bytes, making known generated constant data
**11,028 bytes**. Thirty-five sloped ceilings and 34 sloped floors are converted to
ordinary flat sector heights; floor slopes use the midpoint of their original plane
and retain a one-bit structural marker for wireframe boundaries.

General moving-sector/effectors, ordinary sprites, textures and shades are still omitted. Two narrow exceptions are retained for basic navigation: E1L1's SE7 start-shaft transfer and SE11 swinging-door leaf sectors converted to fixed-XY vertical doors. The SE7 transfer is intentionally one-way (sector 272 -> 259); reverse room-over-room transport is not emulated. Grouped SE11 leaves share a channel and remain open after USE.

E1L1's 38 parallax-ceiling sectors are identified from Build `ceilingstat`. The
renderer does not draw their ceiling outline; when both sides of a portal are sky,
it also omits the upper height-difference seam and leaves the portal aperture open
to the top of the screen. This is deliberately based on Build's parallax-sector
flag rather than trying to infer a generic "sky wall texture".

To regenerate E1L1 from a legally owned Duke 3D GRP, place it at
`iwads/DUKE3D.GRP` and run `make duke-e1l1-map`, or set
`DUKE_GRP=/path/to/DUKE3D.GRP`. The GRP itself is never copied into the project.

The existing Doom gameplay systems remain available for this target. Player
collision, floor/ceiling Z, projectiles and 3-D shot tracing use the Build
walls/sectors plus the simplified dynamic door ceilings. Bots are compiled out in
the default test build; use `make BOTS=1` to restore them. Duke E1L1 has more than 255 sectors, while the
current bot portal graph uses byte sector IDs, so enabled Build bots use the
direct-steer fallback rather than adding a second large navigation representation.

### MAP07 deathmatch-open geometry

MAP07 normally changes tagged sectors after the Mancubi/Arachnotron death
specials. This stripped deathmatch build has no monsters, so those changes are
baked into MAP07 by default:

- tag 666 floors are lowered to their lowest neighboring floor;
- tag 667 floors are raised by 24 WAD units.

This opens the arena from boot instead of leaving geometry dependent on monsters
that do not exist in this build.

## Title / controls

With the default `BOTS=0`, boot shows the compiled map and `SOLO TEST` /
`LINK DEATHMATCH`. `UP/DOWN` selects the mode and `A`, `B`, or `START` begins.
`SELECT` still cycles the frag limit (`5`, `10`, `20`, `NONE`) for retained match
logic. Building with `BOTS=1` restores `BOT DEATHMATCH`, the `LEFT/RIGHT` skill
selection, and `X/Y` bot-count controls from 1 through 3.

Controller:

- `UP / DOWN`: forward / backward
- `LEFT / RIGHT`: turn; taps are now 0.3515625-degree fine steps, holding accelerates
- `L / R`: strafe
- `A`: use / open door
- `B`: fire
- `X`: jump
- `Y`: cycle weapon
- while dead: press a fresh button to respawn

Super Mouse on port 1:

- X: fine yaw
- Y: vertical look by Y-shear
- left button: fire
- right button: use

Physical keyboard support is **disabled by default in Pass 15**. The default
ROM does not link `keyboard.o`, does not call `KeyboardPoll()`, and compiles link
chat out. The dormant keyboard source is retained only for later development.

The kernel controller reader and kernel SNES mouse mode remain disabled so the
game can perform the port-1 16/32-clock joypad/Super Mouse transaction directly.
Normal SNES joypads remain compatible.

### 1024-step turning

Yaw is internally 10-bit (`0..1023`). A digital tap moves one step; holding
accelerates through 1/2/4/8 steps and reaches the previous sustained turn speed.
The renderer interpolates the existing 256-step sine source, avoiding a large new
trig table. Mouse X uses the same deterministic angle state and is carried in
the spare high nibble of the existing auxiliary input byte.

### Y-shear look

Vertical look is **mouse-only** and remains a screen-space shear rather than a
full camera-pitch transform, so it still costs no Z-buffer or extra bitmap.
Joypad input never modifies the vertical view. The same mouse shear
derives the firing slope: SSG/chaingun hitscan, rockets and plasma follow the screen-center
aim point, including floor/ceiling and portal-height collision. Current range is
+/-16 screen pixels; first-person weapon and HUD remain fixed.

### Link sideband / chat status

The Catacombs-derived gameplay packet remains 8 bytes at 9600 baud. On FIRE
frames its existing seven-bit sideband still carries signed vertical shot pitch,
so aimed projectiles/hitscan remain deterministic without packet growth. Link
chat is compiled out while keyboard support is disabled.

## Bot deathmatch

BOT DEATHMATCH supports 1, 2, or 3 bots and three title-screen skills. None changes health or weapon
damage; difficulty comes from movement, reaction time, turn rate, aim error and
firing discipline:

- `EASY`: 75% movement speed, roughly half turn rate, ~0.5 s sight reaction,
  7.5-Hz steering/aim decisions, larger horizontal/vertical aim error and more
  hesitation before firing.
- `NORMAL`: 87.5% movement speed, 3/4 turn rate, ~0.23 s reaction, 10-Hz
  decisions and moderate aim error.
- `HARD`: full player movement/turn capability, ~0.07 s reaction, 15-Hz
  decisions and only slight aim error.

Bots use the same deterministic player/weapon simulation as the human. In a
multi-bot match each bot chooses among visible opponents, so up to four players
form a true free-for-all rather than every bot targeting P1. They choose weapons by range, strafe in combat, remember the last visible
opponent for about three seconds, and route across a precomputed WAD sector-portal
graph after LOS is lost. If pursuit expires they seek useful weapon/ammo/health/
armor pickups, avoiding damaging-floor pickups when low on health. DM starts are
now only a fallback. They understand dynamic mechanisms: if the next portal is a closed door or a too-high moving floor they route to the existing manual/switch/walk trigger, operate it, and resume the original route. Gun-triggered doors are also supported; bots aim an SSG/chaingun at the trigger line. USE/JUMP remains only a fallback for unclassified geometry. To bound CPU cost,
at most one expensive bot LOS/steering refresh runs per 30-Hz game tick; with
three HARD bots this naturally caps each bot near 10-Hz decisions. Movement and
projectile simulation still run at 30 Hz for every player.

## HUD / ammo

The kernel text engine remains disabled. A tiny local 3x5 digit renderer draws:

```text
+100
x 50
A  0
```

The first row is health, the second is ammo for the selected weapon, and the
third is armor. A compact upper-right scoreboard shows every active P1-P4 frag
count, including negative scores from suicides/environmental deaths. Successful
local pickups briefly show a centered label such as `SHELLS`, `ARMOR`, or `CHAINGUN`.

Respawn loadout is deliberately smaller now that the map THINGS are active:

- SSG owned, 12 shells (2 consumed per shot)
- rocket launcher not owned, 0 rockets
- plasma gun not owned, 0 cells
- chaingun not owned, 0 bullets

`Y` cycles only through currently owned weapons. Picking up a new weapon switches
to it immediately. Ammo caps are 50 shells, 20 rockets, 100 cells and 200 bullets.



## Weapon / impact feedback and SFX

Pass 23 keeps the existing line-art weapon silhouettes and adds event-specific feedback
without adding sprite graphics or a Z-buffer:

- SSG has a larger muzzle star and keeps its break-open/reload frame;
- chaingun alternates the visible muzzle between its two barrels;
- rocket muzzle flash is diamond-shaped;
- plasma muzzle flash is a compact orthogonal burst;
- rocket impacts expand as a short-lived diamond/explosion;
- plasma impacts alternate orthogonal and diagonal sparks;
- hits on a player produce a small cross burst at the actual 3-D hit point;
- confirmed local damage replaces the blinking crosshair with a brief X hit marker.

Gameplay SFX use the normal Uzebox patch engine and stock waveforms. There are no PCM
samples, no channel-5 dependency and no background music. The compact patch set covers
SSG, chaingun, rocket launch/explosion, plasma fire/impact, pickup, door/lift use, hurt
and death. Remote/bot weapon and impact sounds use simple distance attenuation; local
weapon/pickup/hurt/death sounds play at full volume.

SFX are enabled by default and can be compiled out completely for timing/size A/B tests:

```sh
make clean && make MAP=E1M1 SFX=0
```

## Lifts

The classic lower/wait/return platform family used by these maps is active.
The generated map records distinguish walk-over triggers from USE/switch triggers.
A reusable lift lowers to its own lowest neighboring floor, waits about three
seconds, then returns to its original floor height. Players standing on it ride
the platform in both directions. Dynamic floor height is used by rendering,
step/collision checks, hitscan/projectile portal tests and pickup placement.

Pass 19 also implements E1M1 linedef special 36/tag 1. This is a separate
one-shot floor action: crossing the original W1 trigger lowers sector 59 quickly
from 96 WAD to -40 WAD (8 above its -48 neighboring floors), then leaves it down.
That restores the route into the side passage/secret overlook beside the nukage.
The original medikit at `(3232,-3808)` was already in the filtered THINGS set and
remains collectible once the route is accessible.

Current dynamic floor movers imported from the selected WADs:

- E1M1: 2 (one reusable lift + one fast one-shot lowering floor)
- E1M2: 5 reusable lifts
- E1M3: 6 reusable lifts
- MAP01: 5 movers (one reusable lift + four permanent switch-lowered floor sectors)
- MAP07: 0 (the arena's monster-triggered sectors remain baked open)
- MAP32: 0

## Weapon / ammo / health / armor pickups

The generators now import only THINGS useful to this four-weapon deathmatch:

- Doom shotgun or Doom II super shotgun -> SSG / shells
- rocket launcher
- plasma gun
- chaingun
- loose shells and shell boxes
- loose rockets and rocket boxes
- energy cells and cell packs
- bullet clips and ammo boxes
- stimpack and medikit
- green armor
- blue megaarmor

Armor bonuses, BFG, chainsaw, keys, decorations and monsters are not imported. Pickups use small monochrome 3D glyphs and are inserted at their
BSP subsector so the existing aperture clipper handles ordinary wall/portal
occlusion. Rendering is capped at the six nearest active pickups within 640 WAD
units to bound line-drawing cost.

Collected items use a packed 4-bit cooldown (two pickups per SRAM byte) and
respawn after 15 seconds. E1M3's 77 pickup timers use 39 bytes of AVR SRAM.
Current imported counts are E1M1 29, E1M2 66, E1M3 72, MAP01 20, MAP07 51 and MAP32 39. Armor counts are E1M1 2, E1M2 4, E1M3 4, MAP01 1, MAP07 0 and MAP32 0.


## Armor

Armor follows the two classic Doom protection classes while remaining compact:

- green armor sets 100 armor and absorbs one third of incoming damage;
- blue megaarmor sets 200 armor and absorbs one half;
- protection is capped by the remaining armor points;
- respawning starts at zero armor.

The original WAD THING positions are preserved. E1M1 has one green armor and one
blue megaarmor; Jaguar E1M2 and E1M3 each have three green and one blue; MAP01 has one green; MAP07/MAP32 have
none. The monochrome world glyph is a shield, with an inner cross on megaarmor.

## Blinking visibility helpers

The center crosshair is five pixels and alternates on/off every **presented**
frame, not every simulation tick. It stays at screen center while Y-shear moves
the world, so it marks the actual pitched SSG/chaingun/rocket/plasma aim line. Dead players
do not get a crosshair.

The remote player/bot outline also alternates every presented frame by default.
This does not alter LOS, BSP occlusion, hit detection or simulation; it only makes
the monochrome opponent easier to distinguish when its lines coincide with wall
geometry. Both helpers can be disabled independently for comparison:

```sh
make clean && make MAP=E1M1 CROSSHAIR=0
make clean && make MAP=E1M1 ENEMY_FLICKER=0
```


## Floor / ceiling stipple

Pass 19 can pre-seed the 1bpp Mode-23 draw buffer with two sparse stipple
patterns before the BSP wireframe pass. The ceiling pattern slopes one way and
the floor pattern the other; their split follows the current Y-shear horizon.
Only one dot every eight columns on one row out of four is emitted (roughly 3%
of the framebuffer), so this is a depth/orientation cue rather than polygon
filling. The code writes directly to the pointer-flipped Mode-23 draw buffer,
avoiding hundreds of `ArduboyDrawPixel()` calls.

It is enabled by default and can be disabled for A/B testing:

```sh
make clean && make MAP=E1M1 SURFACE_STIPPLE=0
```

The wireframe, pickups, opponent, HUD and blinking crosshair are drawn after the
stipple.

## Death camera / respawn

Death no longer starts an automatic respawn timer. A dead player remains dead
until a fresh controller-button press is carried through the deterministic input
packet. In link mode both consoles therefore perform the respawn on the same
simulation tick.

The camera behavior follows classic Doom rather than switching to a spectator
POV: it stays at the corpse, smoothly sinks toward floor level over roughly two
seconds, and continuously turns at a slower rate to keep the killer in view while
the killer moves. Camera Z is now fractional 8.8, so this is a true gradual
collapse rather than six coarse integer-height steps. If killed while jumping,
the corpse base is placed on the current floor before the collapse. Mouse pitch
is ignored while dead and the Y-shear recenters toward level. The weapon overlay
is suppressed while dead. Environment deaths have no player killer, so the
corpse camera retains its current facing while lowering.

The bot uses the same death state, but presses its own respawn request after
about 1.5 seconds so bot matches continue without user intervention.

## Stairs, jumping, drops and wall sliding

Players have an actual feet Z and vertical velocity.

- maximum automatic step-up: 24 WAD units (4 prescaled Z units after correct rounding)
- larger rises block from the low side
- jumping can cross them once the player's feet clear the ledge
- walking off the high side becomes a fall
- low ceilings test the full player height
- ceilings stop upward jump velocity
- player collision radius is 16 WAD units
- blocked movement is projected onto the wall tangent, with three slide passes

Movement deliberately ignores the Doom linedef blocking bit for an otherwise
open two-sided portal. Floor/ceiling geometry controls whether the player fits,
so the E1M1 courtyard window can be too high to step yet still jumpable.

### Zig-zag nukage step / drop fixes

The old collision code intended to allow the original Doom 24-WAD automatic
step, but converted that world height to `3` renderer-Z units. With the actual
6/(8*5) vertical scale, 24 WAD is 3.6 and must round to **4**. E1M1 contains
damaging-sector boundaries with exactly a 24-WAD rise, including the zig-zag
walkway, so the old threshold could incorrectly require a jump to climb back out
of the nukage. Pass 18 uses 4; a 32-WAD rise becomes 5 and still blocks.

The earlier overlap escape rule remains too: if a falling player lands with the
16-WAD collision circle already overlapping a ledge, tangent/separating movement
is allowed while deeper penetration is rejected. Collision therefore remains
active in the air without wedging the player beside a legal step.

## Damaging floors

There is one deliberately simple hazard class. Doom sector specials 4, 5, 7 and
16 are all marked as damaging by the map generators. This covers E1M1 nukage and
E1M3's damaging nukage sectors.

- 5 HP damage every 32 60-Hz simulation ticks
- damage applies only while the player's feet are on the damaging floor
- jumping/falling above it does not damage until landing
- environment deaths do not award a frag

No separate low/medium/high slime damage styles are modeled yet.

## Deathmatch starts

Original type-11 THINGS are imported for every selected map. The first player uses a deterministic seed-derived start; every subsequent spawn/respawn scores all original starts by the distance to the nearest live opponent and chooses the farthest minimum-distance candidate.

Counts: E1M1 5, E1M2 10, E1M3 9, MAP01 4, MAP07 6, MAP32 5. The Jaguar replacements retain the same Doom 1 deathmatch-start counts. Respawns now score every original DM start and choose the one whose nearest live opponent is farthest away; the shared seed breaks ties deterministically.

## Weapons

### Super shotgun

- hitscan
- 9 fixed-spread pellets
- 12 damage per pellet
- missed pellets that strike solid geometry create short-lived projected wall-puff Xs
- consumes 2 shells

### Chaingun

- hitscan automatic weapon
- small deterministic horizontal/vertical spread
- 8 damage per bullet
- 6 legacy-60-Hz-unit cooldown
- consumes 1 bullet; clips give 10 and ammo boxes give 50

### Rocket launcher

- moving 3D projectile
- 12 WAD units per simulation tick
- 100 direct-hit damage
- 70 splash damage within 64 WAD units on wall impact
- consumes 1 rocket

### Plasma gun

- moving 3D projectile
- 15 WAD units per simulation tick
- 20 direct-hit damage
- consumes 1 cell

There are 8 shared rocket/plasma projectile slots and 10 impact-puff slots.
Hitscan and direct projectile collision test the remote player's current vertical
span, so jumping can cause a shot to pass underneath.

## Remote player and occlusion

The opponent is a small monochrome 3D line-art humanoid. No pixel Z-buffer is
used. Players/projectiles/puffs are inserted when their BSP subsector is visited,
so the existing front-to-back top/bottom aperture clips them against nearer
walls and portals. A center LOS trace is used only for the same-subsector leak case; ordinary
cross-subsector player occlusion stays with the BSP aperture. This avoids multiplying
the extra trace cost when three bots are active.

## Direct link cable

Choosing `LINK DEATHMATCH` starts the direct-link negotiation. `SerialLink.c` /
`NetworkWorkspace.c` remain adapted from the supplied working
Catacombs of the Damned UzeLink implementation:

- direct UART link at 9600 baud
- auto-connect / role negotiation
- shared seed and READY barrier
- one-frame delayed deterministic input rings
- checksums, ACKs and repair/retry
- ESP8266 held in reset while direct link is active

The gameplay payload remains two bytes. Weapon ammo, health, player positions,
doors, rockets, plasma, hurt-floor ticks and hit results are all simulated
locally from the synchronized inputs rather than transmitted.

## Frame pacing

Gameplay and direct-link packets now run at one fixed **30 Hz deterministic
tick**. Controller/Super Mouse sampling happens at every 60-Hz VSYNC so input can be
accumulated between game ticks; keyboard polling is absent in the default build. Rendering targets
30 Hz as well, but presentation is skipped whenever simulation has a complete
tick of backlog; complex views therefore lose visual frames before they slow
the world simulation.

```sh
make clean && make MAP=E1M1                  # recommended: 30 Hz game + presentation
make clean && make MAP=E1M1 FRAME_TICKS=3    # optional ~20 Hz presentation, game still 30 Hz
```

`FRAME_TICKS=1` no longer creates a 60-Hz game. It can only redraw the same
30-Hz simulation state more often and is not recommended for this renderer.

## Compact native-IWAD map representation

E1M2, E1M3, MAP01, MAP07 and MAP32 now use packed AVR-oriented records: 10-bit vertex values
and indices, 16-bit subsector records, packed collision edges/BSP children,
normalized BSP direction vectors, a quarter-wave sine table, and a smaller
near-exact/far-quantized reciprocal table. Estimated map/table payloads are:

- E1M1 (Jaguar MAP01): about 12.5 KiB
- E1M2 (Jaguar MAP02): about 26.0 KiB
- E1M3 (Jaguar MAP03): about 23.6 KiB
- MAP01: about 10.8 KiB
- MAP07: about 6.4 KiB
- MAP32: about 6.2 KiB

See `docs/PASS8_NOTES.md` for the exact packing and validation details.

## Regenerating maps

The Doom 1 builds use the smaller Atari Jaguar native BSPs. The generator
auto-detects the Jaguar big-endian WAD directory and decompresses flagged lumps:

```sh
python3 tools/gen_iwad_map.py --wad /path/to/doom_jaguar.wad --map MAP01 --display-name E1M1 --output maps/doom_map_e1m1.h
python3 tools/gen_iwad_map.py --wad /path/to/doom_jaguar.wad --map MAP02 --display-name E1M2 --output maps/doom_map_e1m2.h
python3 tools/gen_iwad_map.py --wad /path/to/doom_jaguar.wad --map MAP03 --display-name E1M3 --output maps/doom_map_e1m3.h
```

Or place the file at `iwads/doom_jaguar.wad` and run `make jaguar-doom1-maps`.
The WAD itself is not bundled.

The PC/registered and Doom II builds continue to use the same generic packer:

```sh
python3 tools/gen_iwad_map.py --wad /path/to/DOOM.WAD --map E3M8 --output maps/doom_map_e3m8.h
python3 tools/gen_iwad_map.py --wad /path/to/doom2.wad --map MAP01 --output maps/doom_map_map01.h
python3 tools/gen_iwad_map.py --wad /path/to/doom2.wad --map MAP07 --output maps/doom_map_map07.h
python3 tools/gen_iwad_map.py --wad /path/to/doom2.wad --map MAP32 --output maps/doom_map_map32.h
```

MAP07's deathmatch-open tag-666/tag-667 transformation is automatic when the
selected source map is `MAP07`.

## Current limitations

- reusable lower/wait/return lifts and E1M1's type-36 one-shot lower floor are
  animated; most other Doom floor/ceiling specials remain static geometry;
- MAP07's monster-triggered arena movers are pre-opened rather than simulated;
- no monsters;
- no score limit/end-of-match screen;
- E1M3 still needs a real AVR link/packed size check;
- complex BSP views can still miss the 30 Hz presentation target even though
  simulation speed remains stable.

## Pass 11 implementation notes

See `docs/PASS11_NOTES.md` for pitched hitscan/projectiles, portal/floor/ceiling
collision, link-sideband packing, and validation details. `PASS10_NOTES.md`
remains the input/mouse/keyboard history for the preceding pass.

## Pass 12: link pacing history

Pass 12 first reduced the Catacombs-derived transport from 60 to 30 packets/sec
while trying to retain two 60-Hz physics subticks per packet. That removed much
of the wire pressure, but Pass 14 removes those subticks entirely: the link
frame itself is now the single deterministic 30-Hz gameplay tick.

Pass 13's 60-Hz input latching remains. USE/FIRE/JUMP/RESPAWN taps and mouse yaw
are accumulated until the next 30-Hz game/link frame, so lowering the simulation
cadence does not reintroduce intermittent controls.

At 9600 baud, an eight-byte 8N1 packet occupies about 8.33 ms. Sending 30 per
second is 25% of the serial capacity per direction instead of 50%, leaving much
more margin for packet phase, retries, rendering jitter and UART service timing.

9600 remains the default. For diagnostics only, both consoles can be built at a
higher direct-link rate, for example `make MAP=E1M1 LINK_BAUD=19200`.

## Pass 13: control sampling fix

Vertical look/weapon pitch is now controlled only by Super Mouse Y. Keyboard
Up/Down no longer change Y-shear; they are alternate forward/back keys, while
Left/Right continue to turn. The old keyboard `C` recenter shortcut is removed
so keyboard input cannot alter pitch at all.

Pass 12's 30-Hz link sampling could miss a button that was pressed and released
entirely during the intervening 60-Hz physics tick. Pass 13 polls controls every
VSYNC and latches USE, FIRE, JUMP and RESPAWN until they are assigned to a frozen
network sample. If the peer is late, retries keep that exact sample while new
taps accumulate for the following link frame. This keeps the lower 30-Hz wire
rate without making short actions intermittent.

## Pass 14: fixed 30 Hz gameplay

The renderer was never a credible 60-Hz target on real hardware, especially in
complex BSP views, so bot and link play now use the same fixed 30-Hz simulation.
One game tick replaces two former physics passes. Open-space player displacement,
turn acceleration, jump trajectory samples, doors, projectile travel, hazard
timing and most timers are scaled in 60-Hz units to preserve real-time behavior.

The expensive work is reduced rather than merely called twice inside a 30-Hz
wrapper: player collision/sliding uses one doubled swept move and each projectile
performs one doubled swept 3D trace. If rendering falls behind, the main loop
skips presentation until game-time backlog is serviced.

## Pass 15: keyboard disabled by default

`KEYBOARD=0` is now the normal build. This removes `keyboard.o`, the per-frame
keyboard/UzeBus transaction, keyboard-held-state processing, and link-chat state
from the active ROM. Joypad and custom Super Mouse input are unchanged. The
keyboard/chat game state is removed; the SerialLink workspace remains 134 bytes because
weapon pitch still uses the gameplay sideband.

For later development only, `make KEYBOARD=1` restores the dormant keyboard/chat
compile path.

## Pass 16: lifts and WAD pickups

Pass 16 reuses the high nibble of each seg's existing flag byte for a compact
lift-side role, so animated floor geometry costs no extra byte per seg. Subsector
mover metadata packs door id, lift id and hurt-floor bit into one byte. E1M3 has
14 doors plus six lifts, which is why lifts are encoded independently rather than
trying to extend the four-bit door-role id.

Pickup runtime state is a 4-bit seconds-to-respawn value per item. At render
time only up to six nearby active pickups are selected, keeping BSP-leaf entity
checks bounded even on E1M3.

## Pass 16a build fix

`SerialLinkState` is marked with GCC `may_alias` because it intentionally overlays
`Network_workspace.bytes`.  This makes the shared SRAM workspace legal under
strict-aliasing optimization and removes the AVR GCC `dereferencing type-punned
pointer` diagnostics without disabling strict aliasing globally or allocating a
second copy of the link state.

### Pass 16a workspace correction

The link workspace is 134 bytes in both keyboard-enabled and keyboard-disabled
builds.  Disabling chat does not remove the per-input sideband because FIRE
frames use that same sideband for signed vertical weapon pitch.  Pass 15/16's
118-byte default was therefore too small for `SerialLinkState` and caused the
compile-time workspace-size assertion to fail.


## Pass 19: E1M1 secret-floor trigger and surface stipple

The E1M1 generator now imports linedef special 36/tag 1 in addition to the
reusable lift family. Its mover config carries `stay-bottom` and `fast` flags,
so the runtime can reuse the same dynamic floor path without another SRAM state
array. The action lowers to 8 WAD above the highest neighboring floor and does
not return.

`SURFACE_STIPPLE=1` adds sparse opposite-diagonal ceiling/floor dot fields in
screen space. This is intentionally independent of the BSP: it supplies a cheap
orientation/background cue, while all actual walls, portals and entities remain
the existing geometry-rendered lines.


## Pass 20: pointer-flip Mode 23, chaingun and up to three bots

The project now builds its own shadow copy of the selected Uzebox kernel under
`default/obj/kernel_shadow`. Only Mode 23 is replaced: the local assembly and its
header both define `sBuffer` as a pointer. `Display()` atomically swaps the draw
and scanout pointers instead of copying 1024 bytes. The two 1-KiB framebuffers still consume 2 KiB, plus four bytes for the two
pointer variables; the change removes the per-present 1024-byte copy.
The stock kernel tree is not modified.

The chaingun uses the existing two-bit weapon field, so direct-link packets remain
8 bytes. Original WAD chaingun, bullet-clip and bullet-box THINGS are imported.
Local BOT DEATHMATCH now supports 1-3 bots (up to four players total); direct link
remains exactly two human players and keeps its existing deterministic protocol.


## Pass 22: frag-limit matches, spawn protection and feedback

The title frag limit can be 5, 10, 20 or unlimited (`NONE`). In direct-link play
the console assigned P1 packs its selected limit into two otherwise-random bits of
the already-shared seed; P2 adopts it before gameplay, so no packet bytes are added.
Reaching the limit freezes gameplay on a winner/final-score screen. `A` starts a
deterministic rematch and `SELECT` returns to the title. Suicides and environmental
deaths subtract one frag from the victim.

Every spawn receives 30 game ticks (about one second) of combat protection. Firing
cancels it immediately. Nukage/environmental damage is deliberately not blocked.
Protected opponents use the opposite phase of the existing enemy flicker, making
the protection visible at no additional geometry cost.

Standard teleport runtime support is now build-time optional and defaults off:

```sh
make clean && make MAP=E1M1 TELEPORTS=0   # default
make clean && make MAP=E1M1 TELEPORTS=1   # future maps with teleports
```

The six pre-generated maps currently contain zero classic teleport triggers/destinations, so the
default build preprocesses the teleport runtime out completely.

## Pass 21: standard teleport infrastructure and portal-routing bots

The map generators recognize classic player teleport linedefs 39 (W1) and 97
(WR) plus type-14 teleport destinations. Destinations are resolved by sector tag.
The runtime preserves destination angle/floor height, stops vertical velocity,
telefrags an occupied destination, and emits small source/destination puffs.
None of E1M1, E1M2, E1M3, MAP01, MAP07 or MAP32 actually contains one of these teleporters,
so the feature compiles away in all four current ROMs.

Bot navigation is generated offline from the WAD's real two-sided sector
boundaries. Multiple boundaries between the same sector pair collapse to the
widest portal. Runtime BFS borrows the non-visible Mode-23 draw buffer as its
queue/parent scratch before the frame is cleared, avoiding another SRAM array.
Current graphs are connected for the pre-generated maps: E1M1 82 sectors/196 directed edges, E1M2 191/440, E1M3 157/350, MAP01 59/128, MAP07 29/74 and MAP32 20/38.


## Pass 24: MAP01 permanent door/floor actions

MAP01's remaining deathmatch-relevant classic linedef actions are now represented
directly from the WAD rather than approximated as adjacent manual doors:

- type 1: manual open / wait / close;
- type 31: manual door open and stay open;
- type 2: W1 tagged door open and stay open;
- type 103: S1 tagged door open and stay open;
- type 102: S1 tagged floor lower to the highest neighboring floor and stay down;
- type 62: reusable lower / wait / return platform.

For MAP01 this produces seven dynamic door sectors. Two wall switches target
permanent doors by tag, the corridor crossing opens one tagged door permanently,
and the type-102 switch lowers four tagged floor sectors from 112 WAD to 48 WAD.
The existing type-62 platform remains a separate reusable mover.

Permanent doors share the existing dynamic-ceiling storage; a generated
`DOOM_DOOR_STAY_MASK` changes only their terminal state, so no additional
per-door SRAM state is needed. Tagged door triggers carry compact door masks,
while permanent floor lowering reuses the lift state machine with its existing
`stay-bottom` flag.

Jaguar E1M3 still has more than 15 exact tagged/manual dynamic-door target sectors, so the compact four-bit door-role representation continues to use the adjacent-sector fallback there. The packed fallback currently yields 14 dynamic door sectors without widening every seg record by another byte.


## Pass 26: Jaguar Doom geometry

E1M1/E1M2/E1M3 are pre-generated from Atari Jaguar Doom MAP01/MAP02/MAP03. The Jaguar WAD uses a big-endian WAD directory and compressed lumps; `gen_iwad_map.py` auto-detects and decodes it. The IWAD itself is not bundled. The Pass-25 zero-copy Mode-23 pointer flip is unchanged; the observed garbage display only after crossing the packed-ROM size limit is treated as a ROM overflow symptom.

## Pass 46 - theater window, real bathroom vent, wall switches

- Theater window traversal now evaluates the matching 30 Hz predicted ascent during XY collision and gives an airborne two-unit ledge allowance. Air/tuck radius is 3 world units; jump height itself is unchanged.
- Slope flattening now preserves any low-clearance portal that was actually passable in the original Build geometry. In E1L1 this repairs the bathroom duct connection (sector 266 ceiling 13, sector 174 floor 7) while runtime surfaces remain flat.
- Masked overpic 962 is no longer treated as a vent. It belongs to the security-monitor recess; only tile 560 mirrors retain their special render-connected/physical-solid treatment.
- Nine wall-aligned E1L1 switch/button sprites are retained and rendered as compact wireframe controls. The nuke/exit button is functional; lighting/access-tag semantics remain intentionally unimplemented for now.
- Five VIEWSCREEN sprites are retained as wireframe monitor markers. E1L1 contains seven CAMERA1 sprites; their count/metadata is analyzed by the packer, but a live feed is not compiled into this pass to avoid spending flash before choosing the camera UI model.

## Pass 47 - security-camera view and switch cleanup

- E1L1's five tile-712 lighting-only switches are omitted entirely. Four gameplay-relevant wall controls remain, including the nuke/exit button.
- The five VIEWSCREEN sprites are rendered as small 1bpp monitors with a cheap changing static pattern. CAMERA1 sprites themselves are never drawn.
- USE on a viewscreen enters a full-screen security feed. The normal world renderer is reused with a packed CAMERA1 position/angle, so there is no picture-in-picture framebuffer and no second render pass.
- LEFT/RIGHT cycles the seven E1L1 cameras. USE/A, B, START or SELECT returns to the player view. Local gameplay input is frozen while viewing, while the world continues to simulate.
- E1L1's five viewscreens and seven cameras all use channel 317. The seven packed camera descriptors occupy 56 bytes of PROGMEM; runtime camera state is two bytes.
- While a security feed is active the local player is eligible for normal entity rendering, so the camera can see the player if the player's sector is visible.

## Pass 48 - native vertical doors, readable viewscreens, camera REC, multi-loop revisit

- E1L1's four native sector-lotag-20 ceiling doors are now converted to the same simple Doom-style vertical up-door model as the retained SE11 doors. This raises the total to nine vertical door groups and adds use points for sectors 85, 101, 242 and 286. The bathroom stall swing leaves remain removed.
- The packed mover nibble is reassigned to 1..12 for vertical doors and 13..14 for the two simple elevators, so the new doors do not widen per-sector runtime data.
- VIEWSCREEN markers are now fixed 9x9 screen-space squares with an obvious alternating static pattern. CAMERA1 entities themselves remain invisible.
- Security-camera mode blinks `*REC` at the bottom-left. The camera feed remains a single normal world render; no picture-in-picture framebuffer is used.
- The fast Pass 37/38 renderer remains. Nineteen multi-loop Build sectors (including the crate/dumpster/theater containing sectors) may now be rendered through one additional independent portal window. A packed two-bit visit counter costs only five bytes of permanent SRAM for E1L1; ordinary sectors remain first-visit-only. This targets the remaining cross-sector ordering/visibility failures without returning to the much slower branch-local or render-BSP experiments.
- Lighting-only switches remain omitted.

## Pass 49 - perspective viewscreens and interaction SFX

- Pass 48's fixed 9x9 HUD-like VIEWSCREEN icon is superseded. Each E1L1 monitor is now a fixed-size world-space wall panel, using the original wall-sprite orientation retained by the map generator. It therefore scales and foreshortens naturally with perspective.
- The five panels are modeled as approximately square geometry, with broken animated scanlines/static inside the projected quadrilateral. CAMERA1 entities remain invisible.
- Security-camera mode remains one normal world render and continues to blink `*REC` in the lower-left.
- Lighting-only switches remain omitted.
- The existing compact procedural weapon, impact, pickup, mover, hurt and death sounds remain. Pass 49 adds three small procedural patches: camera/UI chirp, jetpack hiss and dry-fire click.
- Camera enter/cycle/exit, gameplay switch use, jetpack toggle/thrust, medipack use and empty-weapon fire now produce appropriate cues. No sampled Duke VOC/WAV content is embedded.

## Pass 50 - empty-weapon fallback

- Firing an empty weapon immediately selects the best owned weapon that has enough ammo to fire.
- Manual weapon cycling skips unusable weapons. If every owned weapon is empty, the current weapon remains selected and the dry-fire click is retained.

## Pass 51 - inner-loop ordering and close-range door use

- The fast Pass 37/38 sector renderer remains the default; no BSP or branch-local aperture renderer is restored.
- The E1L1 converter emits a 233-byte PROGMEM bitset marking true inner/hole-loop walls. Normal walls keep nearest-endpoint depth ordering, while marked inner-loop walls use midpoint depth. This prevents side edges of closed obstacles from tying the near face simply because they share its closest corner.
- E1L1 has 178 marked compact inner-loop walls. The known crate loop in sector 182 and dumpster loop in sector 185 are explicitly covered.
- Build doors retain the normal 96-unit facing-based USE range, but a door within 48 units may be activated regardless of exact facing. This makes narrow native lotag-20 slabs such as the theater service/back door less sensitive to their thin-sector centroid.
- The new ordering hint uses flash only and adds no permanent SRAM.
