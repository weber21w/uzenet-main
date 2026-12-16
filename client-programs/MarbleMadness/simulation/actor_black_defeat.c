#include "actor_black_defeat.h"
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#endif

#if defined(__AVR__) && defined(MM_WORLD_FRONT_CODE) && defined(MM_WORLD_HAZARD40)
#define MM_DEFEAT_STORAGE __attribute__((section(".progmem.gcc.mm_defeat_frames")))
#else
#define MM_DEFEAT_STORAGE PROGMEM
#endif
uint8_t MmBlackDefeatStep(MmSpawnActor *actor,uint8_t clock,uint8_t *palette){
    static const uint8_t frames[10] MM_DEFEAT_STORAGE={105,105,105,105,106,107,108,108,108,108};
    if(!actor || !palette || (actor->behavior!=43 && actor->behavior!=44) ||
       actor->source_record>=MM_SPAWN_RECORDS)return 0;
    ++actor->parameter;
    if((clock&15)==1 && ++actor->counter==5){++actor->behavior;actor->parameter=0;}
    if(actor->counter<10){
        *palette=actor->counter*2;actor->frame=pgm_read_byte(frames+actor->counter);
        return MM_BLACK_DEFEAT_DRAW|MM_BLACK_DEFEAT_PALETTE;
    }
    if(actor->parameter>=112){actor->behavior=0;return MM_BLACK_DEFEAT_RETIRE;}
    actor->frame=0;return MM_BLACK_DEFEAT_DRAW;
}
