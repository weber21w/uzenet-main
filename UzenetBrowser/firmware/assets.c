/* GPL-3.0-or-later. Only UZEBROWS.UZE is needed on the SD card. */
#include <bootlib.h>
#include <string.h>
#include "display.h"
#include "assets.h"
/* Startup workspace stays outside the small foreground stack. */
static uint8_t sector[512];
static uint8_t load_asset(void) {
    sdc_struct_t sd={0};
    uint32_t cluster;
    uint8_t i,y=0,offset=0;
    uint16_t pos;
    sd.bufp=sector;
    if(FS_Init(&sd))return 0;
    cluster=FS_Find(&sd,0x555a,0x4542,0x524f,0x5753,0x555a,0x4520);
    if(!cluster)return 0;
    FS_Select_Cluster(&sd,cluster);
    /* 60 KiB padded program plus 512-byte UZE header = 121 sectors. */
    for(i=0;i<121;i++)if(FS_Next_Sector(&sd))return 0;
    if(FS_Read_Sector(&sd) || memcmp(sector,"UZBRAS01",8) || sector[8]!=64)return 0;
    BrowserDisplayPalette(sector+16);
    for(i=0;i<9;i++) {
        if(FS_Next_Sector(&sd) || FS_Read_Sector(&sd))return 0;
        /* RAM and SD share SPI; never assume a failed or fallback FAT path
         * restored its speed and chip select for the next RAM operation. */
        SDC_Release();SPI_Set_Max();
        pos=0;
        while(pos<512) {
            uint16_t remain=512-pos;
            uint8_t n=72-offset;
            if(n>64)n=64;
            if(n>remain)n=(uint8_t)remain;
            if(!BrowserDisplayImage(y,offset,n,sector+pos))return 0;
            pos+=n;offset+=n;
            if(offset==72){offset=0;++y;}
        }
    }
    for(i=0;i<8;i++)BrowserDisplayRowMode(i,5);
    return y==64 && !offset;
}
uint8_t BrowserAssetsLoad(void) {
    uint8_t loaded=load_asset();
    SDC_Release();SPI_Set_Max();
    return loaded;
}
