# Blade decoder fast path (local, unpublished)

The AVR blade overlay now probes the next encoded command before saving its
working registers. If that command belongs to a later row, the original decoder
would return without committing its cursor or drawing a pixel. The new path
returns at that point, avoiding the register-save and full decoder setup.
The probe handles same-row points, row increments, and absolute row commands.
Its local-row subtraction retains the original byte-wrap behavior.

The full path reuses the probe's local row. Forward-facing swords skip the
width-table lookup needed only for mirroring. Clip-left, line start, and blood
grade now live in caller-saved registers; the unchanged right-edge argument
stays in r16. Ten low registers and Y are saved instead of fourteen and Y.
This removes eight transient stack bytes and sixteen push/pop cycles from a
full blade call. Interrupts stay enabled, the zero register and AVR ABI are
preserved, and no SPI transfers were introduced.

`tests/check_blade_probe.py` compares the linked old and new AVR instructions
for all 76 poses, both actor slots, both facings and clean/full blood levels.
It checks exact output pixels, exact cursor state, caller-preserved registers,
and zero stack writes on deferred calls. Separate histories exercise every
world row and only the actor rows a compositor would visit; the latter do not
advance a cursor while its actor is absent or clipped out.

| Instruction comparison | Calls | Previous cycles | Current cycles |
| --- | ---: | ---: | ---: |
| All-row histories | 77,824 | 1,644,198 | 1,578,376 |
| Visible-only histories | 13,264 | 1,275,282 | 1,085,098 |
| Deferred calls within visible histories | 1,724 | 260,260 | 63,048 |

The visible-only blade workload improves about 15%; its deferred calls improve
about 76%. These are kernel CPU measurements, not whole-render frame rates.
The existing independent compositor oracle also checks repeated/narrowed
spans, all blood levels, and foreground clipping.

Matched actual-AVR traces contain 48 render calls after two warmups, in the
same workload order as the baseline. Composition means exclude cached swaps:

| Workload | Previous mean | Current mean | Current maximum | Composed / cached swaps |
| --- | ---: | ---: | ---: | ---: |
| Moving fighters | 23.179 ms | 23.184 ms | 30.732 ms | 26 / 22 |
| Sword wound | 19.775 ms | 19.777 ms | 31.447 ms | 48 / 0 |
| Living fighters with camera offsets | 23.844 ms | 23.851 ms | 30.652 ms | 26 / 22 |
| Controlled pose changes | 29.347 ms | 28.896 ms | 33.205 ms | 48 / 0 |

The controlled pose-changing trace improves about 1.5%; the other means are
essentially unchanged. These durations include IRQ, audio, raster and
publication waits. They do not establish a steady fresh 50 Hz renderer, and
the pose-changing fixture is not a gameplay frame-rate claim.

The change uses 61,394 / 61,440 flash bytes, leaving 46. Static SRAM remains
3,620 / 4,096 and SPI reservations remain 130,441 / 131,072. Assets and canonical
gameplay are unchanged. The public ROM has not been updated. Final matching-ROM
timings and validation are recorded in `build/asm-blade-render-summary.json`.

The final ROM passes 113 actual-AVR gameplay cases, menus/HUD/stage pixel
checks, all 24 complete sound effects across both lanes, five settled
two-console network checks, and 864 mixer instruction paths. The overall
watermark remains 330 bytes used with 146 bytes untouched: the blade routine
uses less stack, but another path still sets the observed maximum. No raster
deadline misses or music/effect underruns were observed. Physical hardware
was not tested.
