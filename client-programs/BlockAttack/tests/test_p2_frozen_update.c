#include <assert.h>
#include <string.h>
#include "../ba_game.h"

int main(void)
{
	BA_Versus vs;
	BA_Game p2_before;

	BA_NewVersus(&vs, 0x12345678UL, 0u, 3u, 2u, 0u, 0u);
	vs.p1.vs_mode = 0u;
	vs.p2.vs_mode = 0u;
	memcpy(&p2_before, &vs.p2, sizeof(p2_before));

	BA_VersusUpdateP1Only(&vs, 360UL);
	assert(vs.p1.ticks == 360UL);
	assert(memcmp(&p2_before, &vs.p2, sizeof(p2_before)) == 0);

	BA_VersusUpdateP1Only(&vs, 720UL);
	assert(vs.p1.ticks == 720UL);
	assert(memcmp(&p2_before, &vs.p2, sizeof(p2_before)) == 0);
	return 0;
}
