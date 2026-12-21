# Iteration 49 status

Iteration 49 extends the 160x192 Mode-3-like renderer estimator from whole-frame totals into per-scanline workload tracking.

New API:

```c
typedef struct JoustVideoMode3LikeScanlineCost {
	u16 background_pixels;
	u16 sprite_pixel_tests;
	u16 sprite_opaque_pixels;
	u16 estimated_pixel_ops;
	u8 sprite_scanline_refs;
	u8 sprite_overflow_count;
} JoustVideoMode3LikeScanlineCost;

const JoustVideoMode3LikeScanlineCost *JoustVideoMode3Like_GetScanlineCost(u8 scanline);
```

The frame-level `JoustVideoMode3LikeCostEstimate` now also records:

- `max_scanline_pixel_ops`
- `max_scanline_sprite_pixel_tests`
- `costliest_scanline`

The runtime stats mirror those fields so the Uzebox-facing sanity path can inspect them without reaching into the cost-estimate object directly.

This gives the eventual AVR scanline renderer a better guardrail than whole-frame totals. The renderer can now identify which individual scanline is most expensive and how many sprite pixels it tests there.

Other changes:

- `joust_main.c` desktop Mode-3-like sanity checks now fail on sprite overflow, scanline-list overflow, or VRAM-update command overflow.
- Regression tests now independently recompute each scanline cost and verify the per-line API, frame max fields, and stats mirror fields.

Validation performed:

```sh
make clean
make test
make uzebox-port-check
```

All passed.
