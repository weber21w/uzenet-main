/* Mode 74 feasibility probe: native flash background + native RAM sprites.
 * This deliberately does not claim to implement Qbert gameplay or Uzenet.
 * Their real struct sizes are reserved to expose the available memory budget. */
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <string.h>
#include <uzebox.h>
#include "../Qbert.h"
#include "../network/QbertNet.h"
#include "assets.h"
const u8 qbert_rom_identity[] __attribute__((used,section(".uzromid")))="UZROMID1QBERTM74";
volatile QbertGame probe_game_state;
volatile QbertNetwork probe_network_state;
volatile u16 probe_frames;
volatile u8 probe_peak_tiles,probe_error;
volatile u8 probe_x[2]={45,72},probe_y[2]={29,45};
volatile u8 probe_animate=1;
static u8 rows[159];
void ProbeDrawStarted(void) __attribute__((noinline));
void ProbeDrawStarted(void){__asm__ __volatile__("" ::: "memory");}
void ProbePresented(void) __attribute__((noinline));
void ProbePresented(void){__asm__ __volatile__("" ::: "memory");}
static void Actor(u8 player,u8 x,u8 y){
    for(u8 ty=0;ty<2;ty++)for(u8 tx=0;tx<2;tx++)
        M74_BlitSprite(PROBE_SPRITES+(u16)player*128+(ty*2+tx)*32,x+tx*8+16,y+ty*8+8,0);
    for(u8 yy=0;yy<16;yy++){
        u16 black=pgm_read_word((const u16 *)(PROBE_BLACK+(u16)player*32+yy*2));
        for(u8 xx=0;xx<16;xx++,black>>=1)if(black&1)M74_PutPixel(0,x+xx+16,y+yy+8,0);
    }
}
int main(void){
    /* Kernel init keeps all mixer volumes zero; this probe is silent. */
    probe_game_state.frame=0;probe_network_state.error=0;
    u8 at=2,previous=0;rows[0]=rows[1]=0;
    for(u8 physical=1;physical<180;physical++){
        u8 logical=(u16)physical*128/180;
        if(logical!=previous+1){rows[at++]=physical;rows[at++]=logical;rows[at++]=0;}
        previous=logical;
    }
    rows[at]=255;
    m74_config=0;m74_rows=(u16)rows;m74_tdesc=0x8020;m74_tidx=0x8050;
    m74_rtmax=24;
    for(;;){
        WaitVsync(2);
        ProbeDrawStarted();
        memcpy_P((void *)M74_VRAM_OFF,(const void *)PROBE_MAP,18*16);
        M74_ResReset();
        if(probe_animate){u8 p=(probe_frames>>1)&31;probe_x[0]=38+p;probe_x[1]=82-p;}
        Actor(0,probe_x[0],probe_y[0]);Actor(1,probe_x[1],probe_y[1]);
        u8 count=0;
        for(u16 i=0;i<18*16;i++)if(((u8 *)M74_VRAM_OFF)[i]>=192)count++;
        if(count>probe_peak_tiles)probe_peak_tiles=count;
        if(count>=24)probe_error=1;
        probe_frames++;probe_game_state.frame++;
        m74_config=M74_CFG_ENABLE;
        ProbePresented();
    }
}
