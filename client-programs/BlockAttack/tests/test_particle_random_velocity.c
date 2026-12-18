#include <assert.h>
#include <stdint.h>
#include <string.h>
#include "../stub/uzebox.h"
#include "../ba_game.h"

/* Capture particle draw positions without pulling in the full video backend. */
static s16 draw_x[8];
static s16 draw_y[8];
static u8 draw_count;

u16 BA_VideoSetParticleTileQ4(s16 x_q4, s16 y_q4, s16 vy_q4, u8 tile)
{
	(void)vy_q4;
	(void)tile;
	if (draw_count < 8u) {
		draw_x[draw_count] = x_q4;
		draw_y[draw_count] = y_q4;
		draw_count++;
	}
	return (u16)(((u16)y_q4 >> 7u) * 30u + ((u16)x_q4 >> 7u));
}
u16 BA_VideoParticleDrawKeyQ4(s16 x_q4, s16 y_q4, s16 vy_q4) { (void)vy_q4; return (u16)(((u16)y_q4 >> 7u) * 30u + ((u16)x_q4 >> 7u)); }
void BA_VideoInvalidateParticleDrawKey(u16 key) { (void)key; }
void BA_VideoInvalidateScreenTile(u8 tx, u8 ty) { (void)tx; (void)ty; }
void BA_VideoRestoreParticleTile(const BA_Versus *vs, u16 draw_index) { (void)vs; (void)draw_index; }

/* ba_particles.c only needs these video globals/constants through its headers. */
unsigned char vram[30u * 26u];
void SetTile(u8 x,u8 y,u8 t){ (void)x; (void)y; (void)t; }
void SetTileTable(const char *table){ (void)table; }
void ClearVram(void){}
u16 ReadJoypad(u8 p){ (void)p; return 0u; }
void WaitVsync(u8 n){ (void)n; }
u16 GetTrueRandomSeed(void){ return 0x1234u; }
u16 GetVsyncCounter(void){ return 0u; }

#include "../ba_particles.c"

static void capture(u16 seed, s16 *x, s16 *y)
{
	u8 i;
	BA_ParticlesReset();
	BA_ParticlesSeed(seed);
	BA_ParticlesSpawnBlock(32u, 80u, 2u);
	BA_ParticlesUpdate();
	draw_count = 0u;
	BA_ParticlesDraw();
	assert(draw_count == 4u);
	for (i = 0u; i < 4u; i++) {
		x[i] = draw_x[i];
		y[i] = draw_y[i];
	}
}


static void test_tuned_velocity_bounds(void)
{
	u8 i;
	BA_ParticlesReset();
	BA_ParticlesSeed(0x2468u);
	BA_ParticlesSpawnBlock(32u, 80u, 2u);
	for (i = 0u; i < 4u; i++) {
		s16 ax = ba_particles[i].vx_q4 < 0 ? (s16)-ba_particles[i].vx_q4 : ba_particles[i].vx_q4;
		s16 launch = (s16)-ba_particles[i].vy_q4;
		s16 before = ba_particles[i].vy_q4;
		assert(ax >= (s16)BA_PARTICLE_HORIZ_MIN_Q4);
		assert(ax < (s16)(BA_PARTICLE_HORIZ_MIN_Q4 + BA_PARTICLE_HORIZ_RANGE_Q4));
		assert(launch >= (s16)BA_PARTICLE_VERT_MIN_Q4);
		assert(launch < (s16)(BA_PARTICLE_VERT_MIN_Q4 + BA_PARTICLE_VERT_RANGE_Q4));
		/* Update is checked separately below to avoid advancing particles repeatedly. */
		(void)before;
	}
	{
		s16 before = ba_particles[0].vy_q4;
		BA_ParticlesUpdate();
		assert(ba_particles[0].vy_q4 == (s16)(before + BA_PARTICLE_GRAVITY_Q4));
	}
}

int main(void)
{
	s16 ax[4], ay[4], bx[4], by[4], cx[4], cy[4];
	u8 i;
	u8 differs = 0u;

	test_tuned_velocity_bounds();

	capture(0x1234u, ax, ay);
	capture(0x1234u, bx, by);
	capture(0x5678u, cx, cy);
	assert(memcmp(ax, bx, sizeof(ax)) == 0);
	assert(memcmp(ay, by, sizeof(ay)) == 0);
	for (i = 0u; i < 4u; i++) {
		if (ax[i] != cx[i] || ay[i] != cy[i]) differs = 1u;
	}
	assert(differs);

	/* Outward signs remain sensible, but magnitudes/vertical launch vary. */
	assert(ax[0] < (32 << 4));
	assert(ax[1] > (40 << 4));
	assert(ax[2] < (32 << 4));
	assert(ax[3] > (40 << 4));
	assert(ay[0] != ay[1] || ay[2] != ay[3]);
	return 0;
}
