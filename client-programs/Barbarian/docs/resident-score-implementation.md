> Historical checkpoint, superseded by [resident-music-native.md](resident-music-native.md).
> Production now uses native resident music in both editions. The old 4,972-byte
> sampled archive was replaced by a 5,074-byte complete control-flow closure.
> Statements below about streaming, missing integration and old budgets describe
> the earlier checkpoint, not the current source or ROMs.

# Compact resident-score continuation — 6 November 2026

Music still streams from SD. This continuation adopted only lossless animation
program storage sharing in the production tree. Sprite compression, background
compression and narrow framebuffers remain isolated experiments.

## Adopted change

`tools/pack_runtime_assets.py` shares byte-identical timeline bodies within each
fighter's program range. It resets the deduplication dictionary at the B range;
the existing offset comparison still selects the correct independent actor
cache. No runtime decoder or new algorithm was added. All 106 program bodies
and their actor-cache partitions match the pre-change bank byte for byte.
The 113/112-byte actor caches and 120-byte end padding are unchanged.

This recovers **337 SPI bytes**. Both rebuilt editions remain single padded
BARBARIN.UZE files with packrom dependency data embedded; no extra SD file is
required. Both are 1,582,905 bytes and retain laugh/neckswing. Nothing was
published or uploaded. The 107 edited PNGs are unchanged.

| Production edition | SHA-256 | Flash / 61,440 | Flash free |
| --- | --- | ---: | ---: |
| Original | 176444690b61a3977176eb54492837139adff89557e9b9f883aaf40c1d0503d7 | 61,310 | 130 |
| Public | cb6ee2156727cf94424ae026674047204de3776d05726cdccb9fe0b1eae500e0 | 58,678 | 2,762 |

Both reserve 130,649 SPI bytes (**423 free**) and 3,603 static SRAM bytes.
The original costs two additional flash bytes due to the changed linked layout.
`default/` remains original; `default/editions/{original,public}/` contains both.
The build keeps 337 zero padding bytes before the SID archive in the embedded
payload, preserving its old absolute file offset **324,769** and SD sector
geometry. The complete archive remains byte-identical at that offset. This is
necessary: an unpadded trial shifted the archive and raised the measured camera
maximum from about 66 to 76 ms. Padding preserves the SPI saving while retaining
the original .uze length. The build asserts the final packed SID offset.
A matched camera-only test measures 65.715 ms before and 65.707 ms after; these
are still streamed-music stalls, not a latency fix. Full padded measurements are
production-padded-full-profile/results.json; see also baseline-camera-only/ and
production-padded-profile/. The unpadded trial is superseded.

The build command remains:

`env UZENET_DIR=/home/datastream/dev/uzenet-master/custom-firmware make -C default editions`

The resident asset check was made Linux-compatible to verify the actual boot
from the new .uze. The adopted runtime renderer, framebuffer geometry, synth,
SD reader, game rules and sound trigger policy are unchanged.

Validation evidence is in `build/resident-score-20261106/` and its logs/:

- 2,642,784 independent complete logic comparisons, including state and ordered
  sound events, in the combined candidate using these same timeline bodies.
- Exact comparison of all 106 packed programs and A/B cache partitions.
- Production actual-AVR native combat/corpse and restored-cue checks in both
  editions, including rollback and real raster periods/low widths.
- Production boot verifies every resident sprite, runtime, sound and menu byte.
- 4,800 linked production compositor cases, 1,800 row preparations and the
  associated row-range/blood/palette cases; register and interrupt preservation.
- Production SPI 155 cases (18-clock writes, 17-clock reads), mixer 864 paths,
  and scanout 36 cases/4,608 rows with the actual 258-clock HSYNC wrapper.
- Matched final production rendering measurements are production-padded-full-profile/results.json;
  the comparison baseline is build/viewport-20261106/before-profile-fast/.
  Treat these as storage validation, not a demonstrated music latency fix.
  Across the six matched workloads, the final camera maximum is 65.906 ms
  versus 65.894 ms before. The complete SID archive stays at its old file
  position. Final native cues/combat/boot and SPI/mixer/scanout checks pass;
  graphics functions are also byte-identical to the earlier audited build.

## Rejected narrow framebuffers

`build/viewport-20261106/work/Barbarian/` holds an isolated 80-byte scanout-row
experiment, keeping the 107-byte clean world master and original raw sprites.
It saves 6,912 SPI bytes and fits both editions. It is **NOT adopted**.

A crucial correction: the production renderer does NOT redraw the full scene
for ordinary camera changes. Its 214-pixel-wide framebuffer already contains
the offscreen world. Cropped buffers must invalidate the old camera image and
redraw the background whenever their camera position changes. The first
experiment omitted this invalidation and had incorrect pixels; its timings are
invalid evidence for a correct viewport renderer.

