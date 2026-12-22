# Native bird traversal in assembly, local build 83

`tools/native_view_birds_avr.S` replaces native `build_bird_range`: player-first
or reverse ordering, enemy rotation, occupied/riderless filtering, canonical
state checks, spawn tint selection, body/rider/feet descriptors, callback room
checks and the semantic descriptor-count limit. It reads the existing packed
flags directly and reuses one nine-byte descriptor on the ordinary stack.
Ten registers preserve traversal state across callbacks. There is no new
persistent allocation, cache or amortized preparation field.

The routine retains the original generic null-room path, including invincible
feet, even though both production native passes supply room callbacks. Players
remain exempt from the decorative room-check early exit. Dead and both birth
states are skipped. Sprite count still saturates at 64 and increments even
without a sink; the separate source-cell/tile admission limits are unchanged.
Riders and feet retain their original ordering, wrapping/clamping and flags.
Caller-clobbered registers may be destroyed by either callback. The original C
body remains available under `JOUST_C_VIEW_BIRDS_REFERENCE` and for portable
builds. Compile-time layout assertions validate the 13-byte frame and nine-byte
descriptor fields consumed by assembly.

Byte animation modulo uses constant multiplication rather than subtraction
loops: `floor(n*171/512)` for division by three and `floor(n*205/1024)` for
division by five. Both are exact for all byte values, bounding the work even
for unusual animation counters. AVR's zero register is restored after each
multiply. The builder now generates the ordinary packed-RAM offset for
`P5C2_Ram`, preserving the player spawn ink lookup.

The AVR oracle compares **16,304 cases** against the retained C traversal,
including every emitted descriptor, callback order/count, room calls and final
frame bytes. It covers all state bytes, coordinate/animation byte values,
every valid begin/end range, all eight enemy starting slots, occupied/riderless
passes, null/stopping callbacks, initial descriptor counts 0/1/62/63/64/65/255,
null sinks and every spawn ink byte for both players. Callbacks deliberately
clobber caller registers. Gameplay RAM and the zero register remain unchanged.
Worst isolated traversal is 5,137 cycles versus 7,429 for the C reference;
complete production-field measurements are below.

| Measurement | Build 82 | Build 83 |
| --- | ---: | ---: |
| Program bytes | 61,122 | 61,048 |
| Free application flash | 318 | 392 |
| Fixed SRAM including alignment | 2,103 | 2,103 |
| RAM tile slots | 54 | 54 |
| Available stack | 265 | 265 |
| Peak rendering stack | 208 | 204 |
| Minimum untouched rendering guard | 57 | 61 |
| Worst complete preparation pass, cycles | 88,004 | 84,067 |
| Worst compositor pass, cycles | 109,374 | 105,488 |

The assembly traversal itself is 800 bytes; the net program saving is 74 bytes
because replacing its C callers also changes which shared helpers the linker
needs. This is not a claim that its isolated function is smaller than the old
C function. Saved stack does not change the fixed SRAM pool; normal automatic
make still selects 54 tiles with its 240-byte minimum reserve.

All sixteen production-ROM video scenarios pass 6,820 fields, plus 800 synth
fields. There are zero source/DAC pixel mismatches, compositor overruns,
sync/cadence errors, retained-image failures or exact tile-admission mismatches.
Both audio backends finish fifteen full-pool images. Captured source artwork
independently requires 54 distinct sprite cells, zero background patches and
every tile slot 0..53. SPI's maximum full-pool compositor is 83,305 cycles with
at least 36,862 cycles before visible scanout; synth's is 82,985 with at least
36,803 cycles. Hardware has not been tested.

The paired ROM passes 123 matching states over 163 steps per peer, with late
join preserving host progress and completing in 88 fields. Both seats pass
BACK/QUIT, mapped names and re-entry; solo death restarts wave one. Prediction
leaves shared state unchanged, authenticated scores pass, UART errors remain
zero and line deviation is at most two cycles. Its 48-byte watched guard stays
intact. SD ranking/initials, all-button dismissal, isolated difficulty tables
and real-reset persistence also pass, preserving EEPROM, neighbors and the
program/audio prefix.

Pterry, egg and effect traversal, frame orchestration and UI/network state
machines still contain C. The pixel mixers, private kernel and shared firmware
are unchanged. Local build 83 remains v1 development; public build 59 is
unchanged. The complete concatenated ROM is `default/JOUST78.UZE`. Evidence is
in `default/native/iteration213-build83/` and
`default/native/iteration213-verification.json`.

ROM SHA-256:
`716e24c80f83bb5c8241a1737d88754ce93bbf068325bd1ee4f3299ed60f599f`.
