/* Original LC E026/E036, E6F3 and E9BA. The pixel callback excludes this shot. */
#include "hunt_projectile.h"
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#endif
static const int8_t muzzle_x[8] PROGMEM={21,19,13,0,-2,-2,7,21};
static const uint8_t muzzle_y[8] PROGMEM={10,0,0,0,10,15,19,15};
static const int8_t shot_dx[8] PROGMEM={4,4,0,-4,-4,-4,0,4};
static const int8_t shot_dy[8] PROGMEM={0,-2,-2,-2,0,2,2,2};
void OregonHuntProjectileFire(OregonHuntProjectile *s,int16_t x,int16_t y,uint8_t aim){
    s->direction=aim;s->active=1;
    s->x=x+(int8_t)pgm_read_byte(&muzzle_x[aim]);s->y=y+pgm_read_byte(&muzzle_y[aim]);
}
uint8_t OregonHuntProjectileAdvance(OregonHuntProjectile *s,OregonHuntPixel pixel){
    if(!s->active)return 0;
    if(pixel(s->x,s->y) || pixel(s->x+1,s->y) || pixel(s->x,s->y+1) || pixel(s->x+1,s->y+1)){
        s->active=0;return 1;
    }
    s->x+=(int8_t)pgm_read_byte(&shot_dx[s->direction]);s->y+=(int8_t)pgm_read_byte(&shot_dy[s->direction]);
    if(s->x<0 || s->y<0 || s->x+1>=280 || s->y+1>=192)s->active=0;
    return 0;
}