The corrected version passes 156 byte-exact native viewport-frame comparisons
across moving, wound, camera, pose, blade-blood and decapitation fixtures. Linked
span checks and exact scanout pixel/HSYNC timing also pass. However, the camera
fixture's mean rises from about 26 to 55 ms with streamed music. With music
explicitly disabled (a counterfactual component test, not a completed resident
player), it rises from about **16 to 49 ms**. This fails the worst-case intent.
Do not merge it or infer safety from its storage saving. Exact results are
build/viewport-20261106/results.json. The older death-bell pause harness also
fails on the unmodified baseline; no passing pause claim was made here.

A music-disabled test of the earlier two-run background candidate still adds
cost: about 21 ms versus 15 ms for the public camera fixture. It remains
experimental, not adopted. There is now a storage path that needs neither of
these background/framebuffer changes.

## Best remaining storage candidate

`build/resident-score-20261106/work/Barbarian/` combines the previously verified
literal-run pose codec with the adopted 337-byte timeline sharing. It keeps the
original world-wide framebuffers and raw clean background. Its original ROM SHA
is 82e85cd89c3688e85adee1d07b95bc3fa7f0b727bd31fb623917dbd26577fa8f
(61,398 flash bytes, 42 free); public SHA is
d3179318063947fd90f7ba6ed75d07aeed3bbd63fab305d0945cd5461493b63b
(58,766 flash bytes). Static SRAM is still 3,603.

The candidate reserves 126,814 SPI bytes, leaving 4,258. Replacing the old
1,024-byte music ring gives 5,282 total free bytes, but some are gaps in the
first bank. The useful **contiguous** score capacity is **5,144 bytes**, after
reserving the existing 856-byte floor backup, 384-byte menu and fixed rollback
bank. See score-fit.json for exact prospective addresses.

The combined candidate passes all 76 poses / 372 linked cache configurations,
actual boot, both editions' native combat/cues, and linked SPI/mixer/scanout.
It also passes **156 exact native framebuffer comparisons** against production
before the change, covering the same six workloads. No sprite quality change.
It retains the previously measured pose decoder overhead, so it stays isolated
until the complete resident player is evaluated.

## Compact score data and unfinished player

The convenient 6,144-byte original table window does not fit this candidate.
Instead, score-audit/BARB-SCORE.DAT contains exactly **4,972 immutable bytes**
across **54 ranges**, with addresses and dense offsets in layout.json. Every
immutable loaded-memory read in the full traces of songs 1, 2 and 3 reconstructs
its original byte. The reproduction script is audit_score_pack.py, in the
experiment directory. It uses the checked-in Barbarian.sid and the previously
validated complete SIDDump traces; this is C64 music data, not a claim about
original commercial Amiga source.

The 4,972 bytes fit the 5,144-byte contiguous region with **172 bytes left**.
This proves byte storage coverage, not a relocated player format. Avoid treating
all total free bytes as one contiguous region. The new native player still needs
its pointer relocation/metadata, live state, envelopes, code and timing checked.

Useful source facts for the next implementation:

- SID load is 0x97c0..0xb580, init entry 0xb527, play entry 0xb470.
- All three music cues are used; keep completion, normal and sorcerer music.
- Captured CIA period is **2,464 C64 clocks**, about **400 Hz**, not 50 Hz.
  There are roughly 150,000 play calls per complete 376-second capture.
- Full-trace executed code totals 1,540 bytes and extends to 0xb54f; 224 of
  those bytes are above 0x9d80. The 6,144-byte window is not pure table data.
- The union of observed writes has 182 addresses: RAM shadow/control state,
  six loaded player bytes at 0x97c0..03 and 0x97c6..07, SID/CIA registers.
  Stack effects require separate accounting; do not assume this is a complete
  ready-to-use AVR live-state allocation.
- Preserve the existing PCM synth/FIFO/mixer if possible. The current stream
  precomputes approximate ADSR levels at ordered SID-write offsets; a native
  sequencer needs the corresponding envelope/control conversion.
- Continuous SD work is still SidDiskRead. No native sequencer has been written.
  AVR flash fit is unresolved: the original has only 42 bytes free in the
  combined candidate, until stream machinery is replaced. Stage LoadBG SD reads
  are a separate requirement from combat streaming.

The next task is implementing and validating the resident score/instrument
player, not another background compression experiment. Keep the known-good
production renderer and original raw framebuffers. Do not promote the sprite
candidate merely because the score bytes fit; finish full-song output/timing,
no-combat-SD, underrun, worst-case camera/wounds/deaths/effects and rollback checks.
