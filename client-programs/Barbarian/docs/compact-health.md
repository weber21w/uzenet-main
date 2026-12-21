# Compact health display (local, unpublished)

The HUD is three rows high. Its separate white border rows are removed,
revealing stage rows 3 and 4. The remaining band uses the existing steel index
7 behind blood-red index 3 gauges. P1's red right edge retreats left; P2's red
left edge retreats right. Twelve life steps still correspond to four pixels
each. Stage art and canonical combat coordinates are unchanged.

The renderer services P1, rest, P2, rest on successive render calls. A bar is
written only if that player's latest clamped life differs from what is shown.
Both fixed framebuffers receive the selected bar together, so buffer swaps
cannot bring back stale health. Pending life catches up within four render
calls, including counter wrap and health restoration after a rewind.

Initialization draws both bars immediately and writes 480 bytes total. A
subsequent one-player update writes 144 bytes: 24 bytes on each of three rows
in both buffers. The previous full HUD refresh required 800 bytes across both
buffers. Unchanged bars and rest slots perform no SPI writes. Audio is serviced
once before each short group; every write keeps its normal raster guard.
HUD-only changes can update the visible buffer without forcing body composition
or a buffer swap. Redundant per-buffer health tags are removed.

`DrawHealth` and `BarbPaintHud` are AVR assembly; the C fallback records the
same behavior for host use. The linked instruction test independently rasterizes
all health pairs and phase slots: 114,920 cases, both buffers, exact pixels,
memory-write bounds, idle stack behavior and AVR ABI. Native tests additionally
check simultaneous damage as `CC -> C6 -> C6 -> 76 -> 76`, both HUD copies,
and the newly exposed background rows at all five stages.

Normal drawing already excludes rows outside current/old actor bounds.
There is no fixed top-third cutoff: heads, jumps and effects can reach those
rows. Full blood/death repair now unions those actor bounds with rows 24–117
instead of preparing all 128 rows. With no actors outside that band, it visits
94 rows; a high-head fixture proves that upper pixels remain intact. Ending
transitions still restore the full affected scene.

Matched 48-call actual-AVR traces exclude cached swaps:

| Workload | Previous mean | Current mean |
| --- | ---: | ---: |
| Moving fighters | 20.481 ms | 20.508 ms |
| Sword wound | 18.523 ms | 18.341 ms |
| Camera offsets | 20.387 ms | 20.392 ms |
| Controlled pose changes | 27.732 ms | 27.731 ms |

Routine draw speed is essentially unchanged; the HUD savings apply when health
changes. The renderer still has not achieved steady 50 fresh draws per second.
Times include interrupts, audio and raster/SPI waits.

The exact ROM passes 113 gameplay/endings cases, the five-stage pixel oracle,
all 24 complete DAC sound waveforms across both lanes, five settled two-console
checks and 864 mixer paths. Sanitizer checks include 16,416 sprite, 2,736 blade
and 8,640 wound-history cases, plus the bounded blood/high-head fixtures. No
raster misses or music/effect underruns were observed.

Flash uses 61,438 / 61,440 bytes; static SRAM uses 3,618 / 4,096. The native
stack watermark leaves 179 bytes untouched. SPI reservations remain
130,441 / 131,072. Assets and original gameplay source are unchanged. Physical
hardware was not tested; the public download remains build 17.

Evidence: `build/hud-render-summary.json`, collected by `tools/summarize_hud.py`.
`build/hud-preview.png` shows the actual assembly-generated HUD over the forest
background, with P1 at seven life and P2 at four.
