/* Keep projectile dirt out of actor spans. Each buffer remembers the actual
 * scene byte beneath each point, including sprites and opaque patches.
 * Reverse restoration also handles several projectiles occupying one byte.
 * GPL-3.0-or-later. */
#include <avr/interrupt.h>
#include <util/atomic.h>
#include "gameplay.h"
#include "projectiles.h"
typedef struct {uint16_t x;uint8_t y;} Point;
typedef struct {uint8_t x,y,under;} SavedPoint;
static Point projectile_points[GAME_BULLETS];
static uint8_t projectile_count;
static SavedPoint projectile_saved[2][GAME_BULLETS];
static uint8_t projectile_saved_count[2];
extern volatile uint16_t jungle_logic_ticks;
void ProjectilesReset(void){
    projectile_count=projectile_saved_count[0]=projectile_saved_count[1]=0;
}
void ProjectilesSnapshot(void){
    uint16_t before,after;
    do{
        ATOMIC_BLOCK(ATOMIC_RESTORESTATE){before=jungle_logic_ticks;}
        asm volatile("" ::: "memory");
        uint8_t n=0;
        for(uint8_t i=0;i<GAME_BULLETS;i++){
            const JungleBullet *b=&jungle_game.bullets[i];
            if(b->active && b->y>=16 && b->y<240 && b->x<3328)
                projectile_points[n++]=(Point){b->x/4,(b->y-16)/2};
        }
        projectile_count=n;
        asm volatile("" ::: "memory");
        ATOMIC_BLOCK(ATOMIC_RESTORESTATE){after=jungle_logic_ticks;}
    }while(before!=after);
}
void ProjectilesErase(uint8_t buffer,uint8_t viewport){
    uint8_t n=projectile_saved_count[buffer];
    projectile_saved_count[buffer]=0;
    while(n){
        const SavedPoint *p=&projectile_saved[buffer][--n];
        /* Recycled offscreen columns already contain newer scenery. */
        if((uint8_t)(p->x-viewport)<64)
            JungleProjectileRestore(((uint16_t)(p->y+(buffer?128:0))<<8)|p->x,p->under);
    }
}
void ProjectilesDraw(uint8_t buffer,uint16_t camera){
    uint16_t view=camera/4;
    uint8_t viewport=view%192,n=0;
    for(uint8_t i=0;i<projectile_count;i++){
        const Point *p=&projectile_points[i];
        uint16_t relative=p->x-view;
        if(relative>=64)continue;
        uint8_t x=viewport+relative;
        uint8_t under=JungleProjectileSwap(((uint16_t)(p->y+(buffer?128:0))<<8)|x);
        projectile_saved[buffer][n++]=(SavedPoint){x,p->y,under};
    }
    projectile_saved_count[buffer]=n;
}
