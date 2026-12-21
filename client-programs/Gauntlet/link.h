#pragma once
#include "link-config.h"
#include <uzebox.h>
/* 0 discovery, 1 snapshot host, 2 snapshot client, 3 linked, 4 failed join. */
extern volatile u8 link_state,link_error;
extern volatile u16 link_frame,link_retries;
void LinkInit(void);
void LinkResume(void);
void LinkService(void);
u8 LinkTick(u16 *p1,u16 *p2);
u8 LinkMenuTick(void);
u8 LinkVideoRestore(void);
u8 LinkLoadLevel(u8 level,u16 crc);
void LinkRebuildWorld(void);
/* Normal-screen paused-world overlay; called only at progress changes. */
void LinkJoinProgress(u8 percent);
/* Show up to 13 name bytes for 240 draws; does not hold gameplay in a wait. */
void LinkJoined(const u8 *name,u8 length);
