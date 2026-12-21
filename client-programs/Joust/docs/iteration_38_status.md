# Iteration 38 status

This iteration turns the graphics-ripping scaffold into a real ROM-consuming pipeline using the uploaded `Joust (USA).a78` image.

## Changes

- `tools/rip_7800_gfx.py` now detects raw ROM vs. `.a78` headers and records ROM metadata in the generated manifest.
- The Joust ROM is detected as a 32 KiB raw image mapped at CPU `$8000`.
- The generated manifest records ROM size, header size, mapping base, and CRC32.
- CPU-address-to-ROM-offset mapping is now strict: RAM addresses such as `$2700` are no longer treated as cartridge offsets.
- `make rip-gfx` now quotes `GFX_ROM` and `GFX_ASM`, so ROM filenames with spaces work.
- With a ROM supplied, the ripper emits both named object-anchor sheets and full ROM-page preview sheets.
- The included `assets_png/` files in this iteration were generated from the uploaded ROM.

## Generated ROM sheets

- `birds_airborne.png`
- `birds_walk_spawn.png`
- `riders.png`
- `eggs.png`
- `pterry.png`
- `troll.png`
- `explosions_dissolve.png`
- `platforms_lava_bridge.png`
- `hud_font.png`
- `score_popups.png` remains placeholder because `$2700` is RAM-side score-popup character data
- `rom_page_a000.png`
- `rom_page_a800.png`
- `rom_page_af00.png`
- `rom_page_c000.png`
- `rom_page_d000.png`

## Decoder status

The decoder is still first-pass MARIA 160A-style 2bpp linear decoding. It is useful for locating art and filling 8x8 sheet slots, but exact object frame boundaries and per-object widths still need tuning.

## Verified

```sh
make clean && make test
make assets
make preview
make rip-gfx GFX_ROM='/mnt/data/Joust (USA).a78' GFX_ASM='/mnt/data/joust7800-disassembly.txt'
make uzebox-port-check
make && ./joust7800_port
make -C default -n
```
