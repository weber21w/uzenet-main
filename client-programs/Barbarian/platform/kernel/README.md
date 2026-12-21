# Barbarian kernel copy

The normal SFA2 build uses this game-local copy of the Uzebox core, its headers,
SPI RAM library and Petit FAT sources. Other stock video modes and unused binary
assets are not included; the active raster/mixer remain in `../sfa2`.
The repository-wide kernel is not modified. `upstream.json` records the original
bytes of all 36 copied source/header files. Original copyright and GPL notices
are retained, with the repository's license copied alongside them.

Local differences:

- `uzeboxCore.c`: remove the two C controller polling routines.
- `controllers.s`: implement those routines with one eight-bit read per port. B
  fires/confirms; Y backs out of menus or decapitates offline. Unused high
  status bytes are cleared. The game does not use plug-detection metadata, so
  its tail-clock probe is omitted. The four-button reset chord and explicit
  latch/settling delays remain; interrupts stay enabled for sync/audio.
- `uzeboxVideoEngineCore.s`: include the existing conditional UzeNet blanking
  hook directly. Previously the build script inserted this same call.

The game-specific bus guard in `../graphics_bus.s` uses this build's fixed
`FIRST_RENDER_LINE=68` and `FRAME_LINES=128`. Both `Initialize()` and the game's
only `SetRenderingParameters()` call request those constants. A future variable
picture geometry must update the guard too.

See `../../docs/eight-bit-controls.md` for the current bindings and validation,
and `../../docs/kernel-assembly.md` for the preceding optimization checkpoint.
