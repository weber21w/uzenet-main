#ifndef UZESWOS_HUD_H
#define UZESWOS_HUD_H
#ifdef UZESWOS_HOST
#include <stdint.h>
typedef uint8_t u8; typedef uint16_t u16;
#else
#include <uzebox.h>
#endif
#include "videoModeBumble/videoModeConfig.h"
#define HUD_CELLS (HUD_COLS*HUD_ROWS)
#define HUD_PAGES 2
extern u8 hudVram[HUD_PAGES][HUD_PAGE_BYTES];
extern volatile u8 hudFrontPage;
void HUD_Init(void);
void HUD_Clear(void);
void HUD_Text(u8 col,u8 row,const char *s);
void HUD_TextRam(u8 col,u8 row,const char *s);
void HUD_Status(u8 score0,u8 score1,u16 seconds,u8 paused,u8 restartType,u8 restartTeam,u8 cardType,u8 cardPlayer,u8 matchPhase,u8 pendingSubPlayer);
u8 *HUD_Scratch(void);
void HUD_Publish(void);
#endif
