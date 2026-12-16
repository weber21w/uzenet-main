# Iteration 14: standard build correction and SRAM cleanup

## Corrected Uzebox link

The project already had the requested standard directory structure, but the
iteration 13 Makefile omitted the Uzebox linker script.  It now links with:

```make
LDFLAGS += -T $(KERNEL_DIR)/uzebox_linkscript.x
```

This is required for the kernel's expected section and SRAM placement.

The Makefile also now provides:

```sh
make elf        # compile, link, map, and size without packrom
make hex        # build ELF and HEX without requiring a UZE package
make            # complete build including UZE packaging when packrom exists
```

`verify-tree` reports a direct error when the directory was copied to the wrong
location or the game source files are not immediately above `default/`.
The `.uze` rule now depends on the generated `.hex`, so parallel builds cannot
attempt packaging before the HEX exists.

## SRAM recovered

Two redundant allocations were removed:

- The game no longer mirrors the physics engine's sixteen per-ball rail flags.
- The ball render cache is packed from six bytes per ball to two bytes per ball.

This saves 80 bytes of static SRAM:

```text
old duplicated rail flags:       16 bytes
old render cache:                 96 bytes
new render cache:                 32 bytes
net static SRAM reduction:        80 bytes
```

Updated application-only directional estimate:

```text
flash-like: approximately 43.8 KiB before final AVR-GCC/kernel link
static SRAM: approximately 1,070 bytes before final kernel allocation
```

Updated estimated allocation floors:

```text
RAM_TILES=24: approximately 2,726 bytes; 1,370 remain
RAM_TILES=32: approximately 3,006 bytes; 1,090 remain
RAM_TILES=40: approximately 3,286 bytes;   810 remain
RAM_TILES=48: approximately 3,566 bytes;   530 remain
```

These figures remain directional.  The authoritative result is the official
AVR-GCC `Uze8Ball.map` and `avr-size` output.  Begin with `make safe` or
`make balanced`; use `make playtest` only after checking stack stability.

## Validation performed

- Every C source passes `-Wall -Wextra -Werror` host syntax checking under the
  compact Mode 13 configuration.
- A dry run from `demos/Uze8Ball/default` compiles every game source from `../`.
- The emitted link command includes `../../../kernel/uzebox_linkscript.x`.
- The archive root is exactly `Uze8Ball/`, not a nested hardware/project path.
