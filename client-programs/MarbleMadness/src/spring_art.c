#include "spring_art.h"
#include <avr/pgmspace.h>
#include <string.h>

/* Bank2 AFF3's local cell placements. Channels1 and2 share the same layout.
   AD75 visits phases ascending within each channel. Compositing order matters
   where successive spring segments share a cell. */
static const uint8_t positions[2][12] PROGMEM={
    {15,21,27,14,20,26,19,25,31,18,24,0},
    {29,22,28,21,27,33,14,20,26,19,25,18}
};
/* AEB3's reachable entries: rows are intermediate code/8, columns are
   segment masks1,3,5,6. All results remain multiples of8 in0..88. Empty
   cells use code96. B122 maps those codes to tiles32..43 or empty255. */
static const uint8_t merge[13][4] PROGMEM={
    {56,24,40,48},{8,24,40,48},{64,80,40,48},{56,24,40,48},
    {72,80,40,48},{64,80,40,48},{72,80,40,48},{56,24,40,48},
    {64,80,40,48},{72,80,40,48},{88,80,40,48},{88,80,40,48},
    {8,24,40,48}
};

uint8_t MmSpringArtTiles(const uint8_t *phases,uint8_t channel,uint8_t *tiles){
    if(!phases || !tiles || channel>=3)return 0;
    phases+=channel*6;
    memset(tiles,96,36);
    for(uint8_t id=0;id<12;++id){
        uint8_t phase=(phases[id>>1]>>((id&1)*4))&15;
        if(!phase)continue;
        uint8_t at=pgm_read_byte(&positions[channel!=0][id]);
        tiles[at]=phase==1 || phase==15?0:phase==2 || phase==14?16:32;
        if(phase>=2 && phase<=14 && at>=6){
            uint8_t kind=phase==2 || phase==14?0:phase==3 || phase==13?1:
                         phase==4 || phase==12?2:3;
            tiles[at-6]=pgm_read_byte(&merge[tiles[at-6]>>3][kind]);
        }
        if(phase>=4 && phase<=12 && at>=12){
            uint8_t kind=phase==4 || phase==12?0:1;
            tiles[at-12]=pgm_read_byte(&merge[tiles[at-12]>>3][kind]);
        }
        /* Channel0/id11 targets cell0. Its other two native writes precede
           the tile map and cannot affect these36 cells. Scripts never fire
           that id; no writes outside the output are needed to decode it. */
    }
    for(uint8_t cell=0;cell<36;++cell)
        tiles[cell]=tiles[cell]==96?255:32+(tiles[cell]>>3);
    return 1;
}

uint8_t MmSpringArtCell(uint8_t channel,uint8_t cell,uint8_t actor_y,
                        uint8_t *x,uint8_t *y){
    if(channel>=3 || cell>=36 || !x || !y)return 0;
    uint8_t col=cell%6,row=cell/6;
    *x=channel?channel*48-4+col*8:col?col*8-4:0;
    *y=actor_y-(uint8_t)(30-row*8+(col&1)*4);
    return 1;
}
