#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;
#include "../default/level.h"
u8 s240_pair_lut[256];u16 monster_tiles;
asm(".global bg_encode");
extern void Stamp(u8 x,u8 y,const u8 *refs,const u8 *pal,u8 mask);
volatile u8 passed;volatile u16 failure;volatile u32 cases;
static u8 trace[512],expected_trace[512],expected_tiles[64],refs[4],pal[4],salt;
static u16 length;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
static void byte(u8 v){CHECK(length<sizeof trace);trace[length++]=v;}
static void word(u16 v){byte(v);byte(v>>8);}
void ReadTile(u8 ref,void *dst,const u8 *lut,u8 phase){
    CHECK(lut==bg_encode);u8 *p=dst;byte(1);byte(ref);word(p-s240_pair_lut);byte(phase);
    for(u8 i=0;i<16;++i)p[i]=ref*173U+i*31U+phase*7+salt;
}
void Descriptor(u8 x,u8 y,u8 palette){byte(2);byte(x);byte(y);byte(palette);}
static void Write(u32 address,const void *src,u16 count){
    CHECK(count==1||count==2);byte(3);word(address);byte(address>>16);word(count);
    const u8 *p=src;for(u8 i=0;i<count;++i)byte(p[i]);
}
void TestWrite(u8 bank,u16 address,const void *src,u16 count){Write(((u32)bank<<16)|address,src,count);}
/* The production SPI writer preserves bank, address, source and Z. */
asm(".global SpiRamWriteFrom\nSpiRamWriteFrom:\n"
    "push r0\npush r20\npush r21\npush r22\npush r23\npush r24\npush r30\npush r31\n"
    "call TestWrite\npop r31\npop r30\npop r24\npop r23\npop r22\npop r21\npop r20\npop r0\nret\n");
void StampRows(u32 address,const u8 *tiles,u8 bytes,u8 mirror){
    CHECK((bytes==2||bytes==4)&&mirror<=bytes);byte(4);word(address);word(address>>16);
    word(tiles-s240_pair_lut);byte(bytes);byte(mirror);
    for(u8 row=0;row<8;++row)for(u8 i=0;i<bytes;++i)byte(tiles[row*2+(i<2?i:i+14)]);
}
#include "reference/stamp.c"
static void check(u8 x,u8 y,u8 mask){
    salt=x^y^mask;
    for(u8 i=0;i<64;++i)s240_pair_lut[i]=i*13+salt;
    u16 initial=0xfffc+(u16)salt;monster_tiles=initial;length=0;StampReference(x,y,refs,pal,mask);
    u16 n=length,total=monster_tiles;memcpy(expected_trace,trace,n);memcpy(expected_tiles,s240_pair_lut,64);
    for(u8 i=0;i<64;++i)s240_pair_lut[i]=i*13+salt;
    monster_tiles=initial;length=0;Stamp(x,y,refs,pal,mask);
    CHECK(monster_tiles==total);CHECK(n==length&&!memcmp(trace,expected_trace,n));
    CHECK(!memcmp(s240_pair_lut,expected_tiles,64));++cases;
}
static void pattern(u8 seed,u8 mode){
    for(u8 i=0;i<4;++i){
        refs[i]=mode==0?seed:mode==1?seed+(i>>1):seed+i;
        pal[i]=mode==3?seed+i*4:mode==4?seed+(i&1):seed;
    }
}
int main(void){
    /* Every coordinate byte, including wrapped columns and y+row=256. */
    for(u16 x=0;x<256;++x)for(u16 y=0;y<256;++y){pattern(x+y,(x^y)%5);check(x,y,x^y);}
    const u8 xs[8]={0,1,2,62,63,64,254,255};
    const u8 ys[4]={0,30,59,255};
    for(u8 x=0;x<8;++x)for(u8 y=0;y<4;++y)for(u16 mask=0;mask<256;++mask)
        for(u8 mode=0;mode<5;++mode){pattern(mask,mode);check(xs[x],ys[y],mask);}
    /* All adjacent reference equalities and phase bits, including reuse
     * across the top-right/bottom-left pair and recursive seam stamps. */
    for(u16 seed=0;seed<256;++seed)for(u8 equal=0;equal<8;++equal)for(u8 phase=0;phase<16;++phase){
        refs[0]=seed;
        for(u8 i=1;i<4;++i)refs[i]=refs[i-1]+!(equal&(1<<(i-1)));
        for(u8 i=0;i<4;++i)pal[i]=(seed&251)|((phase&(1<<i))?4:0);
        check(phase&1?63:0,seed,15);
    }
    CHECK(cases==139264UL);passed=1;test_done();for(;;){}
}
