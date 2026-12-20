#include "input.h"
volatile uint8_t wolf_mouse_ports;
/* Packed local preferences: port one in bits 0..2, port two in 3..5.
 * Setting zero is slower; settings 1..5 are the five original SMS profiles. */
volatile uint8_t wolf_aim_speed=9;
#ifdef __AVR__
#include <avr/pgmspace.h>
#define TABLE PROGMEM
#define READ(p) pgm_read_byte(p)
#else
#define TABLE
#define READ(p) (*(p))
#endif

static const uint8_t profiles[6][3] TABLE={
    {16,44,8},{32,88,8},{36,96,10},{40,112,12},{48,120,14},{56,128,16}};
void WolfInputProfile(WolfAim *a,uint8_t setting){
    uint8_t minimum=READ(&profiles[setting][0]);
    if(a->minimum==minimum)return;
    a->velocity=a->minimum=minimum;
    a->maximum=READ(&profiles[setting][1]);a->period=READ(&profiles[setting][2]);
    a->counter=a->step=0;
}
void WolfInputNextSpeed(uint8_t port){
    uint8_t old=wolf_aim_speed,n=(port?old>>3:old)&7;
    if(++n==6)n=0;
    wolf_aim_speed=port?(old&7)|(n<<3):(old&56)|n;
}

/* Bank 0 $0e7e: fractional movement distribution over sixteen ticks. */
static const uint8_t fractions[32] TABLE={
    0,0,1,0,1,1,17,16,17,17,17,41,37,37,37,85,
    85,85,107,85,107,107,107,119,119,119,119,127,127,127,127,255};

/* Native translation of source bank 0 $1279-$1359, including axis priority,
 * byte arithmetic, acceleration/decay cadence and fractional-step table. */
void WolfAimPad(WolfAim *a,uint8_t directions){
    uint8_t moving=directions&15;
    a->counter++;
    if(!moving){
        if(a->period>=a->counter)return;
        a->counter=0;
        uint8_t v=a->velocity-16;
        a->velocity=v<a->minimum?a->minimum:v;
        return;
    }
    if(a->period<a->counter){
        a->counter=0;
        uint8_t v=a->velocity+16;
        a->velocity=v>a->maximum?a->maximum:v;
    }
    uint8_t bits=READ(fractions+2*(a->velocity&15)+((a->counter>>3)&1));
    a->step=(a->velocity>>4)+((bits>>((a->counter+1)&7))&1);
    if(moving&1){uint8_t y=a->y-a->step;a->y=y>=192?0:y;}
    else if(moving&2){uint8_t y=a->y+a->step;a->y=y<128?y:128;}
    if(moving&4){uint8_t x=a->x-a->step;a->x=x<8?8:x;}
    else if(moving&8){uint16_t x=(uint16_t)a->x+a->step;a->x=x<240?x:240;}
}

static uint8_t clamp(int16_t n,uint8_t low,uint8_t high){
    return n<low?low:n>high?high:(uint8_t)n;
}
static int16_t delta(uint8_t n){return (n&128)?-(int16_t)(n&127):(n&127);}

