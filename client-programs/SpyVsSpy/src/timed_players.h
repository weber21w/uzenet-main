#pragma once
/* Direct native timed translations of source scripts, input selection,
 * movement inhibition and overlap. No source opcode execution at runtime.
 * Entry: r25:r24=loaded ZP, r22=source X, r20=A, r18=Y, r19=carry (0/1).
 * Return r24=status, r22=A, r23=X, r20=Y, r18=carry, r19=NZ result byte.
 * Preserve r2-r17/Y; r1=0. Every completed source instruction calls
 * spy_work_instruction, including source JSR/RTS and taken/page penalties.
 * NZ result encodes source Z by zero and N by bit7; V is not consumed here.
 * Caller owns SPI; active composition/scanout coexistence is not qualified.
 * Context is quiescent only when all three bytes are zero. Executing native
 * stacks are not serialized. Reentry returns4 without changing context.
 */
#ifndef SPY_TIMED_PLAYERS_CONTEXT
#define SPY_TIMED_PLAYERS_CONTEXT spy_timed_players_context
#endif
#define SPY_TIMED_PLAYERS_BYTES 3
