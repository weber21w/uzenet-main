# Renderer 60 Hz verification

The renderer preserves its pixels while replacing clipped per-pixel rectangle
and text loops with native page-byte writes. Fonts are transposed once in flash.
No additional framebuffer or glyph RAM cache is allocated. Frame diagnostics
use five bytes of volatile SRAM.

`renderer_host_regression.c` compares 15,000 clipped rectangles, 38,909 glyph
placements and clipped HUD strings with the previous pixel reference. Existing
all-offset tile blit and checkerboard minimap references also pass.

`benchmark_minimap.py --scene full-frame --draws 600` compares the complete
starting-grid draw/Display loop including WaitVsync: 623 VSync ticks before,
600 after. `--scene stress --draws 6144` exercises every 16x16 camera alignment,
six circuit/mirror variants, four local slots, four visible racers at varying
angles, and four-car physics. The optimized path missed zero of 6,144 next
scanouts. The sweep is synthetic and never injects state into an online game.

The live test uses ordinary controller events and read-only SRAM diagnostics:

```sh
UFO_TEST_LAPS=3 UFO_INITIAL_PLAYERS=2 UFO_JOIN_BETWEEN=1 \
  node Tools/test_public_profile8.js
python3 Tools/verify_render_gp.py /path/to/run default/UfoRace.uze \
  Tools/public_latejoin_result.json
```

Every current human must finish three laps, agree on final results and scores,
and report zero missed scanouts. Both newcomers connect at race-one results,
inherit their CPU scores, and race rounds two and three as humans. The test also
checks the final-to-new-event transition and zeroed scores for all four clients.
Saved events and transitions are audited by the second command, which binds the
report to the exact cartridge SHA-256. The successful run recorded 32,740 measured
client frames with zero misses and 43,084 matching remote snapshot observations.

The scanout deadline is the next Mode 23 frame flag, not a change of the kernel's
VSync counter: those occur at different scanline positions. Counters cover the
full active GP loop, including transport, physics, UI and Display. Emulated-video
60 Hz is independent of slower host wall-clock rendering of four browser AVR
instances. This is not a physical ESP or hardware timing qualification.
