/* Secondary player-38 pool: original FD85 positions and F911 OAM order.
   This is display state. It never changes physics, RNG or recovery counters. */
#include "config.h"
#if DIRECT_COURSE == 4
#include "presentation.h"
#include <string.h>
#include <avr/pgmspace.h>
extern const uint8_t direct_particle_trig[],direct_particle_glyphs[] PROGMEM;
MmParticlePresentation direct_particles;
static uint8_t scaled(uint8_t index,uint8_t size,uint8_t shift){
    uint8_t value=pgm_read_byte(direct_particle_trig+index)>>shift;
    /* FE79 adds the set multiplier bit through ADC's carry as well. */
    return ((uint16_t)value*(size+1u))>>8;
}
void MmParticlePositions(uint8_t *xy,uint8_t x,uint8_t y,uint8_t size,uint8_t vertical,uint8_t angle){
    uint8_t center_x=x-4,center_y=y+16;
    for(uint8_t i=0;i<8;++i,angle+=32){
        uint8_t quadrant=angle>>6,phase=angle&63;
        uint8_t vy=(quadrant&1)?phase:63-phase;
        uint8_t vx=(quadrant&1)?63-phase:phase;
        uint8_t dx=scaled(vx,size,1)*2,dy=scaled(vy,size,2)*2;
        int16_t px=quadrant>=2?(int16_t)center_x-dx:(int16_t)center_x+dx;
        int16_t py=(quadrant==0 || quadrant==3)?(int16_t)center_y-dy:(int16_t)center_y+dy;
        py-=vertical>>1;
        if(px<0 || px>255 || py<0 || py>255)xy[i]=xy[i+8]=248;
        else{xy[i]=px;xy[i+8]=py;}
    }
}
void MmParticlesReset(void){memset(&direct_particles,0,sizeof direct_particles);memset(direct_particles.xy,248,32);}
void MmParticlesBegin(uint16_t frame,uint8_t clock,uint8_t paused){direct_particles.frame=frame;if(!paused)direct_particles.clock=clock;direct_particles.frozen=paused;direct_particles.visible=0;}
void MmParticlesPlayer(uint8_t seat,uint8_t x,uint8_t y,uint8_t high,uint8_t size,uint8_t vertical,uint8_t seed,uint8_t clock){
    uint8_t bit=1u<<seat;
    if(high!=128)return;
    direct_particles.visible|=bit;
    uint8_t entered=!(direct_particles.active&bit);
    if(entered){direct_particles.angle[seat]=seed;memset(direct_particles.xy[seat],248,16);direct_particles.active|=bit;}
    if(!direct_particles.frozen && (entered || direct_particles.last[seat]!=direct_particles.frame) && (clock&1)==seat){
        direct_particles.angle[seat]-=3;
        MmParticlePositions(direct_particles.xy[seat],x,y,size,vertical,direct_particles.angle[seat]);
    }
    direct_particles.last[seat]=direct_particles.frame;
}
void MmParticlesEnd(void){direct_particles.active&=direct_particles.visible;}
uint8_t MmParticlesEmit(uint8_t *out,uint8_t seat,uint8_t clock){
    uint8_t n=0,index=7;const uint8_t *xy=direct_particles.xy[seat];
    do{
        index=(index+(clock&7))&7;
        if(xy[index+8]<215){
            *out++=xy[index];*out++=xy[index+8];
            *out++=pgm_read_byte(direct_particle_glyphs+seat*4+(index&3));++n;
        }
    }while(index--);
    return n;
}
#endif
