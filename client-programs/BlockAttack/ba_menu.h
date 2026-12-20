#ifndef BA_MENU_H
#define BA_MENU_H

#include <uzebox.h>

#define BA_TITLE_ITEM_SINGLE 0u
#define BA_TITLE_ITEM_VERSUS 1u
#define BA_TITLE_ITEM_UZENET 2u
#define BA_TITLE_ITEM_COUNT 3u

#define BA_AI_LEVEL_MIN 1u
#define BA_AI_LEVEL_MAX 9u
#define BA_AI_LEVEL_DEFAULT 5u

#define BA_PAUSE_ITEM_CONTINUE 0u
#define BA_PAUSE_ITEM_TITLE 1u
#define BA_PAUSE_ITEM_COUNT 2u

typedef enum {
	BA_MENU_ACTION_NONE = 0,
	BA_MENU_ACTION_SINGLE,
	BA_MENU_ACTION_VERSUS,
	BA_MENU_ACTION_UZENET
} BA_MenuAction;

typedef struct {
	u16 prev;
	u8 selected;
	u8 ai_level;
} BA_TitleMenu;

typedef enum {
	BA_PAUSE_ACTION_NONE = 0,
	BA_PAUSE_ACTION_CONTINUE,
	BA_PAUSE_ACTION_TITLE
} BA_PauseAction;

typedef struct {
	u16 prev;
	u8 selected;
} BA_PauseMenu;

void BA_TitleMenuInit(BA_TitleMenu *menu);
BA_MenuAction BA_TitleMenuUpdate(BA_TitleMenu *menu, u16 joy);
u8 BA_AiLevelAfterSingleResult(u8 current_level, u8 winner);
void BA_PauseMenuInit(BA_PauseMenu *menu, u16 joy);
BA_PauseAction BA_PauseMenuUpdate(BA_PauseMenu *menu, u16 joy);

#endif
