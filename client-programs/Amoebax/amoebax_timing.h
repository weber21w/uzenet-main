#ifndef AMOEBAX_TIMING_H
#define AMOEBAX_TIMING_H

#include <uzebox.h>

/* CPU timing profiler phases.  These are intentionally coarse outside the AI
 * and fine inside the expensive planner.  The first checkpoint which observes
 * GetVsyncCounter() advance is the operation that crossed the next frame
 * boundary. The profiler is armed only on a gameplay frame that begins
 * immediately after the previous WaitVsync(), so startup/title work cannot
 * create a false overrun. */
#define AX_TIMING_PHASE_NONE              0x00u
#define AX_TIMING_PHASE_INPUT             0x01u
#define AX_TIMING_PHASE_P1                0x02u
#define AX_TIMING_PHASE_P2                0x03u
#define AX_TIMING_PHASE_TRANSFER          0x04u
#define AX_TIMING_PHASE_RENDER            0x05u
#define AX_TIMING_PHASE_SOUND             0x06u
#define AX_TIMING_PHASE_FRAME_END         0x07u
#define AX_TIMING_PHASE_RENDER_COMMON     0x08u
#define AX_TIMING_PHASE_RENDER_CENTER     0x09u
#define AX_TIMING_PHASE_RENDER_PARTICLES  0x0au
#define AX_TIMING_PHASE_RENDER_ATTACK     0x0bu

#define AX_TIMING_PHASE_AI_BEGIN          0x10u
#define AX_TIMING_PHASE_AI_PLACE          0x11u
#define AX_TIMING_PHASE_AI_FLOOD0         0x12u
#define AX_TIMING_PHASE_AI_FLOOD1         0x13u
#define AX_TIMING_PHASE_AI_COPY           0x14u
#define AX_TIMING_PHASE_AI_RESOLVE_SCAN   0x15u
#define AX_TIMING_PHASE_AI_RESOLVE_MARK   0x16u
#define AX_TIMING_PHASE_AI_RESOLVE_CLEAR  0x17u
#define AX_TIMING_PHASE_AI_RESOLVE_COMP   0x18u
#define AX_TIMING_PHASE_AI_FINAL_SHAPE    0x19u
#define AX_TIMING_PHASE_AI_SCORE          0x1au
#define AX_TIMING_PHASE_AI_STEER          0x1bu
#define AX_TIMING_PHASE_AI_DROP           0x1cu
#define AX_TIMING_PHASE_AI_YIELD          0x1du
#define AX_TIMING_PHASE_AI_PLAN_DONE      0x1eu

#if AX_CPU_TIMING_DIAG
void AX_TimingBeginFrame(u16 vsync_counter);
void AX_TimingDisarm(void);
void AX_TimingCheckpoint(u8 phase, u8 detail, u8 extra);
u8 AX_TimingFaulted(void);
u8 AX_TimingFaultPhase(void);
u8 AX_TimingFaultLate(void);
u8 AX_TimingLastAIPhase(void);
u8 AX_TimingLastAIDetail(void);
u8 AX_TimingLastAIExtra(void);
#else
#define AX_TimingBeginFrame(v) ((void)(v))
#define AX_TimingDisarm() ((void)0)
#define AX_TimingCheckpoint(p,d,e) ((void)(p),(void)(d),(void)(e))
#define AX_TimingFaulted() 0u
#define AX_TimingFaultPhase() 0u
#define AX_TimingFaultLate() 0u
#define AX_TimingLastAIPhase() 0u
#define AX_TimingLastAIDetail() 0u
#define AX_TimingLastAIExtra() 0u
#endif

#endif
