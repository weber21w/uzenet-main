# Foreground timing helpers in assembly, local build 94

`tools/native_timing_avr.S` replaces `JoustBlankLinesRemaining` and the fresh
vsync wait. Both use the ordinary AVR ABI without saved registers, local
frames or permanent scratch. Kernel timing constants come from the existing
defines. Kernel implementation and shared firmware are unchanged.

The blank-line helper retains pulse/phase/pulse sampling and retries whenever
the pulse changes between reads. Phase zero uses half-line conversion; other
phases preserve both blanking windows, the active-screen zero budget and the
exclusion of the current almost-finished line. Fresh waiting preserves the
clear/check/service/check/clear sequence. Network pumping remains suspended
only while stream phase equals two, and configured audio service continues
on every wait iteration. Live phase changes are observed each iteration.
Offline and sample-audio-disabled builds omit their corresponding calls.
The original C is retained under `JOUST_C_TIMING_REFERENCE`.

The AVR oracle extracts both C helpers and passes 1,049,600 cases:

- All 65,536 phase/pulse pairs at both 184 and 192 lines, plus 512 interrupt
  sweeps per profile. Timer1 compare interrupts change pulse and phase across
  the three reads. Results must represent a complete old or new snapshot.
- All flag/stream-phase pairs with four wait lengths and live-phase mutation,
  plus offline and no-sample configurations. Callback traces, flags, service
  counts and final state match C exactly; unrelated flag bits survive.
- A deliberately broken helper without the retry is rejected in the
  interrupt sweep after 65,555 cases. This negative control demonstrates that
  the test exercises the torn-read race. It is test-only and never packaged
  into the game.

Callbacks clobber caller registers and the zero register remains clear. The
interrupt fixture uses the emulator's Timer1 implementation.
The compiler's original code was already compact, so this is principally
assembly-conversion progress rather than a large timing optimization.

| Measurement | Build 93 | Build 94 |
| --- | ---: | ---: |
| Program bytes | 60,592 | 60,586 |
| Free application flash | 848 | 854 |
| Fixed SRAM including alignment | 2,103 | 2,103 |
| RAM tiles | 54 | 54 |
| Available stack | 265 | 265 |
| Peak rendering stack | 156 | 156 |
| Minimum rendering guard | 109 | 109 |
| Worst preparation cycles | 78,727 | 78,709 |
| Worst compositor cycles | 100,017 | 100,020 |

The full-pool tests finish at least 45,603 cycles before scanout with both
audio paths. Automatic tile selection retains its 240-byte stack reserve;
no additional tile or stack improvement is claimed. Tick/input/network
orchestration, frontend UI and compositor-window coordination still contain C.

Sixteen SPI scenes plus synth maxpool cover 7,620 fields with zero source/DAC
pixel differences, sync/cadence errors, image-hold failures, admission
mismatches or missed deadlines. Both audio paths produce fifteen full-pool
images; capture independently requires 54 sprite cells, no background cells,
and references every slot 0..53.

The finalizer requires matching-ROM paired networking, prediction, late join,
BACK/QUIT/re-entry, authenticated scores and SD/reset persistence. It verifies
packaged flash, unchanged appended audio/score data and shared kernel inputs.
Actual results are in `default/native/iteration224-verification.json`, with
evidence in `default/native/iteration224-build94/`.

Local only; public remains build 59. Hardware has not been tested.
