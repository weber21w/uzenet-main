#include <string.h>
#include <avr/io.h>
#include <avr/interrupt.h>
#include "joust7800_types.h"
volatile u8 timing_result,timing_error,timing_marker;
volatile u32 timing_case;
volatile u8 sync_phase,sync_pulse,sync_flags;
u8 joust_native_stream_phase;
static u8 irq_phase,irq_pulse;
static volatile u8 irq_hits;
static u16 total_irq_hits,old_results,new_results;
extern u8 JoustBlankLinesRemaining(void),RefBlank(void),TimingRunWithIRQ(u8 (*)(void),u8);
extern void JoustWaitFreshVsync(void),RefFresh(void);
ISR(TIMER1_COMPA_vect){sync_pulse=irq_pulse;sync_phase=irq_phase;TIMSK1=0;irq_hits++;}
struct Script {u8 flags,phase,remaining,gets,pumps,audio,clears,n,events[16];};
static struct Script script;
static u8 mutate;
static void clobber(void){
 __asm__ volatile("ldi r18,165\n mov r0,r18\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
static void event(u8 code){if(script.n>=16){timing_error=4;return;}script.events[script.n++]=code;}
void ClearVsyncFlag(void){event(1);script.clears++;sync_flags&=254;clobber();}
u8 GetVsyncFlag(void){event(2);script.gets++;if(!script.remaining)sync_flags|=1;u8 result=sync_flags&1;
#if !JOUST_SAMPLE_AUDIO
 if(script.remaining)script.remaining--;
#endif
 clobber();return result;}
void JoustNet_Pump(void){event(3);script.pumps++;if(mutate)joust_native_stream_phase=2;clobber();}
void JoustAudio_Service(void){event(4);script.audio++;if(script.remaining)script.remaining--;if(mutate)joust_native_stream_phase++;clobber();}
static u8 zero(void){u8 value;__asm__ volatile("mov %0,r1":"=r"(value));return value==0;}
static u8 budget(u8 phase,u8 pulse){
 if(!phase)return (u8)(pulse/2+FIRST_RENDER_LINE-1);
 if(pulse>SYNC_HSYNC_PULSES-FIRST_RENDER_LINE)return (u8)(pulse-(SYNC_HSYNC_PULSES-FIRST_RENDER_LINE)-1);
 if(pulse<SYNC_HSYNC_PULSES-FIRST_RENDER_LINE-FRAME_LINES)return (u8)(pulse+9+FIRST_RENDER_LINE-1);
 return 0;
}
static u8 stable(u8 phase,u8 pulse){
 sync_phase=phase;sync_pulse=pulse;timing_marker=1;u8 actual=JoustBlankLinesRemaining();timing_marker=2;
 if(!zero())timing_error=1;timing_marker=3;u8 expected=RefBlank();timing_marker=4;
 if(actual!=expected || actual!=budget(phase,pulse))timing_error=2;
 timing_case++;return !timing_error;
}
static u8 interrupted(u8 pair,u8 delay){
 u8 old_pulse=pair<2?248:50,old_phase=1,new_pulse=pair<2?8:9,new_phase=0;
 if(pair&1){u8 temp=old_pulse;old_pulse=new_pulse;new_pulse=temp;temp=old_phase;old_phase=new_phase;new_phase=temp;}
 u8 old=budget(old_phase,old_pulse),new=budget(new_phase,new_pulse);
 sync_phase=old_phase;sync_pulse=old_pulse;irq_phase=new_phase;irq_pulse=new_pulse;irq_hits=0;
 timing_marker=1;u8 actual=TimingRunWithIRQ(JoustBlankLinesRemaining,delay);timing_marker=2;
 if(!zero())timing_error=1;total_irq_hits+=irq_hits;
 sync_phase=old_phase;sync_pulse=old_pulse;irq_hits=0;
 timing_marker=3;u8 expected=TimingRunWithIRQ(RefBlank,delay);timing_marker=4;total_irq_hits+=irq_hits;
 if((actual!=old && actual!=new) || (expected!=old && expected!=new))timing_error=3;
 if(actual==old)old_results++;if(actual==new)new_results++;
 timing_case++;return !timing_error;
}
static void init_script(u8 flags,u8 phase,u8 delay){memset(&script,0,sizeof script);sync_flags=flags;joust_native_stream_phase=phase;script.remaining=delay;}
static u8 fresh(u8 flags,u8 phase,u8 delay){
 init_script(flags,phase,delay);timing_marker=1;JoustWaitFreshVsync();timing_marker=2;
 if(!zero())timing_error=1;script.flags=sync_flags;script.phase=joust_native_stream_phase;struct Script actual=script;
 init_script(flags,phase,delay);timing_marker=3;RefFresh();timing_marker=4;script.flags=sync_flags;script.phase=joust_native_stream_phase;
 if(memcmp(&actual,&script,sizeof script) || script.clears!=2 || script.audio!=(JOUST_SAMPLE_AUDIO?delay:0) || sync_flags!=(flags&254))timing_error=5;
 timing_case++;return !timing_error;
}
int main(void){
#if TIMING_TEST_KIND==0
 for(u16 phase=0;phase<256;phase++)for(u16 pulse=0;pulse<256;pulse++)if(!stable(phase,pulse))goto bad;
 for(u8 pair=0;pair<4;pair++)for(u8 delay=0;delay<128;delay++)if(!interrupted(pair,delay))goto bad;
 if(!total_irq_hits || !old_results || !new_results){timing_error=6;goto bad;}
#else
 for(u16 flags=FLAGS_BEGIN;flags<FLAGS_END;flags++)for(u16 phase=0;phase<256;phase++)for(u8 delay=0;delay<4;delay++)for(mutate=0;mutate<2;mutate++)if(!fresh(flags,phase,delay))goto bad;
#endif
 timing_result=0xa5;for(;;){}
bad:timing_result=0x5a;for(;;){}
}
