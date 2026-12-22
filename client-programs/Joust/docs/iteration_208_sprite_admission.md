# Compound sprite visitor and admission in assembly, local build 79

`tools/native_put_sprite_avr.S` implements the semantic sprite visitor formerly
in `put_sprite`. It selects matching local preview poses, filters paused birds/
riders/pterries and already-grouped rider objects, and appends body, invincible
spawn feet and rider in the original order. Feet use canonical facing and body
screen x; rider position uses canonical or preview coordinates/direction with
the original clamps and wrapping. Rider palette comparison retains tint only
when rider and body palettes match. All canonical game RAM remains read-only.

The visitor saves thirteen registers and constructs the nine-byte rider on the
ordinary stack. It releases that frame and restores its registers before tail-
calling `JoustAdmitSprite`. This avoids nesting a separate admission frame
inside the compound object's lifetime. The initial split-call version was
slower and was replaced before final validation. No setup field, cached work
or persistent scratch allocation is introduced.

`tools/native_admit_sprite_avr.S` handles all final candidate results: command
exhaustion, no new commands, occupancy marking, tile-budget rejection, compositor
budget rejection and acceptance. It preserves the 16-bit tile sum before the
pool limit, byte-wrapped blit accounting, work restoration and rejection counter
wrap. On tile/time rejection it clears and reseeds the bitmap, marks accepted
commands again, and sets the overflow-stop bit only for time rejection. Accepted
count, tile total, blits and bird mask publish only on acceptance. Admission
saves eight registers. The existing C background seed wrapper is now an
explicit callable symbol; its traversal remains C.

Generated offsets now include bird/rider palettes, validating their ten-byte
spans separately from twenty-five-slot object arrays. Both new assembly files
participate in build provenance. C visitor/admission bodies remain available
under JOUST_C_RENDER_REFERENCE. Scene traversal, sprite-room timing checks,
descriptor lookup and the native build-view orchestration still contain C.
Shared firmware and original kernel inputs are unchanged.

The visitor AVR oracle passes 33,280 cases spanning all eleven semantic types,
bird slots 0..9 and other slots 0..24, paused filtering, matching/mismatched/no
preview, legal canonical directions, live/dead/invincible birds, palette tint
rules, coordinate clamps/wrapping, every append failure position and empty
candidates. Append mocks record every byte of semantic sprite and preview and
deliberately clobber caller registers. All game RAM stays unchanged. On early
feet failure C performs rollback directly while assembly tail-calls admission;
that path compares append sequence and final work/rejection state. Other paths
also compare admission arguments exactly. Isolated maximum is 1,050 cycles
versus 1,045 for C with these mocks; this is not a standalone speed claim.

The admission AVR oracle passes 36,144 cases, using the actual occupancy and
compositor-budget helpers plus clobbering/recording wrappers. It covers all 128
tile counts and 256 line-count results, every valid command interval, full-range
integer sums above 255, sentinel/empty candidates, both overflow-bit states,
counter/work wrapping, accepted occupancy recovery and callback-visible state.
Commands, guarded bitmap, all counters and bird masks match. Four bounded runs
avoid the emulator fixture's cycle limit; earlier oversized timed-out runs are
not counted. Isolated maximum is 23,638 cycles versus 23,639 for callable C;
the common occupancy work dominates those fixture maxima. Both oracles preserve
r1 and match their retained C references.

Eight real-ROM scenes pass 3,920 fields without source/DAC pixel mismatches,
sync errors, compositor overruns or cadence failures. Worst complete preparation
falls from 90,307 to 89,585 cycles (722 cycles, about 0.8%). Seven scene maxima
improve; the priority scene changes from 56,274 to 56,318 cycles. Compositor
maximum changes from 70,480 to 70,477. Peak rendering stack use falls from 172
to 170 bytes, increasing the untouched guard from 90 to 92 bytes. No heavy
setup interval amortizes later work.

Program grows 20 bytes to 60,508, leaving 932 application bytes. Fixed SRAM
including alignment remains 2,234 bytes: 50 RAM tiles and 262 available stack
bytes (240 required). The complete 187,904-byte ROM retains concatenated sample
audio and four score sectors. Physical hardware has not been tested.

Controller GPIO passes 150 patterns at 338 cycles. Paired multiplayer passes
123 matching states over 163 steps per console, late join at step 40 with host
progress preserved and a 57-field transfer, both-seat BACK/QUIT and re-entry,
solo wave-one restart and isolated prediction. Mixed sample/synth audio has
zero UART errors, at most two cycles of line deviation and an intact 48-byte
watched stack guard. Runtime evidence uses the same final full ROM hash.

See `default/native/iteration208-verification.json` and
`default/native/iteration208-build79` for final test and package evidence.
Local only; public remains build 59.
