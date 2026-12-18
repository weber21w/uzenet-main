#include <uzebox.h>
#include "amoebax_game.h"
#include "amoebax_render.h"
#include "amoebax_sound.h"
#include "amoebax_sd.h"
#include "amoebax_uart.h"
#include "amoebax_input.h"
#include "amoebax_timing.h"
#include "amoebax_network.h"

#define AX_FRONT_TITLE 0u
#define AX_FRONT_COUNTDOWN 1u
#define AX_FRONT_GAME 2u
#define AX_FRONT_ROUND_END 3u
#define AX_FRONT_NETWORK 4u

#define AX_COUNTDOWN_FRAMES 40u

static AX_Match ax_match;
static u8 ax_front=AX_FRONT_TITLE;
static u8 ax_title_sel=0u;
static u8 ax_ai_level=5u;
static u8 ax_paused=0u;
static u8 ax_pause_sel=0u;
static u8 ax_pause_owner=0u, ax_prev_pause_ports=0u;
static u16 ax_prev_ui=0u;
static u16 ax_prev_port1=0u, ax_prev_port2=0u;
static u16 ax_seed_nonce=1u;
static u8 ax_bg_theme=0u;
static u8 ax_bg_started=0u;
static u8 ax_round_music=0u;
static u8 ax_countdown_value=0u;
static u8 ax_countdown_timer=0u;
#if AX_CPU_TIMING_DIAG
static u8 ax_timing_vsync_synced=0u;
#endif

#if AX_CPU_TIMING_DIAG
#ifndef AX_CPU_TIMING_GUARD_LINES
#define AX_CPU_TIMING_GUARD_LINES 0u
#endif
#define AX_TIMING_FULL_FIRST_LINE ((u8)FIRST_RENDER_LINE)
#define AX_TIMING_FULL_LINES ((u8)(SCREEN_TILES_V * 8u))

static void AX_TimingApplyRendering(void)
{
	u8 guard = (u8)AX_CPU_TIMING_GUARD_LINES;
	if (guard > 16u) guard = 16u;
	/* Keep the diagnostic picture centered. SetRenderingParameters() changes the
	 * live rasterizer window without changing VRAM geometry, so a 2/4/6/8-line
	 * guard directly measures how much render time the foreground CPU needs. */
	SetRenderingParameters((u8)(AX_TIMING_FULL_FIRST_LINE + (guard >> 1u)),
	                       (u8)(AX_TIMING_FULL_LINES - guard));
}

static void AX_TimingFreezeIfFault(void)
{
	if (!AX_TimingFaulted()) return;
	/* Restore the normal 208-line picture for a stable diagnostic screen. */
	SetRenderingParameters(AX_TIMING_FULL_FIRST_LINE, AX_TIMING_FULL_LINES);
	AX_RenderCpuTimingFault(AX_TimingFaultPhase(), AX_TimingFaultLate(),
	                        (u8)AX_CPU_TIMING_GUARD_LINES, ax_match.frame,
	                        AX_TimingLastAIPhase(), AX_TimingLastAIDetail(),
	                        AX_TimingLastAIExtra());
	for (;;) WaitVsync(1);
}
#else
#define AX_TimingApplyRendering() ((void)0)
#define AX_TimingFreezeIfFault() ((void)0)
#endif


#if AX_STACK_DIAG
#ifdef __AVR__
#include <avr/io.h>
#include <avr/interrupt.h>
extern u8 __heap_start;
#define AX_STACK_PATTERN 0xA5u
#define AX_STACK_WARN_BYTES 96u

/* The previous per-stage RAM-tile diagnostic ran from inside AX_MatchStep and
 * therefore added its own stack frame at the exact point being measured.  At
 * 95%+ static SRAM that can manufacture a false P2 failure.  Pass 2x instead
 * watermarks the genuinely unused SRAM once at main entry and inspects it only
 * from the shallow top-level loop. */
static void AX_StackWatermarkInit(void)
{
	u8 saved_sreg = SREG;
	u16 sp;
	u8 *p = &__heap_start;
	u8 *limit;
	cli();
	sp = SP;
	/* Leave the live main/call return area untouched. */
	limit = (u8 *)(sp > 16u ? (sp - 16u) : sp);
	while (p < limit) *p++ = AX_STACK_PATTERN;
	SREG = saved_sreg;
}

