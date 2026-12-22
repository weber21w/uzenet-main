# Pterry and egg/rider traversal in assembly, local build 84

`tools/native_view_actors_avr.S` replaces native `build_pterry_sprites` and
`build_egg_and_rider_sprites`. Both entries share a traversal core, eight saved
registers and one nine-byte stack descriptor. Bird, pterry and egg traversal
also share `JoustView_EmitDescriptor`, exported from the existing bird assembly
without changing its instructions. It retains the semantic 64-descriptor
limit, increments the frame count even without a sink and preserves the local
frame/descriptor registers across callbacks. No permanent state is added.

The rotation sum retains its ninth bit before modulo three/twelve, matching
C's integer promotion even for rotation 255. All modulo operations use bounded
constant multiplication. Room checks remain after slot selection and before
state reads. The next iteration reloads the frame rotation, preserving behavior
even if a room callback changes it. Pterries select separate directional
artwork instead of horizontally flipping it. Their native flag is zero because
their only eligible native flag was the direction bit that the C path cleared.

Eggs preserve the distinctions between normal/hatching images, empty slots,
shell/rider pairs and standing riders. Shell emits before rider. Rider and
shell Y subtraction wraps and aligns to an eight-line MARIA zone; ordinary egg
Y subtraction clamps at zero. All byte-valued X wrapping, animation parity,
object indices and rider levels remain unchanged. The original C bodies remain
available under `JOUST_C_VIEW_ACTORS_REFERENCE` and in portable builds.

The AVR oracle compares **17,152 cases** against retained C, including exact
descriptors, callback order/count and final frame bytes. It covers all state,
rotation, animation and coordinate bytes; ninth-bit rotation sums; every room
stop point; callback rotation changes; shell/rider order; wrapped versus
clamped Y; initial descriptor counts 0/1/62/63/64/65/255; null sinks; and
clobbering callbacks. Gameplay RAM and the zero register are preserved. Worst
isolated traversal is 6,815 cycles versus 10,905 for the C reference. The
production measurements below are complete passes, not amortized averages.

| Measurement | Build 83 | Build 84 |
| --- | ---: | ---: |
| Program bytes | 61,048 | 60,910 |
| Free application flash | 392 | 530 |
| Fixed SRAM including alignment | 2,103 | 2,103 |
| RAM tile slots | 54 | 54 |
| Available stack | 265 | 265 |
| Peak rendering stack across the suite | 204 | 194 |
| Minimum untouched rendering guard | 61 | 71 |
| Worst complete preparation pass, cycles | 84,067 | 80,321 |
| Worst compositor pass, cycles | 105,488 | 100,285 |

Battle and full-pool scenes peak at 187 stack bytes, but hazards and priority
effects still reach **194**. The overall number is used when assessing headroom.
No additional RAM tile is claimed; the normal 240-byte minimum stack reserve
still selects 54 automatically.

All sixteen production-ROM video cases pass 6,820 fields, with a further
800-field synth run: 7,620 fields total. Source/DAC pixels match, and there are
zero deadline overruns, sync/cadence errors, image-hold failures or tile-admission
mismatches. Both backends finish fifteen full-pool images, with independently
verified captures of 54 distinct sprite destination cells, no background
patches, and references to all slots 0..53. SPI full-pool composition peaks at
78,455 cycles with at least 41,363 cycles before visible scanout; synth peaks
at 78,457 with at least 41,310 cycles. Hardware has not been tested.

SD score ranking, initials, both seats, isolated difficulty tables, dismissal
and real-reset persistence pass with the 48-byte watched guard intact. The
program/audio prefix, neighboring sectors and EEPROM remain unchanged.

The paired ROM test passes 123 matching states over 163 steps per peer, with
late join preserving host progress and transferring in 88 fields. Both seats
pass BACK/QUIT, mapped names and re-entry; solo death restarts wave one.
Prediction leaves shared state unchanged and authenticated score submissions
pass. Mixed audio has zero UART errors, at most two cycles of line deviation,
and an intact 48-byte watched live-game guard.

Effects/flame traversal, background selection, frame orchestration and the
UI/network state machines still contain C. The private kernel, pixel mixers
and shared firmware are unchanged. Local build 84 remains v1 development;
public build 59 is unchanged. The complete ROM is `default/JOUST78.UZE`, with
concatenated audio and four score sectors. Evidence is under
`default/native/iteration214-build84/` and
`default/native/iteration214-verification.json`.

ROM SHA-256:
`9b82a979f38d391fb0acaf2cbf09cae27a46a7e4497756b81d7d3a56b931258a`.
