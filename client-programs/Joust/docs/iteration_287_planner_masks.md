# Build 157: faster sprite admission bookkeeping

The assembly planner uses one eight-byte flash table to select a bit when
marking a destination cell, rolling back a rejected candidate, or recording
an accepted object. This replaces three variable-count shift loops. The
address calculation accounts for flash page crossings. No RAM or stack
allocation was added, and program size remains 61,312 bytes (128 free).

The 65-line compositor estimate, live time checks, sprite priorities, and
tile and command limits are unchanged. Battle, crowded respawn, broad spawn,
and ten-bird fixtures admit the same counts as build 156. The gain is in
preparation time, not in sprite count.

| Measurement | Build 156 cycles | Build 157 cycles |
| --- | ---: | ---: |
| Worst planner fixture | 3,530 | 2,978 |
| Battle maximum preparation | 101,278 | 99,184 |
| Crowded respawn maximum preparation | 54,260 | 52,960 |
| Broad spawn maximum preparation | 80,503 | 77,959 |

The 32,768-case transaction fixture verifies acceptance and exact rollback
against independent expectations. The 5,520-case compact delta fixture
exercises all 460 destination cells and 12 rollback slots, including
duplicates and overflow. Video verification covers the 12,220-field standard
suite and 9,600 extended battle and respawn fields on both audio paths.
The shortest measured composition lead before visible output is 10,138 cycles.
The build keeps 60 Hz video, 62 RAM tiles, and the 176-byte stack reserve.
Peak measured usage is 145 stack bytes with a 16-byte test guard.

Gameplay replay, paired play, attract mode, sampled and no-SPI audio, and
offline compilation are covered. Shared kernel and firmware and original
Beginner egg behavior are unchanged. Hardware has not been tested.

Evidence: `default/native/iteration287-verification.json` and
`default/native/iteration287-build157/`. The padded `default/JOUST78.UZE`
embeds its assets via packrom's dependency support. Both peers need build 157.
Public build 147 is unchanged.
