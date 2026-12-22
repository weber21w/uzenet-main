# ROM message glyph traversal in assembly, local build 90

`tools/native_view_messages_avr.S` replaces native `build_message_glyph_tiles`.
It reads the four original timer/enable pairs, visits rows 4/7/9/16 in order,
and scans sixteen characters per enabled line. Empty and invalid glyphs remain
transparent, preserving platform tiles. The original 23-character alphabet
mapping is unchanged, including its omitted letters and final K position.

The callback sink and context are read from the frame for each emitted glyph.
Callbacks can disable subsequent output or alter later text, timer and enable
bytes without changing behavior. Each line's buffer is selected once, matching
C. Seven registers are saved; there is no local array, persistent scratch,
or work deferred to later fields. Existing generated offsets already validate
all four contiguous sixteen-byte buffers and four-byte control arrays.
The retained C implementation is available in portable builds and under
`JOUST_C_VIEW_MESSAGES_REFERENCE`.

The AVR oracle extracts the C walker, glyph mapper and clipped tile emitter
from source. It compares all 65,536 timer/enable pairs and 8,192 glyph/mode
cases: 73,728 total. Cases cover every glyph byte, sparse and dense text,
null sinks/contexts, sink shutdown at different positions, callback changes
to text and future line controls, context changes, caller-register clobbers,
exact callback order, full frame parity and sampled full gameplay RAM parity.
The zero register remains clear. Four executable shards stay within the
emulator's per-run cycle limit. All cases pass. Isolated maximum including
deliberately expensive mutation callbacks is 32,240 cycles versus 32,783 for
C; production scene measurements are more useful than that fixture maximum.

| Measurement | Build 89 | Build 90 |
| --- | ---: | ---: |
| Program bytes | 60,788 | 60,606 |
| Free application flash | 652 | 834 |
| Fixed SRAM including alignment | 2,103 | 2,103 |
| RAM tiles | 54 | 54 |
| Available stack | 265 | 265 |
| Peak rendering stack | 185 | 185 |
| Minimum rendering guard | 80 | 80 |
| Worst preparation cycles | 78,870 | 78,866 |
| Worst compositor cycles | 100,004 | 100,007 |

Message-heavy scenes improve preparation by roughly 330–340 cycles. Overall
worst-case timing is essentially unchanged, so this pass chiefly recovers
flash and advances assembly conversion. No additional RAM tile or peak-stack
improvement is claimed. Automatic selection retains the 240-byte stack
reserve. Static platform/tile selection, frontend UI and frame orchestration
still contain C; the complete renderer is not yet assembly.

Sixteen SPI scenes plus synth maxpool cover 7,620 video fields. Independent
source reconstruction and actual DAC comparison pass with zero pixel errors;
sync, cadence, image holding, tile admission and deadlines pass. Both audio
paths reach the full 54-tile pool; the captured image independently requires
54 sprite cells, no background cells, and references every slot 0..53.

The finalizer requires matching-ROM networking, late join, prediction,
BACK/QUIT/re-entry, authenticated scores and SD/reset score persistence.
It checks packaged flash bytes, unchanged appended audio/score data and
shared kernel inputs. Actual results are in
`default/native/iteration220-verification.json`, with evidence in
`default/native/iteration220-build90/`.

Local only; public remains build 59. Shared firmware and kernel implementation
were not edited. Hardware has not been tested.
