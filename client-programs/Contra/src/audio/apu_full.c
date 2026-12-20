/* The 2A03 as the NES sound driver sees it, for programs that run that driver
 * unchanged (Base 1): length counters, envelopes, sweep units and the
 * triangle's linear counter, following the NESdev APU reference. It feeds the
 * same fixed-cycle mixer as 2a03.c (2a03_inline.s) through the same variables.
 * The frame sequencer runs from ApuFrameTick, once per 60 Hz field: four
 * quarter-frame and two half-frame steps. GPL-3.0-or-later.
 * Source of src/avr/base_audio.s (tools/build_base.py). */
#include "2a03.h"
#include <avr/interrupt.h>
#include <string.h>

/* outside .bss so pcm_ring (256-aligned, in base.c) keeps its place; ApuReset sets them all */
#define KEEP __attribute__((section(".noinit")))

volatile u8 ApuLastSample KEEP,ApuStatus KEEP;
volatile u8 ApuPulse1PhaseLo KEEP,ApuPulse1PhaseHi KEEP,ApuPulse1StepLo KEEP,ApuPulse1StepHi KEEP,ApuPulse1Amp KEEP,ApuPulse1DutyLimit KEEP;
volatile u8 ApuPulse2PhaseLo KEEP,ApuPulse2PhaseHi KEEP,ApuPulse2StepLo KEEP,ApuPulse2StepHi KEEP,ApuPulse2Amp KEEP,ApuPulse2DutyLimit KEEP;
volatile u8 ApuTriPhaseLo KEEP,ApuTriPhaseHi KEEP,ApuTriStepLo KEEP,ApuTriStepHi KEEP,ApuTriAmp KEEP,ApuTriBaseAmp KEEP,ApuTriGateFrames KEEP;
volatile u16 ApuNoiseLfsr KEEP,ApuNoiseDivider KEEP,ApuNoiseReload KEEP;
volatile u8 ApuNoiseMode KEEP,ApuNoiseAmp KEEP,ApuNoiseBaseAmp KEEP,ApuNoiseGateFrames KEEP,ApuNoiseDivider8 KEEP,ApuNoiseReload8 KEEP;

#define PULSE_STEP 465928UL     /* see 2a03.c */
#define TRI_STEP   232964UL
#define TRI_AMP    0x0c

static const u8 lengths[32] PROGMEM={10,254,20,2,40,4,80,6,160,8,60,10,14,12,26,14,12,16,24,18,48,20,96,22,192,24,72,26,16,28,32,30};
/* NES weights per volume step: pulse 0.00752, triangle 0.00851, noise 0.00494,
 * DMC 0.00335; a pulse step is 2 here, so noise steps are 1.31 */
static const u8 noise_amp[16] PROGMEM={0,1,3,4,5,7,8,9,10,12,13,14,16,17,18,20};
static const u8 noise_reload[16] PROGMEM={1,1,1,1,1,1,1,1,2,2,3,4,7,9,18,36};

typedef struct {
    u8 ctrl,length,env_start,env_divider,env_level;
} Envelope;
typedef struct {
    Envelope e;
    u16 timer;
    u8 sweep,sweep_reload,sweep_divider;
} Pulse;
Pulse apu_pulse[2] KEEP;
Envelope apu_noise KEEP;
u8 apu_tri_ctrl KEEP,apu_tri_length KEEP,apu_tri_linear KEEP,apu_tri_reload KEEP;
u16 apu_tri_timer KEEP;

