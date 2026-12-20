#ifndef POOL_RENDER_HOOKS_H
#define POOL_RENDER_HOOKS_H

#include <uzebox.h>

/* Renderer boundary used by the game logic. Production uses the SPI RAM
 * bitmap compositor; the older Mode 13 implementation remains selectable
 * for diagnostic/archive builds.
 */
void Pool_RenderInit(void);
void Pool_RenderBegin(void);
void Pool_RenderEnd(void);
void Pool_RenderProcess(void);
#if POOL_SPI_BITMAP
/* Table rows are immutable while physics runs; HUD rows remain dynamic. */
void Pool_BitmapPhysicsBackground(u8 active);
/* Practice's pre-shot snapshot occupies unused SPI space above both frames. */
void Pool_PracticeTransfer(void* data,u16 size,u16 offset,u8 load);
#endif
u8 Pool_RenderLastRamTiles(void);
u8 Pool_RenderPeakRamTiles(void);
u8 Pool_RenderRejectedSprites(void);
void Pool_HideBall(u8 ball_id);
void Pool_SetBallMotionPriority(u8 ball_id, u8 moving);
u8 Pool_LoadBallFrame4bpp(u8 ball_id, u8 ball_kind, u8 ball_number, u8 frame_key, u8 frame_px, u8 visible_px);
void Pool_LoadBallRamTiles4bpp(u8 ball_id, const u8* pixels_4bpp, u8 frame_px);
void Pool_StampBallBlock(u8 ball_id, s16 sx, s16 sy, u8 frame_px);
void Pool_DrawBallShadow(s16 sx, s16 sy, u8 size_px);
void Pool_DrawAimDot(s16 x, s16 y, u8 color_idx);
void Pool_DrawGhostCue(const u8* pixels_4bpp, s16 sx, s16 sy, u8 size_px);
void Pool_DrawCueStick(s16 cue_x, s16 cue_y, u16 angle_deg, u8 pullback_px, u8 critical);
void Pool_DrawHudText(u8 x_tile, u8 y_tile, const char* text);
void Pool_DrawHudText_P(u8 x_tile, u8 y_tile, const char* text);

#endif
