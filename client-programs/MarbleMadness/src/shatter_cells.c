/* Break apart the current roll's four CHR cells, retaining native origins. */
#include <stdint.h>
#include <avr/pgmspace.h>
typedef struct __attribute__((packed)){uint8_t x,y,pose,owner;} ScenePose;
extern const uint8_t direct_shatter_cells[],direct_shatter_limits[],direct_pose_cells[] PROGMEM;
extern const uint16_t direct_pose_offsets[] PROGMEM;
uint8_t MmDirectShatterCells(uint8_t *out,const ScenePose *p){
    uint8_t phase=p->owner>>4,limit=pgm_read_byte(direct_shatter_limits+phase);
    if(limit && p->y>=limit)return 0;
    const uint8_t *geometry=direct_shatter_cells+phase*12;
    const uint8_t *roll=direct_pose_cells+pgm_read_word(direct_pose_offsets+(p->owner&15));
    uint8_t n=4-phase;
    for(uint8_t i=0;i<n;++i){
        *out++=p->x+pgm_read_byte(geometry++);
        *out++=p->y+pgm_read_byte(geometry++);
        *out++=pgm_read_byte(roll+4+pgm_read_byte(geometry++)*3);
    }
    return n;
}
