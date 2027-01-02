/* 60 Hz procedural SFX & synthetic organ envelope driver for the 66-cycle HSYNC synth.
 * Pure mathematical Uzebox sound effects; no embedded samples or melodies. */
#include <avr/pgmspace.h>
#include "sfx.h"
extern volatile uint8_t sfx_t1_inc_lo,sfx_t1_inc_hi,sfx_t1_vol;
extern volatile uint8_t sfx_t2_inc_lo,sfx_t2_inc_hi,sfx_t2_vol;
extern volatile uint8_t sfx_n_vol;
volatile uint8_t nhl_audio_on=1;
static volatile uint8_t sfx_pending;
static uint8_t sfx_active,sfx_rem,sfx_v1,sfx_v2,sfx_vn;
static uint16_t sfx_f1,sfx_f2;
static int16_t sfx_df1;

typedef struct{
    uint16_t f1,f2;
    int16_t df1;
    uint8_t v1,v2,vn,len;
} SfxPatch;

/* Phase increment = round(Hz * 65536 / 15734.26). Keep v1+v2+vn <= 126. */
static const SfxPatch patches[18] PROGMEM={
    {    0,    0,    0,  0,  0, 12,  6}, /* 1: skate stop scrape */
    { 3000,    0, -180, 18,  0, 10,  4}, /* 2: puck bounce / faceoff drop */
    { 3832,    0, -260, 20,  0, 12,  5}, /* 3: pass */
    { 5206,    0, -320, 18,  0, 10,  4}, /* 4: stick poke / steal */
    { 1500, 2250,  -90, 22, 14, 16,  6}, /* 5: puck off boards / glass */
    { 1000,    0,  -60, 24,  0, 22,  8}, /* 6: goalie save / catch */
    { 2166,  666, -220, 30, 18, 32,  9}, /* 7: wrist / slap shot */
    {  583,  396,  -22, 34, 24, 34, 12}, /* 8: body check / boards slam */
    {    0,    0,    0,  0,  0, 26, 36}, /* 9: crowd roar */
    { 8830,13287,    0, 34, 26, 16, 26}, /* 10: goal post ping */
    { 9400,13800, -180, 28, 22, 38, 32}, /* 11: shattering glass */
    {11579,11808,    0, 28, 24,  6, 24}, /* 12: referee whistle */
    {11912,12183,    0, 30, 26,  6, 38}, /* 13: penalty whistle */
    {  433,  462,    0, 34, 30, 18, 54}, /* 14: period buzzer */
    {  616,  775,    0, 36, 32, 24,108}, /* 15: goal horn + crowd roar + chord */
    { 4580,    0,    0, 16,  0,  0,  2}, /* 16: menu move blip */
    { 3665, 5498,    0, 20, 14,  0,  6}, /* 17: menu confirm blip */
    { 2179, 1633,    0, 22, 16,  0, 48}, /* 18: generic C-major organ arpeggio */
};

/* Original generic major-triad stadium arpeggio (C5-E5-G5-C6-G5-C6 + 5th). */
static const uint16_t organ_f1[6] PROGMEM={2179,2746,3265,4359,3265,4359};
static const uint16_t organ_f2[6] PROGMEM={1633,2179,2746,3265,2746,3265};

static uint8_t sfx_prio(uint8_t c){
    if(!c)return 0;
    if(c==NHL_SFX_ORGAN)return 1;
    return c>=16?20:(uint8_t)(c+1);
}

void NhlSfxSilence(void){
    sfx_pending=0;sfx_active=0;sfx_rem=0;
    sfx_t1_vol=0;sfx_t2_vol=0;sfx_n_vol=0;
}

void NhlSfxQueue(uint8_t cue){
    if(!nhl_audio_on||!cue||cue>18)return;
    if(sfx_prio(cue)>=sfx_prio(sfx_pending))sfx_pending=cue;
}

