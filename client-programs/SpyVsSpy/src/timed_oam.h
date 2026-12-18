#pragma once
/* spy_timed_oam_publish_9085 / spy_timed_oam_copy_909a:
 * r25:r24=loaded source ZP, r20=source A on entry; return r24=status.
 * Saved r2-r17/Y, r1=0. Every original instruction completes its original
 * memory/register effect before invoking spy_work_instruction(PC,clocks,A).
 * Includes the final source RTS's six clocks; excludes the caller's JSR.
 * No source opcode interpreter, fixed field pacing or physical busy wait.
 * $8F37 dispatch and $80A6 serial pad timing are outside these entries.
 */
