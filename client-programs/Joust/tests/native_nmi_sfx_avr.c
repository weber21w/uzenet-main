#include "joust7800_ram.h"
#include "joust7800_consts.h"
#include "joust_uzebox_input.h"
#include <string.h>
u8 ram[JOUST7800_RAM_SIZE];
InputState joust_native_input;
volatile u8 service_result,service_error,service_marker;
volatile u32 service_case;
extern void NmiProcessNormalGame(void),RefNmi(void),JoustServiceSFXVoice(u8),RefVoice(u8);
static u8 before[75],after[75];
static void capture(u8 *p){memcpy(p,ram,64);memcpy(p+64,RP(SFXVoiceTimerBase),8);memcpy(p+72,RP(SWCHA),3);}
static void restore(const u8 *p){memcpy(ram,p,64);memcpy(RP(SFXVoiceTimerBase),p+64,8);memcpy(RP(SWCHA),p+72,3);}
static u8 zero(void){u8 v;__asm__ volatile("mov %0,r1":"=r"(v));return v;}
static u8 check(u8 a,u8 b){
 for(u8 i=0;i<75;i++)before[i]=i*37+a+b;restore(before);
 joust_native_input=(InputState){a,(u8)(a^b),(u8)(a^b^128),b};
 W8(P0LastFire,b);W8(P1LastFire,(u8)~b);W8(P0CurrentFire,a*73+b);W8(P1CurrentFire,(u8)~(a*73+b));
 W8(DemoMode,a+b);W8(TimerLo,a^b);W8(TimerHi,a+b);
 W8(SFXChannel0Index,a);W8(SFXChannel1Index,b);W8(SFXVoiceTimerBase,b);W8(SFXVoiceTimerBase+1,a);
 W8(SFXPitchCursorBase,a*73+b);W8(SFXPitchCursorBase+1,b*73+a);
#if SERVICE_TEST_KIND == 0
 joust_native_input.p0_fire=a;joust_native_input.p1_fire=a^128;
#elif SERVICE_TEST_KIND == 1 || SERVICE_TEST_KIND == 2
 joust_native_input.p0_fire=(SERVICE_TEST_KIND==1?0:128)|(b&127);
 joust_native_input.p1_fire=(SERVICE_TEST_KIND==1?128:0)|(a&127);
 W8(P0LastFire,a);W8(P1LastFire,(u8)~a);W8(P0CurrentFire,b);W8(P1CurrentFire,(u8)~b);
#elif SERVICE_TEST_KIND == 3
 W8(TimerLo,a);W8(TimerHi,b);W8(DemoMode,0);
#else
 const u8 channel=(SERVICE_TEST_KIND-4)/2;
 RP(SFXChannel0Index)[channel]=a;
 RP(SFXVoiceTimerBase)[channel]=(SERVICE_TEST_KIND&1)?1:b;
 RP(SFXPitchCursorBase)[channel]=(SERVICE_TEST_KIND&1)?b:a*73+b;
#endif
 InputState input=joust_native_input;capture(before);
 service_marker=1;
#if SERVICE_TEST_KIND < 4
 NmiProcessNormalGame();
#else
 JoustServiceSFXVoice(channel);
#endif
 service_marker=2;
 if(zero() || memcmp(&input,&joust_native_input,sizeof input))service_error=1;
 capture(after);restore(before);
 service_marker=3;
#if SERVICE_TEST_KIND < 4
 RefNmi();
#else
 RefVoice(channel);
#endif
 service_marker=4;
 capture(before);
 if(zero() || memcmp(after,before,75) || memcmp(&input,&joust_native_input,sizeof input))service_error=2;
 service_case++;return !service_error;
}
int main(void){
 memset(ram,0xa5,sizeof ram);
 if(JoustRam_Index(SFXChannel1Index)>=64 || JoustRam_Index(P1CurrentFire)>=64 || JoustRam_Index(AUDV0)+1>=64 || JoustRam_Index(TimerLo)>=64){service_error=3;goto bad;}
 for(u16 a=0;a<256;a++)for(u16 b=0;b<256;b++)if(!check(a,b))goto bad;
 for(u16 i=64;i<sizeof ram;i++)if(!(i>=JoustRam_Index(SFXVoiceTimerBase) && i<JoustRam_Index(SFXVoiceTimerBase)+8) && !(i>=JoustRam_Index(SWCHA) && i<JoustRam_Index(SWCHA)+3) && ram[i]!=0xa5){service_error=4;goto bad;}
 service_result=0xa5;for(;;){}
bad:service_result=0x5a;for(;;){}
}
