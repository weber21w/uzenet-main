# Build 159: reuse planner bit masks during replay

The draw pass now selects the accepted-object bit with the existing eight
flash masks. It removes the variable shift loop in the assembly replay
gate, retains the object key for the byte index, and preserves its original
arguments and tail call. The gate adds no RAM or stack. Program size falls
two bytes to 61,290 (150 free).

The same Timer1 fixture checks all 65,536 type/slot pairs and 131,072 gate
calls on the archived build-158 source and the new source. It verifies
masked and unmasked plans, preserved arguments, byte wrap, and the zero
register. Maximum measured time drops from 128 to 101 cycles including the
fixture's call and timing overhead.

| Sampled-audio composition maximum | Build 158 cycles | Build 159 cycles |
| --- | ---: | ---: |
| Battle | 114,522 | 114,212 |
| Crowded respawn | 101,241 | 101,137 |
| Broad spawn | 91,419 | 91,102 |
| Ten birds | 106,474 | 106,363 |

The 65-line admission estimate and live guards are unchanged. The compared
scenes admit identical bird counts, with no changes to tile or command
limits. Standard and extended video tests cover 21,820 fields on both audio
paths, with no missed deadlines or cadence errors. The minimum measured
lead before visible output is 10,473 cycles. The planner transaction
fixture still passes. Gameplay replay, paired play, attract, sampled and
no-SPI audio, and offline compilation are recorded in the archive.

The build preserves 62 RAM tiles and the 176-byte stack reserve. Peak
measured use remains 145 bytes with an explicit 16-byte test guard.
The Beginner egg rule, shared firmware and shared kernel are unchanged.
Hardware has not been tested. No new C implementation was compiled.

Evidence: `default/native/iteration289-verification.json` and
`default/native/iteration289-build159/`. The isolated CUEX matches remote HEAD.
Use the single padded `default/JOUST78.UZE`, which embeds all assets via
packrom's dependency support. Both online peers need build 159.
Public build 147 is unchanged.
