/* Native 8CE2 tile rectangles applied to the private display map. */
#include <stdint.h>
#include <avr/pgmspace.h>
#include <spiram.h>
#include "config.h"
#include "sim.h"
extern const uint16_t direct_dynamic_offsets[] PROGMEM;
extern uint8_t direct_cells[],direct_map_coarse,vram[];
extern volatile uint16_t direct_view_top;
static uint8_t last_phase=255;
static void apply(uint8_t phase){
#if DIRECT_COURSE == 3
    uint16_t at=DIRECT_DYNAMIC_PATCHES_SPI+(uint8_t)(phase*42);
    uint16_t map=DIRECT_WORLD_MAP_SPI+61u*28+17;
    for(uint8_t row=0;row<7;++row){
        SpiRamReadInto(0,at,direct_cells,6);SpiRamWriteFrom(0,map,direct_cells,6);
        at+=6;map+=28;
    }
#else
    uint16_t at=DIRECT_DYNAMIC_PATCHES_SPI+pgm_read_word(direct_dynamic_offsets+phase);
    uint8_t count=SpiRamReadU8(0,at++);
    while(count--){
        uint8_t header[2];SpiRamReadInto(0,at,header,2);at+=2;
        uint8_t n=(header[1]>>4)+1;
        uint16_t map=DIRECT_WORLD_MAP_SPI+(header[0]|(uint16_t)(header[1]&15)<<8);
        SpiRamReadInto(0,at,direct_cells,n);
        SpiRamWriteFrom(0,map,direct_cells,n);
        if(direct_map_coarse!=255){
            int16_t cell=(int16_t)(map-DIRECT_WORLD_MAP_SPI)-(uint16_t)direct_map_coarse*28;
            for(uint8_t i=0;i<n;++i)if((uint16_t)(cell+i)<700)vram[cell+i]=direct_cells[i];
        }
        at+=n;
    }
#endif
}
void __attribute__((noinline,externally_visible)) MmDirectBackgroundEffects(void){
#if DIRECT_COURSE == 3
    /* All three phases replace rows61..67 completely. Leave the private SPI
     * map alone while that rectangle is hidden; apply the current phase on
     * re-entry. This neither skips simulation nor changes visible pixels. */
    uint8_t coarse=direct_view_top>>3;
    if((uint8_t)(coarse-(62-DIRECT_VRAM_BYTES/28))>67-(62-DIRECT_VRAM_BYTES/28))return;
    uint8_t phase=game.terrain_phase>>3;if(phase==3)phase=1;
#else
    uint8_t phase=game.platform_phase;
#endif
    if(phase==last_phase)return;
#if DIRECT_COURSE == 5
    uint8_t next=last_phase+1;if(next==23)next=0;
    if(last_phase==255 || next!=phase){
        /* Restore the periodic native patch state after a fresh load or a
           nonsequential diagnostic/confirmed-state jump. */
        for(uint8_t i=0;i<23;++i)apply(i);
        for(uint8_t i=0;i<phase;++i)apply(i);
    }
#endif
    apply(phase);last_phase=phase;
#if DIRECT_COURSE == 3
    direct_map_coarse=255;
#endif
}
