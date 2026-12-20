# Full-circle camera preview

The renderer now rotates around all four sides of a world-space table mesh.
There are 64 yaw steps, 5.625 degrees apart, with integer perspective and
Q7 camera rotation. The table is automatically framed to keep its long end
inside the 192x136 picture. This changes camera distance as the view turns.

The title's six-shot attract rack now makes a full orbit rather than rocking
between nine shifted views. It advances one yaw step every 12 video fields.
While aiming, hold R + Left/Right, or right-drag a mouse, to rotate without an
end stop. R + Up / right-drag up returns to the default broadside view.
R + Down / right-drag down restores the small automatic aiming camera.
Normal right-click, spin, elevation, pause and two-player mouse ownership
retain their existing behavior. The gameplay camera freezes through the cue
stroke and rolling shot. HUD and menus stay upright.

The table includes its top, four apron faces, bevels, cushions and six pocket
mouths. Balls remain shaded camera-facing circles with stable stripe caps.
Their centers, size, airborne lift, ghost, aiming guides and the cue share the
rotating projection. The cue is now a projected world-space line with a white
tip, instead of fixed-orientation screen artwork. Balls are sorted by depth.
Lighting follows the camera so the near apron stays legible from every side.

Seventeen quarter-turn backgrounds are generated from the mesh once during
startup. Table symmetry supplies the other views. Each scanline is encoded
in a 32-byte run record; the authoring oracle checks that the worst row uses
only 25 bytes. Rendering reads these short records directly and paints the
hidden framebuffer. A complete frame publishes at VSync. There is no
per-camera-step mesh rebuild during play. Initial cache generation adds a
few seconds before the title appears.

SPI RAM bank zero retains both output buffers and the practice snapshot at
0x8000..0x8fff. Bank one contains 17 x 3072-byte scanline caches at
0x0000..0xcbff; the startup rasterizer uses 0xd000..0xf3ff as scratch.
All addresses stay within a bank. Interrupted SPI operations still retry.
Static SRAM decreases by one byte to 3263 bytes, leaving the existing
64-byte guard and 400-byte main-stack reservation intact.

The gameplay sources, production simulation flags and networking are
unchanged. Crossplay compatibility remains power-r1, 0x9f9e1acd. Camera input
is consumed by the existing presentation adapter before gameplay packets are
used or transmitted. Link order keeps the non-LTO transport helpers near the
LTO game code to avoid an AVR binutils short-call relaxation overflow; their
source and compiler flags are unchanged.

The cartridge remains one padded .uze with its complete embedded payload
using packrom dependency=. No separate SD data file is needed. This is a
local preview, not a new public release or physical-console qualification.

Validation checks every generated background pixel via an independent
integer raster oracle, all 64 projected pocket locations, both framebuffer
banks, dirty restoration, procedural cue cleanup, interrupted SPI, atomic
publication, fonts, menus and the practice reservation. Controller-only AVR
checks cover complete title and manual orbits, wrap, game-state preservation,
maximum-power shot pacing, camera freeze, menus and mouse input. Exact
receipts and captures are saved as docs/validation/orbit-360*.

The final candidate uses 61,068 program bytes and a 61,992-byte padded cartridge.
SHA-256: `6cc9f455862dc02c5c58b2deedc6d2264dbcf6879cb006d122905a901cf10bdd`. Native boot/cache initialization
completed within 390 video fields (6.5 seconds). The orbit test measured
21.312 title physics updates/second during the busy opening sample; the later
full-demo sample measured 22.25. The maximum-power shot measured 21.848 updates/second
against the 22 Hz target. Peak observed redraw time was four video fields.
Neither static guard nor main-stack margin watches were hit.

A complete six-shot match with published Uze8Ball build 8 passed against the
private real TLS Room/Identity services. Ball and match records were identical
after every shot, including the called eight and final winner. Moving only
the 3D player's camera left both peers' game records unchanged. No new public
WAN or hardware qualification is claimed.
