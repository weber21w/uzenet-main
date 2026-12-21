# Gauntlet local kernel

Both normal and TAS builds now use the kernel sources and headers in this
folder (`KERNEL_DIR=../kernel` from `default/`). No compiled kernel dependency
comes from the parent Uzebox checkout. The game-specific scanline renderer
and 2A03 mixer remain in `../videoMode14` and `../audio`.

`upstream.json` records the source location, copy date and original hashes.
The copied Uzebox files retain their GPL notices and authors; Petit FatFs
retains its separate upstream license. Only the pieces needed by the current
builds were copied, including BL5 API declarations and the TAS FAT reader.
Unused generic functions in the retained C sources are linker-discarded.

## Eight-bit controller reader

Normal builds use `controllers.S` for both controller ports each field. It
clocks exactly eight bits and keeps the existing twelve-cycle latch/settling
delays. Physical controls are:

| Action | NES controller | SNES controller |
| --- | --- | --- |
| Fire / confirm | A | B |
| Bomb / back | B | Y |
| Pause / join | Start | Start |
| Directions / level-test modifier | D-pad / Select | D-pad / Select |

SNES A, X and shoulder buttons are beyond the eight-bit read and are ignored.
The reader translates the first two physical bits to the existing logical
A/B masks (256/1). Gameplay, snapshots, network inputs and TAS data formats do
not change. The four-button reset chord is both action buttons + Select +
Start, with no direction pressed, on either controller.

The generic connection detector is omitted: its serial-tail test requires
finishing the longer SNES transfer, and Gauntlet does not use device detection.
An unplugged port reads no buttons. The existing 16-bit status words and API
remain intact; unused button bits are cleared on each read. No interrupts are
masked in this routine. TAS builds retain the original 16-bit C reader and
original video services from the local copies.

Normal ELF files expose `gauntlet_pad8=1`. The shared Python test API translates
logical test inputs to physical port bits when that symbol exists. Electrical
controller tests opt out with `raw_controller_input=True`. Tests writing
player input directly to SRAM need no translation.

## Video services

`video.S` replaces the used subset of `uzeboxVideoEngine.c` in normal builds:
frame waits, fades and three empty stream-renderer hooks. It saves 50 bytes
from the historical shared-kernel implementation. `WaitVsync` retains signed
counts, consumes pending flags and calls the original `ClearVsyncFlag`.
Fades retain all twelve DAC masks, speed-zero behavior, blocking/nonblocking
entry points and the original speed-plus-one step interval.

Startup and rendering-parameter setup are still C. The raster interrupts and
SPI assembly are copied unchanged; future conversion can proceed locally
without affecting another game.

## Controller conversion measurements

This pass reduces normal application flash from 61,292 to 61,254 bytes,
leaving 186 bytes free. Static SRAM falls from 3,895 to 3,894 bytes; the stack
reserve rises to 202. The removed byte was unused connection status.

Real AVR calls through CUzeBox save 357 cycles per two-port read (701 to 344
including the same call fixture), about 12.5 microseconds per field at the
Uzebox clock. This is a local service measurement, not a new frame-budget
benchmark. The existing CUzeBox executable is reused throughout testing.

Checks and reports are under `build/kernel-pad/`:

- 512 physical input cases per firmware exercise both ports, action and
  direction combinations, high SNES bits, repeated latching, reset chords,
  return ABI and stack guards. CUzeBox's opposite-direction filtering is
  accounted for using the original reader as the physical-state oracle.
- All 16,176 protected raster/mixer/SPI bytes match except relocation operands.
- The local-kernel TAS UZE is byte-identical to the preceding TAS artifact.
- Live menu and level-9 pause/resume checks exercise the new input adapter.

No physical controller hardware test or full TAS replay was run this pass.
