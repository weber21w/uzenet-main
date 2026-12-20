#include <assert.h>
#include "../ba_game.c"

int main(void)
{
	BA_Game g;
	u32 speed1;
	u8 i;
	BA_GameNew(&g, 1UL, 0u, 0u, 3u, 1u, 0u);
	speed1 = g.speed_q8;
	assert(g.speed_level == 1u);
	assert(g.panels_to_speedup == 9u);
	for (i = 0u; i < 8u; i++) BA_OnPanelPopped(&g);
	assert(g.speed_level == 1u && g.panels_to_speedup == 1u);
	BA_OnPanelPopped(&g);
	assert(g.speed_level == 2u);
	assert(g.panels_to_speedup == 12u);
	assert(g.speed_q8 > speed1); /* original quirk: speed 2 is slightly slower */
	for (i = 0u; i < 12u; i++) BA_OnPanelPopped(&g);
	assert(g.speed_level == 3u);
	assert(g.panels_to_speedup == 12u);
	return 0;
}
