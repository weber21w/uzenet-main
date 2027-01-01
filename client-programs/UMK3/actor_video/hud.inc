/* GPL-3.0-or-later. Adapted from SFA2/fifo_display/main.c HudPixel/HudRow.
 * Six fill rows plus a border; mirrored depletion, no super meter. */
static u8 hud_health[2],buffer_health[2][2],hud_dirty;
static u8 hud_round,buffer_round[2],buffer_timer[2];
#include "timer_font.h"
#include "hud_bar_assets.h"
static void HudPixel(u8 x,u8 color){
    if(x&1)row[x/2]=(row[x/2]&0xf0)|color;
    else row[x/2]=(row[x/2]&15)|(color<<4);
}
/* Even body origin, width in packed bytes; flags: mirror1, border2, empty15=4. */
static __attribute__((noinline)) void HudBar(u8 left,u8 width,u8 filled,u8 flags){
    u8 *p=row+left/2;
    p[-1]=(p[-1]&240)|1;p[width]=(p[width]&15)|16;
    memset(p,flags&2?17:flags&4?255:0,width);
    if(flags&2)return;
    if(filled>62)filled=62;
    u16 address=MK_HUD_BAR_OFFSET+(u16)filled*31;
    (flags&1?WalkSpiBlitMirror:WalkSpiBlit)(MK_HUD_BAR_BANK,address,p,width);
}
static void HudRow(void){
    /* Dedicated opaque status rows, as in SFA2: no stage SPI reads. */
    memset(row,0xff,sizeof row);
    u8 flags=line==2||line==9?2:0;
    for(u8 i=0;i<2;i++)HudBar(i?94:4,31,(u16)hud_health[i]*62/100,flags|i);
    if(line>=4&&line<=7)for(u8 i=0;i<2;i++)for(u8 win=0;win<((hud_round>>(i*2))&3)&&win<2;win++){
        u8 x=i?90-win*3:68+win*3;HudPixel(x,2);HudPixel(x+1,2);
    }
    for(u8 x=74;x<=85;x++)HudPixel(x,15);
    for(u8 digit=0;digit<2;digit++){
        u8 n=digit?draw_timer%10:draw_timer/10;
        u8 bit=(line-2)*5,font[2];Read(MK_TIMER_BITS+(u8)(n*5)+(bit>>3),font,2);
        u8 bits=((u16)font[1]*256U+font[0])>>(bit&7);
        for(u8 x=0;x<5;x++)if(bits&(16>>x))HudPixel(75+digit*6+x,1);
    }
    SpiRamWriteFrom(back,(u16)line*80,row,80);
}
static void HudRunRow(void){
    memset(row,0xff,sizeof row);
    if(line>=11&&line<=13)for(u8 i=0;i<2;i++)
        HudBar(i?132:4,12,draw_stamina[i]/2,4|i|(line!=12?2:0));
    SpiRamWriteFrom(back,(u16)line*80,row,80);
}
