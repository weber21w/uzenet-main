#include <assert.h>
#include <string.h>

#include "../ba_game.h"

int main(void)
{
	BA_Game g;
	BA_Garbage out[2];
	u8 count;

	memset(&g, 0, sizeof(g));
	g.send_count = 4u;
	g.send_queue[0].width = 3u;
	g.send_queue[1].width = 4u;
	g.send_queue[2].width = 5u;
	g.send_queue[3].width = 6u;
	g.send_queue[0].height = 1u;
	g.send_queue[1].height = 2u;
	g.send_queue[2].height = 3u;
	g.send_queue[3].height = 4u;

	count = BA_GamePopSendGarbage(&g, out, 2u);
	assert(count == 2u);
	assert(out[0].width == 3u && out[0].height == 1u);
	assert(out[1].width == 4u && out[1].height == 2u);
	assert(g.send_count == 2u);
	assert(g.send_queue[0].width == 5u && g.send_queue[0].height == 3u);
	assert(g.send_queue[1].width == 6u && g.send_queue[1].height == 4u);

	count = BA_GamePopSendGarbage(&g, out, 2u);
	assert(count == 2u);
	assert(out[0].width == 5u && out[0].height == 3u);
	assert(out[1].width == 6u && out[1].height == 4u);
	assert(g.send_count == 0u);

	return 0;
}
