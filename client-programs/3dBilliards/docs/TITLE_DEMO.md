# Live title attract demo

The current preview adds a [full-circle camera](ORBIT_360.md) to this demo.

The title now rehearses the verified six-shot rack using the actual fixed-point
physics engine. It breaks, waits for the balls and pocket animations to settle,
lines up the next shot, and pockets the eight before resetting the rack. The
camera keeps sweeping throughout the shots. The compact title menu stays active.

This is a scripted attract sequence from a recorded winning rack, rather than a
new CPU opponent. It uses the same collisions, cloth, cushions and pockets as
normal play. A two-second setup between shots provides a visible cue stroke;
the complete sequence loops after roughly a minute.

The title owns disposable rack records. Its script cursor and setup timer reuse
otherwise idle turn fields, and its pacing reuses the existing fixed-rate clock.
Local Match, Practice and the online start barrier create a fresh standard game;
the demo cannot become a player's saved match. Instructions temporarily suspend
it. Selecting a menu option still works with either supported controller type.

No static SRAM was added. The old baked rack pixels are omitted from the 3D
cartridge, and pre-break balls now use the same live facet renderer as rolling
balls. Original 2D/Mode13 reference artwork remains available to its existing
builds. This recovers the ROM needed for the attract logic. All runtime content
remains in one padded .uze with its appended packrom dependency payload.

The shared physics and networking remain unchanged, including compatibility
0x9f9e1acd with Uze8Ball build 8. Presentation-only conditionals select the title
demo, live-ball rendering and menu pacing. Static SRAM remains 3,264 bytes with
the 64-byte guard and 400-byte main-stack reservation intact.

Tests cover all six physical shots and the pocketed eight, reracking, starting
Local Match during a moving break, clean Practice entry, glyph and framebuffer
oracles, atomic swaps and interrupted SPI. Native AVR tests check the whole demo
loop, camera views, fixed-rate pacing, menu/race/Instructions navigation, both
mouse ports and clean new-game records. Receipts and the captured demo are in
docs/validation/attract-demo*. This candidate is not published yet.

The tested candidate is 61,992 bytes (61,150 program bytes), SHA-256
`dcfdab6572a78ce95987c0b8cbc03edde60501330a89b8bee77e41e7c06e7253`. The AVR demo maintained 22 updates/second.
A complete six-shot mixed 2D/3D match passed against private real TLS services,
with identical ball and match records after every shot. This is emulator
validation; no new production-WAN or physical-console test is claimed.