static u16 step_of(u32 num,u16 timer){
    if(timer<8)return 0;
    u16 d=timer+1;return (u16)((num+(d>>1))/d);
}
static void store(volatile u8 *lo,volatile u8 *hi,u16 v,volatile u8 *plo,volatile u8 *phi){
    u8 s=SREG;cli();*lo=v;*hi=v>>8;if(plo){*plo=0;*phi=0;}SREG=s;
}
static u8 volume(const Envelope *e){return (e->ctrl&0x10)?(e->ctrl&15):e->env_level;}
/* where the sweep unit would move the period; above 0x7ff mutes the channel */
static u16 target(const Pulse *p,u8 one){
    u16 change=p->timer>>(p->sweep&7);
    if(p->sweep&8)return p->timer-change-one;
    return p->timer+change;
}
static u8 pulse_amp(const Pulse *p,u8 one,u8 enabled){
    if(!enabled || !p->e.length || p->timer<8 || (!(p->sweep&8) && target(p,one)>0x7ff))return 0;
    return volume(&p->e)<<1;
}
static void pulse_step(u8 i,u8 restart){
    Pulse *p=apu_pulse+i;u16 v=step_of(PULSE_STEP,p->timer);
    if(i)store(&ApuPulse2StepLo,&ApuPulse2StepHi,v,restart?&ApuPulse2PhaseLo:0,&ApuPulse2PhaseHi);
    else store(&ApuPulse1StepLo,&ApuPulse1StepHi,v,restart?&ApuPulse1PhaseLo:0,&ApuPulse1PhaseHi);
}
static u8 duty(u8 ctrl){static const u8 d[4] PROGMEM={0x20,0x40,0x80,0xc0};return pgm_read_byte(d+(ctrl>>6));}
static void refresh(void){
    u8 s=ApuStatus;
    ApuPulse1DutyLimit=duty(apu_pulse[0].e.ctrl);ApuPulse2DutyLimit=duty(apu_pulse[1].e.ctrl);
    ApuPulse1Amp=pulse_amp(apu_pulse,1,s&1);
    ApuPulse2Amp=pulse_amp(apu_pulse+1,0,s&2);
    ApuTriBaseAmp=ApuTriAmp=((s&4) && apu_tri_length && (apu_tri_reload?(apu_tri_ctrl&0x7f):apu_tri_linear))?TRI_AMP:0;
    ApuNoiseBaseAmp=ApuNoiseAmp=((s&8) && apu_noise.length)?pgm_read_byte(noise_amp+volume(&apu_noise)):0;
}
static void envelope(Envelope *e){
    if(e->env_start){e->env_start=0;e->env_level=15;e->env_divider=e->ctrl&15;}
    else if(e->env_divider)e->env_divider--;
    else{
        e->env_divider=e->ctrl&15;
        if(e->env_level)e->env_level--;
        else if(e->ctrl&0x20)e->env_level=15;
    }
}
static void length(u8 *n,u8 halt){if(*n && !halt)(*n)--;}
static void sweep(u8 i){
    Pulse *p=apu_pulse+i;u16 t=target(p,!i);
    if(!p->sweep_divider && (p->sweep&0x80) && (p->sweep&7) && p->timer>=8 && t<=0x7ff){p->timer=t;pulse_step(i,0);}
    if(!p->sweep_divider || p->sweep_reload){p->sweep_divider=(p->sweep>>4)&7;p->sweep_reload=0;}
    else p->sweep_divider--;
}
static void quarter(void){
    envelope(&apu_pulse[0].e);envelope(&apu_pulse[1].e);envelope(&apu_noise);
    if(apu_tri_reload)apu_tri_linear=apu_tri_ctrl&0x7f;
    else if(apu_tri_linear)apu_tri_linear--;
    if(!(apu_tri_ctrl&0x80))apu_tri_reload=0;
}
static void half(void){
    for(u8 i=0;i<2;i++){length(&apu_pulse[i].e.length,apu_pulse[i].e.ctrl&0x20);sweep(i);}
    length(&apu_tri_length,apu_tri_ctrl&0x80);length(&apu_noise.length,apu_noise.ctrl&0x20);
}
/* Contra sets the five-step sequence ($4017=$c0): quarter frames at 7457,
 * 14913, 22371 and 37281 CPU cycles, half frames at 14913 and 37281, repeating
 * every 37282 cycles while a video frame is 29780.5 cycles. */
