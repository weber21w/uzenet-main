/* LC E626-E67A and E2A7-E37B. Original inclusive object boxes, grid and RNG. */
#include "hunt_field.h"
#include "hunt_random.h"
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define pgm_read_word(p) (*(const uint16_t *)(p))
#endif
#include "data/generated/hunting/hunt_scenery.inc"
uint8_t OregonHuntSceneryHeight(uint8_t type){return pgm_read_byte(&scenery_heights[type]);}
uint16_t OregonHuntSceneryOffset(uint8_t type){return pgm_read_word(&scenery_offsets[type]);}
uint16_t OregonHuntCorpseOffset(uint8_t type){return pgm_read_word(&corpse_offsets[type]);}
static uint8_t intersects(const OregonHuntBox *a,const OregonHuntBox *b){
    return a->x2>=b->x && a->y2>=b->y && b->x2>=a->x && b->y2>=a->y;
}
uint8_t OregonHuntFieldCollision(const OregonHuntField *f,const OregonHuntBox *candidate,OregonHuntBox *obstacle){
    OregonHuntBox box={f->hunter_x,f->hunter_y,f->hunter_x+20u,f->hunter_y+27u};
    if(intersects(candidate,&box)){if(obstacle)*obstacle=box;return 1;}
    return OregonHuntSceneryCollision(f,candidate,obstacle);
}
uint8_t OregonHuntSceneryCollision(const OregonHuntField *f,const OregonHuntBox *candidate,OregonHuntBox *obstacle){
    OregonHuntBox box;
    for(uint8_t i=0;i<f->count;i++){
        const OregonHuntScenery *s=&f->scenery[i];
        box.x=s->x;box.y=s->y;box.x2=s->x+41u;box.y2=s->y+OregonHuntSceneryHeight(s->type)-1u;
        if(intersects(candidate,&box)){if(obstacle)*obstacle=box;return 1;}
    }
    return 0;
}
void OregonHuntFieldInitialize(OregonHuntField *f,uint8_t random[6],uint8_t region){
    f->aim=(uint8_t)OregonHuntRandomRange(random,8);
    f->hunter_x=OregonHuntRandomRange(random,259);
    f->hunter_y=(uint8_t)OregonHuntRandomRange(random,164);
    uint8_t count=(uint8_t)(4u+OregonHuntRandomRange(random,4));f->count=0;
    while(f->count<count){
        OregonHuntScenery *s=&f->scenery[f->count];
        s->type=pgm_read_byte(&scenery_regions[region*6u+OregonHuntRandomRange(random,6)]);
        uint8_t height=OregonHuntSceneryHeight(s->type);
        OregonHuntBox box;
        do{
            s->x=(uint8_t)(14u*OregonHuntRandomRange(random,18));
            s->y=(uint8_t)OregonHuntRandomRange(random,192u-height);
            box.x=s->x;box.y=s->y;box.x2=s->x+41u;box.y2=s->y+height-1u;
        }while(OregonHuntFieldCollision(f,&box,0));
        f->count++;
    }
}
