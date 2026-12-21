# Rendering throughput investigation after build 16

Latest local results: [source-row repairs and composition measurements](rendering-row-shapes.md).
The sections below retain the earlier investigation and its measurements.

The target is enough rendering throughput to present each changed 50 Hz game
snapshot. Keeping a 50 Hz simulation while rendering several fields late does
not meet this target. Unchanged pictures may still be retained. At 60 Hz video,
the renderer must meet the relevant field deadlines; a 20 ms average alone is
not sufficient if each picture repeatedly misses its next presentation field.

## Confirmed differences from SFA2

SFA2's `fifo_display/main.c` stores stage-wide framebuffer copies and changes
scanout row addresses when the camera moves. Its `compositor.s` batches row and
span work in assembly, with prepared packed-pixel blits. Its current layout
assumes 4 MiB SPI RAM, with framebuffer banks 61 and 62.

Barbarian stores two screen-sized buffers. Every camera change repaints their
160x128 viewport. Its C compositor expands cached 2bpp spans and scans prepared
sword masks while rendering. Before this investigation, a normal sword wound
also invalidated 94 complete playfield rows. Small graphics transfers each
called the general C audio-refill wrapper, saving/restoring registers around
every transaction. Sharing SFA2's video scanout and mixer did not reproduce its
complete rendering architecture.

## Initial local changes

`platform/graphics_bus.s` provides graphics-only SPI helpers, preserving the
same dynamic raster exclusion window. The compositor services audio once per
bounded span. General loading/blood/other transfers retain the audio refill
contract, with small assembly wrappers preserving the six needed argument
bytes. The linked SFX directory uses 16-bit offsets, since every effect is in
the existing 50609-byte resident bank; sample data and starts/lengths are
unchanged. This recovers application space for the rendering changes.

Ordinary wound blood now restores actor damage with a 12-pixel horizontal
margin instead of restoring whole rows. All 12 wound masks fit inside this
margin and the original 80-row body canvases in either facing. Near-edge actors
remain in history until their wound margin is also offscreen. Death/head/gnome
blood retains its conservative full-width repair; a settled death's occasional
floor-only repair no longer has a separate fast path. No simulation fields,
hitboxes, pose timings, music settings or SPI reservations change.

The independent renderer harness now includes 240 transient-blood histories:
both buffers, facing, high/low wound positions, movement, removal and partly
offscreen bodies. Native framebuffer and audio checks cover actual AVR code.

## Measurement method

`tools/profile_render.py` uses CUzeBox instruction-cycle profiling without
instrumenting firmware. It copies the ROM/ELF/symbols into each evidence folder,
loads fixed game snapshots at the actual render entry and measures through the
next input entry. Thus the reported duration includes render work, interrupts,
audio service and the scheduler boundary; it is not a pure blitter benchmark.
Two warm-up snapshots precede each measurement. The moving and coated-sword
cases explicitly exclude wound invalidation. A separate wound case forces the
real wound overlay and its history cleanup.

The published build-16 clean moving workload averaged 51.22 ms. The initial
assembly bus change averaged 40.66 ms in the same workload. Camera workloads
averaged 88.55 and 72.43 ms respectively. These are useful improvements, but
are not evidence of 50 Hz presentation. Raw results and function-cycle profiles
are in `build/render50-clean-baseline` and `build/render50-bus`.

The final local build measures 37.93 ms moving, 71.00 ms panning and 59.13 ms
with a sword wound, versus 75.17 ms for the published wound workload. All 113
native gameplay/endings fixtures and all 24 complete effect waveforms pass.
The source-painter oracle passes 5120 blood pixel cases and 2544 effect cases;
the renderer passes the new 240 wound-history cases, including clearing old
decapitation droplets when returning to ordinary combat. These changes are
local and unpublished. Flash is 61422/61440 and static SRAM 3580/4096 bytes;
the native stack watermark leaves 166 untouched bytes. SPI use is unchanged.

## Resident-pose world framebuffer implementation (local, unpublished)

