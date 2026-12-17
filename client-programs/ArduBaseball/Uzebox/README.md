# Port source notes

- `UzeboxPlatform.cpp`, `main.cpp`, and `Menu.cpp` adapt the original platform
  interface to the local Uzebox video mode, SNES controllers, and mixer.
- `videoMode/` replaces mode 23's monochrome scanout with a local 136x80
  four-colour planar raster. A single 2,720-byte framebuffer holds two horizontal
  1bpp planes; the unrolled raster emits one pixel every 11 clocks across 160
  physical scanlines. Seven additional native scanlines render 28 ROM tiles
  from a 29-byte HUD map (including one prefetch sentinel); no HUD pixels or
  clears touch the bitmap. A row palette shades the green grass in world coordinates.
  The shared kernel is not edited.
- The main loop schedules two-field deadlines and paints after active scanout,
  inside the approximately 6.0 ms blank interval. `ColourGraphics.cpp` clips
  masks and rectangles; `ColourBlit.S` composites byte rows, including shifted
  and clipped edges. Coloured footballers use one masked two-plane sprite pass.
- `tools/generate_colour_assets.py` converts the original page-packed artwork
  to horizontal masks, removes grass dithering from white field lines, crops
  transparent animation margins, and generates white/red/referee sprite bundles.
  The original source artwork remains available to the Arduboy/Windows build.
- `SerialLink.c/.h` and `NetworkWorkspace.c/.h` were adapted from the adjacent
  BoneShakers implementation of the COTD cable protocol. Abort bookkeeping has
  separate bytes so checking it before READY cannot mistake READY flags for a quit.
- `SoccerNet.c/.h` adapts BoneShakers' UART-v4 client to fixed four-seat matches;
  the cold-start AT bootstrap follows `CatacombsOfTheDamned/UzeNet.c`.
- `vendor/uzenet/` contains the shared minimal UART-v4 transport, its AVR assembly,
  C reference implementation, cancellation helpers, and ROM identity definitions,
  copied from the adjacent BoneShakers Uzenet vendor directory.
- `tools/patch_inline_mixer.py` creates a private sound-core shadow using the
  adjacent BoneShakers fix for UART=2 leaving r1 nonzero. It preserves the
  scanline service's instruction timing and never modifies the shared kernel.
- `tests/emulator_smoke.c` peripheral stubs and the local TLS/UDP test plumbing
  are adapted from the adjacent BoneShakers CUzeBox fixtures.

The simulation changes extend input storage to four canonical seats, keep two
selected footballers per team in cooperative matches, reset match state between
sessions, and make selection markers and multiplayer results unambiguous.

The expanded renderer adds a full-pitch radar and a separate indicator pass for
both controlled players on each team. Fixed edge lanes distinguish offscreen
seats, and the local seat has a highlighted badge. Renderer-only tests construct
dense and offscreen scenes in emulator SRAM without changing the deployed ROM.

`Session.cpp` implements the confirmed-input lobby, balanced seat assignments,
ready countdown, shared pause, results voting, and rematches. Player 1 sends one
initial settings record in the existing two-byte input word before readiness.
`Settings.cpp` stores options in EEPROM block 0x534f, with a version/check byte,
and avoids unchanged writes. No EEPROM-wide formatting is performed.

Controller state is now 16 bits. Uzenet retains its two-byte seat stride; UzeLink
carries the upper byte in the existing second gameplay byte. L+A/B/X/Y selects
a teammate by stable roster order, and optional B charging shoots on release.
The compatibility hash and release identity separate this build from prior ROMs.

The native fixtures also validate each actual AVR assembly compositor against
an independent pixel oracle (`tests/colour_oracle.h`), check every emitted
colour pixel, and fail if painting crosses into active scanout. The dense
fixture includes all eleven people, HUD, radar, and match message transitions.

Uzenet uses `INPUT_STREAM` v1 with independent `UN_INPUT_WRITE` datagrams and
`UN_INPUT_FRAME` events. Four local history slots retain immutable submitted
inputs until the ESP watermark acknowledges them; four remote slots hold the
confirmed inputs. The two-frame capture horizon is paced at 30 Hz from the
latest 60 Hz SNES latch. Only the main update consumes frames. Two initial
neutral frames replace the endpoint EXCHANGE delay; its delay/window are zero.

Network work continues between gameplay deadlines. Pre-paint service is sliced
to one byte so a VSYNC interrupt cannot defer a packet's entire parsing work
into the painting interval. Uploads precede physics/rendering and no diagnostic
RPC competes with them. Native `tests/input_latency.h` probes controller capture,
packet queuing, actual ESP decode, UDP sends, confirmation and application.

The radar's 186-byte interleaved layer is composited into bitmap bytes 14..16
at scanout. A balanced 37-cycle row setup and prefetches inside the existing
pixel padding retain the 11-clock bitmap cadence. Markers remain opaque; a
60 Hz checkerboard alternates the black paper against the preserved game
pixels. Layer contents update at 30 Hz. Both phases and every output-clock
offset are checked by the native fixture. The local solid/blend preference is
stored in the previously reserved EEPROM byte 5; old settings remain readable.

The default UART is 57600. `SOCCER_UART_BAUD=115200` selects a tested emulator
variant with the larger PA7 tail reserve and matching temporary AT baud switch.
Physical ESP/console verification is still required before making it default.
