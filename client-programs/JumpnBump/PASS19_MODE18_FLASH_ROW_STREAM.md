# Pass 19 - exact-row flash reduction

The exact RGB332 background remains unchanged. Pass 19 removes the 10-bit logical tile map and 12-bit tile-to-row metadata from program flash.

Cold startup uses a 6,352-byte scanline-major vertical-delta row-ID stream to expand both the 16-bit SPI row-pointer VRAM and the exact RGB332 SPI restoration cache. Runtime edge-pointer preparation uses a second 2,194-byte stream containing only source columns 0..15, which are the only columns that can become the two left-edge tiles of the 240-pixel camera.

The old metadata consumed 11,835 bytes. The two replacement streams consume 8,546 bytes, recovering 3,289 bytes before the small decoder code. The runtime stream is CPU/flash-only and runs before VSync; the four-rabbit post-VSync compositor path is unchanged.

The 672-byte Pass-18 edge cache is retained; this pass intentionally targets flash only.
