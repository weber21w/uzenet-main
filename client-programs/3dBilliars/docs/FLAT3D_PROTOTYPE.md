# 3dBilliars flat-shaded prototype

This is a separate local Git repository derived from Uze8Ball build 7, not a
replacement of the original directory or the older `3dBilliards` experiment.
The project is deliberately named `3dBilliars` as requested.

## Rendering

- A fixed-angle perspective camera with small aiming parallax projects the unchanged 176×80 world into a
  192×136, 16-colour SPI RAM framebuffer. No floating point is used on AVR.
- Broad flat polygons form the table body, wood bevels, cushions and six wells.
  The generated table uses the same world mouth/well coordinates as physics.
- Small depth-scaled, flat-shaded ball silhouettes have stable white stripe
  caps, a highlight and a contact shade. Balls sort from far to near. Visual
  rotation is simplified; these are projected bitmap shapes, not a rotating
  triangle mesh or a freely moving camera.
- Revision 2 raises the camera and reduces perspective taper: cloth depth is
  74 pixels instead of 64, with the far edge 126 pixels wide instead of 106.
  Round six/seven-pixel ball contours keep their complete lower edge. A
  diagonal shade facet and gray white-ball/cap shading replace the old
  felt-colored bottom strip; a separate black contact shadow sits below.
- Compact screen-UI art omits 27 unused 2D base tiles (864 ROM bytes). Logical
  game tile IDs remain unchanged; the renderer maps fonts and the power meter
  to their compact storage offsets. The original table tiles remain in the
  host-only geometry reference fixture. No runtime data file is introduced.
- Nine prerendered table caches occupy bank 0 at 0x9000..0xfbff and bank 1 at
  0x0000..0xd7ff. This avoids generating polygon spans during shots. Output
  framebuffers remain in bank 0 at 0x0000 and 0x4000, and practice at 0x8000.
  Camera motion holds during the stroke/physics; see CAMERA_PARALLAX.md.
- All changes target the hidden framebuffer. VSync publishes only a completed
  frame; dirty spans are restored from the cached table. SPI transactions retry
  if scanout interrupts them. HUD, menu cursors and English controls remain in
  screen space while aiming/placement overlays follow the table camera.

## Simulation and compatibility

The shared gameplay, fixed-point physics, rules, inputs and networking are
byte-for-byte source copies of the shipping baseline. In particular:

- `billiards_game.c`, `uze_billiards.c/.h`, `billiards_config.h`;
- `pool_input.h`, `pool_clock.h`, math/orientation tables;
- `pool_net.c/.h`, `pool_net_avr.c` and `network/vendor`.

`shared-core.json` pins 45 source inputs and the exact production preprocessor
profile. Packaging rejects any changed pinned input or profile before using
compatibility ID **0x0a3f1f64**. Host-only network fixtures use a different ID.
The room identifier, four-byte input samples, race-dependent compatibility,
name exchange, start barrier, confirmed input pipeline and state hashes are
unchanged. This permits the original Uze8Ball build 7 and this visual fork to
play each other with the same race setting. Future physics/rules/input changes
must revise compatibility on both sides rather than bypassing the check.

## Verification

`make test` runs the inherited gameplay, geometry, collision-energy, mouse,
audio and network tests plus the new renderer and compatibility checks. The
renderer checks cover projected well centres, dirty restoration against a full
redraw, both buffers, stripe caps, stable scenes, UI coordinates, interrupted
SPI retries and atomic publication. Packaging tests reject changed shared code,
changed flags, a truncated program, incorrect padding and corrupt payloads.

`docs/validation/flat3d_crossplay.json` identifies the complete mixed-renderer
match. It uses two real AVR emulator instances connected through private local
TLS Room and Identity services, fresh test identities, read-only observations
and ordinary joypad inputs. Ball and match bytes are compared after every shot;
the game's original periodic state-hash exchanges remain enabled. A legal
called-eight finish completes the race-to-one match after 11 shots, 0–1.
The maximum-power timing test completed 237 physics ticks; simulation versus
video elapsed time differed by under 0.1%, with seven fields worst phase lag. This is local TLS
crossplay evidence, not a new test against production uzenet.us.

`flat3d_title.json` and `flat3d_mouse.json` record title/Instructions/race,
practice entry, both mouse ports, SuperMouse, simultaneous joypad+mouse and
local two-mouse port ownership. No AVR game-state writes are used. Stack watches
cover 64 bytes above static SRAM and the lowest 16 bytes of the main-stack area.
`flat3d_maximum_break.json` records the maximum-power break timing.

The production image is one **61,992-byte padded `.uze`**, containing a
60,380-byte program and its 40-byte appended dependency manifest. Static SRAM
is **3,263 bytes**, ending at **0x0dbf**; 65 bytes remain before the reserved
palette, including the 64-byte guard. The main stack reservation is 400 bytes.
Only **1,060 program bytes** remain below the 60 KiB bootloader limit. Further
visual features will need art/code compaction; keep the packaging/memory gates.

Physical console/Hyperkin hardware and production-WAN qualification are still
outstanding. The fixed camera, tiny ball markings and projected legacy cue
art are prototype limitations. Earlier ITERATION documents describe the
imported 2D baseline. The original Uze8Ball catalog and rolling release are preserved. A separate 3dBilliards build 1 entry is now
published at https://uzenet.us/roms.html#3dbilliards; its stable cartridge link
is https://uzenet.us/api/roms/45/download. See
`docs/validation/flat3d_publication_build1.json` for the publication and public
HTTPS verification receipt. The Uze8Ball entry and all other cards are unchanged.

## Reproduce crossplay

Build a host-only planner with `sh tools/build_match_planner.sh /tmp/pool-plan.so`.
Then run the following with a current CUzeboxEX TLS build, the Uzenet service
source tree and a copy of the pinned original cartridge plus its symbols:

```sh
python3 tools/test_crossplay.py \
  --emulator /path/to/cuzebox \
  --server-root /path/to/uzenet-nano \
  --network-tools /path/to/CUzeboxEX/tools \
  --peer-rom /path/to/Uze8Ball.uze \
  --peer-elf /path/to/Uze8Ball.elf \
  --planner /tmp/pool-plan.so \
  --work-dir /tmp/new-crossplay-run
```

This creates local test identities; it requires no production credentials.
