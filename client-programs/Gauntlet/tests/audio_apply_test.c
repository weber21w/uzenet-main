#include <stdint.h>
#include <avr/io.h>
typedef uint8_t u8;typedef uint16_t u16;
volatile u8 ApuPulse1Amp,ApuPulse1DutyLimit,ApuPulse1StepLo,ApuPulse1StepHi;
volatile u8 ApuPulse2Amp,ApuPulse2DutyLimit,ApuPulse2StepLo,ApuPulse2StepHi;
volatile u8 ApuTriAmp,ApuTriStepLo,ApuTriStepHi;
volatile u8 ApuNoiseAmp,ApuNoiseMode,ApuNoiseReload8;
extern void GameAudioApply(const u8 *,const u8 *,u8);
volatile u8 passed;volatile u16 failure;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
int main(void){
    u8 music[16],effect[8];
    for(u16 seed=0;seed<256;++seed){
        for(u8 i=0;i<16;++i)music[i]=seed+i*29;
        for(u8 i=0;i<8;++i)effect[i]=seed+i*73;
        for(u8 mask=0;mask<16;++mask)for(u8 enabled=0;enabled<2;++enabled){
            SREG=enabled?128:0;
            GameAudioApply(music,effect,mask);
            CHECK(!!(SREG&128)==enabled);
            u8 actual[14]={ApuPulse1Amp,ApuPulse1DutyLimit,ApuPulse1StepLo,ApuPulse1StepHi,
                ApuPulse2Amp,ApuPulse2DutyLimit,ApuPulse2StepLo,ApuPulse2StepHi,
                ApuTriAmp,ApuTriStepLo,ApuTriStepHi,ApuNoiseAmp,ApuNoiseMode,ApuNoiseReload8};
            u8 at=0;
            for(u8 c=0;c<4;++c){
                const u8 *s=(mask&(1<<c))?effect+(c==3?4:0):music+c*4;
                CHECK(actual[at++]==s[0]);
                if(c<2){CHECK(actual[at++]==s[1]);CHECK(actual[at++]==s[2]);CHECK(actual[at++]==s[3]);}
                else if(c==2){CHECK(actual[at++]==s[2]);CHECK(actual[at++]==s[3]);}
                else {CHECK(actual[at++]==!!s[1]);CHECK(actual[at++]==(s[2]?s[2]:1));}
            }
        }
    }
    passed=1;test_done();for(;;);
}
