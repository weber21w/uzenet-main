#pragma once
/* Deterministic source CPU service clock, modulo 2^32. Caller-owned state.
 * Deadlines are eligible CPU instruction boundaries, NOT raw PPU edges.
 * The final scheduler must determine PPU/NMI recognition and account for all
 * source work, device/DMA stalls and interrupt body cycles separately.
 * No hardware timer, VSync, SPI time or AVR instruction count advances it.
 */
#ifndef SPY_SOURCE_CLOCK_CONTEXT
#define SPY_SOURCE_CLOCK_CONTEXT spy_source_clock_context
#endif
#define SPY_SOURCE_CLOCK_NOW 0
#define SPY_SOURCE_CLOCK_DEADLINE 4
#define SPY_SOURCE_CLOCK_ARMED 8
#define SPY_SOURCE_CLOCK_BUSY 9
#define SPY_SOURCE_CLOCK_PC 10
#define SPY_SOURCE_CLOCK_BYTES 12
/* All entries preserve r2-r17/Y/Z; r1=0. Return r24=status.
 * reset: r21:r18=initial timestamp, clears deadline/busy/last instruction PC.
 * arm: r21:r18=absolute next eligible deadline, strictly 1..$7fffffff ahead.
 *      Invalid argument returns3 without changing state. Replaces old deadline.
 * advance: r23:r22=elapsed source clocks (0..65535), no callback dispatch.
 * boundary: dispatch due event(s), no recursive dispatch while busy.
 * work: r23:r22=completed original PC, r20=instruction clocks, r24=source A;
 *       record PC, advance, then boundary. Same ABI as spy_work_instruction.
 * Required spy_source_clock_event(): no args; r24=status; normal saved ABI.
 * Boundary service gaps must remain below $80000000 source clocks; timestamp
 * ordering is otherwise ambiguous after modular wrap.
 * A dispatched deadline is disarmed first. The callback accounts for interrupt
 * time with advance, optionally arms the next deadline, and must return.
 * Its nonzero error retains prior effects and leaves busy clear. Quiescent
 * rollback snapshots include all12 bytes and require busy=0.
 */
