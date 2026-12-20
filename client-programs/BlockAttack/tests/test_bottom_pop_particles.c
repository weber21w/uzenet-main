#include <assert.h>
#include <string.h>
#include "../ba_render.h"
#include "../ba_video.h"

BA_VideoState ba_video;
static u8 spawn_count;
static u8 spawn_x;
static u8 spawn_y;
static u8 spawn_color;

void SetTile(u8 x, u8 y, u8 tile)
{
	(void)x;
	(void)y;
	(void)tile;
}

void BA_ParticlesSpawnBlock(u8 x, u8 y, u8 color)
{
	spawn_count++;
	spawn_x = x;
	spawn_y = y;
	spawn_color = color;
}

void BA_ParticlesDraw(void)
{
}

int main(void)
{
	BA_Versus vs;
	memset(&vs, 0, sizeof(vs));
	memset(&ba_video, 0, sizeof(ba_video));

	vs.p1.pop_count = 1u;
	vs.p1.pop_x[0] = 2u;
	vs.p1.pop_y[0] = 0u;
	vs.p1.pop_color[0] = 4u;
	vs.p1.event_flags = BA_GAME_EVENT_POP;
	ba_video.scroll[BA_FIELD_P1] = 8u;

	BA_RenderSpawnPendingParticles(&vs);

	assert(spawn_count == 1u);
	assert(spawn_x == 40u);
	assert(spawn_y == 200u);
	assert(spawn_color == 4u);
	assert(vs.p1.pop_count == 0u);
	assert((vs.p1.event_flags & BA_GAME_EVENT_POP) == 0u);
	return 0;
}