/* Called at the start of every 60 Hz VSYNC (sync_phase==0, synth idle). */
void NhlSfxTick(void){
    if(!nhl_audio_on){
        if(sfx_active||sfx_t1_vol||sfx_t2_vol||sfx_n_vol)NhlSfxSilence();
        return;
    }
    uint8_t q=sfx_pending;sfx_pending=0;
    if(q&&(sfx_prio(q)>=sfx_prio(sfx_active)||sfx_rem<=3)){
        SfxPatch p;memcpy_P(&p,&patches[q-1],sizeof(p));
        sfx_active=q;sfx_f1=p.f1;sfx_f2=p.f2;sfx_df1=p.df1;
        sfx_v1=p.v1;sfx_v2=p.v2;sfx_vn=p.vn;sfx_rem=p.len;
    }
    if(!sfx_rem){
        sfx_active=0;sfx_t1_vol=0;sfx_t2_vol=0;sfx_n_vol=0;
        return;
    }
    uint8_t v1=sfx_v1,v2=sfx_v2,vn=sfx_vn;
    if(sfx_active==15){
        /* Goal horn: two arena horn blasts + organ triumph chord & crowd roar. */
        if(sfx_rem<=30){
            if(sfx_rem==30){sfx_f1=2179;sfx_f2=3265;}
            else if(sfx_rem==18){sfx_f1=2746;sfx_f2=4359;}
            v1=sfx_rem<8?(uint8_t)(sfx_rem*2):20;
            v2=sfx_rem<8?(uint8_t)(sfx_rem*2):16;
            vn=(uint8_t)(sfx_rem>>1);
        }else if(sfx_rem>66&&sfx_rem<=72){v1>>=2;v2>>=2;}
    }else if(sfx_active==NHL_SFX_ORGAN){
        uint8_t step=(uint8_t)((48-sfx_rem)>>3);
        if(step>5)step=5;
        sfx_f1=pgm_read_word(organ_f1+step);
        sfx_f2=pgm_read_word(organ_f2+step);
        if((sfx_rem&7)==1){v1>>=2;v2>>=2;}
        else if(sfx_rem<6){v1=(uint8_t)(sfx_rem*3);v2=(uint8_t)(sfx_rem*2);}
    }else if(sfx_active==14){
        /* Period buzzer: steady blast, short fadeout at end. */
        if(sfx_rem<8){v1=(uint8_t)((uint16_t)v1*sfx_rem/8);v2=(uint8_t)((uint16_t)v2*sfx_rem/8);vn=(uint8_t)((uint16_t)vn*sfx_rem/8);}
    }else if(sfx_active==12||sfx_active==13){
        /* Referee whistle: crisp start/end with slight pitch dip on penalty. */
        if(sfx_active==13&&sfx_rem>=14&&sfx_rem<=22){v1>>=2;v2>>=2;}
        if(sfx_rem<4){v1>>=1;v2>>=1;}
    }else if(sfx_active==11){
        /* Shattering glass: shimmering high pitches + decaying crash noise. */
        if(sfx_rem&1){sfx_f1^=0x1320;sfx_f2^=0x1c40;}
        if(sfx_v1)sfx_v1--;if(sfx_v2)sfx_v2--;
        if(sfx_vn>1)sfx_vn--;
    }else if(sfx_active==10){
        /* Goal post ping: ringing metallic decay, instant impact noise off. */
        if(sfx_rem<24)sfx_vn=0;
        if(!(sfx_rem&1)){if(sfx_v1>2)sfx_v1-=2;if(sfx_v2>2)sfx_v2-=2;}
    }else if(sfx_active==9){
        /* Crowd roar: soft swell then fade. */
        vn=sfx_rem>26?(uint8_t)((37-sfx_rem)*2):(uint8_t)sfx_rem;
        if(vn>26)vn=26;
    }else if(sfx_active==17){
        /* Menu confirm: two-note rising chime. */
        if(sfx_rem==3){sfx_f1=5498;sfx_f2=7330;}
    }else{
        /* Short percussive hockey SFX: pitch sweep + rapid linear decay. */
        int32_t nf=(int32_t)sfx_f1+sfx_df1;
        sfx_f1=nf<200?200:(nf>16000?16000:(uint16_t)nf);
        if(sfx_v1>3)sfx_v1-=3;else sfx_v1=0;
        if(sfx_v2>3)sfx_v2-=3;else sfx_v2=0;
        if(sfx_vn>3)sfx_vn-=3;else sfx_vn=0;
    }
    sfx_t1_inc_lo=(uint8_t)sfx_f1;sfx_t1_inc_hi=(uint8_t)(sfx_f1>>8);sfx_t1_vol=v1;
    sfx_t2_inc_lo=(uint8_t)sfx_f2;sfx_t2_inc_hi=(uint8_t)(sfx_f2>>8);sfx_t2_vol=v2;
    sfx_n_vol=vn;
    sfx_rem--;
}
