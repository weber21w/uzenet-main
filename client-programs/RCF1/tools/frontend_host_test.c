#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "rcp_frontend.h"
#include "rcproam_spivram_mode.h"
#include "rcp_tracks.h"
#include "assets/gui_bank.h"
#include "assets/results_assets.h"
#include "rcp_series.h"
#include "assets/menu_assets.h"
uint8_t rcproam_vm_analysis;
uint8_t RcpResultsAward(const RcpResults *r,uint8_t car){ (void)r; (void)car; return 0; }
uint8_t rcproam_vm_band_rows,rcproam_vm_band_stride,rcproam_vm_band_sprites;
uint8_t rcproam_vm_hud_active;
uint16_t rcproam_vm_band_addr;
/* Pass236: the host pool is 36 so an overflow of the 32-tile game pool is
 * detected instead of silently clipped. */
#define GAME_POOL 32u
uint8_t rcproam_vm_ram_tiles[36*64],rcproam_vm_ram_tile_used;
uint16_t rcproam_vm_ram_tiles_list[36];
static uint8_t gui[RCP_GUI_SECTORS*512],catalog[RCP_TRACK_VARIANTS*RCP_TRACK_STRIDE],menus[RCP_RESULTS_SECTORS*512];
static unsigned selected;
static unsigned patching,patch_bytes;
uint8_t rcp_track_bank=RCP_TRACK_SPI>>16;
void RcpTrackPreview(uint8_t xy[4]){ memcpy(xy,catalog+selected*RCP_TRACK_STRIDE+RCP_TRACK_META_OFFSET+20,4); }
void RcpSpiRead(uint32_t addr,uint16_t n,uint8_t *p){
    if(patching)assert(addr>=RCP_MENU_LAYOUT_SPI && n<=32);
    if(addr>=RCP_TRACK_SPI){ assert(addr+n<=RCP_TRACK_SPI+sizeof(catalog));memcpy(p,catalog+addr-RCP_TRACK_SPI,n); }
    else if(addr>=0x8000){ assert(addr+n<=0x8000+sizeof(menus)); memcpy(p,menus+addr-0x8000,n); }
    else { assert(addr>=0x6000 && addr+n<=0x6000+sizeof(gui)); memcpy(p,gui+addr-0x6000,n); }
}
uint8_t rcproam_vm_row_start[25],rcproam_vm_overlay_first_row,rcproam_vm_overlay_row_count;
static uint8_t map[800],track[16384];
void RcpFrontendPump(void){}
void RcpSpiWrite(uint32_t addr,uint16_t n,const uint8_t *p){
    if(patching){patch_bytes+=n;assert(((addr-0x4800)&31u)>=2u);}
    assert(addr>=0x4800 && addr+n<=0x4800+800); memcpy(map+addr-0x4800,p,n);
}
void RcpMapRead(uint8_t x,uint8_t y,uint8_t n,uint8_t *p){
    assert(x+n<=128 && y<128); memcpy(p,catalog+selected*RCP_TRACK_STRIDE+y*128+x,n);
}
static void patch(RcpFrontend *u,uint8_t dirty){
    uint8_t atlas[2048],got[800];memcpy(atlas,rcproam_vm_ram_tiles,2048);
    uint8_t rows=rcproam_vm_band_rows,sprites=rcproam_vm_band_sprites,used=rcproam_vm_ram_tile_used;
    u->dirty=dirty;patch_bytes=0;patching=1;RcpFrontendUpdate(u);patching=0;
    assert(patch_bytes<=78);
    assert(!memcmp(atlas,rcproam_vm_ram_tiles,2048));
    assert(rows==rcproam_vm_band_rows && sprites==rcproam_vm_band_sprites && used==rcproam_vm_ram_tile_used);
    memcpy(got,map,800);RcpFrontendDraw(u);assert(!memcmp(got,map,800));
}
static void draw(RcpFrontend *u,const char *name){
    rcp_track_bank=(uint8_t)((RCP_TRACK_SPI>>16)+2*selected);
    RcpFrontendDraw(u);
    assert(rcproam_vm_ram_tile_used<=GAME_POOL);
    assert(rcproam_vm_analysis || rcproam_vm_ram_tile_used>0);
    if(rcproam_vm_analysis) for(unsigned i=0;i<800;i++) assert(map[i]<6 || (map[i]>=128 && map[i]<160));
    for(unsigned i=1;i<rcproam_vm_ram_tile_used;i++)
        assert(rcproam_vm_ram_tiles_list[i]>rcproam_vm_ram_tiles_list[i-1]);
    assert(rcproam_vm_band_addr==0x4800 && rcproam_vm_band_rows==25);
    if(name){
        FILE *f=fopen(name,"wb"); assert(f);
        fwrite(map,1,800,f); fwrite(rcproam_vm_ram_tiles,1,2304,f);
        fputc(rcproam_vm_ram_tile_used,f);
        fwrite(rcproam_vm_ram_tiles_list,2,36,f); fclose(f);
    }
}
int main(int argc,char **argv){
    FILE *f=fopen("assets/track_map.bin","rb"); assert(f);
    assert(fread(track,1,sizeof(track),f)==sizeof(track)); fclose(f);
    f=fopen("assets/track_catalog.bin","rb"); assert(f);
    assert(fread(catalog,1,sizeof(catalog),f)==sizeof(catalog)); fclose(f);
    f=fopen("assets/gui_bank.bin","rb"); assert(f);
    assert(fread(gui,1,sizeof(gui),f)==sizeof(gui)); fclose(f);
    f=fopen("assets/results_bank.bin","rb"); assert(f);
    assert(fread(menus,1,sizeof(menus),f)==sizeof(menus)); fclose(f);
    RcpFrontend u={0}; char path[256];
    u.screen=RCP_UI_WAIT;draw(&u,0);assert(!map[15*32+2]);
    u.cursor=1;draw(&u,0);assert(map[15*32+2]>=128 && !map[15*32+7]);
    assert(map[19*32+11]>=128);u.cursor=0;
    const char *names[]={"title","setup","preview","waiting","error"};
    for(unsigned screen=0;screen<5;screen++){
        selected=0; u.track=0;
        u.screen=screen; u.mode=1; u.difficulty=1;
        if(argc>1){ snprintf(path,sizeof(path),"%s/%s.bin",argv[1],names[screen]); draw(&u,path); }
        for(unsigned mode=0;mode<4;mode++)
            for(unsigned ai=0;ai<3;ai++) for(unsigned cam=0;cam<3;cam++){
                u.mode=mode; u.difficulty=ai; u.camera=cam;
                for(unsigned cursor=0;cursor<4;cursor++) for(selected=0;selected<RCP_TRACK_COUNT;selected++){
                    u.cursor=cursor; u.track=selected; draw(&u,0);
                }
            }
    }
    for(unsigned screen=RCP_UI_PAUSE;screen<=RCP_UI_POSTMENU;screen++)
    for(unsigned mode=0;mode<4;mode++){
        u.screen=screen;u.mode=mode;
        for(unsigned cursor=0;cursor<2;cursor++){
            u.cursor=cursor;draw(&u,0);
            assert(map[(9+8*cursor)*32+8]==3);
            assert(map[(17-8*cursor)*32+8]!=3);
        }
    }
    u.screen=RCP_UI_PREVIEW;
    for(selected=7;selected<14;selected++){ u.track=(uint8_t)(128u+selected-7u); draw(&u,0); }
    for(unsigned gp=0;gp<3;gp++){ selected=0;u.track=(uint8_t)(64u+gp);draw(&u,0); }
    u.screen=RCP_UI_CAR;
    for(unsigned gp=0;gp<2;gp++) for(unsigned car=0;car<4;car++)
    for(unsigned ready=0;ready<2;ready++) for(unsigned level=0;level<5;level++){
        u.track=gp?64:0; rcp_series.local=car;rcp_series.ready=ready?15:0;
        rcp_series.car[car]=(RcpCarSetup){0,level,level,level}; rcp_series.credit[car]=255;
        for(unsigned stat=0;stat<3;stat++){
            u.cursor=stat;draw(&u,0);
            for(unsigned x=0;x<5;x++) assert(map[(7+4*stat)*32+17+x]==(x<=level?158:159));
        }
    }
    selected=0;u=(RcpFrontend){0};u.screen=RCP_UI_SETUP;draw(&u,0);
    for(unsigned n=0;n<1000;n++){u.cursor=n&3;patch(&u,RCP_UI_DIRTY_CURSOR);}
    for(unsigned n=0;n<36;n++){u.difficulty=n%3;u.camera=(n/3)%3;u.track=(n/9)&1?64:0;patch(&u,RCP_UI_DIRTY_DATA);}
    for(unsigned screen=RCP_UI_PAUSE;screen<=RCP_UI_POSTMENU;screen++){
        u.screen=screen;u.cursor=0;draw(&u,0);
        for(unsigned n=0;n<1000;n++){u.cursor=n&1;patch(&u,RCP_UI_DIRTY_CURSOR);}
    }
    u.screen=RCP_UI_CAR;u.cursor=0;rcp_series.local=0;draw(&u,0);
    for(unsigned n=0;n<1000;n++){u.cursor=n%3;patch(&u,RCP_UI_DIRTY_CURSOR);}
    for(unsigned n=0;n<10;n++){
        rcp_series.credit[0]=n;rcp_series.ready=n&1?15:0;
        rcp_series.car[0]=(RcpCarSetup){0,n%5,(n+1)%5,(n+2)%5};patch(&u,RCP_UI_DIRTY_DATA);
    }
    u.screen=RCP_UI_WAIT;u.cursor=0;draw(&u,0);
    for(unsigned n=0;n<70;n++){u.cursor=n%7;patch(&u,RCP_UI_DIRTY_DATA);}
    puts("PASS incremental cursor/data/wait updates match full-render pixels, preserve atlas/raster state, and touch at most 78 map bytes");
    puts("PASS all menu/settings combinations fit the 32-tile pool and preserve sorted compositor cells");
    return 0;
}
