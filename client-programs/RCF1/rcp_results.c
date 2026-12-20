#include "rcp_results.h"
#include "rcp_race_feedback.h"
#include "rcproam_spivram_mode.h"
#include "rcproam_spimap.h"
#include "videoModeRcProAm/videoMode.h"
#include "assets/results_assets.h"
#include "assets/menu_assets.h"
#include "rcp_series.h"
#include "rcp_names.h"
#include "rcp_frontend.h"
#include <string.h>
const uint8_t rcp_results_tiles[6] PROGMEM __attribute__((aligned(8)))={
#include "assets/results_tiles.inc"
};
void RcpResultsStart(RcpResults *r){
    r->clock=r->deadline=0; r->done=r->complete=r->estimated=0;
    memset(r->start,0,sizeof(r->start));
    memset(r->best,255,sizeof(r->best)); memset(r->lap,0,sizeof(r->lap)+sizeof(r->place));
}
__attribute__((noinline)) uint8_t RcpResultsAward(const RcpResults *r,uint8_t car){
    uint8_t pos=r->place[car];
    return pos==1?10u:(uint8_t)((5u-pos)*2u);
}
uint8_t RcpResultsStep(RcpResults *r,const RcpProgress *p,const uint8_t *order,uint8_t humans){
    if(r->complete) return 1;
    if(humans&128u){r->estimated|=128u;humans&=15u;}
    if(r->clock<65535u) r->clock++;
    uint8_t count=0;
    for(uint8_t k=0;k<4;k++) if(r->done&(1u<<k)) count++;
    for(uint8_t k=0;k<4;k++){
        uint8_t i=order[k];
        if(p[i].lap<=r->lap[i] || (r->done&(1u<<i))) continue;
        if(p[i].lap>1u){
            uint16_t lap=(uint16_t)(r->clock-r->start[i]);
            if(lap<r->best[i]) r->best[i]=lap;
        }
        r->lap[i]=p[i].lap; r->start[i]=r->clock;
        if(p[i].lap>RCP_RACE_LAPS){
            r->total[i]=r->clock; r->place[i]=++count; r->done|=(uint8_t)(1u<<i);
        }
    }
    if(!r->deadline && (r->done&humans)) r->deadline=r->clock>47535u?65535u:(uint16_t)(r->clock+18000u);
    if(r->done!=15u && (!r->deadline || r->clock<r->deadline)) return 0;
    RcpResultsFinish(r,order); return 1;
}
void RcpResultsFinish(RcpResults *r,const uint8_t *order){
    if(r->complete) return;
    uint8_t count=0;
    uint16_t last=r->clock;
    uint8_t random=(uint8_t)(r->clock^(r->clock>>8));
    for(uint8_t i=0;i<4;i++) if(r->place[i]) count++;
    for(uint8_t k=0;k<4;k++){
        uint8_t i=order[k];
        if(!r->place[i]){
            r->place[i]=++count;
            random=(uint8_t)(random*65u+17u);
            uint16_t gap=(uint16_t)(180u+random);
            last=last>65535u-gap?65535u:(uint16_t)(last+gap);
            r->total[i]=last; r->estimated|=(uint8_t)(1u<<i);
        }
    }
    if(r->estimated&128u){
        r->estimated&=15u;
        for(uint8_t i=0;i<4;i++){
            r->place[i]=1;
            for(uint8_t j=0;j<4;j++)if(r->total[j]<r->total[i] ||
                (r->total[j]==r->total[i] && j<i))r->place[i]++;
        }
    }
    for(uint8_t i=0;i<4;i++){
        uint8_t add=RcpResultsAward(r,i);
        r->points[i]=r->points[i]>65535u-add?65535u:(uint16_t)(r->points[i]+add);
    }
    r->complete=1;
}
#define number(p,v,n) RcpUiNumber(p,v,n,128u+RCP_RESULTS_DIGIT)
static __attribute__((noinline)) void time_text(uint8_t *out,uint16_t frames){
    if(!frames){ for(uint8_t k=0;k<8;k++) out[k]=(k==2 || k==5)?0u:159u; return; }
    uint16_t seconds=frames/60u;
    number(out,seconds/60u,2); out[2]=0;
    number(out+3,seconds%60u,2); out[5]=0;
    number(out+6,(uint16_t)((frames%60u)*100u/60u),2);
}
static void driver_names(void){
    uint8_t row[32],keys[24],count=0;
    for(uint8_t y=0;y<25;y++){
        RcpSpiRead(RCP_NAME_LAYOUT_SOURCE_SPI+(uint16_t)y*32u,32,row);
        RcpSpiWrite(RCP_NAMES_LAYOUT_SPI+(uint16_t)y*32u,32,row);
    }
    for(uint8_t car=0;car<4;car++){
        uint8_t text[8],tiles[6];RcpSpiRead(RCP_NAMES_SPI+(uint16_t)car*8u,8,text);
        if(!(human_mask&(1u<<car)))memcpy_P(text,PSTR("CPU   "),6);
        else if(text[0]<'0' || text[0]>'Z')memcpy_P(text,PSTR("PLAYER"),6);
        for(uint8_t i=0;i<6;i++){
            uint8_t c=text[i];tiles[i]=0;
            if(!((c>='A' && c<='Z') || (c>='0' && c<='9')))continue;
            uint8_t slot=0;while(slot<count && keys[slot]!=c)slot++;
            if(slot==count){
                keys[count++]=c;uint8_t glyph=c>='A'?(uint8_t)(c-'A'):(uint8_t)(c-'0'+26u);
                RcpSpiRead(RCP_NAME_FONT_SPI+(uint16_t)glyph*64u,64,rcproam_vm_ram_tiles+(uint16_t)slot*64u);
            }
            tiles[i]=128u+slot;
        }
        RcpSpiWrite(RCP_NAMES_LAYOUT_SPI+(uint16_t)(4u+5u*car)*32u+10u,6,tiles);
    }
}
void RcpAnalysisDraw(const RcpResults *r,uint8_t phase,uint8_t first){
    uint8_t drivers=(uint8_t)(ui.mode==RCP_MODE_NET && ui.cursor);
    if(first){
        RcProAmVmSetReady(0);
        rcproam_vm_analysis=1; rcproam_vm_hud_active=0;
        rcproam_vm_band_rows=25; rcproam_vm_band_sprites=1;
        rcproam_vm_band_addr=0x4800; rcproam_vm_band_stride=32;
        RcProAmVmSetCamera(0,0); RcProAmVmSetFlashTilesBase((uint16_t)(uintptr_t)rcp_results_tiles);
        RcpSpiRead(RCP_RESULTS_ART_SPI,32u*64u,rcproam_vm_ram_tiles);
        if(drivers)driver_names();
    }
    /* Only checker seams change pixels; card and font tiles stay fixed. */
    for(uint8_t y=0;y<8;y++) for(uint8_t x=0;x<8;x++){
        uint8_t v=x<(phase&7u)?255u:0u;
        rcproam_vm_ram_tiles[28u*64u+y*8u+x]=v;
        rcproam_vm_ram_tiles[29u*64u+y*8u+x]=(uint8_t)~v;
    }
    /* Cards/numbers are immutable until a full redraw. Between tile steps,
     * only the two seam tiles and edge pixels change. At a tile step write
     * the exposed background runs, preserving the fixed foreground in SPI. */
    if(first || !(phase&7u)){
        for(uint8_t y=0;y<25;y++){
            uint8_t row[32],left=29,right=29,line=255;
            if(y>=3u && y<23u){
                line=(uint8_t)((y-3u)%5u);
                left=line<4u?1u:2u;right=line<4u?27u:28u;
            }else if(y==1u){left=7;right=20;}
            else if(y==23u){left=11;right=16;}
            if(first)RcpSpiRead((drivers?RCP_NAMES_LAYOUT_SPI:(rcp_series.final?RCP_RESULTS_FINAL_LAYOUT_SPI:RCP_RESULTS_LAYOUT_SPI))+(uint16_t)y*32u,32u,row);
            for(uint8_t side=0;side<2;side++){
                uint8_t start=side?right:0u,end=side?29u:left;
                for(uint8_t x=start;x<end;x++){
                    uint8_t tx=(uint8_t)(x-(phase>>3));
                    uint8_t white=(uint8_t)(((tx>>2)^(y>>2))&1u);
                    row[x]=(tx&3u)?white:(uint8_t)(128u+28u+white);
                }
                if(!first && end>start)RcpSpiWrite(0x4800UL+(uint16_t)y*32u+start,(uint8_t)(end-start),row+start);
            }
            if(first){
                if(!drivers && line<4u){
                    uint8_t i=(uint8_t)((y-3u)/5u);
                    if(line==1u){ time_text(row+6,r->total[i]); time_text(row+18,r->best[i]==65535u?0u:r->best[i]); if(r->estimated&(1u<<i)) row[14]=158u; }
                    if(line==2u) number(row+3,rcp_series.final?RcpSeriesPlace(r,i):r->place[i],1);
                    if(line==3u){ number(row+7,RcpResultsAward(r,i),2); number(row+18,r->points[i],5); }
                }
                RcpSpiWrite(0x4800UL+(uint16_t)y*32u,32u,row);
            }
            rcproam_vm_row_head[y*2u]=row[0];
            if(first || left>1u)rcproam_vm_row_head[y*2u+1u]=row[1];
        }
        RcProAmVmBuildRowAddresses();
        rcproam_vm_overlay_row_count=0;
        RcProAmVmBuildHotRows();
    }
    RcProAmVmBuildEdgePixels();
    if(first) RcProAmVmSetReady(1);
}
