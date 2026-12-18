/* Pass232 race-start banner. See rcp_banner.h. */
#include <stdint.h>
#include <avr/pgmspace.h>
#include "rcp_banner.h"
#include "rcproam_spimap.h"
#define RCP_BANNER_NO_LAYOUT
#include "assets/banner_tiles.h"
#include "assets/gui_bank.h"
#include "assets/track_assets.h"
_Static_assert(RCP_BANNER_FLASH_TILES==RCP_BANNER_TILE_COUNT,"rerun tools/build_banner_tiles.py / build_track_assets.py");

__attribute__((noinline)) void RcpBannerSetState(uint8_t state){
    /* Pass237: the band-map rows live in the SPI GUI bank (loaded at boot) */
    uint8_t buf[RCP_BANNER_COLS];
    uint32_t src=RCP_GUI_LAYOUT_SPI+(uint16_t)state*(RCP_BANNER_ROWS*RCP_BANNER_COLS);
    for(uint8_t r=0;r<RCP_BANNER_ROWS;r++,src+=RCP_BANNER_COLS){
        RcpSpiRead(src,RCP_BANNER_COLS,buf);
        RcpSpiWrite((uint32_t)RCP_BANNER_SPI+(uint16_t)r*RCP_BANNER_STRIDE,RCP_BANNER_COLS,buf);
    }
}

void RcpBannerCompose(uint8_t tx,uint8_t ty,uint8_t state){
    uint8_t buf[30];
    RcpBannerSetState(state);
    for(uint8_t r=0;r<RCP_BANNER_ROWS;r++){
        uint8_t my=(uint8_t)(ty+r), n=30u;
        if(my>=RCP_MAP_H) my=(uint8_t)(RCP_MAP_H-1u);
        if((uint16_t)tx+n>RCP_MAP_W) n=(uint8_t)(RCP_MAP_W-tx);
        RcpMapRead(tx,my,n,buf);
        for(uint8_t i=n;i<30u;i++) buf[i]=buf[(uint8_t)(n-1u)];
        RcpSpiWrite((uint32_t)RCP_BANNER_SPI+(uint16_t)r*RCP_BANNER_STRIDE+RCP_BANNER_COLS,30u,buf);
    }
}
