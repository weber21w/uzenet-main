#include <assert.h>
#include <stdio.h>
#include "un_radio_pace.h"
static uint8_t output[65536];static size_t output_n;
static uint32_t clock_us,queued_us,extra_delay,drains,delays,writes;
static int fail_write,fail_drain;
static uint32_t now(void *p){(void)p;return clock_us;}
static int write_bytes(void *p,const uint8_t *data,size_t n)
{
    (void)p;if(fail_write)return 0;
    assert(output_n+n<=sizeof output);memcpy(output+output_n,data,n);output_n+=n;
    queued_us+=(uint32_t)(n*10000000u/298295u);writes++;return 1;
}
static int drain(void *p){(void)p;if(fail_drain)return 0;clock_us+=queued_us;queued_us=0;drains++;return 1;}
static void delay(void *p,uint32_t us){(void)p;clock_us+=us+extra_delay;delays++;}
static const UnRadioPaceIO io={NULL,now,write_bytes,drain,delay};
static unsigned frame(uint8_t *p,unsigned bits,unsigned wrapper)
{
    unsigned prefix=wrapper==2?17u:wrapper==1?9u:0u;
    unsigned len=7u+30u*bits+prefix;p[0]=0xf1;p[1]=len;memset(p+2,0x37,len);
    if(prefix)p[2]=wrapper==2?'Y':'X';
    uint8_t *a=p+2+prefix;a[0]='A';a[1]=240;a[2]=0x40|bits;a[3]=128;a[4]=16;
    return len+2u;
}
static void reset(void){output_n=queued_us=extra_delay=drains=delays=writes=0;clock_us=1000;fail_write=fail_drain=0;}
int main(void)
{
    const uint8_t up[]="\xf1\x12" "Link 298295/PCM128" "\xf1\x07" "Audio47";
    for(unsigned split=0;split<=sizeof up-1;++split){
        UnRadioArm arm={0};un_radio_arm_feed(&arm,up,split);un_radio_arm_feed(&arm,up+split,sizeof up-1-split);
        assert(arm.linked && arm.enabled);un_radio_arm_reset(&arm);assert(!arm.enabled);
    }
    UnRadioArm arm={0};un_radio_arm_feed(&arm,(const uint8_t *)"\xf1\x07" "Audio47",9);assert(!arm.enabled);
    uint8_t wire[512],input[8192];
    for(unsigned bits=1;bits<=4;++bits)for(unsigned wrapper=0;wrapper<3;++wrapper){
        unsigned n=frame(wire,bits,wrapper);
        if(wire[1]>144)continue;
        assert(un_radio_frame_samples(wire,n)==240);
        for(unsigned split=0;split<=n;++split){
            UnRadioPace s={0};reset();
            assert(un_radio_pace_feed(&s,&io,wire,split)==(int)split);
            assert(un_radio_pace_feed(&s,&io,wire+split,n-split)==(int)(n-split));
            assert(output_n==n && !memcmp(output,wire,n) && s.frames==1 && s.samples==240);
        }
    }
    for(unsigned wrap=0;wrap<2;++wrap){
        reset();if(wrap)clock_us=UINT32_MAX-10000u;
        UnRadioPace s={0};unsigned n=frame(wire,1,0),count=0;
        for(unsigned i=0;i<25;++i){memcpy(input+count,wire,n);count+=n;}
        uint32_t first=clock_us;assert(un_radio_pace_feed(&s,&io,input,count)==(int)count);
        assert(s.samples==6000 && s.frames==25 && s.windows==5 && s.window_samples==1200);
        assert(s.waits==4 && delays==4 && drains==5);
        assert((uint32_t)(clock_us-first)>=4u*((1200u*1000000u+UN_RADIO_PCM_RATE-1)/UN_RADIO_PCM_RATE));
        assert(output_n==count && !memcmp(output,input,count));
        /* An urgent non-audio tunnel is never held for a PCM deadline. */
        uint8_t control[]={0xf3,2,7,9};unsigned previous_delays=delays;
        assert(un_radio_pace_feed(&s,&io,control,sizeof control)==sizeof control && delays==previous_delays);
        extra_delay=50000;assert(un_radio_pace_feed(&s,&io,wire,n)==(int)n);
        assert(s.window_start==clock_us && s.window_samples==240); /* no catch-up debt */
    }
    for(unsigned which=0;which<2;++which){
        reset();UnRadioPace s={0};unsigned n=frame(wire,1,0);
        if(which)fail_write=1;else fail_drain=1;
        assert(un_radio_pace_feed(&s,&io,wire,n)<0 && s.failed);
        unsigned before=writes;fail_write=fail_drain=0;
        assert(un_radio_pace_feed(&s,&io,wire,n)<0 && writes==before);
    }
    assert(sizeof(UnRadioPace)<320);
    puts("PASS: explicit Radio arm, every frame split/depth/wrapper, exact bytes,1200sample bursts, wire drain, urgent controls, timer wrap, late wake and poisoned I/O");
}
