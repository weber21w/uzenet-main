#include <stdint.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;
u8 primary_raw[35]={1},other_raw[35]={1};
volatile u8 passed;volatile u16 failure,cases;
extern void PlayerActorSwap(void),PlayerRenderSwap(void);
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
int main(void){
 const u8 actor[13]={0,1,2,3,4,5,14,15,21,22,28,29,31};
 const u8 render[9]={0,1,2,3,4,5,19,21,27};
 for(u16 seed=0;seed<4096;++seed)for(u8 type=0;type<2;++type){
  u8 a[35],b[35],expected_a[35],expected_b[35];
  for(u8 i=0;i<35;++i){primary_raw[i]=a[i]=expected_a[i]=(seed*29+(seed>>8)*13+i*37)^(seed>>(i&7));other_raw[i]=b[i]=expected_b[i]=seed*17+(seed>>8)*7+i*53;}
  const u8 *fields=type?render:actor;u8 n=type?9:13;
  for(u8 i=0;i<n;++i){u8 index=fields[i]+1;expected_a[index]=b[index];expected_b[index]=a[index];}
  if(type)PlayerRenderSwap();else PlayerActorSwap();
  CHECK(!memcmp(primary_raw,expected_a,35)&&!memcmp(other_raw,expected_b,35));
  if(type)PlayerRenderSwap();else PlayerActorSwap();
  CHECK(!memcmp(primary_raw,a,35)&&!memcmp(other_raw,b,35));++cases;
 }
 CHECK(cases==8192);passed=1;test_done();for(;;){}
}
