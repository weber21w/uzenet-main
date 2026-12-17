#include "spring_cells.h"
#include "spring_art.h"
#include "sim.h"
#include <avr/pgmspace.h>
#include <spiram.h>
#include "config.h"
#if DIRECT_SPI_BYTES>9216
#error Spring display cache overlaps immutable sprite data
#endif
extern const uint8_t direct_spring_glyphs[] PROGMEM;
uint8_t MmDirectSpringTiles(uint8_t channel,uint8_t *tiles){
    uint8_t ok=MmSpringArtTiles(game.springs.phase,channel,tiles);
    if(ok)SpiRamWriteFrom(0,0x4400u+(uint16_t)channel*36,tiles,36);
    return ok;
}
uint8_t MmDirectSpringCells(uint8_t *out,uint8_t first,
                           uint8_t last,uint8_t channel,uint8_t y){
    uint8_t tiles[10],n=0;
    SpiRamReadInto(0,0x4400u+(uint16_t)channel*36+first,tiles,last-first);
    for(uint8_t i=first;i<last;++i){
        uint8_t tile=tiles[i-first],x,cy;
        if(tile==255)continue;
        uint8_t column=i%6,row=i/6;
        x=channel?channel*48-4+column*8:column?column*8-4:0;
        cy=y-(uint8_t)(30-row*8+(column&1)*4);
        *out++=x;*out++=cy;*out++=pgm_read_byte(direct_spring_glyphs+tile-32);++n;
    }
    return n;
}
