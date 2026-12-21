# Persistent decapitation blood

This is an optional visual extension of the original game, requested after
build 8. It follows Mortal Kombat's sparse masked-overlay approach rather than
adding another fighter sprite. The flying head and goblin retain their own
render slots.

`tools/build_blood.py` prepares eight different spray trajectories, mirrored
for either facing. The sequence includes rising neck jets, falling droplets,
lower spurts as the body crumples, and intermittent bleeding from the settled
corpse. A ragged pool grows through ticks 90..180, after the original final
body image at tick 81. These are procedural Barbarian effects, not copied
Mortal Kombat artwork. Original gameplay timing, hits, AI, and sound requests
are unchanged.

The effect advances at one mask every six game ticks. It is intentionally
cheaper in animation rate than ordinary combat. Falling blood is a temporary
overlay; landed droplets and pool strokes are written into the clean SPI
background at rows 110..117. Both display buffers are repaired through the
existing compositor when the effect changes. Fighters and the goblin appear
over floor stains, while airborne blood overlays the actors. Once the sequence
settles, the background holds the pool without further particle simulation.
Loading a new background clears all stains and effect history.

Eight pristine floor rows are retained in a 640-byte SPI region at 128024,
plus 216 bytes for the scrolling world's right extension at 127808.
A rewound or cancelled death restores these rows and reapplies only the
deposits already due. Corrected early corpse positions reconstruct the spray.
No gameplay random numbers are consumed; the variant is selected from the
death reference clock and fighter positions. The 132-byte rollback snapshot
does not change.

The 6,078-byte sparse command stream is appended to the resident sprite and
timeline bank. To fit the feature in application flash, the 531-byte animation
action pool also moves to SPI. The most recently read three-byte action is
cached. This changes storage and access only; the original action order and
values remain identical.

The music low-water mark is raised from 128 to 160 queued PCM bytes, about
21 ms of audio, so the heavier SPI sequence starts refilling earlier. The mixer
gains, saturation rules and 192-byte FIFO allocation stay the same.

The pre-drag blood prototype used 61,272/61,440 application flash bytes and 3,577/4,096
static SRAM bytes. SPI reservations are 123,987/131,072 bytes, leaving 7,085
bytes in gaps. The runtime asset bank is 31,778 bytes. The effect and action
cache add 17 static SRAM bytes over build 8.

The two most common GOTO actions execute directly in flash; the packer checks
their source operands before allowing a build. This keeps the common control
flow out of SPI without changing action order.

`make check-blood` executes the real painter against an independent pixel
oracle for 5,120 cases: all eight variants, both fighters, both facings and five
screen positions. It checks immutable gameplay state, clipping, permanent
deposits, late pooling, rewind reconstruction and cancellation. The packed SPI
timeline suite also compares 2,642,784 complete logic passes and ordered sounds.
Linked AVR checks use `tests/check_startup.py --blood --ending --performance
--audio --music-cues --emulator PATH`.

The linked AVR run passes 84 fixtures with zero music/effect underruns and zero
raster misses. Combat executes 500 updates in 600 video fields (50 Hz). The
stack watermark leaves 181 bytes untouched. The checked pool grows from 54 red
pixels at tick 84 to 138 at tick 180, persists at tick 186, and disappears when
rewound to tick 18. The linked mixer output stays within 8..245 without
wraparound; captured audio contains no rail samples.

The final timing run also passes the existing strict cadence checks: at most
two idle video fields and a three-update catch-up burst. Its walking capture
has 51 visible position changes in two seconds, with a maximum two-pixel step.
That run leaves 175 stack bytes untouched. Earlier candidates showed larger
bursts and one music underrun; the final action fast path/cache and earlier
music refill are included in these passing measurements.

Pre-drag prototype ROM SHA-256:
`9524f7465e5d8bf9fe4c242a2901e2a94a612a79b6ed6aff0681bcf1e2d8e2a3`.
Actual framebuffer previews are under `build/blood-final/blood-84.png` and
`blood-180.png`; `build/blood-final/results.json` contains the linked evidence.

The [subsequent drag/color extension](drag-and-colors.md) adds sparse trails for
both corpse types, original enemy palettes and a frame-based blood epoch that
survives the gnome's timer reuse. It also updates the bank layout and budgets.
Build 8 remains the published release; these extensions are built locally.
