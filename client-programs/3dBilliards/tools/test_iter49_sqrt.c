#include <assert.h>
#include <stdio.h>
#include "../uze_billiards.c"

static u32 reference(uint64_t x){
    uint64_t r=0,b=(uint64_t)1<<62;
    while(b>x)b>>=2;
    while(b){uint64_t t=r+b;r>>=1;if(x>=t){x-=t;r+=b;}b>>=2;}
    return (u32)r;
}
int main(void){
    u32 random=123456789;
    assert(isqrt_fx(-1)==0 && isqrt_fx(0)==0);
    for(u32 i=1;i<1000000;i++){
        assert((u32)isqrt_fx(i)==reference((uint64_t)i<<16));
        random=random*1664525UL+1013904223UL;
        u32 a=random&0x7fffffffUL;
        assert((u32)isqrt_fx(a)==reference((uint64_t)a<<16));
        fix d=(fix)(a?a:1),n=(fix)(i%(u32)d);
        assert(unit_div(n,d)==FX_DIV(n,d));
        assert(unit_div(-n,d)==FX_DIV(-n,d));
        fix signed_value=(fix)(int32_t)random;
        fix dt=(fix)(i&65535);
        assert(mul_dt(signed_value,dt)==FX_MUL_WIDE(signed_value,dt));
        assert(fx_mul_dynamic(signed_value,dt)==FX_MUL_WIDE(signed_value,dt));
        assert(fx_mul_dynamic(signed_value,-dt)==FX_MUL_WIDE(signed_value,-dt));
        assert(fx_mul_dynamic(-dt,signed_value)==FX_MUL_WIDE(-dt,signed_value));
    }
    assert((u32)isqrt_fx(0x7fffffffL)==reference((uint64_t)0x7fffffff<<16));
    assert(unit_div(FX_ONE,FX_ONE)==FX_ONE);
    assert(unit_div(FX_ONE,FX_ONE-1)==FX_DIV(FX_ONE,FX_ONE-1));
    assert(mul_dt(-2147483647L-1,65535)==FX_MUL(-2147483647L-1,65535));
    assert(mul_dt(2147483647L,65535)==FX_MUL(2147483647L,65535));
    assert(mul_dt(-12345,FX_ONE*2)==FX_MUL(-12345,FX_ONE*2));
    assert(mul_dt(12345,-FX_ONE)==FX_MUL(12345,-FX_ONE));
    for(u32 sample=0;sample<200000;sample++){
        random=random*1664525UL+1013904223UL;
        fix x=(fix)(random%FX_FROM_INT(500))-FX_FROM_INT(250);
        random=random*1664525UL+1013904223UL;
        fix y=(fix)(random%FX_FROM_INT(500))-FX_FROM_INT(250),ux,uy;
        fix length=cloth_direction(x,y,&ux,&uy);
        uint64_t square=(uint64_t)((int64_t)x*x)+(uint64_t)((int64_t)y*y);
        fix exact=(fix)reference(square);
        assert(FX_ABS(length-exact)<=exact/2048+3);
        if(exact){
            fix ex=(fix)(((int64_t)x*FX_ONE)/exact),ey=(fix)(((int64_t)y*FX_ONE)/exact);
            assert(FX_ABS(ux-ex)<FX_ONE/1024 && FX_ABS(uy-ey)<FX_ONE/1024);
        }
    }
    const fix edge[]={-2147483647L-1,-2147483647L,-65537,-65536,-65535,-1,0,1,65535,65536,65537,2147483647L};
    for(u8 a=0;a<12;a++)for(u8 b=0;b<12;b++)assert(fx_mul_dynamic(edge[a],edge[b])==FX_MUL_WIDE(edge[a],edge[b]));
    puts("iteration49 32-bit fixed square root matches exact 64-bit reference: PASS");
    return 0;
}
