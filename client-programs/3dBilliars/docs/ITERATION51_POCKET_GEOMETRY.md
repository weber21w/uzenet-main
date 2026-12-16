# Pocket and collision corrections / build 5

All six physics capture points and drop-animation targets previously lay on the
felt: corner centres were at local (12,12), while side centres were ten pixels
inside the playing area. The visible wells sit four pixels outside it. Corner
targets were therefore displaced sixteen pixels per axis; side targets fourteen.
The earlier flicker/synchronization validation did not test this correspondence.

`Billiards_PocketCenter` now supplies shared well coordinates for capture,
dropping, called-pocket markers and CPU/test-controller aiming. In screen
coordinates the six targets are (4,36), (188,36), (96,36), (96,124), (4,124)
and (188,124). Tests decode the current table tiles and require each point to
be black, independently of the physics definitions.

Cushions have openings at the six mouths. Jaw faces start at the rail and extend
behind it; they no longer create invisible diagonal obstacles in the felt.
A drop commits after crossing the mouth and reaching the well, including slow
entries. The existing pocket artwork remains unchanged.

Jaw reflection now applies only to inward normal velocity. Separating overlaps
receive position correction without a second impact impulse. Ball contacts are
resolved after movement so impacts are visible in the same update. Nearby fast
closing pairs can request three or four substeps; ordinary motion retains one
or two. The regression includes opposing 300 px/s balls at the production 22 Hz
rate, which previously crossed without a collision.

The tighter jaw bounds also permit a smaller pocket broad phase. Interior balls
skip mouth/rail work, and ordinary velocity pairs skip the additional closing-pair
search. These changes keep the corrected motion in real time on the AVR.

## Validation

`sh tools/run_geometry_tests.sh` covers six slow/medium/fast entries, actual
painted-well coordinates, shrinking-ball endpoints, solid-cushion near misses,
all four rail normals, departing jaw contacts, separating overlaps, linear
momentum, same-update contact response and fast head-on collisions. The original
cartridge failed 32 checks in the initial fixture. The corrected fixture passes.
Physics/rules/math, network/checksum/clock, bitmap pixel-oracle, CPU, audio and
single-file packaging suites also pass. The CPU combination fixture now blocks
direct lanes to the corrected wells and keeps its blockers inside the cloth.

Two current-firmware AVR emulators completed a legal race-to-one on uzenet.us:
1–0 after twelve shots, ending on the correctly called eight. The driver used
only controller inputs and read-only observations. Both the 64-byte static-data
gap and the lowest sixteen bytes of the main-stack region remained unwritten.
Every shot passed the timing budget; maximum phase lag was two video fields.

The full-power online break completed 237 physics steps, with 643 fields between
first and last completed steps: 10.7167 seconds elapsed for 10.7240 seconds of
simulation. Its increased duration follows the corrected capture geometry:
balls remain on the cloth until reaching actual pocket mouths.

Native recordings contain 12,951 and 12,955 fields. No isolated mass ball dropout
was detected. Raw pocket-core changes numbered 245 and 248 fields because balls
now visibly enter the wells; cue sticks and called-pocket markers also cover
them. Every flagged field is mapped to one of 92 unique palette-decoded pocket
images, all reviewed. Three green-valued samples coincide with a shrinking
green-ball edge in the lossy recording and leave the pocket visible. Raw flags,
contact sheets and grouping data remain in the video report. No unexplained
pocket change was found. The independent complete-frame pixel oracle also passes.

The [six-pocket GIF](previews/iteration51_pocket_entries.gif) is explicitly a
focused host fixture using the actual physics, ROM art and SPI compositor. It
is separate from the [actual AVR capture](previews/iteration51_motion.mp4).
See the [match receipt](validation/iteration51_uzenet.json),
[video review](validation/iteration51_video.json),
[regression-test receipt](validation/iteration51_units.json), and
[P1](previews/iteration51_p1.png)/[P2](previews/iteration51_p2.png) final results.
Full native recordings remain in `default/geometry-live-full-match/`.
Physical hardware remains untested.

## Extended race-to-three validation

The extended test downloaded the published catalog cartridge (build 5, id 43)
and verified its bytes against the local ROM before starting two current-firmware
AVR emulators on uzenet.us. Ordinary shot search completed a 3–1 race-to-three
after 45 shots. Rack scores were 1–0, 2–0, 2–1 and 3–1; all four racks ended
with a legal called eight. No early-eight scenario was forced. The driver used
controller inputs and read-only observations, with zero state writes.

Both clients agreed throughout and finished with zero network errors. Every
shot passed the timing budget; maximum phase lag was three video fields
(50 ms). Neither the 64-byte static-data gap nor the lowest sixteen bytes of
the main-stack region received a write.

The two complete native recordings contain 49,460 and 49,461 video fields,
98,921 in total. The automatic scan found no isolated mass ball dropout.
It flagged pocket-core changes on 1,768 and 1,780 fields. All 376 unique
palette-decoded pocket images representing those fields were reviewed:
changes correspond to entering balls, cue sticks or called-pocket markers.
Three green-valued samples in the first recording coincide with a shrinking
green-ball edge in the lossy video; the well remains drawn. Raw flags and
their reviewed image groups remain in the report. No unexplained pocket
flicker was found. This recording review complements the independent host
compositor pixel oracle.

`tools/test_contact_energy.c`, run by `sh tools/run_geometry_tests.sh`, adds
6,804 glancing ball-pair cases, 1,512 jaw cases and 504 rail cases across
normal directions, tangential velocities and spin. The tests check exact
planar linear momentum for ball pairs, approach direction and independent
kinetic-energy bounds. All 8,820 cases pass without another physics change.

Public evidence includes the
[match receipt](https://uzenet.us/downloads/uze8ball-build5-race3/validation.json),
[recording review](https://uzenet.us/downloads/uze8ball-build5-race3/video-analysis.json),
[contact tests](https://uzenet.us/downloads/uze8ball-build5-race3/contact-validation.json),
and complete recordings for
[P1](https://uzenet.us/downloads/uze8ball-build5-race3/full-match-player-1.MP4) and
[P2](https://uzenet.us/downloads/uze8ball-build5-race3/full-match-player-2.MP4).
Local copies of the receipts are under `docs/validation/iteration51_race3_*`;
final screenshots are [P1](previews/iteration51_race3_p1.png) and
[P2](previews/iteration51_race3_p2.png). Complete raw evidence remains in
`default/geometry-race3-full-match/`.

The ROM, catalog entry and download card remain unchanged. All eleven new
public evidence files and the original fifteen release files were verified
over HTTPS against their SHA-256 hashes. Recovered temporary test keys and
both generated emulator configs were deleted; original server slots remain
unchanged. Physical hardware remains untested.

## Distribution

Build 5 is one 61,992-byte padded `.uze`, with 59,328 program bytes, 3,264 static
SRAM bytes and the 40-byte manifest appended through `packrom dependency=`.
It requires 128 KiB SPI RAM and no separate runtime SD data files. The main-stack
region remains 400 bytes. Current UART-v4 firmware configured with UNTool is
required for online play; both players need matching ROM and race settings.

Tested and published SHA-256:
`d69bfedc557688cbe00fb5bf250c93b2c7f1b9334d0152bb1c2b553e57bae961`.
The public ROM and release assets are verified over HTTPS after publication.
Earlier release history and other download cards are preserved. Recovered CUEX
3/4 test keys and generated temporary configs were removed; original server
slots were unchanged.
