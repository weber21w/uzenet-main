# Iteration 37 status

This pass adds the first Joust 7800 graphics-ripping pipeline for the Uzebox target.

## Added

- `tools/rip_7800_gfx.py`
  - emits 8-bit indexed PNG sheets
  - each sheet is aligned as 16 x 16 tiles maximum
  - each tile is 8 x 8 pixels
  - writes `joust_gfx_manifest.json`
  - writes `joust_gfx_manifest.h`
  - writes `joust_gfx_asm_reference.txt`
- `make rip-gfx`
  - default output directory: `assets_png`
  - optional `GFX_ROM=/path/to/JOUST.a78`
  - optional `GFX_ASM=/path/to/joust7800-disassembly.txt`

## Current decoder state

The tool is functional without a ROM: it creates deterministic placeholder PNG sheets and manifests. This lets the Uzebox tile-bank and renderer pipeline be developed immediately.

With a ROM, it performs a first-pass MARIA 2bpp linear preview from known render-pointer regions. This is useful for locating graphics, but it is not yet a final per-object decoder. Some 7800 graphics will need asset-specific frame boundary and palette-width handling once the actual ROM binary is supplied.

## Output sheets

- `birds_airborne.png`
- `birds_walk_spawn.png`
- `riders.png`
- `eggs.png`
- `pterry.png`
- `troll.png`
- `explosions_dissolve.png`
- `platforms_lava_bridge.png`
- `hud_font.png`
- `score_popups.png`

All PNGs are 8-bit indexed and use a logical RGB332 Uzebox-style palette. Palette index 0 is transparent/background.

## Usage

Placeholder/layout mode:

```sh
make rip-gfx
```

ROM preview mode:

```sh
make rip-gfx GFX_ROM=/path/to/JOUST7800.a78
```

With disassembly reference report:

```sh
make rip-gfx GFX_ROM=/path/to/JOUST7800.a78 GFX_ASM=/path/to/joust7800-disassembly.txt
```
