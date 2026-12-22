# Effects and flame traversal in assembly, local build 85

`tools/native_view_effects_avr.S` replaces native `build_effect_sprites` and
`build_flame_sprites`. Sparkles, player explosions, platform particles, troll,
score popups and fire now use the same assembly descriptor emitter as birds,
pterries and eggs. The shipped world-sprite traversal loops and descriptor
construction are now assembly. Scene ordering, background selection, frame
orchestration and UI rendering still contain C; the complete renderer is not
claimed to be assembly.

The two entries share a core with six saved registers and a nine-byte stack
descriptor. The first failed effects room check returns after saving only the
frame pointer, without allocating the descriptor. Inactive standalone flames
return before creating any stack frame. There is no new persistent state or
work cached for later fields. The original C implementations remain under
`JOUST_C_VIEW_EFFECTS_REFERENCE` and in portable builds.

Original effect order and every room-check position are retained, including
the extra check before explosion traversal. Native fire remains last and is
gated by bridge width and an active burn routine. The generic null-room path
still puts flames before other effects. Flame source ranges, the 249..255
left-wrap window, sparkle source ranges, explosion/particle countdown frames,
troll's target-dependent Y offset and popup byte wrapping remain unchanged.
Popup variant arithmetic recognizes only the original six character values;
every other byte keeps the original default variant. The builder validates
and emits offsets for all three popup metadata arrays.

The AVR oracle compares **13,440 cases** against retained C. It checks exact
descriptors, order, counts, room calls and final frame bytes, covering raw
source bytes, sparse/full/disabled effects, every callback stop point, all
flame frame bytes against sixteen X boundaries, both burn gates, every popup
character byte, troll offsets, count limits 0/1/62/63/64/65/255 and null sinks.
Callbacks deliberately clobber caller registers. Canonical gameplay RAM and
the zero register are preserved. Worst isolated traversal is 7,476 cycles
versus 9,131 for C; complete production-field measurements follow.

| Measurement | Build 84 | Build 85 |
| --- | ---: | ---: |
| Program bytes | 60,910 | 60,732 |
| Free application flash | 530 | 708 |
| Fixed SRAM including alignment | 2,103 | 2,103 |
| RAM tile slots | 54 | 54 |
| Available stack | 265 | 265 |
| Peak rendering stack across the suite | 194 | 187 |
| Minimum untouched rendering guard | 71 | 78 |
| Worst complete preparation pass, cycles | 80,321 | 80,271 |
| Worst compositor pass, cycles | 100,285 | 100,035 |

The overall time gain is small because heavy scenes already reject most
optional effects. Stack and flash improve without increasing any complete
gameplay preparation maximum in the suite; title preparation varies by two
cycles. No additional tile is claimed. Normal automatic make retains its
240-byte minimum stack reserve and selects 54 RAM tiles.

All sixteen video scenes pass 6,820 fields, plus 800 synth fields: 7,620 total,
with zero source/DAC pixel differences, deadline overruns, sync/cadence errors,
retained-image failures or tile-admission mismatches. Both backends finish
fifteen full-pool images. Their captured source footprints independently need
54 distinct sprite cells, no background patches, and references to every slot
0..53. SPI's full-pool maximum is 78,201 cycles; synth's is 78,207. Both finish
at least 41,602 cycles before visible scanout. Hardware has not been tested.

The paired ROM passes 123 matching states over 163 steps per peer, with late
join preserving progress and transferring in 88 fields. Both seats pass
BACK/QUIT, names and re-entry; solo death restarts wave one. Prediction leaves
shared state unchanged and authenticated scores pass. Mixed audio has zero
UART errors, at most two cycles of line deviation and an intact 48-byte watched
guard. SD ranking/initials, isolated difficulty tables, dismissal and persistence
over real reset pass, preserving EEPROM, neighbors and program/audio bytes.

The private kernel, pixel mixers and shared firmware are unchanged. Local
build 85 remains v1 development; public build 59 is unchanged. The complete
ROM is `default/JOUST78.UZE`, including concatenated audio and four score
sectors. Evidence is under `default/native/iteration215-build85/` and
`default/native/iteration215-verification.json`.

ROM SHA-256:
`4ee9fc32be679a2e127f96cb9b77ad549689d30f0478ab23d3599be4613f82ce`.
