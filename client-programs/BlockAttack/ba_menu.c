#include "ba_menu.h"
#include "ba_game.h"

static u8 BA_MenuPressed(u16 joy, u16 prev, u16 mask)
{
	return (u8)(((joy & mask) != 0u) && ((prev & mask) == 0u));
}

void BA_TitleMenuInit(BA_TitleMenu *menu)
{
	if (menu == 0) {
		return;
	}
	menu->prev = 0u;
	menu->selected = BA_ENABLE_AI ? BA_TITLE_ITEM_SINGLE : BA_TITLE_ITEM_VERSUS;
	menu->ai_level = BA_AI_LEVEL_DEFAULT;
}

BA_MenuAction BA_TitleMenuUpdate(BA_TitleMenu *menu, u16 joy)
{
	u16 prev;
	BA_MenuAction action = BA_MENU_ACTION_NONE;

	if (menu == 0) {
		return BA_MENU_ACTION_NONE;
	}
	prev = menu->prev;

	if (BA_MenuPressed(joy, prev, BTN_UP)) {
		menu->selected = (menu->selected == 0u) ? (BA_TITLE_ITEM_COUNT - 1u) : (u8)(menu->selected - 1u);
		if (!BA_ENABLE_AI && menu->selected == BA_TITLE_ITEM_SINGLE) menu->selected = BA_TITLE_ITEM_UZENET;
	}
	if (BA_MenuPressed(joy, prev, BTN_DOWN)) {
		menu->selected++;
		if (menu->selected >= BA_TITLE_ITEM_COUNT) {
			menu->selected = BA_ENABLE_AI ? BA_TITLE_ITEM_SINGLE : BA_TITLE_ITEM_VERSUS;
		}
	}

	if (menu->selected == BA_TITLE_ITEM_SINGLE) {
		if (BA_MenuPressed(joy, prev, BTN_LEFT) && menu->ai_level > BA_AI_LEVEL_MIN) {
			menu->ai_level--;
		}
		if (BA_MenuPressed(joy, prev, BTN_RIGHT) && menu->ai_level < BA_AI_LEVEL_MAX) {
			menu->ai_level++;
		}
	}

	if (BA_MenuPressed(joy, prev, BTN_A) || BA_MenuPressed(joy, prev, BTN_START)) {
		if (menu->selected == BA_TITLE_ITEM_SINGLE) {
			action = BA_MENU_ACTION_SINGLE;
		}
		else if (menu->selected == BA_TITLE_ITEM_VERSUS) {
			action = BA_MENU_ACTION_VERSUS;
		}
		else {
			action = BA_MENU_ACTION_UZENET;
		}
	}

	menu->prev = joy;
	return action;
}


u8 BA_AiLevelAfterSingleResult(u8 current_level, u8 winner)
{
	if (current_level < BA_AI_LEVEL_MIN) current_level = BA_AI_LEVEL_MIN;
	if (current_level > BA_AI_LEVEL_MAX) current_level = BA_AI_LEVEL_MAX;

	/* Single-player P1 win -> make the next CPU one step harder.
	 * P2/CPU win -> make the next CPU one step easier.  Draws keep level. */
	if (winner == 1u) {
		if (current_level < BA_AI_LEVEL_MAX) current_level++;
	}
	else if (winner == 2u) {
		if (current_level > BA_AI_LEVEL_MIN) current_level--;
	}
	return current_level;
}

void BA_PauseMenuInit(BA_PauseMenu *menu, u16 joy)
{
	if (menu == 0) {
		return;
	}
	menu->prev = joy;
	menu->selected = BA_PAUSE_ITEM_CONTINUE;
}

BA_PauseAction BA_PauseMenuUpdate(BA_PauseMenu *menu, u16 joy)
{
	u16 prev;
	BA_PauseAction action = BA_PAUSE_ACTION_NONE;

	if (menu == 0) {
		return BA_PAUSE_ACTION_NONE;
	}
	prev = menu->prev;

	if (BA_MenuPressed(joy, prev, BTN_UP) || BA_MenuPressed(joy, prev, BTN_DOWN)) {
		menu->selected ^= 1u;
	}

	/* B is always the fast way out; A/START activate the highlighted item. */
	if (BA_MenuPressed(joy, prev, BTN_B)) {
		action = BA_PAUSE_ACTION_TITLE;
	}
	else if (BA_MenuPressed(joy, prev, BTN_A) || BA_MenuPressed(joy, prev, BTN_START)) {
		action = (menu->selected == BA_PAUSE_ITEM_TITLE) ?
			BA_PAUSE_ACTION_TITLE : BA_PAUSE_ACTION_CONTINUE;
	}

	menu->prev = joy;
	return action;
}