u16 apu_sequence KEEP;u8 apu_odd KEEP;
static const u16 steps[4] PROGMEM={7457,14913,22371,37281};
void ApuFrameTick(void){
    u16 left=29780+(apu_odd^=1),at=apu_sequence;
    for(;;){
        u8 k=0;while(k<3 && pgm_read_word(steps+k)<=at)k++;
        u16 next=pgm_read_word(steps+k);
        if(next-at>left){at+=left;break;}
        left-=next-at;quarter();if(k&1)half();
        at=next;if(k==3)at=0xffff;   /* step 5 is the last cycle before the wrap */
        if(at==0xffff){at=0;left--;if(!left)break;}
    }
    apu_sequence=at;
    refresh();
}
void ApuSetTriangleGate(u8 frames){(void)frames;}
void ApuSilence(void){
    ApuLastSample=0x80;ApuStatus=0;
    ApuPulse1Amp=ApuPulse2Amp=ApuTriAmp=ApuTriBaseAmp=ApuNoiseAmp=ApuNoiseBaseAmp=0;
    ApuPulse1DutyLimit=ApuPulse2DutyLimit=0x80;
}
void ApuReset(void){
    memset(apu_pulse,0,sizeof apu_pulse);memset(&apu_noise,0,sizeof apu_noise);
    apu_tri_ctrl=apu_tri_length=apu_tri_linear=apu_tri_reload=0;apu_sequence=0;apu_odd=0;apu_tri_timer=0;
    ApuPulse1PhaseLo=ApuPulse1PhaseHi=ApuPulse1StepLo=ApuPulse1StepHi=0;
    ApuPulse2PhaseLo=ApuPulse2PhaseHi=ApuPulse2StepLo=ApuPulse2StepHi=0;
    ApuTriPhaseLo=ApuTriPhaseHi=ApuTriStepLo=ApuTriStepHi=0;
    ApuNoiseLfsr=1;ApuNoiseDivider=ApuNoiseReload=1;ApuNoiseMode=0;ApuNoiseDivider8=ApuNoiseReload8=1;
    ApuSilence();
}
void ApuWrite(u16 addr,u8 v){
    u8 r=addr-APU_REG_BASE;
    if(addr<APU_REG_BASE || r>=0x18)return;
    if(r<8){
        u8 i=r>>2;Pulse *p=apu_pulse+i;
        switch(r&3){
            case 0:p->e.ctrl=v;break;
            case 1:p->sweep=v;p->sweep_reload=1;break;
            case 2:p->timer=(p->timer&0x700)|v;pulse_step(i,0);break;
            case 3:
                p->timer=(p->timer&0xff)|((u16)(v&7)<<8);pulse_step(i,1);
                if(ApuStatus&(1<<i))p->e.length=pgm_read_byte(lengths+(v>>3));
                p->e.env_start=1;break;
        }
    }else switch(r){
        case 0x08:apu_tri_ctrl=v;break;
        case 0x0a:apu_tri_timer=(apu_tri_timer&0x700)|v;store(&ApuTriStepLo,&ApuTriStepHi,step_of(TRI_STEP,apu_tri_timer),0,0);break;
        case 0x0b:
            apu_tri_timer=(apu_tri_timer&0xff)|((u16)(v&7)<<8);
            /* the triangle keeps its phase on the NES */
            store(&ApuTriStepLo,&ApuTriStepHi,step_of(TRI_STEP,apu_tri_timer),0,0);
            if(ApuStatus&4)apu_tri_length=pgm_read_byte(lengths+(v>>3));
            apu_tri_reload=1;break;
        case 0x0c:apu_noise.ctrl=v;break;
        case 0x0e:
            ApuNoiseMode=v>>7;ApuNoiseReload8=pgm_read_byte(noise_reload+(v&15));ApuNoiseReload=ApuNoiseReload8;
            if(!ApuNoiseDivider8 || ApuNoiseDivider8>ApuNoiseReload8)ApuNoiseDivider8=ApuNoiseReload8;
            break;
        case 0x0f:
            if(ApuStatus&8)apu_noise.length=pgm_read_byte(lengths+(v>>3));
            apu_noise.env_start=1;break;
        case 0x15:
            ApuStatus=v;
            if(!(v&1))apu_pulse[0].e.length=0;
            if(!(v&2))apu_pulse[1].e.length=0;
            if(!(v&4))apu_tri_length=0;
            if(!(v&8))apu_noise.length=0;
            break;
    }
    refresh();
}
void Write2A03(u16 addr,u8 val){ApuWrite(addr,val);}
