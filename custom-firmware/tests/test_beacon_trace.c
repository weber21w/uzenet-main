#include <assert.h>
#include <stdio.h>
#include "un_beacon_trace.h"
#include "un_link_liveness.h"
static const uint8_t ap[6]={2,0x70,3,0x5a,0x83,0x4a};
static void frame(uint8_t *f,uint8_t fc,const uint8_t *from){memset(f,0,40);f[0]=fc;memcpy(f+10,from,6);f[32]=100;}
int main(void){
    UnBeaconTrace t;memset(&t,0,sizeof t);uint8_t f[40],other[6]={1,2,3,4,5,6};uint32_t p5[6],p6[6];
    frame(f,0x80,ap);assert(unbt_classify(f,ap)==UNBT_BEACON);
    frame(f,0x50,ap);assert(unbt_classify(f,ap)==UNBT_PROBE_RESP);
    frame(f,0x80,other);assert(unbt_classify(f,ap)==UNBT_NONE);
    frame(f,0x08,ap);assert(unbt_classify(f,ap)==UNBT_NONE); /* data from the AP */
    /* Nothing counts before association. */
    unbt_irq(&t,UNBT_BEACON,1);unbt_stack(&t,UNBT_BEACON,1,f);assert(!t.irq_frames && !t.stack_beacons);
    unbt_connect(&t,ap,(const uint8_t *)"SpectrumSetup-2B",16,1000,0);
    frame(f,0x80,ap);
    for(uint32_t ms=1100;ms<=2000;ms+=100){unbt_irq(&t,UNBT_BEACON,ms*160000u);unbt_stack(&t,UNBT_BEACON,ms,f);}
    /* Then 8 s of data only, with pool failures, before the drop. */
    for(int i=0;i<500;i++){unbt_irq(&t,UNBT_NONE,0);unbt_pool(&t,i%50!=0);}
    unbt_disconnect(&t,10000,10000u*160000u,160000u);
    assert(t.stack_beacons==10 && t.irq_beacons==10 && t.interval_tu==100);
    assert(t.snap_stack_gap_ms==8000 && t.snap_irq_gap_ms==8000 && t.max_stack_gap_ms==8000);
    assert(t.snap_frames==500 && t.snap_pool_fail==10 && t.connected_ms==9000);
    unbt_disconnect(&t,11000,0,160000u);assert(t.connected_ms==9000); /* repeat events ignored */
    unbt_pages(&t,12000,p5,p6);
    assert(p5[0]==(UNBT_MAGIC<<16|100) && p5[1]==10 && p5[5]==9000 && p6[0]==10 && p6[1]==490 && p6[5]==(500u|10u<<16));
    /* Multiple BSSID: profile listing our SSID; another SSID; none; truncation. */
    {
        uint8_t b[96]={0};unsigned n=12;const char *ssid="SpectrumSetup-2B";
        b[n++]=0;b[n++]=0;                          /* hidden SSID of the transmitter */
        b[n++]=71;b[n++]=1+2+4+2+16+3;b[n++]=4;     /* Multiple BSSID, max indicator */
        b[n++]=0;b[n++]=4+2+16+3;                    /* nontransmitted profile */
        b[n++]=83;b[n++]=2;b[n++]=0x11;b[n++]=0x04;  /* capability */
        b[n++]=0;b[n++]=16;memcpy(b+n,ssid,16);n+=16;
        b[n++]=85;b[n++]=1;b[n++]=1;                 /* BSSID index */
        assert(unbt_mbssid(b,n,(const uint8_t *)ssid,16)==UNBT_SIBLING_LISTS_US);
        assert(unbt_mbssid(b,n,(const uint8_t *)"Quantum BDT",11)==UNBT_SIBLING_MBSSID);
        assert(unbt_mbssid(b,14,(const uint8_t *)ssid,16)==UNBT_SIBLING);
        for(unsigned cut=15;cut<n;cut++)assert(unbt_mbssid(b,cut,(const uint8_t *)ssid,16)!=UNBT_SIBLING_LISTS_US);
        b[15]=255;assert(unbt_mbssid(b,n,(const uint8_t *)ssid,16)!=UNBT_SIBLING_LISTS_US); /* overlong element */
        b[15]=1+2+4+2+16+3;assert(unbt_mbssid(b,n,(const uint8_t *)ssid,16)==UNBT_SIBLING_LISTS_US);
        uint8_t s[40];frame(s,0x80,ap);s[10]=0;assert(unbt_is_sibling(s,ap));
        s[15]^=1;assert(!unbt_is_sibling(s,ap));frame(s,0x80,ap);assert(!unbt_is_sibling(s,ap));
        UnBeaconTrace u;memset(&u,0,sizeof u);unbt_connect(&u,ap,(const uint8_t *)ssid,16,0,0);
        unbt_sample(&u,b,n);assert(u.sample[0]==0 && u.sample[1]==71 && u.sample[2]==0xff);
        unbt_sibling(&u,UNBT_SIBLING_LISTS_US,1,7000);unbt_sibling(&u,UNBT_SIBLING,0,7100);
        assert(u.sibling_beacons==2 && u.sibling_lists_us==1 && u.fed==1 && u.stack_last_ms==7000 && u.max_stack_gap_ms==7000);
        /* A stamp from before the last reset (another task) must not wrap. */
        unbt_mark(&u,6900);assert(u.stack_last_ms==7000 && u.max_stack_gap_ms==7000);
        unbt_mark(&u,7100);assert(u.stack_last_ms==7100 && u.max_stack_gap_ms==7000);
        unbt_disconnect(&u,7050,0,160000u);assert(u.snap_stack_gap_ms==0);
        uint32_t p7[6];unbt_page7(&u,p7);assert(p7[3]==1 && (p7[4]&0xffff)==(71u<<8));
    }
    /* Data liveness rate limit: first frame due, then once per interval,
     * including across 32-bit millisecond wrap. */
    {
        UnLiveness l;memset(&l,0,sizeof l);
        assert(unl_due(&l,1000,500));unl_done(&l,1000);
        assert(!unl_due(&l,1100,500) && !unl_due(&l,1499,500));
        assert(unl_due(&l,1500,500));unl_done(&l,1500);
        assert(l.frames==4 && l.rearms==2);
        l.last_ms=0xffffff00u;assert(!unl_due(&l,0x000000f0u,500) && unl_due(&l,0x00000200u,500));
    }
    puts("beacon trace: ok");return 0;
}
