# Iteration 56 Status

Focus: separate prepared sprite-span commands from the packed scanline render loop.

Changes:
- Added `JoustVideoMode3Like_RenderScanlinePackedFromSpans()`.
- The new function copies the packed 4bpp background row, then applies a caller-supplied span command list.
- Updated `JoustVideoMode3Like_RenderScanlinePackedDirect()` so it only builds the current scanline span list and delegates rendering to the span-fed renderer.
- Preserved invalid-scanline clearing and internal row/span count clearing behavior for the direct path.
- Added regression coverage that builds span commands separately, renders from them, and compares the result against the unpacked scanline reference.

Why this matters:
- This gives the future AVR scanline routine a clean contract: background row copy plus a small prepared `data/mask` span list.
- It keeps sprite command preparation outside the hot path, which is the right shape for either a pre-VBlank/pre-scanline builder or an SPI-RAM-backed command stream.

Validation:
- `make test`
- `make uzebox-port-check`
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1`
- `make uzebox-port-check` again after the RLE check
- `default/Makefile` AVR dry-run with `make -n`
