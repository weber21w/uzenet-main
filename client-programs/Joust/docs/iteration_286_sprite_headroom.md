# Build 156: three more estimated drawing lines

The direct planner now admits up to 65 estimated compositor lines, up from
62 in build 155. Its policy reserve drops from 16 to 13 lines. The live
preparation guard, compositor window check, estimate formula, tile and
command limits, rollback, and player priority are unchanged. The planner
still lets later sprites try after one fails the estimate. The C reference
and AVR transaction fixture use the same 65/66 boundary.

| Stress scene | Build 155 bird appearances | Build 156 bird appearances |
| --- | ---: | ---: |
| Crowded respawn (397 views) | 3,244 | 3,514 |
| Broad spawn (147 views) | 568 | 603 |
| Ten birds (397 views) | 3,909 | 3,966 |
| Battle (147 views) | 1,284 | 1,284 |

The ten-bird case shows all ten in 393 of 397 views, up from 336. The
crowded respawn case shows all ten in 72 views, up from 10. Battle is still
the timing limit; its bird count does not rise, though fewer candidates
are rejected. Heavier scenes still defer objects. The tests establish a
measured margin for this change; they do not establish that all remaining
rejections are necessary, or guarantee every possible hardware frame.

Verification covers 12,220 standard video fields and 9,600 additional
battle and crowded respawn fields across both audio paths. Cadence, exact
tile accounting, compositor deadlines, and standard pixel comparisons
pass. Minimum measured completion lead is 10,122 cycles, about 5.6
scanlines, in the synthesized-audio battle scene. Both standard audio
profiles exercise all 62 tiles. The AVR object-plan fixture checks 32,768
cases. Gameplay replay, paired play, attract mode, sampled and no-SPI audio,
and offline compilation are archived with the test evidence.

The program stays at 61,312 bytes (128 free), with 62 RAM tiles and 177
stack bytes available. Runtime tests keep the explicit 16-byte guard.
Peak measured stack usage is 145 bytes; the 176-byte reserve is unchanged.
No new C implementation was compiled. The Beginner egg rule, shared
firmware, and shared kernel are unchanged.

Evidence: `default/native/iteration286-verification.json` and
`default/native/iteration286-build156/`. The isolated CUEX revision is
`70a80ad5dff491d4dab2b171fa5c2160883f5085`, which matches remote HEAD.

Distribute only the padded `default/JOUST78.UZE`, with all assets embedded
via packrom's `dependency=`. Both peers need build 156. Public build 147 is
unchanged. ROM SHA-256:
`bc58db54391e424729236d104d85f456c2867040fab870a77e8a6aa65a0399b4`.
