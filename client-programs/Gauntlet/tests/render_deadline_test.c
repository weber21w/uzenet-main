#include <stdint.h>
typedef uint8_t u8;typedef uint16_t u16;
volatile u8 s240_enabled,sync_pulse,sync_phase,first_render_line,s240_busy,s240_missed,s240_yields;
volatile u16 s240_frames;
volatile u8 passed;volatile u16 failure,cases;
static u8 mode,cleared,restored,waited;
extern u8 RenderDeadline(u8),RenderCheckpoint(u8);
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
void RestorePairLut(void){CHECK(s240_busy);restored=1;}
void ClearVsyncFlag(void){CHECK(s240_busy&&restored);cleared=1;}
void WaitVsync(int n){CHECK(n==1&&!s240_busy&&restored&&cleared);waited=1;if(mode==1)++s240_missed;else s240_frames+=mode==2?256:1;}
int main(void){
 const u8 first[3]={0,36,100},reserves[5]={0,3,8,14,32};
 for(u8 enabled=0;enabled<3;++enabled)for(u8 f=0;f<3;++f)for(u8 phase=0;phase<2;++phase)for(u16 pulse=0;pulse<256;++pulse)for(u8 r=0;r<5;++r){
  s240_enabled=enabled;first_render_line=first[f];sync_phase=phase;sync_pulse=pulse;
  u8 threshold=252-first[f],delta=pulse-threshold;
  u8 expected=enabled==1&&phase&&pulse>=threshold&&(!delta||(u8)(delta-1)<reserves[r]);
  CHECK(RenderDeadline(reserves[r])==expected);++cases;
 }
 for(u16 seed=0;seed<256;++seed)for(u8 busy=1;busy<3;++busy)for(u8 m=0;m<4;++m){
  mode=m;s240_enabled=1;first_render_line=36;sync_phase=1;sync_pulse=m==3?250:220;
  s240_busy=busy;s240_missed=seed;s240_yields=seed^0xa5;s240_frames=seed*257;u16 frames=s240_frames;
  restored=cleared=waited=0;u8 yielded=s240_yields,result=RenderCheckpoint(8);
  CHECK(s240_busy==busy);
  if(m==3)CHECK(!result&&!restored&&!cleared&&!waited&&s240_missed==seed&&s240_yields==yielded&&s240_frames==frames);
  else{
   CHECK(result&&restored&&cleared&&waited&&s240_missed==(u8)(seed+1));
   CHECK(s240_yields==(u8)(yielded+(m!=1)));
   CHECK(s240_frames==(u16)(frames+(m==1?0:m==2?256:1)));
  }
  ++cases;
 }
 CHECK(cases==25088);passed=1;test_done();for(;;){}
}
