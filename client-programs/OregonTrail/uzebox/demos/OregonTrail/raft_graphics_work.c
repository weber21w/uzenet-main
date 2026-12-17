#include "raft_graphics_work.h"
#include <string.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define pgm_read_word(p) (*(const uint16_t *)(p))
#define memcpy_P memcpy
#endif
#include "data/generated/raft/graphics_work.inc"

uint32_t OregonRaftGraphicsClockTick(const OregonRaftState *before,const OregonRaftState *after){
    if(after->outcome)return 0;
    uint32_t cycles=0;
    if(after->position!=before->position)
        cycles+=OregonRaftGraphicsClockPut(0,84+8*after->position,5*after->position-6);
    if(after->sign_active)cycles+=OregonRaftGraphicsClockImage(4,after->sign_x-6,after->sign_y+3);
    if(after->trail_active)cycles+=OregonRaftGraphicsClockImage(5,after->trail_x-6,after->trail_y+3);
    for(uint8_t i=0;i<2u;i++)if(before->rock_active[i] || after->rock_active[i])
        cycles+=OregonRaftGraphicsClockPut(i+1u,after->rock_x[i],after->rock_y[i]);
    for(uint8_t n=2;n;n--){uint8_t i=n-1u;if((before->rock_active[i] || after->rock_active[i]) && !after->rock_active[i])
        cycles+=OregonRaftGraphicsClockPut(i+1u,275,0);}
    return cycles;
}
