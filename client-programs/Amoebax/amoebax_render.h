#ifndef AMOEBAX_RENDER_H
#define AMOEBAX_RENDER_H
#include "amoebax_game.h"
#define AX_RENDER_BG_THEME_COUNT 7u
#define AX_ROUND_END_FRAMES 120u
void AX_RenderInit(void);
/* Restore any Mode 3 temporary compositor tiles before foreground code reuses
 * RAM tiles 15+ as transient AI workspace. No-op on ordinary frames. */
void AX_RenderPrepareScratch(void);
void AX_RenderBeginMatch(u8 theme);
void AX_RenderPlayerName(u8 player, const char *name);
void AX_RenderTitle(u8 selected, u8 ai_level);
void AX_RenderResetTitle(void);
void AX_RenderCountdown(AX_Match *m, u8 number);
void AX_RenderMatch(AX_Match *m, u8 paused, u8 pause_selected);
/* pause_selected: bit 0 selects BACK/QUIT, bit 1 owns P1/P2's panel. */
void AX_RenderResult(AX_Match *m, u8 selected);
void AX_RenderNetworkStatus(u8 phase);
void AX_RenderRoundEnd(AX_Match *m, u8 frame);
void AX_DrawText(u8 x, u8 y, const char *s);
#if AX_CPU_TIMING_DIAG
void AX_RenderCpuTimingFault(u8 phase, u8 late, u8 guard_lines, u8 frame,
                             u8 last_ai_phase, u8 last_ai_detail, u8 last_ai_extra);
#endif
#if AX_RAMTILE_DIAG
void AX_RenderRamTileFault(u8 stage, u8 front, u8 tile, u8 first_byte, u8 last_byte,
                           u8 old_byte, u8 new_byte, u8 count, u8 frame);
#endif
#if AX_STACK_DIAG
void AX_RenderStackFault(u8 reason, u16 free_bytes, u8 frame);
#endif
#if AX_VIDEO_DIAG
u8 AX_RenderVideoDiagCheck(u8 stage, u8 frame, u8 trace);
#endif
#endif