void WolfInputDecode(WolfAim *a,uint16_t b,uint16_t motion,WolfInput *out){
    uint8_t actions=0;
    if(b&OW_MOUSE_SIGNATURE){
        /* period's high bit marks mouse mode; velocity/step retain signed
         * fractional motion as nonnegative remainders, even at slow speed.
         * The default minimum of 32 keeps the original 1:1 mouse response. */
        if(!(a->period&128)){a->period|=128;a->velocity=a->step=0;}
        int16_t dx=delta(motion)*a->minimum+a->velocity;
        int16_t dy=delta(motion>>8)*a->minimum+a->step;
        a->velocity=dx&31;a->step=dy&31;
        a->x=clamp((int16_t)a->x+(dx>>5),8,240);
        a->y=clamp((int16_t)a->y+(dy>>5),0,128);
        if(b&OW_MOUSE_LEFT)actions|=OW_FIRE;
        if(b&OW_MOUSE_RIGHT)actions|=OW_GRENADE;
        /* Release after half a second for pause, after one second for
         * Select. A two-second hold emits the separate network command.
         * counter is unused by mouse aiming; no additional SRAM is needed. */
        if(actions==3){
            if(a->counter<120&&++a->counter==120)actions|=OW_NETWORK;
        }else{
            if(a->counter>=30&&a->counter<60)actions|=OW_START;
            if(a->counter>=60&&a->counter<120)actions|=OW_SELECT;
            a->counter=0;
        }
    }else{
        if(a->period&128){a->period&=127;a->velocity=a->minimum;a->counter=a->step=0;}
        WolfAimPad(a,((b&OW_PAD_UP)?1:0)|((b&OW_PAD_DOWN)?2:0)|
                     ((b&OW_PAD_LEFT)?4:0)|((b&OW_PAD_RIGHT)?8:0));
        if(b&OW_PAD_B)actions|=OW_FIRE;
        if(b&OW_PAD_A)actions|=OW_GRENADE;
        if(b&OW_PAD_START)actions|=OW_START;
        if(b&OW_PAD_SELECT)actions|=OW_SELECT;
        if((actions&(OW_START|OW_SELECT))==(OW_START|OW_SELECT))actions=(actions&~(OW_START|OW_SELECT))|OW_NETWORK;
        if(b&512)actions|=OW_DEBUG_LIFE; /* SNES X */
        if(b&2)actions|=OW_DEBUG_STAGE; /* SNES Y */
    }
    *out=(WolfInput){a->x,a->y,actions,0};
}

#if defined(__AVR__) && !defined(WOLF_ASM)
#include <uzebox.h>
#include <util/delay.h>
static volatile uint8_t reset_players;
void WolfInputReset(uint8_t players){reset_players=players;}
/* Both ports are clocked together. Read 32 bits once per field; do not use
 * the stock single-selected-mouse cursor or consume deltas twice. */
void WolfInputPoll(WolfInput out[2]){
    /* First original sensitivity profile: minimum 2.0, maximum 5.5,
     * acceleration interval 9 ticks. The source comparison is strictly >8. */
    static WolfAim aim[2]={{96,64,32,0,0,32,88,8},{160,64,32,0,0,32,88,8}};
    uint8_t reset=reset_players;
    if(reset){
        reset_players=0;
        for(uint8_t p=0;p<2;p++)aim[p]=(WolfAim){(reset==2?p==1:p==0)?120:160,72,32,0,0,32,88,8};
    }
    uint16_t low[2]={0,0},high[2]={0,0};
    JOYPAD_OUT_PORT|=_BV(JOYPAD_LATCH_PIN);
    _delay_us(12);
    JOYPAD_OUT_PORT&=(uint8_t)~_BV(JOYPAD_LATCH_PIN);
    for(uint8_t i=0;i<32;i++){
        _delay_us(5);
        JOYPAD_OUT_PORT&=(uint8_t)~_BV(JOYPAD_CLOCK_PIN);
        uint8_t pins=JOYPAD_IN_PORT;
        for(uint8_t p=0;p<2;p++){
            uint8_t bit=!(pins&_BV(p?JOYPAD_DATA2_PIN:JOYPAD_DATA1_PIN));
            if(i<16)low[p]=(low[p]>>1)|((uint16_t)bit<<15);
            else high[p]=(high[p]<<1)|bit;
        }
        JOYPAD_OUT_PORT|=_BV(JOYPAD_CLOCK_PIN);
        _delay_us(5);
        /* Pads are complete after sixteen bits. A mouse on either port
         * requests the remaining motion word for both ports. */
        if(i==15&&!((low[0]|low[1])&OW_MOUSE_SIGNATURE))break;
    }
    wolf_mouse_ports=((low[0]&OW_MOUSE_SIGNATURE)?1:0)|((low[1]&OW_MOUSE_SIGNATURE)?2:0);
    for(uint8_t p=0;p<2;p++){
        uint8_t setting=(wolf_aim_speed>>(p*3))&7;
        WolfInputProfile(aim+p,setting);WolfInputDecode(aim+p,low[p],high[p],out+p);
        out[p].reserved=setting+1;
    }
}
#endif
