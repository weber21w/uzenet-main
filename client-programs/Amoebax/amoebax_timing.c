#include "amoebax_timing.h"

#if AX_CPU_TIMING_DIAG
static u8 ax_timing_start_vsync;
static u8 ax_timing_armed;
static u8 ax_timing_fault_phase;
static u8 ax_timing_fault_late;
static u8 ax_timing_last_ai_phase;
static u8 ax_timing_last_ai_detail;
static u8 ax_timing_last_ai_extra;

void AX_TimingBeginFrame(u16 vsync_counter)
{
	ax_timing_start_vsync = (u8)vsync_counter;
	ax_timing_armed = 1u;
	ax_timing_fault_phase = AX_TIMING_PHASE_NONE;
	ax_timing_fault_late = 0u;
	ax_timing_last_ai_phase = AX_TIMING_PHASE_NONE;
	ax_timing_last_ai_detail = 0u;
	ax_timing_last_ai_extra = 0u;
}

void AX_TimingDisarm(void)
{
	ax_timing_armed = 0u;
	ax_timing_fault_phase = AX_TIMING_PHASE_NONE;
}

void AX_TimingCheckpoint(u8 phase, u8 detail, u8 extra)
{
#ifdef __AVR__
	u8 now;
	u8 delta;
	if (!ax_timing_armed || ax_timing_fault_phase != AX_TIMING_PHASE_NONE) return;
	/* AI sub-phase markers are deliberately just three byte stores. Calling
	 * GetVsyncCounter() after every flood/copy/scan measurably perturbs the very
	 * workload being profiled. The coarse P2/render checkpoints detect the
	 * boundary crossing and the saved marker tells us what AI work ran last. */
	if (phase >= AX_TIMING_PHASE_AI_BEGIN) {
		ax_timing_last_ai_phase = phase;
		ax_timing_last_ai_detail = detail;
		ax_timing_last_ai_extra = extra;
		return;
	}
	now = (u8)GetVsyncCounter();
	delta = (u8)(now - ax_timing_start_vsync);
	if (delta != 0u) {
		ax_timing_fault_phase = phase;
		ax_timing_fault_late = delta;
	}
#else
	(void)phase;
	(void)detail;
	(void)extra;
#endif
}

u8 AX_TimingFaulted(void) { return (u8)(ax_timing_fault_phase != AX_TIMING_PHASE_NONE); }
u8 AX_TimingFaultPhase(void) { return ax_timing_fault_phase; }
u8 AX_TimingFaultLate(void) { return ax_timing_fault_late; }
u8 AX_TimingLastAIPhase(void) { return ax_timing_last_ai_phase; }
u8 AX_TimingLastAIDetail(void) { return ax_timing_last_ai_detail; }
u8 AX_TimingLastAIExtra(void) { return ax_timing_last_ai_extra; }
#endif
