#ifndef MEGALEMMINGS_HUD_H
#define MEGALEMMINGS_HUD_H
#ifdef MEGALEMMINGS_HOST
#include <stdint.h>
typedef uint8_t u8; typedef uint16_t u16;
#else
#include <uzebox.h>
#endif

#ifndef HUD_COLS
#define HUD_COLS 28
#endif
#ifndef HUD_ROWS
#define HUD_ROWS 2
#endif
#define HUD_CELLS (HUD_COLS*HUD_ROWS)
#define HUD_PAGES 2
#ifndef HUD_SCANLINES
#define HUD_SCANLINES 16
#endif

/* One extra sentinel cell per page lets the pipelined renderer prefetch the
 * tile following column 27 without reading beyond the page. */
#ifndef HUD_PAGE_BYTES
#define HUD_PAGE_BYTES (HUD_CELLS+1)
#endif

extern u8 hudVram[HUD_PAGES][HUD_PAGE_BYTES];
extern volatile u8 hudFrontPage;

void HUD_Init(void);
void HUD_Clear(void);
void HUD_Gameplay(u16 level,u8 saved,u8 required,const u8 *skills,u8 skillCount,
                  u8 current,u8 window,u8 paused,u8 hoverSkill,u8 blinkOn,
                  u8 versus,u8 score0,u8 score1,u8 timed,u16 timeRemaining);
void HUD_Publish(void);
/* Opposite tile page is not scanned until the next HUD build/publish. Long
 * world-cache fills may borrow it as transient foreground scratch. */
u8 *HUD_BackScratch(void);

#ifdef MEGALEMMINGS_HOST
u8 HUD_HostCell(u8 col,u8 row);
#endif
#endif
