# Separate blood repairs (local, unpublished)

Barbarian now adapts MortalKombat's separation of blood damage from actor
damage. Ordinary wound-mask changes repair a small blood rectangle instead of
marking the whole fighter dirty and padding its wound band by 12 pixels.

Each framebuffer retains four bytes: left/right byte columns and top/bottom
pixel rows. The current rectangle temporarily occupies four bytes of the
existing blood-command window. Composition commits it before the painter
reuses that window. A small AVR helper merges old and current blood bounds on
each affected row; the result joins the existing sorted damage spans. There
is room for four actors plus this extra span. Background restoration, actor
order, steel/blade overlays, foreground clipping, and the final blood overlay
retain their existing order.

The rectangle covers the union of all 12 ordinary sword masks: local x 0..23
and y 58..69, transformed using the actual emitter's current position and
facing. It is a conservative box, not a per-particle history. This deliberately
avoids MortalKombat's 1,488-byte row-history array. The asset builder rejects
sword masks outside that box. Bounds generation reads no SPI and changes no
canonical game state. When neither fighter has active blood, the extra emitter
pass is skipped. Decapitation, head droplets, pools, and body dragging retain
their full repair path.

The change adds eight static SRAM bytes, bringing the total to 3,620 / 4,096.
Flash is 61,380 / 61,440 bytes, leaving 60. SPI reservations remain
130,441 / 131,072 bytes. The public ROM is unchanged.

Matched 48-call actual-AVR traces, after two warmups, count only render calls
that enter `ComposeSpan` as composition:

| Workload | Previous mean | Current mean | Current maximum | Composed / cached swaps |
| --- | ---: | ---: | ---: | ---: |
| Sword wound | 23.129 ms | 19.202 ms | 31.277 ms | 48 / 0 |
| Moving fighters | 24.547 ms | 24.962 ms | 30.683 ms | 26 / 22 |
| Living fighters with camera offsets | 23.356 ms | 24.157 ms | 30.646 ms | 26 / 22 |

Wound composition improves about 17%. The no-blood traces are slightly slower
in this matched run; their timing is sensitive to code layout and raster phase,
and this pass does not establish a general movement-speed improvement. The
means include IRQ, audio, raster waits, and publication inside the render call.
The worst-case draws remain above the 20 ms budget, so this is not a steady
50 Hz renderer. Cached swaps and retained front images are excluded from the
composition means.

Independent checks cover 20,736 emitter-bound cases, 8,640 wound histories with
two, three, and four actors, and 2,400 executions of the AVR bounds helper.
Existing sprite, blade, foreground, blood, and pool pixel checks remain active.
Full timing and final-ROM validation are recorded in
`build/blood-bounds-render-summary.json`.

The final ROM passes 113 actual-AVR gameplay cases, menu/HUD/stage pixel checks,
all 24 complete sound-effect waveforms on both lanes, five settled two-console
network checks, and 864 mixer instruction paths. The gameplay stack watermark
is 330 bytes used with 146 bytes untouched. No raster deadline misses or
music/effect underruns were observed. Physical hardware was not tested.
