#include <assert.h>
#include "../ba_menu.h"

int main(void)
{
	BA_PauseMenu menu;

	/* Single-player CPU adapts one level after each result, with saturation. */
	assert(BA_AiLevelAfterSingleResult(5u, 1u) == 6u);
	assert(BA_AiLevelAfterSingleResult(5u, 2u) == 4u);
	assert(BA_AiLevelAfterSingleResult(5u, 0u) == 5u);
	assert(BA_AiLevelAfterSingleResult(9u, 1u) == 9u);
	assert(BA_AiLevelAfterSingleResult(1u, 2u) == 1u);

	/* Entering pause while START is held must not instantly resume. */
	BA_PauseMenuInit(&menu, BTN_START);
	assert(menu.selected == BA_PAUSE_ITEM_CONTINUE);
	assert(BA_PauseMenuUpdate(&menu, BTN_START) == BA_PAUSE_ACTION_NONE);
	assert(BA_PauseMenuUpdate(&menu, 0u) == BA_PAUSE_ACTION_NONE);
	assert(BA_PauseMenuUpdate(&menu, BTN_START) == BA_PAUSE_ACTION_CONTINUE);

	/* Direction changes selection; A/START activate it. */
	BA_PauseMenuInit(&menu, 0u);
	assert(BA_PauseMenuUpdate(&menu, BTN_DOWN) == BA_PAUSE_ACTION_NONE);
	assert(menu.selected == BA_PAUSE_ITEM_TITLE);
	assert(BA_PauseMenuUpdate(&menu, 0u) == BA_PAUSE_ACTION_NONE);
	assert(BA_PauseMenuUpdate(&menu, BTN_A) == BA_PAUSE_ACTION_TITLE);

	/* B is always an immediate return-to-title shortcut. */
	BA_PauseMenuInit(&menu, 0u);
	assert(BA_PauseMenuUpdate(&menu, BTN_B) == BA_PAUSE_ACTION_TITLE);

	/* UP and DOWN both toggle a two-item menu. */
	BA_PauseMenuInit(&menu, 0u);
	assert(BA_PauseMenuUpdate(&menu, BTN_UP) == BA_PAUSE_ACTION_NONE);
	assert(menu.selected == BA_PAUSE_ITEM_TITLE);
	return 0;
}
