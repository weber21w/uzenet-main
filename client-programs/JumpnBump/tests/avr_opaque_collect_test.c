#include <stdint.h>
#include <avr/pgmspace.h>
#include "../data/mode18_sprites.inc"
typedef struct {int16_t x,y;uint8_t w,h,stride,mstride;const uint8_t *pixels,*mask,*palette;uint8_t flags,view;} Sprite;
Sprite opaque_sprites[4];
uint8_t opaque_active[6],opaque_columns[14],opaque_map[33],parameters[5],abi_before[18];
volatile uint8_t phase,go,result,m18_sprite_overflow;
volatile uint16_t returned;
extern uint16_t M18CollectSpriteColumns(const void *,uint8_t,uint8_t,uint8_t,uint8_t,uint8_t,uint8_t *,uint8_t *,uint8_t *);
extern uint8_t CheckOpaqueAbi(void);
int main(void){
    opaque_sprites[0].mask=jnb_m18_player_masks;
    for(uint32_t i=0;i<578441UL;i++){
        phase=1;while(!go);go=0;
        if(i==578440UL){if(!CheckOpaqueAbi()){result=7;for(;;);}}
        else returned=M18CollectSpriteColumns(opaque_sprites,parameters[0],parameters[1],parameters[2],parameters[3],parameters[4],opaque_active+1,opaque_columns+1,opaque_map+1);
        phase=2;while(!go);go=0;
    }
    result=165;for(;;);
}
