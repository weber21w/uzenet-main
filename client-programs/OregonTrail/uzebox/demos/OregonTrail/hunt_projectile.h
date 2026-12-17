#pragma once
#include <stdint.h>
typedef struct __attribute__((packed)) {
    int16_t x,y;
    uint8_t direction,active;
} OregonHuntProjectile;
typedef uint8_t (*OregonHuntPixel)(int16_t x,int16_t y);
void OregonHuntProjectileFire(OregonHuntProjectile *shot,int16_t hunter_x,int16_t hunter_y,uint8_t aim);
/* Erase the old dot before querying. Return1 on an occupied2x2 pixel footprint;
 * source E9BA tests before moving and leaves the hit coordinates unchanged. */
uint8_t OregonHuntProjectileAdvance(OregonHuntProjectile *shot,OregonHuntPixel pixel);
