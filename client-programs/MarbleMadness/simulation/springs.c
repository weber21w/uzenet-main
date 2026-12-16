#include "springs.h"
#include <avr/pgmspace.h>
#include <string.h>

#if defined(MM_COMPACT_SURFACE_OPS) && defined(MM_WORLD_FRONT_CODE)
#define MM_SCRIPT_OFFSETS_STORAGE __attribute__((section(".progmem.gcc.mm_script_offsets")))
#else
#define MM_SCRIPT_OFFSETS_STORAGE PROGMEM
#endif
static const uint8_t script_offsets[4] MM_SCRIPT_OFFSETS_STORAGE={0,100,145,216};
static uint8_t ScriptRead(uint8_t channel,uint8_t at,uint8_t *out,uint8_t bytes){
    uint8_t base=pgm_read_byte(script_offsets+channel);
    uint8_t length=pgm_read_byte(script_offsets+channel+1)-base;
    return at<=length && bytes<=length-at && MmSpringRead((uint16_t)base+at,out,bytes);
}
static void PhaseSet(MmSprings *s,uint8_t id){
    uint8_t shift=(id&1)*4,mask=15u<<shift;
    s->phase[id>>1]=(s->phase[id>>1]&~mask)|(1u<<shift);
}
void MmSpringsInit(MmSprings *s){
    memset(s,0,sizeof *s);
    for(uint8_t i=0;i<3;++i)s->setup_gate[i]=127;
}
uint8_t MmSpringPhase(const MmSprings *s,uint8_t id){
    return id<36?(s->phase[id>>1]>>((id&1)*4))&15:0;
}
uint8_t MmSpringsGate(MmSprings *s,uint8_t owners,const MmSpringPlayer players[2]){
    uint8_t gates[3];memcpy(gates,s->setup_gate,sizeof gates);
    for(uint8_t i=0;i<3;++i){
        if(!(owners&(1u<<i)))continue;
        uint8_t region[9];
        if(!MmSpringRead(MM_SPRING_REGIONS+(uint16_t)i*9,region,sizeof region))return 0;
        uint16_t low_u=region[0]|(uint16_t)region[1]<<8,high_u=region[2]|(uint16_t)region[3]<<8;
        uint16_t low_v=region[4]|(uint16_t)region[5]<<8,high_v=region[6]|(uint16_t)region[7]<<8;
        uint8_t gate=128;
        for(uint8_t seat=0;seat<2;++seat){
            const MmSpringPlayer *p=players+seat;
            if(p->normal && p->u>=low_u && p->u<high_u && p->v>=low_v && p->v<high_v && p->depth_low<region[8])gate=0;
        }
        gates[i]=(gates[i]&127)|gate;
    }
    memcpy(s->setup_gate,gates,sizeof gates);return 1;
}
uint8_t MmSpringsStep(MmSprings *s,uint8_t frame){
    if(!(frame&1))return 1;
    MmSprings next=*s;
    for(uint8_t i=0;i<sizeof next.phase;++i){
        uint8_t low=next.phase[i]&15,high=next.phase[i]>>4;
        if(low)low=(low+1)&15;
        if(high)high=(high+1)&15;
        next.phase[i]=low|(high<<4);
    }
    uint8_t selected=255;
    for(uint8_t n=0;n<3;++n){
        uint8_t i=frame&2?(n==1?1:2):n;
        if(!(next.setup_gate[i]&128)){selected=i;break;}
        next.channel[i].delay=0;
    }
    if(selected!=255){
        MmSpringChannel *c=next.channel+selected;
        if(!c->delay){
            uint8_t at=c->cursor,yielded=0;
            /* Valid extracted scripts always yield. Bound decoding as well
               so corrupt loop/cursor state cannot stall a video field. */
            for(uint16_t commands=0;commands<512;++commands){
                uint8_t op;
                if(!ScriptRead(selected,at,&op,1))return 0;
                if(op&128){c->delay=op&127;c->cursor=at+1;yielded=1;break;}
                if(op<36){PhaseSet(&next,op);++at;}
                else if(op==0x50){
                    uint8_t pose[4];
                    if(!ScriptRead(selected,at+1,pose,sizeof pose))return 0;
                    next.setup_gate[selected]=(next.setup_gate[selected]&128)|at;at+=5;
                }else if(op==0x7f)at=0;
                else if(op==0x7e){--c->count;at=c->count?c->start:at+1;}
                else if(op==0x42){c->count=2;c->start=++at;}
                else return 0;
            }
            if(!yielded)return 0;
        }
        --c->delay;
    }
    *s=next;return 1;
}
uint8_t MmSpringPose(const MmSprings *s,uint8_t channel,uint8_t pose[4]){
    if(channel>=3)return 0;
    uint8_t at=s->setup_gate[channel]&127;
    if(at==127){memset(pose,0,4);return 1;}
    uint8_t op,next[4];
    if(!ScriptRead(channel,at,&op,1) || op!=0x50 || !ScriptRead(channel,at+1,next,4))return 0;
    memcpy(pose,next,4);return 1;
}
uint8_t MmSpringVisualFrame(const MmSprings *s,uint8_t channel){
    if(channel>=3)return 255;
    const uint8_t *phases=s->phase+channel*6;
    for(uint8_t i=0;i<6;++i)if(phases[i])return 95;
    return 0;
}
