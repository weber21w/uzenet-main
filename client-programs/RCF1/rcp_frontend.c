#include <avr/pgmspace.h>
#include <string.h>
#include "rcp_frontend.h"
#include "rcproam_spimap.h"
#include "rcproam_spivram_mode.h"
#include "videoModeRcProAm/videoMode.h"
#include "assets/gui_bank.h"
#include "rcp_tracks.h"
#include "rcp_series.h"
#include "assets/menu_assets.h"

__attribute__((noinline,noclone)) void RcpUiNumber(uint8_t *p,uint16_t value,uint8_t digits,uint8_t base){
    do{ p[--digits]=(uint8_t)(base+value%10u); value/=10u; }while(digits);
}
#define number(p,v,n) RcpUiNumber(p,v,n,128u+RCP_MENU_DIGIT)
static uint8_t menu_page(const RcpFrontend *u){
    if(u->screen==RCP_UI_SETUP)return (uint8_t)(1u+u->mode+4u*u->difficulty+12u*u->camera+36u*((u->track&64u)!=0));
    if(u->screen==RCP_UI_CAR)return (uint8_t)(75u+((u->track&64u)!=0)+2u*((rcp_series.ready>>rcp_series.local)&1u));
    if(u->screen==RCP_UI_WAIT){
        if(u->cursor==1u)return 81u;
        if(u->cursor==2u)return 73u;
        return u->cursor? (uint8_t)(81u+u->cursor):83u;
    }
    if(u->screen==RCP_UI_ERROR)return 74u;
    if(u->screen>=RCP_UI_PAUSE)return u->screen==RCP_UI_POSTMENU?82u:79u;
    return 0;
}
/* Same atlas and row-head tiles remain live. Touch only changed menu fields;
 * none of these writes reaches columns 0/1 cached by the raster. */
__attribute__((noinline)) void RcpFrontendUpdate(const RcpFrontend *u){
    uint8_t row[32],page=menu_page(u);
    if((u->dirty&RCP_UI_DIRTY_CURSOR) && (u->screen==RCP_UI_TITLE || u->screen==RCP_UI_SETUP || u->screen>=RCP_UI_CAR)){
        uint8_t count=u->screen==RCP_UI_SETUP?4u:u->screen==RCP_UI_CAR?3u:2u;
        for(uint8_t i=0;i<count;i++){
            uint8_t tile=i==u->cursor?3u:0u;
            uint8_t y=u->screen==RCP_UI_TITLE?(uint8_t)(9u+3u*i):u->screen>=RCP_UI_PAUSE?(uint8_t)(9u+8u*i):(uint8_t)(6u+4u*i);
            uint8_t x=u->screen==RCP_UI_TITLE || u->screen>=RCP_UI_PAUSE?8u:2u;
            RcpSpiWrite(0x4800UL+(uint16_t)y*32u+x,1,&tile);
        }
    }
    if(u->screen==RCP_UI_CAR){
        uint8_t car=rcp_series.local;
        if(u->dirty&RCP_UI_DIRTY_DATA){
            if(u->track&RCP_GP_FLAG){
                number(row,(uint8_t)((u->track&63u)+1u),2);RcpSpiWrite(0x4828UL,2,row);
                number(row,(uint8_t)(rcp_series.round+1u),1);RcpSpiWrite(0x4830UL,1,row);
            }
            number(row,rcp_series.credit[car],3);RcpSpiWrite(0x488cUL,3,row);
            for(uint8_t stat=0;stat<3;stat++){
                uint8_t level=RcpSeriesLevel(car,stat);
                for(uint8_t x=0;x<5;x++)row[x]=(uint8_t)(x<=level?158u:159u);
                RcpSpiWrite(0x48f1UL+(uint16_t)stat*128u,5,row);
            }
            RcpSpiRead(RCP_MENU_LAYOUT_SPI+(uint32_t)page*800u+22u*32u+4u,10,row);
            RcpSpiWrite(0x4ac4UL,10,row);
        }
        RcpSpiRead(RCP_MENU_LAYOUT_SPI+(uint32_t)page*800u+18u*32u+11u,3,row);
        uint8_t cost=RcpSeriesCost(car,u->cursor);
        if(cost){number(row,cost,2);row[2]=0;}
        RcpSpiWrite(0x4a4bUL,3,row);
    }else if(u->screen==RCP_UI_SETUP && (u->dirty&RCP_UI_DIRTY_DATA)){
        for(uint8_t y=6;y<=18;y+=4){
            RcpSpiRead(RCP_MENU_LAYOUT_SPI+(uint32_t)page*800u+(uint16_t)y*32u+13u,10,row);
            RcpSpiWrite(0x4800UL+(uint16_t)y*32u+13u,10,row);
        }
    }else if(u->screen==RCP_UI_WAIT && (u->dirty&RCP_UI_DIRTY_DATA)){
        for(uint8_t y=9;y<=19;y+=(y==9?6u:4u)){
            RcpSpiRead(RCP_MENU_LAYOUT_SPI+(uint32_t)page*800u+(uint16_t)y*32u+2u,26,row);
            RcpSpiWrite(0x4800UL+(uint16_t)y*32u+2u,26,row);
        }
    }
}
void RcpFrontendDraw(const RcpFrontend *u){
    uint8_t row[32],group=0,page=menu_page(u);
    uint8_t preview=(uint8_t)(u->screen==RCP_UI_PREVIEW),gp=(uint8_t)((u->track&64u)!=0);
    rcproam_vm_analysis=1;
    rcproam_vm_band_addr=0x4800u; rcproam_vm_band_stride=32;
    rcproam_vm_band_rows=25; rcproam_vm_band_sprites=1; rcproam_vm_hud_active=0;
    rcproam_vm_ram_tile_used=0;
    if(!preview){
        if(u->screen>=RCP_UI_PAUSE)group=4;
        else if(u->screen==RCP_UI_SETUP)group=1;
        else if(u->screen==RCP_UI_CAR)group=3;
        else if(u->screen==RCP_UI_WAIT || u->screen==RCP_UI_ERROR)group=2;
    }
    RcpSpiRead(preview?rcp_track_base+RCP_OVERVIEW_ART:RCP_MENU_ART_SPI+(uint16_t)group*2048u,2048u,rcproam_vm_ram_tiles);
    for(uint8_t y=0;y<25;y++){
        RcpSpiRead((preview?rcp_track_base+RCP_OVERVIEW_LAYOUT:RCP_MENU_LAYOUT_SPI+(uint32_t)page*800u)+(uint16_t)y*32u,32u,row);
        if(preview && gp && y==1u){ row[11]=152;row[12]=153;row[14]=(uint8_t)(155u+(u->track&63u)); }
        RcpSpiWrite(0x4800UL+(uint16_t)y*32u,32u,row); RcpFrontendPump();
    }
    if(!preview){RcpFrontend view=*u;view.dirty=RCP_UI_DIRTY_CURSOR|RCP_UI_DIRTY_DATA;RcpFrontendUpdate(&view);}
    rcproam_vm_overlay_first_row=rcproam_vm_overlay_row_count=0;
}
