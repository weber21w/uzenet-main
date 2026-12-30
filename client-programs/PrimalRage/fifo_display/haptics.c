#include <uzebox.h>
#include <avr/pgmspace.h>
#include "game.h"
#include "network.h"
#include "haptics.h"

#ifdef PRIMAL_RAGE
/* Legacy CUzeBox treats the haptic preamble as a keyboard handshake and
 * redirects keyboard input away from the SNES pads. Keep pad input active. */
void HapticEvent(u8 fighter,u8 sound){(void)fighter;(void)sound;}
void HapticStop(void){}
void HapticTick(void){}
#else
static volatile u8 request[2];
static u8 remaining[2]={1,1};
/* Upper bits select motors; lower bits are video frames. */
static const u8 pulses[] PROGMEM={0,0x44,0x47,0xca,0xca,0x83,0x83,0x83,0,0,0,0x44};
__attribute__((noinline)) void HapticEvent(u8 fighter,u8 sound){
#if SFA2_NET
    if(network.phase){if(fighter!=network.seat)return;fighter=0;}
    else
#endif
    if(!game_mode&&fighter)return;
    if(sound<sizeof pulses){u8 pulse=pgm_read_byte(pulses+sound);if(pulse)request[fighter]=pulse;}
}
__attribute__((noinline)) void HapticStop(void){request[0]=request[1]=1;}
/* Called after controller sampling in the vertical-blank callback. */
__attribute__((noinline)) void HapticTick(void){
    for(u8 i=0;i<2;i++){
        u8 pulse=request[i];
        if(pulse){request[i]=0;remaining[i]=pulse&63;}
        else if(!remaining[i]||--remaining[i])continue;
        u8 payload=0x40|(i<<3)|((pulse>>6)<<1);
#ifdef __AVR__
        PORTA&=~_BV(3);PORTA|=_BV(2);
        asm volatile("lpm\n\tlpm\n\tlpm\n\tlpm" ::: "r0");
        PORTA&=~_BV(2);PORTA|=_BV(3);
        asm volatile("lpm\n\tlpm\n\tlpm\n\tlpm" ::: "r0");
        for(u8 bit=0;bit<16;bit++){
            if(payload&128)PORTA|=_BV(2);else PORTA&=~_BV(2);
            PORTA&=~_BV(3);
            asm volatile("lpm" ::: "r0");
            PORTA|=_BV(3);payload<<=1;
            if(bit==7)payload=1;
        }
        PORTA&=~_BV(2); /* Release latch before the next controller sample. */
#else
        extern void HapticWire(u8 payload);
        HapticWire(payload);
#endif
    }
}
#endif
