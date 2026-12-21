/* Whole-tile SPI compositor microbenchmark. Blank video resumes after each
 * measured frame; host reconstructs captures. This is NOT live scanout. */
#include <uzebox.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <spiram.h>
#include <petitfatfs/pff.h>
#include <string.h>
#define CAPACITY 56
#include "../default/tilebench/fixture.h"
volatile u8 bench_ready,bench_request,bench_error,bench_room;
volatile u8 bench_overlap;
volatile u16 bench_frame,bench_fetch_ticks,bench_expand_ticks;
volatile u32 bench_ticks;
static u16 last_tick;
static u32 elapsed;
volatile u8 bench_count;
u8 bench_tiles[CAPACITY][32];
u16 bench_cells[CAPACITY], original[CAPACITY], references[320];
u8 attributes[320], sprite[128];
u8 bench_positions[6][2];
static FATFS fs;
static u16 background;
static const u8 expand_pair[32] PROGMEM={
    0x00,0x01,0x02,0x03,0x10,0x11,0x12,0x13,
    0x20,0x21,0x22,0x23,0x30,0x31,0x32,0x33,
    0x00,0x09,0x0A,0x0B,0x90,0x99,0x9A,0x9B,
    0xA0,0xA9,0xAA,0xAB,0xB0,0xB9,0xBA,0xBB
};
/* Sample at every destination tile and actor: each interval is far shorter
 * than 65536 cycles, including an SPI fetch. CUzeBox has no Timer1 prescaler. */
static void Tick(void){u16 now=TCNT1;elapsed+=(u16)(now-last_tick);last_tick=now;}

static u8 Init(void){
    u8 buffer[64]; UINT got; u32 offset=0;
    if(pf_mount(&fs)!=FR_OK) return 1;
    if(SpiRamInitGetSize()<2) return 2;
    if(pf_open("BENCH.DAT")!=FR_OK || fs.fsize!=65664UL) return 3;
    while(offset<fs.fsize){
        if(pf_read(buffer,64,&got)!=FR_OK || got!=64) return 4;
        SpiRamWriteFrom(offset>>16,(u16)offset,buffer,64); offset+=64;
    }
    return 0;
}
static void LoadRoom(u8 room){
    bench_count=0;
    u16 base=(u16)room*16384;
    background=base+pgm_read_word(&sections[room][0]);
    SpiRamReadInto(0,base+pgm_read_word(&sections[room][1]),references,640);
    SpiRamReadInto(0,base+pgm_read_word(&sections[room][2]),attributes,320);
}
static u8 Cache(u16 cell){
    Tick();
    u16 ref=references[cell];
    if(ref&0x8000) return ref&255;
    u8 slot=bench_count;
    if(slot==CAPACITY){bench_error=5;return 255;}
    u8 raw[16]; u16 start=TCNT1;
    SpiRamReadInto(0,background+ref,raw,16);
    bench_fetch_ticks+=(u16)(TCNT1-start);
    start=TCNT1;
    u8 priority=(attributes[cell]&128)?16:0;
    u8 *output=bench_tiles[slot];
    for(u8 i=0;i<16;++i){
        u8 b=raw[i];
        *output++=pgm_read_byte(expand_pair+priority+(b>>4));
        *output++=pgm_read_byte(expand_pair+priority+(b&15));
    }
    bench_expand_ticks+=(u16)(TCNT1-start);
    original[slot]=ref;bench_cells[slot]=cell;
    references[cell]=0x8000|slot;bench_count=slot+1;
    return slot;
}
static void Draw(u8 sx,u8 sy){
    for(u8 ty=sy/8;ty<=(sy+15)/8;++ty){
        for(u8 tx=sx/8;tx<=(sx+15)/8;++tx){
            u16 cell=(u16)ty*20+tx;
            u8 slot=Cache(cell);if(slot==255)return;
            u8 left=tx*8,right=left+8,top=ty*8,bottom=top+8;
            if(left<sx)left=sx;if(right>sx+16)right=sx+16;
            if(top<sy)top=sy;if(bottom>sy+16)bottom=sy+16;
            for(u8 y=top;y<bottom;++y){
                const u8 *src=sprite+(u16)(y-sy)*8;
                u8 *dst=bench_tiles[slot]+(y&7)*4;
                for(u8 x=left;x<right;++x){
                    u8 px=x-sx,b=src[px>>1];
                    u8 color=(px&1)?b&15:b>>4;
                    if(!color)continue;
                    u8 *p=dst+((x&7)>>1),old=*p;
                    u8 previous=(x&1)?old&15:old>>4;
                    if(previous&8)continue;
                    color+=4;
                    *p=(x&1)?(old&240)|color:(old&15)|(color<<4);
                }
            }
        }
    }
}
static u8 Bounce(u16 frame,u8 phase,u8 range){
    u8 p=(frame+phase)%(range*2);return p>range?range*2-p:p;
}
int main(void){
    memset(vram,0,VRAM_SIZE);memset(ram_tiles,0,VM14_TILE_BYTES);
    bench_error=Init();u8 loaded=255;
    bench_ready=1;
    for(;;){
        WaitVsync(1);if(!bench_request || bench_error)continue;
        bench_ready=0;
        if(bench_room>3){bench_error=6;bench_ready=1;continue;}
        if(loaded!=bench_room){LoadRoom(bench_room);loaded=bench_room;}
        u8 saved=SREG;cli();
        u8 a=TCCR1A,b=TCCR1B;u16 counter=TCNT1;
        TCCR1B=0;TCCR1A=0;TCNT1=0;TIFR1=_BV(TOV1);TCCR1B=_BV(CS10);
        last_tick=0;elapsed=0;
        /* Restore previous mappings and refresh sprite data inside the budget. */
        for(u8 i=0;i<bench_count;++i)references[bench_cells[i]]=original[i];
        bench_count=0;bench_fetch_ticks=0;bench_expand_ticks=0;
        SpiRamReadInto(1,0,sprite,128);
        for(u8 i=0;i<6;++i){
            u8 x=4+(i%3)*48+Bounce(bench_frame,i*3,23);
            u8 y=4+(i/3)*64+Bounce(bench_frame,i*5,23);
            if(bench_overlap){x=64+i+Bounce(bench_frame,0,7);y=60+i;}
            bench_positions[i][0]=x;bench_positions[i][1]=y;Draw(x,y);
            Tick();
        }
        Tick();bench_ticks=elapsed;
        TCCR1B=0;TCCR1A=a;TCNT1=counter;TCCR1B=b;
        TIFR1=_BV(TOV1)|_BV(OCF1A)|_BV(OCF1B);SREG=saved;
        bench_request=0;bench_ready=1;
    }
}
