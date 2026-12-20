#include "ba_particles.h"
#include "ba_render.h"
#include "ba_video.h"

#define BA_PARTICLE_DRAW_INVALID 0xffffu
#define BA_PARTICLE_RNG_FALLBACK 0x9e37u
#define BA_PARTICLE_FIELD_TOP_PX (BA_FIELD_TOP_TILE_Y * 8u)
#define BA_PARTICLE_FIELD_BOTTOM_PX ((BA_SCREEN_TILES_H * 8u) - 1u)

static BA_Particle ba_particles[BA_PARTICLE_MAX];
static u16 ba_particle_rng = BA_PARTICLE_RNG_FALLBACK;
static u8 ba_particle_active_count;
static u8 ba_particle_drawn_count;
static u8 ba_particle_span; /* highest slot that may still be active or need restore */

static u8 BA_ParticleIsActive(const BA_Particle *p)
{
	return (u8)((p->meta & BA_PARTICLE_META_ACTIVE) != 0u);
}

static void BA_ParticleSetActive(BA_Particle *p, u8 active)
{
	if (active) p->meta |= BA_PARTICLE_META_ACTIVE;
	else p->meta &= (u8)~BA_PARTICLE_META_ACTIVE;
}

static u8 BA_ParticleField(const BA_Particle *p)
{
	return (p->meta & BA_PARTICLE_META_FIELD_P2) ? BA_FIELD_P2 : BA_FIELD_P1;
}

static u8 BA_ParticleColor(const BA_Particle *p)
{
	return (u8)(p->meta & BA_PARTICLE_META_COLOR_MASK);
}

static u8 BA_ParticlePart(const BA_Particle *p)
{
	return (u8)((p->meta & BA_PARTICLE_META_PART_MASK) >> BA_PARTICLE_META_PART_SHIFT);
}

void BA_ParticlesSeed(u16 seed)
{
	ba_particle_rng = seed ? seed : BA_PARTICLE_RNG_FALLBACK;
}

static u8 BA_ParticleRand8(void)
{
	/* Small dedicated xorshift: visual randomness never perturbs game/netplay RNG. */
	u16 x = ba_particle_rng;
	x ^= (u16)(x << 7u);
	x ^= (u16)(x >> 9u);
	x ^= (u16)(x << 8u);
	if (x == 0u) {
		x = BA_PARTICLE_RNG_FALLBACK;
	}
	ba_particle_rng = x;
	return (u8)x;
}

void BA_ParticlesReset(void)
{
	u8 i;
	for (i = 0u; i < BA_PARTICLE_MAX; i++) {
		BA_ParticleSetActive(&ba_particles[i], 0u);
		ba_particles[i].draw_index = BA_PARTICLE_DRAW_INVALID;
	}
	ba_particle_active_count = 0u;
	ba_particle_drawn_count = 0u;
	ba_particle_span = 0u;
}

void BA_ParticlesInvalidatePreviousDraws(void)
{
	u8 i;
	if (ba_particle_drawn_count == 0u) return;
	for (i = 0u; i < ba_particle_span; i++) {
		BA_Particle *p = &ba_particles[i];
		if (p->draw_index != BA_PARTICLE_DRAW_INVALID) {
			BA_VideoInvalidateParticleDrawKey(p->draw_index);
			p->draw_index = BA_PARTICLE_DRAW_INVALID;
		}
	}
	ba_particle_drawn_count = 0u;
	while (ba_particle_span != 0u &&
		!BA_ParticleIsActive(&ba_particles[ba_particle_span - 1u])) {
		ba_particle_span--;
	}
}

static BA_Particle *BA_ParticleAlloc(void)
{
	u8 i;
	for (i = 0u; i < ba_particle_span; i++) {
		if (!BA_ParticleIsActive(&ba_particles[i]) &&
			ba_particles[i].draw_index == BA_PARTICLE_DRAW_INVALID) {
			return &ba_particles[i];
		}
	}
	if (ba_particle_span < BA_PARTICLE_MAX) {
		return &ba_particles[ba_particle_span++];
	}
	return &ba_particles[0];
}