static u16 AX_StackUnusedPrefix(void)
{
	u8 *p = &__heap_start;
	u8 *end = (u8 *)RAMEND;
	u16 n = 0u;
	while (p <= end && *p == AX_STACK_PATTERN) {
		++p;
		++n;
	}
	return n;
}
#else
static void AX_StackWatermarkInit(void) { }
static u16 AX_StackUnusedPrefix(void) { return 0xffffu; }
#define AX_STACK_WARN_BYTES 0u
#endif

static u16 ax_diag_tile7_sig;
static u8 ax_diag_tile7_ready;

static u16 AX_DiagTile7Signature(void)
{
	u8 i;
	u8 a = 0u, b = 0u;
	u8 *p = GetUserRamTile(7u);
	for (i = 0u; i < 64u; ++i) {
		a = (u8)(a + p[i]);
		b = (u8)(b + a);
	}
	return (u16)a | ((u16)b << 8u);
}

static void AX_DiagBaseline(void)
{
	ax_diag_tile7_sig = AX_DiagTile7Signature();
	ax_diag_tile7_ready = 1u;
}

static void AX_DiagTopCheck(void)
{
	u16 free_bytes = AX_StackUnusedPrefix();
	u16 sig;
	if (free_bytes < AX_STACK_WARN_BYTES) {
		AX_RenderStackFault(0u, free_bytes, ax_match.frame);
		for (;;) WaitVsync(1);
	}
	if (!ax_diag_tile7_ready) return;
	sig = AX_DiagTile7Signature();
	if (sig != ax_diag_tile7_sig) {
		AX_RenderStackFault(1u, free_bytes, ax_match.frame);
		for (;;) WaitVsync(1);
	}
}
#else
#define AX_StackWatermarkInit() ((void)0)
#define AX_DiagBaseline() ((void)0)
#define AX_DiagTopCheck() ((void)0)
#endif

#if AX_VIDEO_DIAG
static u8 ax_video_diag_armed;

static void AX_VideoDiagCheck(u8 stage)
{
	if (!ax_video_diag_armed || ax_front != AX_FRONT_GAME || ax_paused || ax_match.finished) return;
#if AX_STACK_DIAG
	/* Check the stack watermark at the same boundary as the video signatures.
	 * Pass 2z only checked it at TOP, so a MatchStep stack excursion could
	 * corrupt .bss and then be reported as RAM PIXELS before the next TOP had
	 * a chance to say STACK LOW.  A stack deep enough to touch any .bss byte
	 * below __heap_start necessarily consumes the entire watermark prefix. */
	{
		u16 free_bytes = AX_StackUnusedPrefix();
		if (free_bytes < AX_STACK_WARN_BYTES) {
			AX_RenderStackFault(0u, free_bytes, ax_match.frame);
			for (;;) WaitVsync(1);
		}
	}
#endif
	if (AX_RenderVideoDiagCheck(stage, ax_match.frame, ax_diag_game_trace)) {
		for (;;) WaitVsync(1);
	}
}
#else
#define AX_VideoDiagCheck(stage) ((void)(stage))
#endif

static u32 AX_NewSeed(void)
{
	u32 s=((u32)GetTrueRandomSeed()<<16) ^ (u32)GetVsyncCounter() ^ (u32)(ax_seed_nonce++*0x9e37u);
	return s?s:1u;
}

