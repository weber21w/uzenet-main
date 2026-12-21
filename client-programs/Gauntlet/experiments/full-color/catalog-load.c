/* Cold loader for the separate 256K version. Fixed destinations, bounded
 * tile counts, matched flash-bank fingerprint and payload CRC. No BSS.
 * Returns the established 0..6 loader statuses; busy stays set on failure.
 */
#include <stdint.h>
#include <avr/pgmspace.h>
#include "bootfs.h"
#include "spi-layout.h"
extern uint8_t fc_busy,gauntlet_spi_banks,s240_workspace[];
extern const uint8_t fc_resident_tag[] PROGMEM;
extern uint8_t ReadExact(void *,uint16_t);
extern uint8_t StreamAsset(uint32_t,uint32_t,uint16_t *);

static uint16_t word(const uint8_t *p){return (uint16_t)p[0]|(uint16_t)p[1]<<8;}
static uint32_t dword(const uint8_t *p){return (uint32_t)word(p)|(uint32_t)word(p+2)<<16;}

uint8_t FullColorCatalogLoad(uint8_t level,uint8_t variant){
    uint8_t *b=s240_workspace+41;
    uint16_t n,size,count,expected,crc=65535;
    uint32_t offset;
    fc_busy=1;
    if(gauntlet_spi_banks<FC_REQUIRED_SPI_BANKS)return 6;
    if(pf_mount((FATFS *)s240_workspace))return 1;
    if(BootFsOpen(ASSET_FCLEVEL))return 2;
    if(!ReadExact(b,16)||b[0]!='F'||b[1]!='C'||b[2]!='X'||b[3]!='2'||word(b+4)!=101||word(b+6)!=354)return 3;
    for(n=0;n<8;++n)if(b[n+8]!=pgm_read_byte(fc_resident_tag+n))return 3;
    for(n=0;n<354;++n){
        if(!ReadExact(b,8))return 3;
        if(b[0]==level&&b[1]==variant)break;
    }
    if(n==354)return 2;
    offset=dword(b+2);size=word(b+6);
    if(offset<3072||offset>((FATFS *)s240_workspace)->fsize||size>((FATFS *)s240_workspace)->fsize-offset)return 3;
    if(pf_lseek(offset)||!ReadExact(b,12))return 3;
    count=word(b+6);
    if(b[0]!='F'||b[1]!='C'||b[2]!='P'||b[3]!='2'||b[4]!=level||b[5]!=variant||!count||count>128||word(b+8)!=6032+count*32||size!=12+6032+count*32)return 3;
    expected=word(b+10);
    if(StreamAsset(FC_WORLD_GRID_BASE,FC_WORLD_SCENE_BYTES,&crc)||
       StreamAsset(FC_TERRAIN_LOOKUP_BASE,FC_TERRAIN_LOOKUP_BYTES,&crc)||
       StreamAsset(FC_RESIDENT_TABLE_BASE,FC_RESIDENT_TABLE_BYTES,&crc)||
       StreamAsset(FC_CATALOG_TILES_BASE,(uint16_t)(count*32),&crc))return 4;
    return crc==expected?0:5;
}