static void BA_ParticleStart(u8 x_px, u8 y_px, s16 vx_q4, s16 vy_q4, u8 color, u8 part)
{
	BA_Particle *p = BA_ParticleAlloc();
	u8 was_active = BA_ParticleIsActive(p);
	u16 old_draw_index = p->draw_index;
	p->x_q4 = (s16)x_px << 4;
	p->y_q4 = (s16)y_px << 4;
	p->vx_q4 = vx_q4;
	p->vy_q4 = vy_q4;
	p->life = BA_PARTICLE_LIFE;
	p->meta = (u8)((color & BA_PARTICLE_META_COLOR_MASK) |
		((part & 3u) << BA_PARTICLE_META_PART_SHIFT));
	if (x_px >= (BA_P2_FIELD_TILE_X * 8u)) p->meta |= BA_PARTICLE_META_FIELD_P2;
	BA_ParticleSetActive(p, 1u);
	if (!was_active && ba_particle_active_count < BA_PARTICLE_MAX) ba_particle_active_count++;
	/* If the pool is saturated BA_ParticleAlloc() reuses an active slot. Keep
	 * that slot's old draw key until the next atomic draw, which will restore
	 * the old tile before drawing the replacement particle. Dropping the key
	 * here left a permanent particle-shaped tile behind. */
	p->draw_index = old_draw_index;
}

static s16 BA_ParticleHorizontalVelocity(u8 right)
{
	/* 24..51 Q4 pixels/frame: a visibly punchier outward burst. */
	s16 magnitude = (s16)(BA_PARTICLE_HORIZ_MIN_Q4 +
		(u8)(((u16)BA_ParticleRand8() * BA_PARTICLE_HORIZ_RANGE_Q4) >> 8));
	return right ? magnitude : (s16)-magnitude;
}

static s16 BA_ParticleVerticalVelocity(void)
{
	/* Every chunk gets an independent 36..71 Q4 upward launch speed. */
	return (s16)-(s16)(BA_PARTICLE_VERT_MIN_Q4 +
		(u8)(((u16)BA_ParticleRand8() * BA_PARTICLE_VERT_RANGE_Q4) >> 8));
}

void BA_ParticlesSpawnBlock(u8 screen_x_px, u8 screen_y_px, u8 color)
{
	/*
	 * Preserve the four real 8x8 quadrants, but randomize both velocity
	 * magnitudes independently.  Left/right signs still bias the explosion
	 * outward so the effect remains readable rather than collapsing together.
	 */
	BA_ParticleStart((u8)(screen_x_px + 0u), (u8)(screen_y_px + 0u),
		BA_ParticleHorizontalVelocity(0u), BA_ParticleVerticalVelocity(), color, BA_PARTICLE_UL);
	BA_ParticleStart((u8)(screen_x_px + 8u), (u8)(screen_y_px + 0u),
		BA_ParticleHorizontalVelocity(1u), BA_ParticleVerticalVelocity(), color, BA_PARTICLE_UR);
	BA_ParticleStart((u8)(screen_x_px + 0u), (u8)(screen_y_px + 8u),
		BA_ParticleHorizontalVelocity(0u), BA_ParticleVerticalVelocity(), color, BA_PARTICLE_BL);
	BA_ParticleStart((u8)(screen_x_px + 8u), (u8)(screen_y_px + 8u),
		BA_ParticleHorizontalVelocity(1u), BA_ParticleVerticalVelocity(), color, BA_PARTICLE_BR);
}

