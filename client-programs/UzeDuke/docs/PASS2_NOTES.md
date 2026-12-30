# Pass 2 engineering notes

## Movement units

Runtime position is stored as centered, `/8`-prescaled signed 8.8 coordinates in
32-bit variables. E1M1 needs more than signed 16-bit range once the fractional
byte is included. At cardinal headings forward speed is approximately 5 WAD
units per rendered frame, matching the reference viewer's nominal 300 WAD/s at
60 Hz.

## Projection

The source fixed-point renderer is 256x160. Pass 2 projects directly to 128x64:

- horizontal center/focal length: 64 pixels;
- vertical center: 32 pixels;
- source Z already has the 1.2 aspect correction baked in;
- vertical focal scale is therefore 4/5 of horizontal after 160 -> 64 scaling.

A 1024-entry `PROGMEM` reciprocal table stores `64/depth` in 8.8 form, replacing
per-endpoint divisions for the normal projection path. Division remains only in
rare near-plane clipping and in line-fragment interpolation around occluded
columns.

## RAM strategy

Mode 23 consumes 2 KiB for its two complete 1bpp framebuffers. Pass 2 adds only:

- 128 bytes: solid-column visibility mask;
- 48 bytes: maximum-depth explicit BSP stack (24 child IDs);
- small camera/view globals and ordinary call stack.

There is still no full per-vertex cache. The final analytical span representation
must remain similarly compact.

## Why the spawn view differs from the fixture

The source engine maintains top and bottom clipping functions through two-sided
portals. Pass 2 only marks fully solid wall columns. This correctly hides most
rear geometry behind one-sided walls, but it cannot yet hide rear geometry above
or below portal steps. The host spawn renderer currently emits 95 line fragments
instead of the exact 71-reference-fragment frame.

## Collision

Pass 2 adds a compact list of 321 unique solid/closed wall edges. Movement tests
the short old->new player segment against these edges and rejects crossings;
diagonal movement then retries X and Y independently for simple wall sliding.
This is deliberately a zero-radius collision model and does not yet implement
DOOM's player radius or step-height rules.
