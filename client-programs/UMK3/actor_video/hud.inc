/* GPL-3.0-or-later. Adapted from SFA2/fifo_display/main.c HudPixel/HudRow.
 * Six fill rows plus a border; mirrored depletion, no super meter. */
static u8 hud_health[2],buffer_health[2][2],hud_dirty;
static u8 hud_round,buffer_round[2],buffer_timer[2];
#include "timer_font.h"
static void HudPixel(u8 x,u8 color){
    if(x&1)row[x/2]=(row[x/2]&0xf0)|color;
    else row[x/2]=(row[x/2]&15)|(color<<4);
}
static void HudRow(void){
    /* Dedicated opaque status rows, as in SFA2: no stage SPI reads. */
    memset(row,0xff,sizeof row);
    for(u8 i=0;i<2;i++){
        u8 left=i?94:4,filled=(u16)hud_health[i]*62/100;
        for(u8 j=0;j<64;j++){
            u8 border=line==2||line==9||j==0||j==63;
            u8 distance=i?62-j:j-1;
            HudPixel(left-1+j,border?1:distance<filled?2:0);
        }
    }
    if(line>=4&&line<=7)for(u8 i=0;i<2;i++)for(u8 win=0;win<((hud_round>>(i*2))&3)&&win<2;win++){
        u8 x=i?90-win*3:68+win*3;HudPixel(x,2);HudPixel(x+1,2);
    }
    for(u8 x=74;x<=85;x++)HudPixel(x,15);
    for(u8 digit=0;digit<2;digit++){
        u8 n=digit?draw_timer%10:draw_timer/10,bits=pgm_read_byte(&mk_timer_digits[n][line-2]);
        for(u8 x=0;x<5;x++)if(bits&(16>>x))HudPixel(75+digit*6+x,1);
    }
    SpiRamWriteFrom(back,(u16)line*80,row,80);
}
static void HudRunRow(void){
    memset(row,0xff,sizeof row);
    if(line>=11&&line<=13)for(u8 i=0;i<2;i++){
        u8 left=i?131:3,filled=draw_stamina[i]/2;
        for(u8 j=0;j<26;j++){
            u8 border=line!=12||j==0||j==25;
            u8 distance=i?24-j:j-1;
            HudPixel(left+j,border?1:distance<filled?2:15);
        }
    }
    SpiRamWriteFrom(back,(u16)line*80,row,80);
}
