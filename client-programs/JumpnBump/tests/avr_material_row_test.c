#include <avr/pgmspace.h>
#include <stdint.h>
uint8_t rcproam_vm_ram_tiles[2304] __attribute__((aligned(8)));
uint8_t row_map[3];
#define V(n,k) (((k)*7+(n)*3)&15)
#define ROW(n) V(n,0),V(n,1),V(n,2),V(n,3),V(n,4),V(n,5),V(n,6),V(n,7),V(n,8),V(n,9),V(n,10),V(n,11),V(n,12),V(n,13),V(n,14),V(n,15)
#if M18_BYTE_STEP_SOURCE_ROWS
#define ROW_ALIGNMENT __attribute__((aligned(16)))
#else
#define ROW_ALIGNMENT
#endif
const uint8_t row_pixels[256] PROGMEM ROW_ALIGNMENT={ROW(0),ROW(1),ROW(2),ROW(3),ROW(4),ROW(5),ROW(6),ROW(7),ROW(8),ROW(9),ROW(10),ROW(11),ROW(12),ROW(13),ROW(14),ROW(15)};
const uint8_t row_palette[272] PROGMEM __attribute__((aligned(256)))={19,42,7,251,35,77,90,131,5,211,99,111,69,203,146,23};
volatile uint8_t phase,go,result;
volatile uint16_t parameters[5];
extern void M18BlitMaterialRow(const uint8_t *,const uint8_t *,uint16_t,const uint8_t *,uint8_t,uint16_t);
extern void CallMaterialRowScratchMask(const uint8_t *,const uint8_t *,uint16_t,const uint8_t *,uint8_t,uint16_t);
#if JNB_TEST_ROW_SCRATCH_MASK
#define ROW_FUNCTION CallMaterialRowScratchMask
#else
#define ROW_FUNCTION M18BlitMaterialRow
#endif
extern uint8_t CheckMaterialRowAbi(void);
int main(void){
    for(uint32_t i=0;i<=221184UL;i++){
        uint16_t bits;uint8_t count,px,py,flip,missing;
        if(i<131072UL){bits=i>>1;count=16;px=(i>>1)&7;py=(i>>4)&7;flip=i&1;missing=0;}
        else if(i<147456UL){
            uint16_t g=i-131072UL;
            bits=g*109u+0xa55au;count=1+(g&15);px=(g>>4)&7;
            py=(g>>7)&7;flip=(g>>10)&1;missing=(g>>11)&7;
        }else if(i<221184UL){
            /* Every destination tile/row/pixel/count/flip combination.
             * This includes real low-byte wraps at the end of a segment. */
            uint32_t g=i-147456UL;
            bits=(g&3)?(uint16_t)(g*109u+0xa55au):0xffffu;
            count=1+(g&15);px=(g>>4)&7;py=(g>>7)&7;flip=(g>>10)&1;missing=0;
        }else{bits=0xfedcu;count=16;px=1;py=3;flip=1;missing=0;}
        row_map[0]=(missing&1)?255:5;row_map[1]=(missing&2)?255:16;row_map[2]=(missing&4)?255:28;
        if(i>=147456UL && i<221184UL){
            uint8_t tile=(i-147456UL)>>11;
            row_map[0]=tile;row_map[1]=(tile+11)%36;row_map[2]=(tile+23)%36;
        }
        parameters[0]=(uint16_t)(row_pixels+((i>>6)&15)*16+(flip?15:0));
        if(i==221184UL)parameters[0]=(uint16_t)(row_pixels+15);
        parameters[1]=(uint16_t)row_palette;parameters[2]=bits;
        parameters[3]=py*8+px;parameters[4]=count|((uint16_t)flip<<8);
        phase=1;while(!go);go=0;
        if(i==221184UL){if(!CheckMaterialRowAbi()){result=7;for(;;);}}
        else ROW_FUNCTION((const uint8_t *)parameters[0],(const uint8_t *)parameters[1],parameters[2],row_map,parameters[3],parameters[4]);
        phase=2;while(!go);go=0;
    }
    result=165;for(;;);
}
