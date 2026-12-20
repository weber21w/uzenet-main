#include <assert.h>
#include <stdint.h>
#include <string.h>
#include "../stub/uzebox.h"
#include "../ba_game.h"

#define EVENT_RESTORE 1u
#define EVENT_DRAW    2u

typedef struct {
    u8 kind;
    u16 index;
} Event;

static Event events[16];
static u8 event_count;

void BA_VideoRestoreParticleTile(const BA_Versus *vs, u16 draw_index)
{
    (void)vs;
    assert(event_count < 16u);
    events[event_count].kind = EVENT_RESTORE;
    events[event_count].index = draw_index;
    event_count++;
}

u16 BA_VideoSetParticleTileQ4(s16 x_q4, s16 y_q4, s16 vy_q4, u8 tile)
{
    u8 tx = (u8)((u16)x_q4 >> 7u);
    u8 ty = (u8)((u16)y_q4 >> 7u);
    (void)vy_q4;
    (void)tile;
    assert(event_count < 16u);
    events[event_count].kind = EVENT_DRAW;
    events[event_count].index = (u16)ty * 30u + tx;
    event_count++;
    return (u16)ty * 30u + tx;
}

u16 BA_VideoParticleDrawKeyQ4(s16 x_q4, s16 y_q4, s16 vy_q4)
{
    u8 tx = (u8)((u16)x_q4 >> 7u);
    u8 ty = (u8)((u16)y_q4 >> 7u);
    (void)vy_q4;
    return (u16)ty * 30u + tx;
}
void BA_VideoInvalidateParticleDrawKey(u16 key) { (void)key; }

void BA_VideoInvalidateScreenTile(u8 tx, u8 ty) { (void)tx; (void)ty; }
unsigned char vram[30u * 26u];
void SetTile(u8 x,u8 y,u8 t){ (void)x; (void)y; (void)t; }
void SetTileTable(const char *table){ (void)table; }
void ClearVram(void){}
u16 ReadJoypad(u8 p){ (void)p; return 0u; }
void WaitVsync(u8 n){ (void)n; }
u16 GetTrueRandomSeed(void){ return 0x1234u; }
u16 GetVsyncCounter(void){ return 0u; }

#include "../ba_particles.c"

int main(void)
{
    BA_Versus vs;
    memset(&vs, 0, sizeof(vs));
    BA_ParticlesReset();

    /* Moved particle: old tile must be restored immediately before new draw. */
    ba_particles[0].meta = (u8)(BA_PARTICLE_META_ACTIVE | 2u | (1u << BA_PARTICLE_META_PART_SHIFT));
    ba_particles[0].x_q4 = (s16)(5u * 8u) << 4;
    ba_particles[0].y_q4 = (s16)(6u * 8u) << 4;
    ba_particles[0].vy_q4 = -16;
    ba_particles[0].draw_index = (u16)(6u * 30u + 4u);
    ba_particle_active_count = 1u;
    ba_particle_drawn_count = 1u;
    ba_particle_span = 1u;

    BA_ParticlesDrawAtomic(&vs);
    assert(event_count == 2u);
    assert(events[0].kind == EVENT_RESTORE);
    assert(events[0].index == (u16)(6u * 30u + 4u));
    assert(events[1].kind == EVENT_DRAW);
    assert(events[1].index == (u16)(6u * 30u + 5u));

    /* Same-cell motion should redraw without an unnecessary clear. */
    event_count = 0u;
    ba_particles[0].x_q4 += 1;
    BA_ParticlesDrawAtomic(&vs);
    assert(event_count == 1u);
    assert(events[0].kind == EVENT_DRAW);
    assert(events[0].index == (u16)(6u * 30u + 5u));

    /* Expired particle restores its previous tile and draws nothing. */
    event_count = 0u;
    BA_ParticleSetActive(&ba_particles[0], 0u);
    ba_particle_active_count = 0u;
    BA_ParticlesDrawAtomic(&vs);
    assert(event_count == 1u);
    assert(events[0].kind == EVENT_RESTORE);
    assert(events[0].index == (u16)(6u * 30u + 5u));
    assert(ba_particles[0].draw_index == BA_PARTICLE_DRAW_INVALID);

    /* Saturated particle pool: replacing an active slot must retain the old
     * draw key until BA_ParticlesDrawAtomic() can restore that tile. */
    {
        u8 i;
        u16 old_key = 123u;
        BA_ParticlesReset();
        for (i = 0u; i < BA_PARTICLE_MAX; i++) {
            ba_particles[i].meta = BA_PARTICLE_META_ACTIVE;
            ba_particles[i].draw_index = (u16)(old_key + i);
        }
        ba_particle_span = BA_PARTICLE_MAX;
        ba_particle_active_count = BA_PARTICLE_MAX;
        ba_particle_drawn_count = BA_PARTICLE_MAX;
        BA_ParticleStart(40u, 80u, 16, -32, 2u, 0u);
        assert(ba_particles[0].draw_index == old_key);
    }
    return 0;
}
