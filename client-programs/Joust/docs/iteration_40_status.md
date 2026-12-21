# Iteration 40 status

This iteration keeps the graphics-ripping work moving in the correct direction after the raw ROM page sweeps proved visually misleading.

## Added

- Explicit MARIA pixel decode profiles in `tools/rip_7800_gfx.py`:
  - `pairs_msb`: bit pairs 76,54,32,10
  - `pairs_lsb`: bit pairs 67,45,23,01
  - `planes_hi_lo`: high plane in bits 7-4, low plane in bits 3-0
  - `planes_lo_hi`: low plane in bits 7-4, high plane in bits 3-0
- `--decode-profile` CLI option.
- `GFX_DECODE_PROFILE` and `GFX_RIP_FLAGS` Makefile controls.
- Cropped, scaled contact sheets under `assets_png/debug_contacts/`.
  - These are for human inspection only.
  - Source sheets remain the 8-bit indexed, 8x8-aligned PNGs at the top of `assets_png/`.
- `decode_profiles_contact_x8.png`, showing four sample objects across every decode profile/orientation combination.
- `decode_profiles_legend.txt`, documenting contact-sheet column order.
- Manifest metadata now records decode profile and orientation flags for every generated sheet/frame.

## Still not final art

The source PNGs are real ROM-derived MARIA slices now, but they are still extraction sheets, not hand-polished Uzebox graphics. The next steps are:

1. Choose/lock decode profile and orientation after inspecting contact sheets.
2. Assign final Uzebox palette indexes.
3. Convert selected ripped frames into the actual tile banks used by `joust_uzebox_assets`.
4. Replace placeholder asset-bank data with PNG-derived 4bpp tile data.