static void AX_Start(u8 mode)
{
	u32 seed=AX_NewSeed();
#if AX_NET
	if(mode==AX_MODE_NETWORK) { seed=AX_NetworkSeed();ax_round_music=(u8)((u8)(seed>>8)%3u); }
#endif
	AX_SoundRound(ax_round_music);
	if (++ax_round_music==3u) ax_round_music=0u;
	AX_MatchInit(&ax_match,seed,mode,ax_ai_level);
	if (!ax_bg_started) {
		/* Multiply-high maps one random seed byte evenly into the 0..7 theme range
		 * without pulling in a 32-bit modulo helper. */
		ax_bg_theme=(u8)(((u16)(u8)seed * AX_RENDER_BG_THEME_COUNT) >> 8);
		ax_bg_started=1u;
	}
	else {
		ax_bg_theme++;
		if (ax_bg_theme >= AX_RENDER_BG_THEME_COUNT) ax_bg_theme=0u;
	}
	AX_RenderBeginMatch(ax_bg_theme);
#if AX_NET
	if(mode==AX_MODE_NETWORK) {
		AX_RenderPlayerName(0u,AX_NetworkName(0u));
		AX_RenderPlayerName(1u,AX_NetworkName(1u));
	} else
#endif
	{
		AX_RenderPlayerName(0u,"PLAYER 1");
		AX_RenderPlayerName(1u,mode==AX_MODE_SINGLE?"CPU":"PLAYER 2");
	}
#if AX_VIDEO_DIAG
	ax_video_diag_armed = 0u;
#endif
	AX_DiagBaseline();
	AX_SoundResetMatch(&ax_match);
	ax_front=AX_FRONT_COUNTDOWN;
	ax_countdown_value=3u;
	ax_countdown_timer=AX_COUNTDOWN_FRAMES;
	ax_paused=0u;
	ax_pause_sel=0u;
}

