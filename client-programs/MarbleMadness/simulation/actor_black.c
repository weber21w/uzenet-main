#include "actor_black.h"
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_word(p) (*(const uint16_t *)(p))
#endif

/* Native bank0 8B64..8B73, stored here as complete little-endian words. */
static const uint16_t anchors[2][4] PROGMEM={{220,520,348,608},{148,424,440,592}};

static uint8_t distance(uint16_t u,uint16_t v,const MmBlackPlayer *player){
    if((player->behavior!=1 && player->behavior!=42) || !player->grounded)return 48;
    uint16_t du=u>=player->u?u-player->u:player->u-u;
    uint16_t dv=v>=player->v?v-player->v:player->v-v;
    /* DACD rejects distances>=48. Clamp each magnitude before addition so
       two large whole-coordinate differences cannot wrap into pursuit. */
    if(du>=48 || dv>=48)return 48;
    uint8_t sum=du+dv;
    return sum<48?sum:48;
}
static uint8_t direction(const MmSpawnActor *actor,uint16_t u,uint16_t v){
    /* Both native helpers branch on the16-bit subtraction's sign bit,
       including wrapped differences. Equality chooses the negative axis. */
    uint8_t axes=((uint16_t)(actor->v-v)&32768u)?1:4;
    if(actor->subtype!=2)axes|=((uint16_t)(actor->u-u)&32768u)?2:8;
    return axes;
}
uint8_t MmBlackActorAxes(const MmSpawnActor *actor,const MmBlackPlayer players[2],
                         uint8_t gameplay_disabled){
    if(!actor || !players || actor->parameter>=4)return 255;
    uint16_t u=pgm_read_word(&anchors[0][actor->parameter]);
    uint16_t v=pgm_read_word(&anchors[1][actor->parameter]);
    if(!gameplay_disabled){
        uint8_t nearest=48,selected=0;
        for(uint8_t seat=0;seat<2;++seat){
            uint8_t next=distance(u,v,players+seat);
            if(next<=nearest){nearest=next;selected=seat;}
        }
        if(nearest<48){
            const MmBlackPlayer *player=players+selected;
            /* The native carry/high-byte gates admit exactly player depths
               in actor.depth..actor.depth+8, without wrapping at65535. */
            if(player->depth>=actor->depth && player->depth-actor->depth<=8)
                return direction(actor,player->u,player->v);
        }
    }
    return direction(actor,u,v);
}
