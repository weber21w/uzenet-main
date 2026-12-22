# Build 155: keep looking for sprites that fit

Build 154 stopped object traversal after the first estimated compositor budget
rejection. Build 155 rolls back just that candidate and lets later objects
try. The existing live preparation guard still stops traversal when it sees
fewer than 12 blank lines. Player priority, atomic rollback, and RAM tile and
command limits remain in place. Production uses the direct object planner; the
inactive legacy planner is unchanged.

The 184-line direct object planner now admits up to 62 estimated compositor
lines rather than 55 (16 rather than 23 lines of policy reserve). The actual
compositor window check, cost model, frame cadence, and display timing are
unchanged. The C reference follows the assembly policy. A reserve-only trial
drew 3,238 bird appearances in the crowded respawn fixture; continuing the
search added six more there and six more in the broad spawn fixture.

| Fixture | Build 154 bird appearances | Build 155 bird appearances |
| --- | ---: | ---: |
| Crowded respawn (397 views) | 2,692 | 3,244 |
| Broad spawn (147 views) | 493 | 568 |
| Ten birds (397 views) | 3,473 | 3,909 |
| Battle (147 views) | 1,248 | 1,284 |

The crowded respawn fixture draws 7–10 birds per view versus 5–8. The ten-bird
fixture draws all ten in 336 of 397 views versus 77. Some scenes still reject
objects against the estimated budget. Rejection counters can rise because
more candidates are actually evaluated; compare visible counts and deadline
results instead.

The video harness checks completed updates at their first visible line and
subtracts a whole line from the timestamp to bound the remaining lead
conservatively. Across 12,220 fields and 6,016 such checks, the minimum was
15,075 cycles (about 8.3 lines), in the battle test. There were no detected
composition overruns, cadence misses, image-hold failures, or source pixel
mismatches. Both audio modes exercise all 62 tile slots. Entire-suite maxima
are 101,413 preparation and 109,917 composition cycles; the renderer does more
work to display additional objects. These results do not prove an exhaustive
hardware timing bound or that every estimate rejection is necessary.

The AVR transaction fixture checks 32,768 cases at the new 62/63 boundary,
including rejection rollback, preserved traversal state, capacity and player
priority. Replay compares 384 AVR updates, and paired play, attract, sampled
and no-SPI fallback audio, and the offline build are recorded in the evidence.
Verification uses the isolated CUEX at remote HEAD 70a80ad5, with a 16-byte
stack guard for video/runtime tests. Graphics, gameplay, the original
Beginner egg rule, shared kernel and shared firmware are unchanged.

Program size is 61,312 bytes, leaving 128 flash bytes free. There are 62 RAM
tiles, 177 stack bytes available and a required reserve of 176 bytes. Build
155 needs the matching build on both peers. The single padded
`default/JOUST78.UZE` embeds all assets through packrom's dependency support.
SHA-256: `e1dade42c3bb2454a6e74b15fc9ce305158e57310ae35b2147f5bdd7f78d0b3e`.
Nothing published; public build remains 147.