The SD pose-streaming proposal was replaced. All 22323 compressed pose bytes
remain resident in SPI RAM. Changing pose/facing/stain introduces no SD fetch.
Two contiguous 214x128 framebuffers replace the 160x128 buffers. Sprites,
foreground occlusion and blood use world coordinates; scanout row addresses
select the camera window. Scrolling no longer invalidates the framebuffer.
The five HUD rows retain a fixed scanout origin; menu/title and ending text
are positioned in the visible window. Original collision/animation state is
unchanged.

The music control ring is 1024 bytes instead of 8192. This saves 7168 bytes,
covering the extra 6912 framebuffer bytes. Music format, rate, synthesis and
mixer gains are unchanged. The one-byte empty/full guard leaves 1023 usable
control-stream bytes. This change reduces buffering headroom; it does not
remove existing SD music reads or guarantee arbitrary SD latency tolerance.

Runtime tables now have their own base below 64 KiB. Pose data is split only
at a complete-pose boundary, around the unchanged ADPCM bank. The on-disk
asset order and SFX offset contract are unchanged. Boot copies each region
separately; animation caches read the resident copies.

| Region | Start | Bytes |
| --- | ---: | ---: |
| front | 0 | 13696 |
| back | 13696 | 13696 |
| background | 27392 | 13696 |
| runtime | 41088 | 12493 |
| sprites0 | 53581 | 11943 |
| effects | 65536 | 50609 |
| sprites1 | 116145 | 10380 |
| music | 126528 | 1024 |
| blood_ground_backup | 127552 | 856 |
| rollback | 129024 | 2048 |

Total reserved: **130441/131072 bytes**, with **631 bytes** free across gaps.
Each world row is 107 bytes, without horizontal padding. The pristine floor
backup stores all eight 214-pixel rows.

Blade overlays keep a row cursor per fighter instead of rescanning each mask
from the beginning. On AVR the two five-byte cursors reuse the otherwise unused
ten bytes after the maximum 502-byte pose in the 512-byte work buffer; a compile
assertion guards this allocation. SD boot/scene loads do not overlap composition,
and music SD reads use their separate buffer. Dead cache bookkeeping was removed.
The assembly 2bpp blitter now has four source-phase paths and advances its source
pointer per byte. It preserves the AVR ABI and leaves interrupts enabled.

The latest matched 12-snapshot workloads average **33.74 ms moving**, **39.33 ms
panning**, and **53.78 ms with a wound**. The published build-16 comparison was
51.22, 88.55 and 75.17 ms. These durations include interrupt/audio/scheduler time;
they are not measured game presentation rates. **50 Hz presentation is still not
achieved.** Further work is needed in row/span composition and damage repair.

Validation evidence is recorded in `build/render50-resident-summary.json`.
Host tests cover full-world rendering, both framebuffer histories, signed edge
clipping, independent foreground GIF contours and blood deposition/rewind.
The assembly blitter matches 2000 independently decoded cases (24936 pixel
pairs). The real music producer matches 394988 packets across two loops of all
three tracks, including temporary failures, callback reentry and repeated
simulated 100 ms SD outages. This is not a physical SD-card latency measurement.
Camera-only passes also update their buffer history tags, allowing the
settled view to be retained. Final-ROM checks pass all 113 native gameplay
fixtures, all five stages at three camera anchors on both buffers, all 24
complete effect waveforms, and five two-console checks over 320 updates.
Music and SFX underrun counters remain zero; the native stack watermark leaves
128 untouched bytes. Final flash use is 61374/61440 and static SRAM 3603/4096.
The final ROM SHA is recorded in the evidence summary. Physical hardware/SD
latency has not been measured. This backend has not been published.

The subsequent [assembly compositor pass](assembly-compositor.md) replaces
span painting, blade overlays and row preparation on AVR. Its newer timings
and matching-ROM validation are recorded in `build/asm-render-summary.json`.

The subsequent [bounded-repair and HUD pass](rendering-traffic.md) is the
current local backend; its measurements separate rendering from the following
scheduler wait and its evidence is in `build/traffic-render-summary.json`.
