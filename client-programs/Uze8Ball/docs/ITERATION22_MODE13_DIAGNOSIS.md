# Iteration 22: Mode 13 diagnosis

## Source comparison

The uploaded `videoMode13core.s` SHA-256 is:

```text
3ecd1478a99b7df07956b2da5f88e60b8889ae1a57618c5bf5fab985d61f5051
```

It is byte-identical to the current `Uzebox/uzebox` master copy checked during
this iteration. This was not a fork/version mismatch.

## One-cycle tile-row timing error

In the no-scroll scanline driver, an ordinary line takes this path after the
line counter comparison:

```text
breq not taken  1 cycle
WAIT 11        11 cycles
rjmp             2 cycles
                 ---------
                 14 cycles
```

The tile-row transition takes 13 cycles through either low-byte update path.
The next HSync therefore begins one CPU cycle earlier once every eight
scanlines. This matches a scope trace that shifts at tile-row boundaries.

Changing `WAIT r19,11` to `WAIT r19,10` would correct that isolated mismatch,
but it does not repair the no-scroll path's larger VRAM-layout problems.

## VRAM-layout mismatch

The no-scroll assembly renderer advances the VRAM pointer by eight bytes per
horizontal tile and by one byte per tile row. That is an interleaved layout.
The same mode's C `ProcessSprites()` and assembly `SetTile()` instead calculate:

```text
(y * VRAM_TILES_H) + x
```

That is linear layout. A background written by game code and a background read
by the renderer therefore do not describe the same cells.

## Reduced-VRAM overwrite

Upstream `InitializeVideoMode()` contains:

```c
for(int i=0;i<(30*28);i++) vram[i]=0x80+5;
```

This writes 840 bytes regardless of `VRAM_SIZE`. Iteration 21 allocated only
408 bytes, so initialization could overwrite 432 bytes beyond VRAM. The new
local Mode 13 C file uses `i < VRAM_SIZE`.

## Chosen correction

Iteration 22 uses `SCROLLING=1` with `Screen.scrollX=0` and
`Screen.scrollY=0`. That path consistently uses Mode 13's interleaved VRAM
formula in rendering, `SetTile()`, and `ProcessSprites()`.

A 32x16 VRAM allocation costs 512 bytes and supports the displayed 24x16
window. This is more SRAM than the attempted compact no-scroll allocation, but
it avoids kernel memory corruption and scanline-row jitter.
