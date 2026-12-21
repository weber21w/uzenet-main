# Iteration 48 status

Iteration 48 adds a renderer timing/cost estimator for the 160x192 Mode-3-like backend.

New APIs:

```c
typedef struct JoustVideoMode3LikeCostEstimate {
	u32 background_pixels;
	u32 sprite_scanline_refs;
	u32 sprite_pixel_tests;
	u32 sprite_opaque_pixels;
	u32 estimated_pixel_ops;
	u16 dirty_tile_count;
	u16 vram_update_count;
	u16 vram_update_overflow_count;
	u8 sprite_cell_count;
	u8 sprite_overflow_count;
	u8 busiest_scanline;
	u8 busiest_scanline_sprite_count;
	u8 scanline_overflow_count;
	u8 has_sprite_overflow;
	u8 has_scanline_overflow;
	u8 has_vram_update_overflow;
} JoustVideoMode3LikeCostEstimate;

void JoustVideoMode3Like_RebuildCostEstimate(void);
const JoustVideoMode3LikeCostEstimate *JoustVideoMode3Like_GetCostEstimate(void);
```

The estimator is built from the same renderer-facing state as the eventual AVR renderer:

- 20x24 tile VRAM and dirty tile state
- VRAM update command count
- flat 8x8 sprite-cell list
- per-scanline sprite lists
- generated 4bpp tile-bank pixel fetches

Reported costs include:

- full background pixel count: 160 x 192
- sprite-cell scanline references
- sprite pixel tests after clipping to the 160-pixel line
- nontransparent sprite pixels
- total estimated pixel operations: background pixels + sprite pixel tests
- overflow flags for source sprite list, scanline sprite lists, and VRAM update commands

This is not a cycle-accurate AVR measurement yet. It is a stable workload estimator that identifies expensive frames and confirms whether renderer structures are within expected limits before writing the custom scanline code.

Regression tests now verify that the cost estimate matches an independent pass over the scanline lists and generated sprite pixels.
