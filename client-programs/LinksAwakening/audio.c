#include "audio.h"
#include <avr/pgmspace.h>
#include <util/atomic.h>
#include <string.h>

/* 253 full HSYNC calls / 262 line-equivalents in this kernel's NTSC frame.
 * EQ/serration calls hold the preceding sample (as in the 2A03 backend).
 */
#define SAMPLE_RATE ((28636360UL*253ULL)/(1820UL*262UL))
typedef struct { uint16_t phase,step; uint8_t duty,amp; } Pulse;
volatile Pulse GbPulses[2];
volatile uint16_t GbWavePhase,GbWaveStep;
volatile uint8_t GbWaveSamples[64],GbWaveOffset,GbNoisePhase[3],GbNoiseStep[3];
volatile uint16_t GbNoisePeriod,GbNoiseBase;
volatile uint8_t GbNoiseAmp,GbCenter,GbLastSample;
extern const uint8_t GbNoise15[],GbNoise7[];
static uint8_t volumes[4];
static void center(void) { GbCenter=128-volumes[0]-volumes[1]-volumes[2]-volumes[3]; }
extern volatile uint8_t sync_phase;
/* Sync edges tolerate only a few cycles of interrupt latency. Short mixer
 * commits fit between cycle 240 and the compare-B edge near 878, even during
 * vertical sync. The longer reset (~500 cycles) needs a regular scanline. */
static void safe_update(void){
    if(SREG&128)for(;;){
        uint16_t t=TCNT1;
        if(t>=240 && (t<=600 || (sync_phase && OCR1A>=1800 && t<=1400)))break;
    }
}
static void safe_reset(void){
    if(SREG&128)while(!sync_phase || OCR1A<1800 || TCNT1>1000){}
}

void GbAudioReset(void) {
    safe_reset();
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        memset((void*)GbPulses,0,sizeof GbPulses);
        memset((void*)GbWaveSamples,0,sizeof GbWaveSamples);
        memset((void*)GbNoisePhase,0,3);
        memset((void*)GbNoiseStep,0,3);
        memset(volumes,0,4);
        GbWavePhase=GbWaveStep=0; GbNoiseAmp=0;
        GbWaveOffset=0;
        GbNoisePeriod=32767; GbNoiseBase=(uint16_t)GbNoise15;
        GbCenter=GbLastSample=128;
    }
}
void GbPulse(uint8_t channel,uint16_t frequency,uint8_t duty,uint8_t volume) {
    if(channel>1) return;
    duty&=3;
    uint8_t threshold=duty ? duty*64 : 32;
    uint16_t step=(uint32_t)((131072ULL*65536)/SAMPLE_RATE)/(2048-(frequency&2047));
    volume&=15;
    safe_update();
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        GbPulses[channel].step=step; GbPulses[channel].duty=threshold;
        GbPulses[channel].amp=volume*2; volumes[channel]=volume; center();
    }
}
void GbWave(uint16_t frequency,uint8_t level,const uint8_t packed[16]) {
    GbWaveGain(frequency,level,packed,16);
}
void GbWaveGain(uint16_t frequency,uint8_t level,const uint8_t packed[16],uint8_t gain) {
    uint16_t step=(uint32_t)((65536ULL*65536)/SAMPLE_RATE)/(2048-(frequency&2047));
    level&=3;
    uint8_t next=GbWaveOffset^32;
    /* Build inactive wave with interrupts enabled; publish a one-byte offset.
     * Never mask HSYNC for a 32-sample conversion. */
    for(uint8_t i=0;i<32;i++) {
        uint8_t v=(packed[i>>1]>>((i&1)?0:4))&15;
        GbWaveSamples[next+i]=level ? ((uint16_t)(v>>(level-1))*2*gain)>>4 : 0;
    }
    safe_update();
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        GbWaveStep=step;
        GbWaveOffset=next;
        volumes[2]=level ? ((15>>(level-1))*gain)>>4 : 0; center();
    }
}
void GbNoise(uint8_t polynomial,uint8_t volume) {
    GbNoiseUpdate(polynomial,volume,1);
}
void GbWaveTrigger(void) { safe_update();ATOMIC_BLOCK(ATOMIC_RESTORESTATE) { GbWavePhase=0; } }
void GbNoiseUpdate(uint8_t polynomial,uint8_t volume,uint8_t trigger) {
    uint8_t divisor=polynomial&7,shift=polynomial>>4;
    uint32_t hz=(divisor ? 262144UL/divisor : 524288UL)>>shift;
    uint32_t step=hz*256UL/SAMPLE_RATE;
    volume&=15;
    safe_update();
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        GbNoiseStep[0]=step; GbNoiseStep[1]=step>>8; GbNoiseStep[2]=step>>16;
        uint16_t period=(polynomial&8)?127:32767;
        if(period!=GbNoisePeriod)trigger=1;
        GbNoisePeriod=period;
        GbNoiseBase=(uint16_t)((polynomial&8)?GbNoise7:GbNoise15);
        if(trigger)memset((void*)GbNoisePhase,0,3);
        GbNoiseAmp=volume*2; volumes[3]=volume; center();
    }
}
