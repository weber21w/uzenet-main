#ifndef FLAT3D_VIEW_H
#define FLAT3D_VIEW_H
/* Presentation-only adapter, force-included for billiards_game.o. The shared
 * input implementation remains untouched; camera gestures are removed before
 * gameplay consumes or transmits a packet. Ordinary input passes unchanged. */
#include "billiards_config.h"
#include "pool_input.h"
#include "pool_table.h"
#define POOL_FLAT3D_TITLE 1
#define POOL_FLAT3D_DEMO 1
void Pool_DrawFlatTable(void);
#define Pool_DrawTable Pool_DrawFlatTable
void Pool_DrawTitleMenu(u8 selected,u8 race);
u32 Pool_ViewInput(u32 input);
#define Pool_InputRead(single,owner) Pool_ViewInput(Pool_InputRead(single,owner))
#endif
