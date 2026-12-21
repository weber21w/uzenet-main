#include <stdint.h>
typedef uint8_t u8;typedef uint16_t u16;
volatile u8 s240_busy,s240_missed,s240_yields;
volatile u16 s240_frames;
volatile u8 passed;volatile u16 failure,cases;
static u16 seed;
static u8 late,length,trace[32],expected_trace[32];
extern u8 RenderCheckpoint(u8);
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
static void event(u8 tag,u8 arg){
    CHECK(length+7<=sizeof trace);
    trace[length++]=tag;trace[length++]=arg;trace[length++]=s240_busy;
    trace[length++]=s240_frames;trace[length++]=s240_frames>>8;
    trace[length++]=s240_missed;trace[length++]=s240_yields;
}
u8 __attribute__((noinline)) RenderDeadline(u8 reserve){
    event(0,reserve);s240_busy^=(seed&16)?128:0;return late;
}
void __attribute__((noinline)) RestorePairLut(void){
    event(1,0);s240_frames+=seed&3;s240_busy+=2;
}
void __attribute__((noinline)) ClearVsyncFlag(void){
    event(2,0);s240_frames+=(seed>>2)&1;s240_busy^=48;
}
void __attribute__((noinline)) WaitFrame(void){
    event(3,0);CHECK(!s240_busy);
    u8 mode=(seed>>3)%3;
    s240_frames+=mode==0?0:mode==1?1:65535;
    s240_busy=seed^85;
}
static u8 __attribute__((noinline)) reference(u8 reserve){
    if(!RenderDeadline(reserve))return 0;
    u8 busy=s240_busy;
    RestorePairLut();u16 frames=s240_frames;
    ClearVsyncFlag();s240_busy=0;WaitFrame();s240_busy=busy;
    if(s240_frames!=frames){++s240_missed;++s240_yields;}
    return 1;
}
static void init(void){
    s240_busy=seed;s240_frames=(seed*251U)^65532U;
    s240_missed=seed*17;s240_yields=~seed;length=0;
}
int main(void){
    const u8 deadlines[3]={0,1,255},reserves[3]={0,8,255};
    for(seed=0;seed<1024;++seed)for(u8 a=0;a<3;++a)for(u8 b=0;b<3;++b){
        late=deadlines[a];init();u8 want=reference(reserves[b]);
        u8 busy=s240_busy,missed=s240_missed,yields=s240_yields,n=length;
        u16 frames=s240_frames;
        for(u8 i=0;i<n;++i)expected_trace[i]=trace[i];
        init();CHECK(RenderCheckpoint(reserves[b])==want);
        CHECK(s240_busy==busy&&s240_frames==frames);
        CHECK(s240_missed==missed&&s240_yields==yields&&length==n);
        for(u8 i=0;i<n;++i)CHECK(trace[i]==expected_trace[i]);
        ++cases;
    }
    CHECK(cases==9216);passed=1;test_done();for(;;){}
}
