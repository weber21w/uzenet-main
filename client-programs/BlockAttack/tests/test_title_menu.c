#include <assert.h>
#include "../ba_menu.h"

static void release(BA_TitleMenu *menu)
{
	(void)BA_TitleMenuUpdate(menu, 0u);
}

int main(void)
{
	BA_TitleMenu menu;
	u8 level;
	BA_TitleMenuInit(&menu);
	assert(menu.selected == BA_TITLE_ITEM_SINGLE);
	assert(menu.ai_level == 5u);

	for (level = 6u; level <= 9u; level++) {
		assert(BA_TitleMenuUpdate(&menu, BTN_RIGHT) == BA_MENU_ACTION_NONE);
		assert(menu.ai_level == level);
		release(&menu);
	}
	(void)BA_TitleMenuUpdate(&menu, BTN_RIGHT);
	assert(menu.ai_level == 9u);
	release(&menu);

	(void)BA_TitleMenuUpdate(&menu, BTN_DOWN);
	assert(menu.selected == BA_TITLE_ITEM_VERSUS);
	release(&menu);
	/* Left/right do not change CPU difficulty off SINGLE. */
	(void)BA_TitleMenuUpdate(&menu, BTN_LEFT);
	assert(menu.ai_level == 9u);
	release(&menu);
	assert(BA_TitleMenuUpdate(&menu, BTN_A) == BA_MENU_ACTION_VERSUS);
	release(&menu);

	(void)BA_TitleMenuUpdate(&menu, BTN_DOWN);
	assert(menu.selected == BA_TITLE_ITEM_UZENET);
	release(&menu);
	assert(BA_TitleMenuUpdate(&menu, BTN_START) == BA_MENU_ACTION_UZENET);
	release(&menu);

	(void)BA_TitleMenuUpdate(&menu, BTN_DOWN);
	assert(menu.selected == BA_TITLE_ITEM_SINGLE);
	release(&menu);
	for (level = 8u; level >= 1u; level--) {
		(void)BA_TitleMenuUpdate(&menu, BTN_LEFT);
		release(&menu);
	}
	assert(menu.ai_level == 1u);
	(void)BA_TitleMenuUpdate(&menu, BTN_LEFT);
	assert(menu.ai_level == 1u);
	release(&menu);
	assert(BA_TitleMenuUpdate(&menu, BTN_START) == BA_MENU_ACTION_SINGLE);
	return 0;
}
