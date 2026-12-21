# Blood command batching (local, unpublished)

The MortalKombat renderer audit identified separate blood bounds and blending
blood into each composed row as possible improvements. Neither is ported yet:
its complete row history requires 1,488 SRAM bytes, and Barbarian has little
flash or stack room. This pass first reduces the existing painter's command
transactions without changing its ordering, clipping, or deposits.

`BloodStamp` now reads up to four three-byte rectangles at once into a reusable
12-byte command window. The old window held one rectangle. The output row stays
separate, so drawing a drop cannot corrupt the following commands. Each transfer
still passes through the existing audio service and raster guard; no interrupt
masking, SD reads, asset changes, or new SPI reservations were introduced.

A four-droplet sword mask needs three command reads (index, count, rectangles)
instead of six. Across every mask and both floor modes, the independent host
check counts 2,418 reads instead of 5,280, a 54.2% reduction. It checks the exact
bytes transferred, including empty and partial batches. Existing pixel checks
also cover mirrored and clipped sprays, moving neck attachments, head bounces,
drag trails, permanent pools, and rollback cleanup.

Matched 48-call actual-AVR traces after two warmups show a small whole-render
change for sword wounds: 23.218 ms before, 23.129 ms after (about 0.4%). This is
not a substantial frame-rate improvement. Cached-buffer swaps are excluded;
all 48 wound calls compose pixels. Moving and camera traces remain separate in
the evidence because code layout and raster phase can affect their timing even
though their no-blood path is unchanged.

The build uses 61,050 / 61,440 flash bytes and 3,612 / 4,096 static SRAM bytes:
54 more flash bytes and nine more SRAM bytes than the preceding build. SPI
reservations remain 130,441 / 131,072 bytes. Fresh 50 Hz drawing is still not
achieved. The public build remains unchanged.

Final validation passes 113 actual-AVR gameplay cases, menus, HUD and stage
pixel checks, all 24 complete effect waveforms across both lanes, and five
settled two-console network checks. The mixer passes 864 instruction paths.
The gameplay run observes 328 stack bytes and 156 untouched SRAM bytes, with
no music/effect underruns or raster deadline misses. These are emulator
measurements; physical hardware was not tested in this pass.

Reproduce the command and pixel checks with `tests/check_blood.py`. Timing
evidence is in `build/blood-batch-before-measured/results.json` and
`build/blood-batch-after-measured/results.json`; the immutable baseline ROM and
source are in `build/blood-batch-before`. Consolidated final validation is in
`build/blood-batch-render-summary.json`.
