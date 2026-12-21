#include "snapshot.h"
#include <stdio.h>
#include <string.h>
#include <assert.h>
#ifdef __AVR__
volatile uint8_t passed;
volatile uint16_t failure;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#undef assert
#define assert(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
#endif
static uint8_t base[128],state[128],packed[128],restored[128];
static uint32_t rng=1;
static uint8_t random_byte(void){rng=rng*1664525UL+1013904223UL;return rng>>24;}
static void roundtrip(void){
    uint8_t n=GnDeltaEncode(state,base,packed);
    assert(n<128);memcpy(restored,base,128);
    assert(GnDeltaApply(restored,packed,n));assert(!memcmp(restored,state,128));
}
#ifdef __AVR__
int main(void){
#else
int main(int argc,char **argv){
#endif
    assert(GnSnapshotAddress(0)==4128UL);
    assert(GnSnapshotAddress(60)==11840UL);
    assert(GnSnapshotAddress(93)==80704UL);
    assert(GnSnapshotAddress(221)==97088UL);
    assert(GnSnapshotAddress(237)==120000UL);
    assert(GnSnapshotAddress(238)==120128UL);
    for(unsigned k=0;k<10000;++k){
        for(unsigned i=0;i<128;++i){base[i]=random_byte();state[i]=base[i];
            if((random_byte()&15)<(k%17))state[i]^=random_byte();}
        roundtrip();
    }
    for(unsigned i=0;i<128;++i){memset(base,0,128);memset(state,0,128);state[i]=255;roundtrip();}
    memset(base,0,128);memset(state,0,128);assert(GnDeltaEncode(state,base,packed)==1 && packed[0]==127);
    for(unsigned k=0;k<10000;++k){
        uint8_t guard[130];memset(guard,0xa5,sizeof guard);
        uint8_t n=random_byte()&127;
        for(unsigned i=0;i<128;++i)packed[i]=random_byte();
        GnDeltaApply(guard+1,packed,n);assert(guard[0]==0xa5 && guard[129]==0xa5);
    }
    uint8_t short_run[]={0},too_long[]={127,0},missing[]={255};
    assert(!GnDeltaApply(restored,short_run,1));assert(!GnDeltaApply(restored,too_long,2));
    assert(!GnDeltaApply(restored,missing,1));assert(!GnDeltaApply(restored,packed,128));
#ifdef __AVR__
    passed=1;test_done();for(;;);
#else
    if(argc==4){
        FILE *b=fopen(argv[1],"rb"),*s=fopen(argv[2],"rb"),*out=fopen(argv[3],"wb");assert(b&&s&&out);
        unsigned total=1,changed=0;
        for(unsigned block=0;block<GN_SNAPSHOT_BLOCKS;++block){
            assert(fread(base,1,128,b)==128 && fread(state,1,128,s)==128);
            uint8_t n=GnDeltaEncode(state,base,packed);
            if(n==1 && packed[0]==127)continue;
            fputc(block,out);fputc(n,out);assert(fwrite(packed,1,n?n:128,out)==(n?n:128));
            total+=2+(n?n:128);++changed;
            memcpy(restored,base,128);assert(GnDeltaApply(restored,packed,n));assert(!memcmp(restored,state,128));
        }
        assert(fgetc(b)==EOF && fgetc(s)==EOF);fputc(255,out);fclose(b);fclose(s);assert(!fclose(out));
        printf("%u %u\n",total,changed);
    }else puts("snapshot codec: 10128 round trips, 10000 malformed-buffer checks; passed");
#endif
    return 0;
}
