#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "rcp_results.h"
#include "rcp_series.h"
#include "rcp_names.h"
#include "rcproam_spivram_mode.h"
#include "assets/results_assets.h"
#include "assets/menu_assets.h"

RcpFrontend ui;
RcpSeries rcp_series;
uint8_t human_mask=15;
RcProAmVmState rcproam_vm;
uint8_t rcproam_vm_analysis,rcproam_vm_hud_active,rcproam_vm_band_rows,rcproam_vm_band_sprites,rcproam_vm_band_stride;
uint16_t rcproam_vm_band_addr;
uint8_t rcproam_vm_ram_tiles[RCPROAM_VM_RAM_TILES*64u],rcproam_vm_row_head[50],rcproam_vm_overlay_row_count;
static uint8_t spi[131072],initial[800],art[2048],ready;
static unsigned reads,writes,hot,edges;
void RcpSpiRead(uint32_t a,uint16_t n,uint8_t *p){assert(a+n<=sizeof spi);memcpy(p,spi+a,n);reads+=n;}
void RcpSpiWrite(uint32_t a,uint16_t n,const uint8_t *p){assert(a+n<=sizeof spi);memcpy(spi+a,p,n);writes+=n;}
void RcProAmVmSetReady(uint8_t v){ready=v;}
void RcProAmVmSetCamera(uint16_t x,uint16_t y){assert(x==0 && y==0);}
void RcProAmVmSetFlashTilesBase(uint16_t a){(void)a;}
void RcProAmVmBuildRowAddresses(void){}
void RcProAmVmBuildHotRows(void){hot++;}
void RcProAmVmBuildEdgePixels(void){edges++;}
void RcpUiNumber(uint8_t *p,uint16_t value,uint8_t digits,uint8_t base){
    do{p[--digits]=(uint8_t)(base+value%10u);value/=10u;}while(digits);
}
uint8_t RcpSeriesPlace(const RcpResults *r,uint8_t car){
    uint8_t place=1;
    for(uint8_t i=0;i<4;i++)if(r->points[i]>r->points[car] || (r->points[i]==r->points[car] && i<car))place++;
    return place;
}
static uint8_t foreground(unsigned x,unsigned y){
    return x>=29 || (y>=3 && y<23 && x>=1 && x<27 && (y-3)%5<4) ||
        (y>=7 && (y-7)%5==0 && x>=2 && x<28) ||
        (y==1 && x>=7 && x<20) || (y==23 && x>=11 && x<16);
}
static void check(unsigned phase){
    for(unsigned y=0;y<25;y++)for(unsigned x=0;x<32;x++){
        unsigned at=y*32+x;uint8_t want=initial[at];
        if(!foreground(x,y)){
            unsigned tile=(x+32-phase/8)%8,white=((tile/4)^(y/4))&1;
            want=tile%4?white:(uint8_t)(156+white);
        }
        assert(spi[0x4800+at]==want);
    }
    for(unsigned y=0;y<25;y++)assert(!memcmp(rcproam_vm_row_head+y*2,spi+0x4800+y*32,2));
    for(unsigned y=0;y<8;y++)for(unsigned x=0;x<8;x++){
        unsigned at=y*8+x;uint8_t v=x<phase%8?255:0;
        assert(rcproam_vm_ram_tiles[28*64+at]==v);
        assert(rcproam_vm_ram_tiles[29*64+at]==(uint8_t)(255-v));
    }
    assert(!memcmp(art,rcproam_vm_ram_tiles,28*64));
    assert(!memcmp(art+30*64,rcproam_vm_ram_tiles+30*64,2*64));
}
int main(void){
    FILE *f=fopen("assets/results_bank.bin","rb");assert(f);
    assert(fread(spi+RCP_RESULTS_SPI,1,RCP_RESULTS_SECTORS*512u,f)==RCP_RESULTS_SECTORS*512u);fclose(f);
    memcpy(spi+RCP_NAMES_SPI,"ALICE1  BOB222  CAROL3  DAVE44  ",32);
    RcpResults r={0};r.estimated=2;
    for(unsigned i=0;i<4;i++){r.total[i]=3751+i*97;r.best[i]=1771+i*51;r.place[i]=i+1;r.points[i]=10+i*7;}
    for(unsigned mode=0;mode<4;mode++){
        ui.mode=mode>=2?RCP_MODE_NET:RCP_MODE_SOLO;ui.cursor=mode==3;rcp_series.final=mode==1;
        ready=0;RcpAnalysisDraw(&r,0,1);assert(ready && rcproam_vm_analysis);
        memcpy(initial,spi+0x4800,800);memcpy(art,rcproam_vm_ram_tiles,sizeof art);
        check(0);
        if(mode!=3){
            assert(initial[4*32+6]==128+RCP_RESULTS_DIGIT);
            assert(initial[4*32+7]==129+RCP_RESULTS_DIGIT); /* 01:02.51 */
            assert(initial[4*32+9]==128+RCP_RESULTS_DIGIT);
            assert(initial[4*32+10]==130+RCP_RESULTS_DIGIT);
        }
        for(unsigned phase=1;phase<=512;phase++){
            reads=writes=hot=edges=0;RcpAnalysisDraw(&r,(uint8_t)phase,0);check((uint8_t)phase);
            assert(!reads && writes==((phase&7)?0:187));
            assert(hot==((phase&7)?0:1) && edges==1 && ready);
        }
        const uint8_t restarts[]={5,127,255};
        for(unsigned k=0;k<sizeof restarts;k++){
            uint8_t phase=restarts[k];RcpAnalysisDraw(&r,phase,1);
            memcpy(initial,spi+0x4800,800);memcpy(art,rcproam_vm_ram_tiles,sizeof art);check(phase);
            phase++;reads=writes=0;RcpAnalysisDraw(&r,phase,0);check(phase);
            assert(!reads && writes==((phase&7)?0:187));
        }
    }
    puts("PASS 2048 updates + 12 restart transitions: cards/names/times, phases/wraps, edge heads, immutable art; 0/187 SPI bytes");
}
