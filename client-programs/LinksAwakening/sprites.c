/* Live SPI framebuffer / whole-tile compositor stress test. */
#include <uzebox.h>
#include <avr/pgmspace.h>
#include <spiram.h>
#include <petitfatfs/pff.h>
#include <string.h>
#include "audio.h"
#include "default/sprites/fixture.h"
#define CAPACITY 64
#define FRAMEBUFFER 0x2000
volatile u8 live_enabled,live_busy,live_missed,live_error,live_room,live_count,live_peak;
volatile u16 live_frames,live_updates;
volatile u8 live_pause;
u8 attributes[320], references[320], pixels[CAPACITY][32], sprite[128];
u16 cells[CAPACITY];
u8 positions[6][2];
extern u8 live_palette[128];
static FATFS fs;
static u16 background;
static u8 previous_count;
extern const u8 expand_pair[] PROGMEM;
extern void ExpandTile(const u8 *src,u8 *dst,const u8 *table);
extern void BlitRow(const u8 *src,u8 *dst,u8 source_pixel,u8 dest_pixel,u8 count);

static u8 Init(void){
    u8 buffer[64];UINT got;u32 offset=0;
    if(pf_mount(&fs)!=FR_OK)return 1;
    if(SpiRamInitGetSize()<2)return 2;
    if(pf_open("BENCH.DAT")!=FR_OK || fs.fsize!=65664UL)return 3;
    while(offset<fs.fsize){
        if(pf_read(buffer,64,&got)!=FR_OK || got!=64)return 4;
        SpiRamWriteFrom(offset>>16,(u16)offset,buffer,64);offset+=64;
    }
    SpiRamReadInto(1,0,sprite,128);return 0;
}
static void Fetch(u8 slot,u16 cell){
    u8 raw[16];
    SpiRamReadInto(0,background+(u16)references[cell]*16,raw,16);
    const u8 *table=expand_pair+((attributes[cell]&128)?16:0);
    ExpandTile(raw,pixels[slot],table);
}
static u8 Cache(u16 cell){
    u8 slot=vram[cell];
    if(slot!=255){slot&=127;vram[cell]=slot;return slot;}
    slot=live_count;if(slot==CAPACITY){live_error=5;return 255;}
    cells[slot]=cell;vram[cell]=slot;Fetch(slot,cell);live_count=slot+1;return slot;
}
static void Draw(u8 sx,u8 sy){
    for(u8 ty=sy/8;ty<=(sy+15)/8;++ty)for(u8 tx=sx/8;tx<=(sx+15)/8;++tx){
        u8 slot=Cache((u16)ty*20+tx);if(slot==255)return;
        u8 left=tx*8,right=left+8,top=ty*8,bottom=top+8;
        if(left<sx)left=sx;if(right>sx+16)right=sx+16;
        if(top<sy)top=sy;if(bottom>sy+16)bottom=sy+16;
        for(u8 y=top;y<bottom;++y){
            const u8 *src=sprite+(u16)(y-sy)*8;
            BlitRow(src,pixels[slot]+(y&7)*4,left-sx,left&7,right-left);
        }
    }
}
static void Flush(void){
    u8 row[80];
    for(u8 ty=0;ty<16;++ty){
        u16 base=(u16)ty*20;
        for(u8 x=0;x<20;){
            if(vram[base+x]==255){++x;continue;}
            u8 first=x;
            while(x<20 && vram[base+x]!=255)++x;
            u8 length=(x-first)*4;
            for(u8 y=0;y<8;++y){
                u8 *p=row;
                for(u8 tx=first;tx<x;++tx){
                    u8 *src=pixels[vram[base+tx]&127]+y*4;
                    *p++=*src++;*p++=*src++;*p++=*src++;*p++=*src;
                }
                SpiRamWriteFrom(1,FRAMEBUFFER+((u16)ty*8+y)*80+first*4,row,length);
            }
        }
    }
}
static void LoadRoom(void){
    live_enabled=0;
    u16 base=(u16)live_room*16384;
    background=base+pgm_read_word(&sections[live_room][0]);
    u16 maps=base+pgm_read_word(&sections[live_room][1]);
    for(u16 cell=0;cell<320;++cell){
        u16 ref=SpiRamReadU16(0,maps+cell*2);references[cell]=ref/16;
    }
    SpiRamReadInto(0,base+pgm_read_word(&sections[live_room][2]),attributes,320);
    u8 palette[32];SpiRamReadInto(0,base+pgm_read_word(&sections[live_room][4]),palette,32);
    for(u8 p=0;p<8;++p)for(u8 c=0;c<16;++c)
        live_palette[p*16+c]=(c>=4 && c<8)?pgm_read_byte(link_palette+c-4):palette[p*4+(c&3)];
    memset(vram,255,320);
    for(u8 ty=0;ty<16;++ty){
        live_count=0;
        for(u8 x=0;x<20;++x)Cache((u16)ty*20+x);
        Flush();memset(vram,255,320);
    }
    live_count=0;previous_count=0;
}
static u8 Bounce(u16 frame,u8 phase,u8 range){u8 p=(frame+phase)%(range*2);return p>range?range*2-p:p;}
int main(void){
    GbAudioReset();
    memset(vram,0,VRAM_SIZE);memset(ram_tiles,0,VM14_TILE_BYTES);
    live_error=Init();if(live_error)for(;;)WaitVsync(1);
    positions[0][0]=12;positions[0][1]=12;LoadRoom();u16 previous_buttons=0,animation_frame=0;
    for(;;){
        ClearVsyncFlag();WaitVsync(1);live_busy=1;
        u16 buttons=ReadJoypad(0);
        if((buttons&BTN_B) && !(previous_buttons&BTN_B))live_pause^=1;
        if((buttons&BTN_A) && !(previous_buttons&BTN_A)){
            live_room=(live_room+1)%4;LoadRoom();
        }
        previous_buttons=buttons;
        if(buttons&BTN_LEFT && positions[0][0])--positions[0][0];
        if(buttons&BTN_RIGHT && positions[0][0]<144)++positions[0][0];
        if(buttons&BTN_UP && positions[0][1])--positions[0][1];
        if(buttons&BTN_DOWN && positions[0][1]<112)++positions[0][1];
        live_count=0;
        for(u8 i=0;i<previous_count;++i){u16 cell=cells[i];u8 slot=Cache(cell);vram[cell]=slot|128;}
        for(u8 i=1;i<6 && !live_pause;++i){
            positions[i][0]=4+(i%3)*48+Bounce(animation_frame,i*3,23);
            positions[i][1]=4+(i/3)*64+Bounce(animation_frame,i*5,23);
        }
        if(!live_pause)++animation_frame;
        for(u8 i=0;i<6;++i)Draw(positions[i][0],positions[i][1]);
        if(live_count>live_peak)live_peak=live_count;
        Flush();
        previous_count=0;
        for(u8 i=0;i<live_count;++i){u16 cell=cells[i];if(!(vram[cell]&128))cells[previous_count++]=cell;vram[cell]=255;}
        ++live_updates;live_busy=0;live_enabled=1;
    }
}
