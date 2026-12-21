# Assembly compositor (local, unpublished)

Historical mean timings here include calls reusing prepared buffers. Use
[corrected composition-only measurements](rendering-wounds.md) for the draw budget.

The AVR renderer now uses `platform/compositor.s` for three previously C hot
sections. Canonical gameplay, animation timelines, assets, music and network
snapshots are unchanged. All poses remain resident in the existing 128 KiB
SPI layout; no animation-time SD fetches were introduced.

* `ComposeSpan` restores one damaged world interval, clips actors behind the
  foreground columns, blends packed pairs and individual edge pixels in draw
  order, applies blade overlays and writes the interval once.
* `BarbBladeRow` walks the existing row-ordered blade cursor, paints steel or
  the appropriate blood grade and handles signed world coordinates.
* `BarbPrepareRows` walks cached sprite row headers, handles initial vertically
  clipped rows, projects mirrored/unmirrored row bounds, and merges old actor
  rectangles with the ordinary wound margin into the damage intervals.

The C implementations remain as the host reference. Assembly constants come
from the same generated layout headers. Linker aliases expose the existing
arrays without allocating copies. `ComposeRow` has a compile-time AVR size
check. The routines follow AVR-GCC's register/zero-register contract; their
tests deliberately clobber all call-clobbered registers in SPI/audio stubs.

Interrupts remain enabled. Each span calls `AudioRefill` once, and all SPI
transfers still use `BarbGraphicsRead`/`BarbGraphicsWrite` with the original
dynamic raster exclusion guard. Row preparation is a bounded leaf routine
with no SPI, SD or audio calls. The existing 502-byte pose cache plus ten-byte
blade cursor allocation is unchanged.

## Workload measurements

Matched 12-snapshot workloads, using the real AVR emulator:

| Workload | Before this pass | Assembly |
| --- | ---: | ---: |
| Moving fighters | 33.74 ms | 29.91 ms |
| Coated swords | 33.65 ms | 28.38 ms |
| Moving camera and fighters | 39.33 ms | 36.76 ms |
| Sword wound | 53.78 ms | 50.33 ms |

These measure render entry through the next input entry, including raster,
audio and scheduler time. They are not presentation-rate measurements and
do not establish 50 Hz presentation. The game simulation still targets 50 Hz.

The initial span/blade-only pass measured 31.20 ms moving; the row-preparation
port reduced it further. Native profiles and their exact ROM/ELF/symbols are
in `build/asm-measured` and `build/asm-rows-measured`. The baseline ROM is
preserved in `build/asm-before`.

## Validation and budgets

`tests/check_asm_compositor.py` executes the linked AVR instructions against
independently decoded source pixels and original foreground GIF alpha. Its
4800 span cases include both facings, four blood levels, up to four actors,
signed clipping, repeated rows and narrower spans after cursor advancement.
Another 1800 cases check row descriptors, cursor advancement and old/new
damage intervals against independent calculations, including both histories,
vertical clipping, removal, cache swapping and the 12-pixel wound margin.
These stubs check ABI preservation and reject interrupt-state changes; the
native suite checks real SPI/audio/interrupt integration separately.

Flash is 61090/61440 bytes (350 free), a reduction of 284 bytes from the
resident-pose backend. Static SRAM remains 3603/4096 bytes. SPI reservations
remain 130441/131072 bytes, with 631 bytes free across gaps. The full native
run leaves 155 untouched stack bytes, up from 128 before this pass.

The final ROM passes all 113 native gameplay fixtures, all five stages at
three camera anchors on both buffers, all 24 complete effect waveforms, and
five two-console checkpoints over 320 updates. Music/SFX underrun counters
and raster deadline-miss counters remain zero. Its entire appended asset
payload is byte-for-byte identical to the baseline ROM.

The matching-ROM native gameplay, all-effects, network, instruction and
timing evidence is collected by `tools/summarize_asm_render.py` into
`build/asm-render-summary.json`. Physical hardware has not been tested.
This work is local and has not been published.

The later [bounded-repair/HUD pass](rendering-traffic.md) reduces SPI traffic
and adds a verified render-return timing endpoint. Its budgets and current
validation are recorded separately in `build/traffic-render-summary.json`.
