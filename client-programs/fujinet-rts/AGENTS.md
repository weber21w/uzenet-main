# Atari-first online RTS

The Atari 800 with 48 KB RAM is the shared-game design baseline. The Uzebox
client must remain a thin renderer/input frontend; simulation, pathfinding,
combat, economy, bot decisions, and command validation belong to the server.

Profile 5 limits are a 128x128 server world and a 32x32 client terrain cache,
sixteen unit slots (eight per team), fourteen building slots (seven per team),
two production lanes per team, twelve shared unit types, terrain IDs 0..17, and 176-byte state snapshots.
Never allocate the whole world in either retro client. Window origins and tokens
must reject stale chunks; camera motion must not change unit selection or orders.
Keep the default two snapshots per second until real Atari/FujiNet SIO and
rendering measurements justify another negotiated profile. Never increase
these limits only for Uzebox or require mouse-only input for shared mechanics.

Any change to the shared wire format, unit/terrain vocabulary, commands, or
capacity must update shared/wire.h, server/PROTOCOL.md and server/ATARI_PARITY.md
and pass the actual 48 KB Atari decoder build/emulator check. Roster or art
changes must also pass the native 16-actor Atari gallery pixel check. Display changes
must also remain representable by the existing Atari custom-character renderer.
Retain controller/joystick-accessible commands and keep instructions in menus.

Run the online rules/TCP tests, native Atari wire test, and actual AVR online
test for relevant changes. Preserve the offline Atari sandbox and its existing
checks. Do not claim Atari cross-play or physical SIO performance is verified
until the real Atari network frontend and transport have been exercised.

Creating or modifying game code does not publish the service or ROM. Integration
installers default to dry-run and must preserve other games and reject collisions.

Factory badges use Atari glyphs 120..123; the dock uses redundant blank glyph 1. Online grass cells must use glyph 0 in all four quadrants. All twelve unit groups occupy glyphs 72..119. The Uzebox tileset is at 244 ROM tiles
plus four RAM tiles; extend art by reusing/repacking assets rather than silently
exceeding the eight-bit tile index. Keep building and unit reservations isolated
by team, and test cancellation/destruction refunds for any production change.

Naval type IDs 8..11 use metadata bit 7 as the fourth type bit; decode with rUnitType, never meta&7 alone. Ships move/spawn only on water (terrain 4); bridges (5) block them. Docks are dry 2x2 footprints with an orthogonal water neighbor. Fishing uses the existing FARM opcode and gathers indefinitely like farms. Shared army/building caps are unchanged.
