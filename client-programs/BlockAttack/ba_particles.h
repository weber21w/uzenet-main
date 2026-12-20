#ifndef BA_PARTICLES_H
#define BA_PARTICLES_H

#include <uzebox.h>
#include "ba_game.h"

#define BA_PARTICLE_MAX 24u
#define BA_PARTICLE_LIFE 42u

/* Q4 pixels/frame.  Tuned for a quicker, more ballistic panel burst. */
#define BA_PARTICLE_HORIZ_MIN_Q4 24u
#define BA_PARTICLE_HORIZ_RANGE_Q4 28u
#define BA_PARTICLE_VERT_MIN_Q4 36u
#define BA_PARTICLE_VERT_RANGE_Q4 36u
#define BA_PARTICLE_GRAVITY_Q4 4

#define BA_PARTICLE_UL 0u
#define BA_PARTICLE_UR 1u
#define BA_PARTICLE_BL 2u
#define BA_PARTICLE_BR 3u

/*
 * Particle metadata is packed because this array is one of the larger pieces
 * of frontend SRAM.  meta bits: 0..2 color, 3..4 quadrant, 5 active,
 * 6 field (P2), 7 spare.
 */
#define BA_PARTICLE_META_COLOR_MASK 0x07u
#define BA_PARTICLE_META_PART_MASK  0x18u
#define BA_PARTICLE_META_PART_SHIFT 3u
#define BA_PARTICLE_META_ACTIVE     0x20u
#define BA_PARTICLE_META_FIELD_P2   0x40u

typedef struct {
	s16 x_q4;
	s16 y_q4;
	s16 vx_q4;
	s16 vy_q4;
	u16 draw_index;
	u8 life;
	u8 meta;
} BA_Particle;

void BA_ParticlesReset(void);
void BA_ParticlesSeed(u16 seed);
void BA_ParticlesInvalidatePreviousDraws(void);
void BA_ParticlesSpawnBlock(u8 screen_x_px, u8 screen_y_px, u8 color);
void BA_ParticlesUpdate(void);
void BA_ParticlesDraw(void);
void BA_ParticlesDrawAtomic(const BA_Versus *vs);

#endif
