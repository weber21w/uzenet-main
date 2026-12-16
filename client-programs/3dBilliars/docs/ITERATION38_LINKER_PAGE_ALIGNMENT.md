# Iteration 38: Mode 13 linker page alignment

Iteration 37 correctly detected that `PoolTableTiles` was not at flash byte
`0x0100`, but its C declaration used `aligned(256)`. With the AVR program-memory
object format/toolchain used by the project, that over-aligned the input section
and linked the table at `0x0400`.

Mode 13 uses the same `0x0100` low-page layout for cycle-selected ROM and RAM
tiles. The table therefore still must start at `0x0100`; accepting `0x0400` or
weakening the check would preserve the corrupted display.

This iteration removes the C `aligned(256)` attribute and generates a local
linker script from the stock `kernel/uzebox_linkscript.x`. The only generated
change is:

```ld
. = ALIGN(0x100);
```

inserted immediately after the interrupt vectors and before
`.uze_progmem_origin`. The normal post-link check still requires
`PoolTableTiles == 0x00000100`.

The game continues to compile the stock global Mode 13 sources. No local video
mode implementation is included.

Build:

```sh
make clean && make safe
```

Useful diagnostics:

```sh
make show-mode13-linkscript
make verify-rom-page
```

`docs/uzebox_linkscript_mode13_alignment.patch` contains the corresponding
one-line upstream linker-script change.
