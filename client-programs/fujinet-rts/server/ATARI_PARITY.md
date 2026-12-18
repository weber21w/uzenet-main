# Atari-first compatibility audit: profile 5

The Atari 800/48 KB defines the display, input, memory and transfer baseline.
The Uzebox client renders state and sends commands. Pathfinding, combat, jobs,
production, bots and validation all run on the server. No feature requires a mouse.

| Constraint | Shared profile | Native Atari evidence |
|---|---|---|
| World | 128x128; 18 terrain IDs; 32x32 cache | Three windows including (96,96), checksum and stale-view rejection |
| Units | Sixteen slots, twelve types; five bytes each | Native decoder and sixteen-actor gallery |
| Buildings | Fourteen slots, seven types; four bytes each | Derived footprints/HP and native two-team building display |
| Production | Two four-byte lanes per team | Native fixture with four active, distinct producer/slot reservations |
| State | 176 bytes, two updates/second | Same decoder/validator compiled for 6502 and timed on 48K target |
| Terrain transfers | Sixteen 70-byte map payloads | Split/concatenated framing, full cache and oversized-header rejection |
| Inputs | Joystick/controller commands and modal choices | Actual AVR construction/training/cancel/menu tests; no mouse-only actions |

`atari/wire_probe.c` uses the same block decoder as a future network client.
Fixtures combine actual worker-generated travel/construction frames with a
separately funded native-core roster/production fixture. Funding is test setup,
not a server command. The decoder reconstructs the far-corner window, checks
state, rejects delayed old-view chunks and an oversized header, and times 32
worst-case four-queue snapshots. `build/atari-wire-validation.json` records the
current measured cost; earlier profile-3 measurements do not cover this layout.

The timing excludes screen drawing, firmware, Wi-Fi and physical SIO. Two updates
per second remain the default until physical Atari/FujiNet measurements justify
a different negotiated profile. A real frontend should use bounded block reads
and redraw changed cells. A codec benchmark does not establish hardware cross-play.

The full 16 KB world is server-only. Uzebox keeps 512 packed terrain bytes and the
176-byte state; the Atari probe keeps a 1024-byte window and the same state.
Packed buildings derive dimensions and maximum health from type, freeing enough
space for fourteen buildings and four training lanes without enlarging snapshots.
Positions, counts, rules and public information are identical across platforms.

`build/RTS_ROSTER.xex` is a native 48K graphics proof, not an online frontend.
It shows all sixteen actors and all seven building types in both team palettes on
the normal 20x11 viewport. Tests compare every unit/badge pixel and character
attribute against source art. Character allocation fits stock ANTIC graphics:
terrain 0..71 with redundant grass glyph1 reused for the dock badge, twelve
type groups 72..119, factory badges 120..123, cursor 124..127. No expanded RAM, VBXE or
player/missile graphics are required. Extra terrain composites must fit that map.

Uzebox has a smaller 14x11 viewport. Its 244 ROM tiles plus four RAM tiles
fit eight-bit tile indices. Badge art is shared with Atari. The three newer unit
silhouettes use a simplified grass background on other terrain; this cosmetic
variation does not change gameplay. Static SRAM remains about 3.7 KB; see the
build validation record for exact flash and RAM counts.

The original `build/RTS.xex` remains the offline Atari sandbox with its original
army, rules and budgets. Native sandbox and combat captures are retained and
rerun after shared header/art changes. `RTS_WIRE.xex` and `RTS_ROSTER.xex` are
separate proof utilities. The Atari FujiNet transport/input/rendering frontend
has not been connected yet, and physical hardware has not been tested.

A future Atari frontend can open `N:TCP://HOST:8105/`, send profile-5 HELLO,
feed bounded blocks through the decoder, request camera windows and use compact
building/queue helpers. AppKey is optional discovery metadata, not needed for
direct TCP. The northwest starter map still needs competitive balancing.
Army paging beyond sixteen, research/ages, defenses, fog, deeper AI, resource
carrying and physical performance remain future work. `AGENTS.md` preserves
the target limits and native checks for every shared format/capacity change.


## Naval profile 5

Twelve shared types, still sixteen actors and 176-byte snapshots. Native 48K
decoder fixtures include high-bit naval type metadata and dock records. The
gallery installs all twelve type groups (glyphs72..119) simultaneously and
cycles land/naval display pages with sixteen actors in both team colors.
Factory badges occupy120..123; dock badge reuses redundant grass glyph1;
online grass cells must map every quadrant to glyph0. Cursor124..127 remains and can share the effect composite bank as on Uzebox; the old offline effect slots116..119 belong to unit types in the online font.
Uzebox uses244 ROM tiles plus4 cursor RAM tiles, retaining grass/path variants
for the original five land units and water backgrounds for ships. Farm terrain
under a unit currently uses a grass composite. Naval type silhouettes use the
same original 8x16 four-color source pixels as Atari.
The Atari gallery is a display/memory proof, not the unfinished FujiNet frontend.
Physical SIO and Atari network cross-play remain unverified.