void BA_ParticlesUpdate(void)
{
	u8 i;
	if (ba_particle_active_count == 0u) return;
	for (i = 0u; i < ba_particle_span; i++) {
		BA_Particle *p = &ba_particles[i];
		s16 min_x_q4;
		s16 max_x_q4;
		s16 min_y_q4 = (s16)BA_PARTICLE_FIELD_TOP_PX << 4;
		s16 max_y_q4 = (s16)BA_PARTICLE_FIELD_BOTTOM_PX << 4;
		if (!BA_ParticleIsActive(p)) {
			continue;
		}

		if (BA_ParticleField(p) == BA_FIELD_P2) {
			min_x_q4 = (s16)(BA_P2_FIELD_TILE_X * 8u) << 4;
			max_x_q4 = (s16)(((BA_P2_FIELD_TILE_X + BA_FIELD_TILE_COLS) * 8u) - 1u) << 4;
		}
		else {
			min_x_q4 = (s16)(BA_P1_FIELD_TILE_X * 8u) << 4;
			max_x_q4 = (s16)(((BA_P1_FIELD_TILE_X + BA_FIELD_TILE_COLS) * 8u) - 1u) << 4;
		}

		p->x_q4 += p->vx_q4;
		p->y_q4 += p->vy_q4;
		p->vy_q4 += BA_PARTICLE_GRAVITY_Q4;

		/* Keep particles inside their own playfield so they do not dirty the HUD. */
		if (p->x_q4 < min_x_q4) {
			p->x_q4 = min_x_q4;
			p->vx_q4 = (s16)(-p->vx_q4);
		}
		if (p->x_q4 > max_x_q4) {
			p->x_q4 = max_x_q4;
			p->vx_q4 = (s16)(-p->vx_q4);
		}
		if (p->y_q4 < min_y_q4) {
			p->y_q4 = min_y_q4;
			p->vy_q4 = (s16)(-p->vy_q4 / 2);
		}
		if (p->y_q4 > max_y_q4) {
			BA_ParticleSetActive(p, 0u);
			if (ba_particle_active_count != 0u) ba_particle_active_count--;
			continue;
		}

		if (p->life > 0u) {
			p->life--;
		}
		else {
			BA_ParticleSetActive(p, 0u);
			if (ba_particle_active_count != 0u) ba_particle_active_count--;
		}
	}
}

void BA_ParticlesDraw(void)
{
	u8 i;
	u8 drawn = 0u;
	if (ba_particle_active_count == 0u) return;
	for (i = 0u; i < ba_particle_span; i++) {
		BA_Particle *p = &ba_particles[i];
		if (BA_ParticleIsActive(p)) {
			p->draw_index = BA_VideoSetParticleTileQ4(p->x_q4, p->y_q4, p->vy_q4,
				BA_BLOCK_TILE(BA_ParticleColor(p), BA_ParticlePart(p)));
			if (p->draw_index != BA_PARTICLE_DRAW_INVALID) drawn++;
		}
	}
	ba_particle_drawn_count = drawn;
}

void BA_ParticlesDrawAtomic(const BA_Versus *vs)
{
	u8 i;
	u8 drawn = 0u;
	if (ba_particle_active_count == 0u && ba_particle_drawn_count == 0u) return;
	for (i = 0u; i < ba_particle_span; i++) {
		BA_Particle *p = &ba_particles[i];
		u16 old_index = p->draw_index;
		u16 new_index = BA_PARTICLE_DRAW_INVALID;

		if (BA_ParticleIsActive(p)) {
			new_index = BA_VideoParticleDrawKeyQ4(p->x_q4, p->y_q4, p->vy_q4);
		}

		/*
		 * Restore and replace one particle at a time.  The old implementation
		 * invalidated every old particle cell, rebuilt all of those backgrounds,
		 * and only then drew the complete particle set.  On a live Mode 3 frame
		 * that creates a much larger interval in which particles are absent.
		 *
		 * If the particle remains in the same 8x8 cell there is nothing to erase;
		 * just redraw it after the background update in case the block beneath it
		 * changed this frame.
		 */
		if (old_index != BA_PARTICLE_DRAW_INVALID && old_index != new_index) {
			BA_VideoRestoreParticleTile(vs, old_index);
			p->draw_index = BA_PARTICLE_DRAW_INVALID;
		}

		if (BA_ParticleIsActive(p) && new_index != BA_PARTICLE_DRAW_INVALID) {
			p->draw_index = BA_VideoSetParticleTileQ4(p->x_q4, p->y_q4, p->vy_q4,
				BA_BLOCK_TILE(BA_ParticleColor(p), BA_ParticlePart(p)));
		}
		else if (!BA_ParticleIsActive(p)) {
			p->draw_index = BA_PARTICLE_DRAW_INVALID;
		}
		if (p->draw_index != BA_PARTICLE_DRAW_INVALID) drawn++;
	}
	while (ba_particle_span != 0u &&
		!BA_ParticleIsActive(&ba_particles[ba_particle_span - 1u]) &&
		ba_particles[ba_particle_span - 1u].draw_index == BA_PARTICLE_DRAW_INVALID) {
		ba_particle_span--;
	}
	ba_particle_drawn_count = drawn;
}

