# Movement-only actor saves and projectile terrain assembly

This pass removes redundant actor-kind SPI writes from ordinary movement
and converts ProjectileTerrainCell and ProjectileTerrain to assembly.
Flash moves from **61,036 to 61,034 bytes**, saving **two bytes overall**
and leaving **406 free**. Static SRAM remains **3,881 bytes**, with
**215 bytes reserved for the stack**.

## Movement-only saves

Full Put stores the eight-byte native actor record, both kind lookups,
changed cached Y with SPI write-through, and the cached timer. Ordinary
movement changes position, direction, flags, health/state and timer but
preserves kind. Its two kind writes therefore repeat existing values.

The default Move, Slime and Teleporter paths now call PutMotion. It shares
Put's assembly record/Y/timer code while skipping both kind writes. The
mode survives the bulk SPI write in ZH, which that kernel helper preserves.
There is no additional array, cache or persistent state. Full Put still
handles creation, damage, transformation, removal, content initialization,
melee updates and generator saves. Its shared-entry dispatch costs seven
additional instruction cycles compared with the prior full path.

PutMotion's contract requires that kind is unchanged and both lookup bytes
already match it. An audit of **all 354 packaged variants**, spanning the
101 level files and **3,738 live native actor records**, finds matching
initial kinds. Runtime constructors and kind-changing operations retain
full saves. Future callers must honor this contract; arbitrary debug
fixtures must initialize the kind lookups as well as the native record.

TAS builds map movement saves back to full Put. The TAS assembly input
section remains **100 bytes, byte-for-byte identical** to the previous
version. Ordered writes are retained in that mode.

Eight interrupt-free real-firmware cases compare the old full save with
PutMotion using the kernel SPI driver. They cover both cache pages,
changed/unchanged Y, empty records and active enemy kinds. Each checks the
complete 128 KiB SPI image against a write oracle, source preservation,
cached Y/timer, unchanged globals and return ABI. PutMotion saves exactly
**209 cycles per call** in every case.

## Projectile terrain probes

ProjectileTerrain retains the current, top, left and top-left probes in
the same short-circuit order. The preceding Y cell still wraps as a byte;
the preceding X anchor still masks to 63. ProjectileTerrainCell retains the
terrain-first check, out-of-level handling and destructible-wall exception.
TerrainAt's existing preservation of r20/r21 avoids a cell-probe stack
frame; the production helper and raw SPI reader are exercised by the tests.

The linked terrain routines shrink from **78 + 132 bytes to 64 + 108**.
Caller/layout effects leave a 26-byte firmware saving, offsetting the
24 bytes added for the shared PutMotion entry. The terrain conversion is
used in both builds and retains read order. No gameplay rules, projectile
limits, raster code, SPI transfer timing or networking behavior change.

## Targeted verification

- **16,384 AVR save cases** cover both build modes, full and motion entries,
  all owner-byte values, byte-coordinate patterns, changed/unchanged Y,
  empty/live records and word timer truncation. Ordered effects and final
  data match retained C rules. The TAS Put bytes are also compared directly.
- **65,536 terrain cases** cover every byte-coordinate pair, using the real
  terrain helper. Results and ordered SPI/kind reads match retained C,
  including 18,096 destructible-wall reads across the reference and new paths.
- The eight real-SPI comparisons above verify actual helper contracts and
  isolated cycle savings. The save-test generator initially had a signed
  overflow in its synthetic timer expression; using unsigned word arithmetic
  fixes the harness without changing game code.

The final level 9 two-player cardinal walking/shooting run matches all
**52 serialized gameplay fields and actor/NES/projectile hashes through
120 updates**, plus **three complete 128 KiB SPI snapshots**. Missed frames
remain **6**. Average elapsed cycles fall from **110,626.51 to 110,490.61**;
maximum cycles fall from **493,657 to 492,755**. Those elapsed measurements
include video/audio interrupts and frame-boundary effects. Heavy rendering
frames still overrun.

No full TAS replay, diagonal rerun or hardware certification was performed
this pass. The firmware CRC and all **114 bundled assets** verify. All
emulator tests reuse default/cuzebox.exe; no executable copies were made.
The build remains local and uzenet.us is unchanged.

Reports and previous source/firmware are under `build/actor-state/`. The
final gameplay trace is `build/monster-animation/actor-state-final/`.

UZE SHA-256:
`57b086b9aec8ee2cf1054c0300f0e6f8731936f8dbcbe3e7bb708d4031006336`.