int main(void)
{
	AX_StackWatermarkInit();
	AX_RenderInit();
	AX_SDInit();
	AX_UartInit();
	AX_SoundInit();
	AX_InputInit();
	for(;;) {
		u16 j1,j2;
		AX_NetworkPoll();
		AX_TimingApplyRendering();
#if AX_CPU_TIMING_DIAG
		/* The very first loop iteration does not begin at a known VSync edge.
		 * Title/countdown work can also legitimately span VSyncs and is not the
		 * CPU planner workload we are profiling. Arm only active gameplay after
		 * at least one bottom-of-loop WaitVsync() has synchronized us. */
		if (ax_timing_vsync_synced && ax_front==AX_FRONT_GAME && !ax_paused && !ax_match.finished)
			AX_TimingBeginFrame(GetVsyncCounter());
		else
			AX_TimingDisarm();
#endif
		/* Check before doing any foreground work. If this fires after a clean
		 * post-VSync check, the write occurred in the tiny tail between frames. */
		AX_DiagTopCheck();
		AX_VideoDiagCheck(1u);
		AX_InputRead(&j1,&j2);
		AX_TimingCheckpoint(AX_TIMING_PHASE_INPUT, 0u, 0u);
		AX_TimingFreezeIfFault();
		AX_VideoDiagCheck(2u);
		/* Front-end controls are deliberately port-agnostic. This also lets a
		 * single-player game use a joypad or mouse in either physical port; local
		 * versus remains split between P1/P2 once gameplay starts. */
		u16 ui_joy=(u16)(j1 | j2);
		u16 ui_pressed=(u16)(ui_joy & (u16)~ax_prev_ui);
		ax_prev_ui=ui_joy;
		u16 pressed1=(u16)(j1 & (u16)~ax_prev_port1), pressed2=(u16)(j2 & (u16)~ax_prev_port2);
		ax_prev_port1=j1; ax_prev_port2=j2;
		u8 pause_ports=(u8)(((j1&BTN_START)?1u:0u)|((j2&BTN_START)?2u:0u));
		u8 pause_edges=(u8)(pause_ports & (u8)~ax_prev_pause_ports);
		ax_prev_pause_ports=pause_ports;

#if AX_NET
		if(AX_NetworkPhase()!=AX_NETWORK_OFF &&
		   ((ax_front==AX_FRONT_NETWORK && (ui_pressed&BTN_B)) ||
		    (ui_joy&(BTN_START|BTN_SELECT))==(BTN_START|BTN_SELECT))) {
			AX_NetworkClose();ax_front=AX_FRONT_TITLE;
			AX_RenderResetTitle();AX_SoundTitle();
			ui_pressed=0u;
		}
		if(AX_NetworkPhase()==AX_NETWORK_ERROR) ax_front=AX_FRONT_NETWORK;
		if(ax_front==AX_FRONT_NETWORK) {
			if(AX_NetworkPhase()==AX_NETWORK_ROOM) {
				AX_Start(AX_MODE_NETWORK);AX_NetworkLoaded();ax_front=AX_FRONT_NETWORK;
			}
			if(AX_NetworkPhase()==AX_NETWORK_PLAY) ax_front=AX_FRONT_COUNTDOWN;
			if(AX_NetworkPhase()==AX_NETWORK_FENCE || ax_front==AX_FRONT_COUNTDOWN)
				AX_RenderCountdown(&ax_match,3u);
			else AX_RenderNetworkStatus(AX_NetworkPhase());
		}
		else
#endif
		if(ax_front==AX_FRONT_TITLE) {
			u8 old_sel=ax_title_sel, old_level=ax_ai_level;
			if(ui_pressed&BTN_UP) ax_title_sel=0u;
			if(ui_pressed&BTN_DOWN) ax_title_sel=1u;
			if(ax_title_sel==0u) {
				if((ui_pressed&BTN_LEFT) && ax_ai_level>1u) ax_ai_level--;
				if((ui_pressed&BTN_RIGHT) && ax_ai_level<9u) ax_ai_level++;
			}
			if(old_sel!=ax_title_sel || old_level!=ax_ai_level) {
				AX_SoundMenuMove();
			}
			if(ui_pressed&(BTN_A|BTN_START)) {
#if AX_NET
				if(ax_title_sel==1u) { AX_NetworkBegin();ax_front=AX_FRONT_NETWORK; }
				else AX_Start(AX_MODE_VERSUS);
#else
				AX_Start(ax_title_sel==0u?AX_MODE_SINGLE:AX_MODE_VERSUS);
#endif
				if(ax_front==AX_FRONT_COUNTDOWN) {
				AX_RenderCountdown(&ax_match, ax_countdown_value);
				AX_SoundProcessFrame(&ax_match);
				}
			}
			else {
				AX_RenderTitle(ax_title_sel,ax_ai_level);
			}
		}
		else if(ax_front==AX_FRONT_COUNTDOWN) {
			AX_RenderCountdown(&ax_match, ax_countdown_value);
			AX_SoundProcessFrame(&ax_match);
			if(ax_countdown_timer>0u) ax_countdown_timer--;
			if(ax_countdown_timer==0u) {
				if(ax_countdown_value>1u) {
					ax_countdown_value--;
					ax_countdown_timer=AX_COUNTDOWN_FRAMES;
				} else {
					ax_front=AX_FRONT_GAME;
				}
			}
		}
		else if(ax_front==AX_FRONT_ROUND_END) {
			AX_SoundProcessFrame(&ax_match);
			AX_RenderRoundEnd(&ax_match,ax_countdown_timer);
			if (++ax_countdown_timer>=AX_ROUND_END_FRAMES) ax_front=AX_FRONT_GAME;
		}
		else if(ax_match.finished) {
			/* Gameplay SFX are dispatched one foreground tick after their event.
			 * Consume the final result/board edge before drawing the result screen. */
			AX_SoundProcessFrame(&ax_match);
			u8 old_sel=ax_pause_sel;
			u8 action=AX_InputResult(ui_joy,ui_pressed,&ax_paused,&ax_pause_sel);
			if(old_sel!=ax_pause_sel) AX_SoundMenuMove();
			if(action) {
#if AX_NET
				if(ax_match.mode==AX_MODE_NETWORK) {
					AX_NetworkClose();
					if(action==1u) { AX_NetworkBegin();ax_front=AX_FRONT_NETWORK; }
					else { ax_front=AX_FRONT_TITLE;AX_RenderResetTitle();AX_SoundTitle(); }
				} else
#endif
				if(action==1u) AX_Start(ax_match.mode);
				else { ax_front=AX_FRONT_TITLE;AX_RenderResetTitle();AX_SoundTitle(); }
			}
			if(ax_front==AX_FRONT_TITLE) AX_RenderTitle(ax_title_sel,ax_ai_level);
			else if(ax_front==AX_FRONT_COUNTDOWN) AX_RenderCountdown(&ax_match,ax_countdown_value);
#if AX_NET
			else if(ax_front==AX_FRONT_NETWORK) AX_RenderNetworkStatus(AX_NetworkPhase());
#endif
			else AX_RenderResult(&ax_match,ax_pause_sel);
		}
		else {
			/* Pass 2bb: board sound_events are already a persistent edge queue.
			 * Consume the PREVIOUS gameplay frame's events here, before this
			 * frame's resolver/planner work. This intentionally adds one 60 Hz
			 * tick of SFX latency, but prevents TriggerFx/TriggerNote setup from
			 * stacking on the same expensive frame that generated the edge. */
			AX_SoundProcessFrame(&ax_match);
			AX_TimingCheckpoint(AX_TIMING_PHASE_SOUND, 0u, 0u);
			AX_TimingFreezeIfFault();

			if(ax_match.mode!=AX_MODE_NETWORK && pause_edges && (!ax_paused || ax_match.mode==AX_MODE_SINGLE || (pause_edges & (1u<<ax_pause_owner)))) {
				if (!ax_paused) ax_pause_owner=(u8)(ax_match.mode==AX_MODE_SINGLE || (pause_edges&1u)?0u:1u);
				ax_paused^=1u; ax_pause_sel=0u; AX_SoundPause();
#if AX_CPU_TIMING_DIAG
				if (ax_paused) AX_TimingDisarm();
#endif
			}
			if(ax_paused) {
				u16 menu_pressed=ax_match.mode==AX_MODE_SINGLE?ui_pressed:(ax_pause_owner?pressed2:pressed1);
				if(menu_pressed&BTN_UP) ax_pause_sel=0u;
				if(menu_pressed&BTN_DOWN) ax_pause_sel=1u;
				if(menu_pressed&BTN_B) { ax_front=AX_FRONT_TITLE; ax_paused=0u; AX_RenderResetTitle(); AX_SoundTitle(); }
				else if(menu_pressed&BTN_A) {
					if(ax_pause_sel==0u) ax_paused=0u;
					else { ax_front=AX_FRONT_TITLE; ax_paused=0u; AX_RenderResetTitle(); AX_SoundTitle(); }
				}
			}
			else {
				/* The previous frame's orb may still have VRAM cells pointing at
				 * temporary Mode 3 RAM tiles. Restore those references before the
				 * CPU reuses tiles 15+ as its transient simulation board. */
				AX_RenderPrepareScratch();
#if AX_NET
				if(ax_match.mode==AX_MODE_NETWORK) AX_NetworkStep(&ax_match,(u16)(j1|j2));
				else
#endif
				if(ax_match.mode==AX_MODE_SINGLE) AX_MatchStep(&ax_match,(u16)(j1|j2),0u);
				else AX_MatchStep(&ax_match,j1,j2);
				/* Columns' adaptive ladder works well here and costs no persistent
				 * state: MatchStep runs only until the frame that sets finished, so
				 * this executes exactly once per result. */
				if(ax_match.finished && ax_match.mode==AX_MODE_SINGLE) {
					if(ax_match.winner==0u) { if(ax_ai_level<9u) ax_ai_level++; }
					else if(ax_match.winner==1u) { if(ax_ai_level>1u) ax_ai_level--; }
				}
				if(ax_match.finished) {
					ax_front=AX_FRONT_ROUND_END;
					ax_pause_sel=ax_paused=0u;
					ax_countdown_timer=0u;
				}
				AX_VideoDiagCheck(3u);
				AX_TimingFreezeIfFault();
			}
			if (ax_front==AX_FRONT_TITLE) AX_RenderTitle(ax_title_sel,ax_ai_level);
			else AX_RenderMatch(&ax_match,ax_paused,(u8)(ax_pause_sel|(ax_pause_owner<<1u)));
			AX_TimingCheckpoint(AX_TIMING_PHASE_RENDER, 0u, 0u);
			AX_TimingFreezeIfFault();
#if AX_VIDEO_DIAG
			if (!ax_video_diag_armed && !ax_paused && !ax_match.finished) ax_video_diag_armed = 1u;
#endif
			AX_VideoDiagCheck(4u);
		}
		AX_TimingCheckpoint(AX_TIMING_PHASE_FRAME_END, 0u, 0u);
		AX_TimingFreezeIfFault();
#if AX_NET
		if(AX_NetworkPhase()!=AX_NETWORK_OFF && AX_NetworkPhase()!=AX_NETWORK_ERROR) {
			u16 before=GetVsyncCounter();
			do { AX_NetworkPoll(); } while(GetVsyncCounter()==before);
		} else
#endif
		WaitVsync(1);
#if AX_CPU_TIMING_DIAG
		ax_timing_vsync_synced = 1u;
#endif
		AX_VideoDiagCheck(5u);
	}
}
