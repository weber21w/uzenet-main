/* Cold indexed word-catalog loading. Source game CRC chooses the exact
 * native exit variant. The payload goes to one fixed bounded SPI extent.
 */
#include <stdint.h>
#include <avr/pgmspace.h>
#include "bootfs.h"
#include "spi-layout.h"
#include "word-layout.h"
extern uint8_t fc_busy,gauntlet_spi_banks,s240_workspace[];
extern const uint8_t fc_word_atlas_tag[] PROGMEM;
extern uint8_t ReadExact(void *,uint16_t);
extern uint8_t StreamAsset(uint32_t,uint32_t,uint16_t *);
static uint16_t word(const uint8_t *p){return (uint16_t)p[0]|(uint16_t)p[1]<<8;}
static uint32_t dword(const uint8_t *p){return (uint32_t)word(p)|(uint32_t)word(p+2)<<16;}

uint8_t FullColorWordLoad(uint8_t level,uint16_t game_crc){
    uint8_t *b=s240_workspace+41,variant;
    uint16_t n,size,expected,crc=65535;
    uint32_t offset;
    fc_busy=1;
    if(gauntlet_spi_banks<4)return 6;
    if(pf_mount((FATFS *)s240_workspace))return 1;
    if(BootFsOpen(ASSET_FCLEVEL))return 2;
    if(!ReadExact(b,16)||b[0]!='F'||b[1]!='C'||b[2]!='X'||b[3]!='3'||word(b+4)!=101||word(b+6)!=354)return 3;
    for(n=0;n<8;++n)if(b[n+8]!=pgm_read_byte(fc_word_atlas_tag+n))return 3;
    for(n=0;n<354;++n){
        if(!ReadExact(b,10))return 3;
        if(b[0]==level&&word(b+2)==game_crc)break;
    }
    if(n==354)return 2;
    variant=b[1];offset=dword(b+4);size=word(b+8);
    if(offset<3584||size!=FC_WORD_SCENE_BYTES+12||offset>((FATFS *)s240_workspace)->fsize||size>((FATFS *)s240_workspace)->fsize-offset)return 3;
    if(pf_lseek(offset)||!ReadExact(b,12))return 3;
    if(b[0]!='F'||b[1]!='C'||b[2]!='P'||b[3]!='3'||b[4]!=level||b[5]!=variant||!word(b+6)||word(b+6)>128||word(b+8)!=FC_WORD_SCENE_BYTES)return 3;
    expected=word(b+10);
    if(StreamAsset(FC_WORD_SCENE_BASE,FC_WORD_SCENE_BYTES,&crc))return 4;
    return crc==expected?0:5;
}
