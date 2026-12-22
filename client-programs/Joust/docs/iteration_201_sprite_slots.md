# Private-kernel destination management, local build 72

The next bounded renderer conversion adds kernel/videoMode13/joustSpriteSlots.s.
JoustAcquireSpriteSlots replaces the C quadrant-allocation loop;
JoustCommitSpriteSlots replaces its final publication loop. ProcessSprites
still orchestrates commands and normal row drawing in C. The kernel file is
compiled directly from the private copy and participates in source provenance.
No shared kernel or firmware source is changed.

Acquisition initializes all four borrowed slot bytes to 255, handles only the
coverage bits, reuses existing RAM tiles even at pool exhaustion, and copies
new backgrounds using the existing unrolled kernel routine. It preserves the
per-quadrant blit counter and returns the same four fresh bits. VRAM is unchanged
until commit, after drawing pixels. Commit updates only fresh cells. The original
twenty-column quadrant offsets and wrapping 16-bit cell arithmetic are retained.
The helpers add no persistent scratch RAM or per-frame precomputation.

The actual AVR fixture checks 17,920 acquisition/commit pairs against the former
C loops, using the real kernel CopyTileToRam source. It covers all sixteen
coverage masks and RAM/ROM combinations, both low and near-exhausted allocation
indices, exhausted/invalid free indices, byte counter wrap, row ends, bottom
clipping and the wrapped -1 cell. The test models sixteen tile slots at a time,
at indices 0..15 and 33..48, to retain exact full-state comparisons inside 4 KB
SRAM. It preserves the real 49-tile limit. Complete VRAM, modeled pixel storage,
slot bytes, counters and surrounding guards match; r1 remains zero. Acquisition
is separately checked to leave every VRAM byte unpublished. Timing markers have
memory barriers and the reference retains its normal callback ABI.

Worst acquisition cost is 952 cycles versus 1,165 for callable C in the fixture.
Production previously inlined the loops, so complete compositor-field maxima
are the deciding measurement, rather than that isolated helper comparison.

The renderer conversion alone saves 68 flash bytes. Final program is 60,960
bytes after the 26-byte quit-race fix described below, saving 42 overall from
build 71 and leaving 480 application bytes. Fixed SRAM including alignment stays 2,282 bytes: 49 RAM tiles and
246 bytes available stack against a 240-byte requirement. ProcessSprites local
stack storage shrinks from 28 to 24 bytes. Whole-program stack high-water stays
182 bytes, with a 64-byte untouched guard in the rendering suite. Audio and all four appended score sectors
retain their bytes and layout. Not tested on physical hardware.

Evidence: default/native/iteration201-verification.json and
iteration201-build72. Local build 72; public UzeNet remains build 59.

Six matched renderer scenes pass 3,320 video fields: normal, spawn, hazards,
tenbirds, groundbirds and priority. There are zero source-pixel mismatches,
sync errors, compositor overruns, cadence misses, admission-count mismatches or
retained-image failures. Every compositor maximum improves versus build 71.
The worst complete compositor field falls from 80,696 to 75,905 cycles; the
worst preparation field falls from 81,003 to 81,001. No setup spike or work
amortization is introduced. Per-scene maxima are archived in worst-render.json.
The host blit/reference harness now supplies C models for the separated helpers.

The initial paired run reached matching frame 163 on both consoles, then the
guest's END transaction received UE_NOT_READY (3). Inspection of the portable
endpoint's fence path confirms this can occur after the peer has already cleared
the session. An unchanged diagnostic retry passed, confirming an intermittent
close race. The game now treats only UM_ERROR/NOT_READY with a four-byte END
reply as successful explicit quit. Other errors and gameplay phases still fail.
No shared firmware change is made. This costs 26 bytes; overall savings remain 42.

A targeted actual-ROM test injects valid CRC-framed UART replies into the RX
ring and executes the real parser/Pump/Stop path. Closed END and ordinary END
both stop cleanly. END with another error and gameplay NOT_READY both remain
errors. The final paired run passes 123 matching states (163 steps per console),
late join at frame 40 with host progress preserved, a 58-field transfer, both-seat
BACK/QUIT and re-entry, solo restart and isolated predictions. Mixed sample/synth
audio has no UART errors, at most two cycles of line deviation and an intact
48-byte watched stack guard. Controller GPIO passes 150 cases/eight clocks at
338 cycles, including reset; all 65,536 mapper arguments pass as well.
