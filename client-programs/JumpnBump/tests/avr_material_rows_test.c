#include <stdint.h>
#include <avr/pgmspace.h>
typedef struct {
    int16_t x,y;
    uint8_t width,height,pixel_stride,mask_stride;
    const uint8_t *pixels,*mask,*palette;
    uint8_t flags,view;
} Sprite;
typedef char SpriteLayout[sizeof(Sprite)==16?1:-1];
uint8_t rcproam_vm[14];
Sprite strip_sprite;
uint8_t strip_map[5];
uint8_t rcproam_vm_ram_tiles[2304] __attribute__((aligned(8)));
#if M18_BYTE_STEP_SOURCE_ROWS
#define ROW_ALIGNMENT __attribute__((aligned(16)))
#else
#define ROW_ALIGNMENT
#endif
const uint8_t strip_pixels[256] PROGMEM ROW_ALIGNMENT={1};
const uint8_t strip_masks[32] PROGMEM={1};
const uint8_t strip_palette[16] PROGMEM __attribute__((aligned(16)))={1};
const uint8_t jnb_foreground_presence[352] PROGMEM={1};
uint16_t fg_calls[24];
uint8_t fg_count;
volatile uint8_t phase,go,result;
volatile uint16_t parameters[7];
extern void M18CompositeMaterialRows(const Sprite *,uint8_t,uint8_t,uint8_t,uint8_t,const uint8_t *,uint8_t);
extern uint8_t CheckMaterialRowsAbi(void);
uint16_t JnbForegroundVisibleKnown(uint16_t x,uint16_t y,uint8_t flip){
    if(fg_count>=8){result=9;for(;;);}
    uint8_t at=fg_count++*3;
    fg_calls[at]=x;fg_calls[at+1]=y;fg_calls[at+2]=flip;
    if(x>=352 || y>=256)return 0xffff;
    if(!pgm_read_byte(jnb_foreground_presence+(y>>3)*11+(x>>5)))return 0xffff;
    uint16_t bits=0;
    for(uint8_t k=0;k<16;k++)if(((uint16_t)((x+k)*3+y*5))%17>=3)
        bits|=flip?1u<<k:0x8000u>>k;
    return bits;
}
int main(void){
    strip_sprite.pixels=strip_pixels;strip_sprite.mask=strip_masks;strip_sprite.palette=strip_palette;
    for(uint32_t i=0;i<333185UL;i++){
        phase=1;while(!go);go=0;
        fg_count=0;
        if(i==333184UL){if(!CheckMaterialRowsAbi()){result=7;for(;;);}}
        else M18CompositeMaterialRows((const Sprite *)parameters[0],parameters[1],parameters[2],parameters[3],parameters[4],(const uint8_t *)parameters[5],parameters[6]);
        phase=2;while(!go);go=0;
    }
    result=165;for(;;);
}
