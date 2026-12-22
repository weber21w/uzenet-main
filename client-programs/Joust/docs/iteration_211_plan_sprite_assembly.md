# Atomic object planner in assembly, local build 81

`tools/native_plan_sprite_avr.S` replaces the production C `plan_sprite`
transaction. It looks up the object's admission key, creates the bounded
25-byte delta, invokes the existing compound sprite generator, checks command,
tile and compositor budgets, and either publishes the admitted object or rolls
back only its newly marked destination cells. No permanent scratch allocation,
new cache or amortized setup field is introduced.

Player keys 0 and 1 still bypass the optional-object time cutoff, while the
hard tile-pool limit applies to everyone. Empty candidates leave counters
alone. Command exhaustion, delta exhaustion and tile rejection retain their
precedence over time rejection. Rejection restores the original work value,
wraps its diagnostic byte, clears only recorded new bits and sets the stop flag
only for time rejection. Byte-wrapped blit totals and the C expression's
promoted line-count comparison are retained, including a returned value of 255.

The routine saves eight registers instead of thirteen and retains the same
25-byte stack delta. Ignored object keys return before allocating that frame.
It uses the documented local ABI of `JoustObjectKey` only for the initial
lookup; the generator and budget helper use the ordinary AVR calling
convention. The original C planner remains under
`JOUST_C_OBJECT_PLAN_REFERENCE` for the AVR oracle.

The updated oracle runs 32,768 parameter combinations through **both** the C
and assembly planner: 65,536 checked transactions. Both must match an
independent occupancy/counter model. It covers all quadrant masks, reused
cells, command failure, empty candidates, bounded-delta exhaustion, exact
rollback, object keys, reserved player keys, pool limits 0/12/49/54, line counts
0/55/56/255, counter/work wrapping, guards and AVR's zero register. The existing
196,608-pose geometric check and both borrowed-workspace scenarios also pass.
Worst isolated transaction time is 3,393 cycles for assembly versus 3,690 for
the C reference. The complete-frame measurements below are the relevant
runtime result; these isolated tests include a synthetic generator.

| Measurement | Build 80 | Build 81 |
| --- | ---: | ---: |
| Application program bytes | 61,176 | 61,104 |
| Application flash free | 264 | 336 |
| Fixed SRAM including alignment | 2,103 | 2,102 |
| RAM tile slots | 54 | 54 |
| Available stack bytes | 265 | 266 |
| Peak rendering stack bytes | 213 | 208 |
| Minimum untouched rendering guard | 52 | 58 |
| Worst complete preparation pass, cycles | 89,773 | 88,033 |
| Worst compositor pass, cycles | 109,435 | 109,435 |

All sixteen production-ROM video scenarios pass 6,820 fields with zero source
pixel mismatches, deadline overruns, sync/cadence errors, retained-image failures
or exact tile-admission mismatches. Preparation improves in every gameplay
fixture; title preparation is unchanged. Small compositor timing variations in
individual scenes do not change its overall worst case. This is not presented
as a pixel-blitter speed improvement.

The full-pool test still independently verifies **54 distinct sprite cells**,
zero background-patch cells in its capture and unique references to all slots
0..53. Both SPI sample and synth audio complete 800 fields with fifteen
full-pool images each. SPI's full-pool maximum is 84,373 compositor cycles with
at least 35,409 cycles before visible scanout; synth's is 84,371 with at least
35,438 cycles. Both retain a 58-byte rendering guard. Total video coverage is
7,620 fields. Hardware has not been tested.

The SD score interface/persistence test also passes, including both-seat entry,
ranking, four isolated difficulty tables and real reset. Its watched live-game
48-byte guard stays intact, and program/audio, EEPROM and neighboring sectors
remain unchanged.

The paired ROM test passes 123 matching states over 163 steps per peer, with
late join at step 40 preserving the host's progress. Snapshot transfer remains
88 fields. Both seats pass BACK/QUIT, re-entry and mapped names; solo death
restarts wave one. Prediction moves only the local presentation and leaves
shared state unchanged. Authenticated score submissions pass. Mixed SPI/synth
audio produces zero UART errors, at most two cycles of line deviation, and an
intact 48-byte watched live-game guard.

Scene traversal, plan reset/dispatch, streamed-cell routing, menus, networking
and frame orchestration still contain C. The pixel compositor, private kernel
and shared firmware are unchanged in this pass. Normal automatic make still
selects 54 tiles with a 240-byte minimum stack reserve; the saved bytes do not
justify another tile.

The local version is v1 development build 81. Public build 59 is unchanged.
The complete ROM remains `default/JOUST78.UZE`, with its concatenated audio and
four score sectors. Evidence is archived under
`default/native/iteration211-build81/` and
`default/native/iteration211-verification.json`.

Complete ROM SHA-256:
`18113ed455d7b0570569c0ef1a81dfd120f8e8feecf646a0378ac9db1b2ffe72`.
