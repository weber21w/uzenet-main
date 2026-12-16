# SPI-RAM bitmap renderer

The source has switched from Mode 13 software-sprite admission to Mode 748's
192×136, 16-colour bitmap output. A standard 128 KiB SPI-RAM module is required.

Build 4 is published on [uzenet.us](https://uzenet.us/roms.html#uze8ball).
The public download and all fifteen release assets were fetched over HTTPS and
matched their staged hashes. Earlier releases and unrelated download cards
were preserved.

## Presentation

Two 16 KiB SPI-RAM slots contain independent frame images and their metadata.
Each image has 13,056 pixel bytes: 11,424 for the 168-pixel right region and 1,632
for the 24-pixel left region. Mode 748 streams the right region from SPI RAM;
the visible left region is copied into its SRAM row descriptors at commit time.

For each hidden buffer, the renderer compares the current ball/overlay records
with the records last rendered into that buffer. Changed objects dirty both
old and new footprints. Dirty tile spans are restored from the ROM table art,
then all intersecting current objects are composited into those spans. Scanline
transfers are batched and adjacent opaque source pixels are processed together.
Stationary scenes stop producing unnecessary buffer swaps.

The game explicitly identifies physics frames, whose table rows are immutable.
After both hidden-buffer table maps have been validated, those rows need no
repeated SPI metadata reads. HUD and footer changes are still checked every
frame. Setup, pause, and other states invalidate this optimization.

A complete frame is published only by the pre-VSync callback. It copies the
needed left-column data before swapping the SPI scanout address. A previous
complete frame remains visible during slow game work or network waits. An SPI
transaction interrupted by scanout is repeated with a fresh command/address;
video and UART interrupts are never disabled for a transfer.

There is no per-ball RAM-tile admission, position alignment fallback, or
visibility-priority rotation. The same seven-pixel ball artwork is placed at
integer pixel coordinates, with all sixteen balls available simultaneously.
The first three header/footer columns are a shared blank margin to preserve
SRAM for the stack. HUD starts are remapped into the remaining columns.

## Timing and physics

The simulation timestep is 1/22 second, rounded to Q16.16. Deadlines retain the
fractional video-field remainder rather than truncating to an integer number
of fields. They refer to the start of VSync; waiting for the end of scanout
would waste a useful computation window. Brief transport waits retain the
simulation clock origin; menus and actual pauses start a new pacing interval.
The kernel's counter getter reads its two bytes separately. All game,
transport and renderer timing uses two matching reads so a VSync interrupt
between byte loads cannot manufacture a future timestamp. Interrupts remain
enabled. A dedicated fixture covers torn byte rollovers and full counter wrap.

Positions, velocities and spin remain signed 32-bit 16.16 fixed point. Exact
bounded multiplication avoids general 64-bit operations for dynamic unit
coefficients. The digit square root uses a proven 24-bit bound on AVR where
possible, retaining a wider exact fallback. Tests compare against wide integer
references over millions of cases and edge values.

Cloth direction/speed use interpolated octant tables with less than 0.02%
relative error. Collision normals retain exact normalization. Computing cloth
speed from magnitudes also avoids the signed Q16 squared-speed overflow at the
strongest cue settings. Cloth forces integrate once per simulation tick;
collision/position substeps remain available to avoid deep overlaps.

Texture normals use bounded Q13 rotation and a near-unit Newton normalization,
with full-precision fallbacks for unusual angular displacement or drift. This
visual state does not drive collisions. The plain-white cue frame has no
visible orientation, so its unused surface-normal rotation is skipped; its
angular velocity still participates in the physics.

## Online synchronization

Setup controls use agreed server input. Physics uses up to twelve confirmed
ticks per input block; the next confirmed block is requested while the current
one runs, and is never consumed early. Periodic checksums still fence the same
simulation state on both peers. After at least 64 ticks, the next fresh block
starts a check with eleven agreed ticks available to cover its round trip.
Physics checks therefore occur 64–75 ticks apart. Input blocks retain all
twelve ticks rather than being shortened to reach an exact modulo boundary;
those short blocks previously left too little time for the next WAN reply.

Requests are put on the UART before expensive game/render work. The transport
also pumps while the simulation waits for its next deadline. Short Start
presses during motion are latched until sampled; physics-block buffering can
add pause-command latency. No shot, score, ball position, or game-state writes
are used by the live match driver.

The SPI profile uses a 64-byte RX ring and a 16-byte TX ring. Flow-control credit
is derived from the actual RX ring size. The bounded replies plus the negotiated
firmware tail fit the ring; framing, retries, deferred replies, cancellation,
checksums, input ownership, pending pause edges, and faults have host coverage.

## SRAM layout

| Region | AVR data addresses | Bytes |
| --- | --- | ---: |
| Static C/kernel objects | `0x0100–0x0dbf` | 3,264 |
| Guarded gap | `0x0dc0–0x0dff` | 64 |
| Expanded video palette | `0x0e00–0x0eff` | 256 |
| Scanline buffer | `0x0f00–0x0f5f` | 96 |
| Video stack | `0x0f60–0x0f6f` | 16 |
| Main/interrupt stack region | `0x0f70–0x10ff` | 400 |

The build rejects overlaps between static data, its 64-byte write-watch region,
and the fixed Mode 748 workspaces. Shared kernel files are unchanged. The main
stack must not be counted as the simple difference between static SRAM and
4 KiB, because the video workspaces occupy part of that address range.
The static-data guard is separate from the main-stack margin. An additional
write watch covers the lowest sixteen bytes of the main-stack region from
cartridge startup in the final live match; its start point is saved with the evidence.

## Verification

The bitmap fixture reconstructs complete frames with an independent per-pixel
oracle. It covers all sixteen balls, all source banks, arbitrary pixel positions,
shrink frames, overlapping objects, dynamic HUD rows, background restoration,
interrupted SPI transfers, atomic commits, and stationary-frame reuse.

The native video recorder captures every displayed field from each emulator.
The video analyzer checks all recorded frames for unstable pocket cores and
isolated mass ball dropouts. These video checks complement the exact host pixel
oracle; lossy video alone cannot prove the identity of overlapping contours.

The live driver runs shots continuously at the display-rate limiter, reads SRAM
without changing it, and uses only controller input to complete the match.
Timing reports compare completed simulation time with video fields; the online
budget is 3% elapsed-time deviation (with two fields of quantization allowance)
and at most six video fields / 100 ms of accumulated phase lag. Physical hardware
has not been tested.

## Validated release

Two current-firmware AVR emulations completed a live TLS match on uzenet.us,
using only controller inputs and read-only game observations. Both agreed on
scores 1–0, 2–0, then 3–0 after 28 shots. The first rack was a legal called-eight
clearance; the others exercised an early-eight loss and a push foul on the eight.
All shots passed the stated timing budget. The full-power break completed
114 steps, with 308 fields between first/last completed steps: 5.133 seconds
elapsed for 5.135 seconds of simulated motion. Maximum phase lag was six fields.

The two uninterrupted recordings contain 23,794 and 23,792 native fields.
No isolated mass ball dropout was detected. The pocket-core detector flagged
ten and twelve fields where the gold cue crosses the bottom-middle pocket
while aiming. Every flagged field and adjacent fields was inspected; review
images and raw detector flags are retained. No unexplained pocket changes
remain. The independent complete-frame pixel oracle also passed.

Physics/rules, exact-math, protocol, checksum-boundary regression, clock-rollover,
bitmap and packaging suites passed. Static SRAM is 3,264 bytes; the program is
58,560 bytes. Both the full 64-byte static-data gap and the lowest sixteen bytes
of the 400-byte main-stack region stayed unwritten throughout the live run.
Temporary recovered test keys and generated configs were deleted after both
recordings finalized; the existing server test slots were not changed.

Tested and published SHA-256:
`425bc41770c545286f53ea5a0089180d688bdd3d55249f045395ceb6fde601ab`.

See the [match receipt](validation/iteration50_spi_uzenet.json),
[video review](validation/iteration50_spi_video.json),
[motion clip](previews/iteration50_spi_motion.mp4),
[P1 result](previews/iteration50_spi_p1.png), and
[P2 result](previews/iteration50_spi_p2.png). Full recordings remain in
`default/bitmap-uniform-full-match/`. Physical hardware remains untested.

## Distribution

The cartridge is one padded `.uze`. `packrom dependency=` appends the build
manifest; gameplay art remains embedded in flash, and no runtime SD data file is
required. SPI RAM is initialized directly after releasing the SD bus, without
calling a filesystem or requiring a particular resident-loader API.
