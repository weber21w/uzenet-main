# Build 158: keep the rollback pointer in a register

The direct assembly cell marker keeps the rollback record base in Y for the
whole command walk. It saves Y once on entry, preserves the original command
cursor in X and the bitmap address in Z, and writes each new cell through Y.
The count doubles as the index of the new low byte. The two bytes of the
high-bit history are shifted through carry, retaining the exact nine-bit
cell record. Duplicate bits and overflow leave the bitmap behavior unchanged.
The legacy marker path is unchanged.

| Measurement | Build 157 cycles | Build 158 cycles |
| --- | ---: | ---: |
| Worst planner fixture | 2,978 | 2,522 |
| Battle maximum preparation | 99,184 | 97,899 |
| Crowded respawn maximum preparation | 52,960 | 51,895 |
| Broad spawn maximum preparation | 77,959 | 76,404 |

The 65-line drawing estimate, live time checks and tested sprite counts are
unchanged. The complete planner transaction and compact delta fixtures pass
(32,768 and 5,520 cases respectively). The standard and extended video runs
cover 21,820 fields across sampled and synthesized audio. The tightest tested
composition finishes at least 10,122 cycles before visible output. No missed
deadlines or cadence misses. Gameplay replay, paired play, attract, both
audio paths including no-SPI, and offline compilation are in the archive.

Program size is 61,292 bytes (148 bytes free), saving 20 bytes. The build
keeps 62 RAM tiles, 177 bytes available for stack and the full 176-byte reserve.
Peak measured usage is 145 bytes with the explicit 16-byte test guard.
Original Beginner egg behavior and shared firmware/kernel are unchanged.
No new C implementation was added. No hardware verification.

Evidence: `default/native/iteration288-verification.json` and
`default/native/iteration288-build158/`. The isolated CUEX matches remote HEAD.
The padded `default/JOUST78.UZE` embeds all assets via packrom's dependency
support. Both online peers need build 158. Public build 147 is unchanged.
