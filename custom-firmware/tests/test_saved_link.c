/* Deferred saved link: start-pulse qualification and the boot hold decision. */
#include <assert.h>
#include <stdio.h>
#include "un_saved_link.h"
#include "un_tls_session.h"
#include "un_wifi_fast.h"
#include "un_session.h"

/* The entry sampler links with the session codec; nothing is sent here. */
void un_put(uint8_t b){(void)b;assert(0);}

static uint32_t now;
/* Hold the level for ms milliseconds at the firmware's 5 ms sampling;
 * count accepted requests. */
static int hold(UnLinkPulse *p,int high,uint32_t ms){
    int hits=0;
    for(uint32_t t=0;t<ms;t+=5){hits+=unlp_sample(p,high,now);now+=5;}
    return hits;
}
static int pulse(uint32_t idle_ms,uint32_t low_ms){
    UnLinkPulse p={0,0};
    int hits=hold(&p,1,idle_ms);
    hits+=hold(&p,0,low_ms);
    hits+=hold(&p,1,50);
    return hits;
}
/* The released entry sampler, fed the same waveform. */
static int entry(uint32_t idle_ms,uint32_t low_ms){
    UnTrigger t={0};int hits=0;
    for(uint32_t x=0;x<idle_ms;x+=5){hits+=un_trigger_sample(&t,1,now);now+=5;}
    for(uint32_t x=0;x<low_ms;x+=5){hits+=un_trigger_sample(&t,0,now);now+=5;}
    for(uint32_t x=0;x<50;x+=5){hits+=un_trigger_sample(&t,1,now);now+=5;}
    return hits;
}

int main(void){
    /* Accepted range, at both edges of the 5 ms sample grid. */
    assert(pulse(200,150)==1);
    assert(pulse(200,200)==1);
    assert(pulse(200,400)==1);
    /* Too short (the entry range and the gap above it), too long, held low. */
    assert(pulse(200,30)==0);
    assert(pulse(200,100)==0);
    assert(pulse(200,140)==0);
    assert(pulse(200,410)==0);
    assert(pulse(200,5000)==0);
    /* Not armed: the line must be high for 100 ms first, so a pulse right
     * after boot or after a reset is not a request. */
    assert(pulse(50,200)==0);
    {UnLinkPulse p={0,0};assert(hold(&p,0,200)+hold(&p,1,50)==0);}
    /* One request per pulse; the next needs its own 100 ms high. */
    {
        UnLinkPulse p={0,0};
        assert(hold(&p,1,200)==0);
        assert(hold(&p,0,200)==0);
        assert(hold(&p,1,20)==1);
        assert(hold(&p,0,200)+hold(&p,1,50)==0);   /* only 20 ms high */
        assert(hold(&p,1,150)==0);
        assert(hold(&p,0,200)+hold(&p,1,50)==1);
    }
    /* Millisecond clock wrap mid-pulse. */
    now=0xffffff00u;assert(pulse(200,200)==1);
    /* The two pulses never overlap: entry ignores every start pulse and the
     * start sampler ignores every entry pulse. */
    for(uint32_t low=150;low<=400;low+=5)assert(entry(200,low)==0);
    for(uint32_t low=20;low<=100;low+=5){assert(entry(200,low)==1);assert(pulse(200,low)==0);}
    /* Third PA7 pulse band (500..900 ms): pure-binary no-TLS entry.
     * Strictly disjoint from 20..100 ms (entry) and 150..400 ms (saved link). */
    {
        UnLinkPulse cp={0,0};
        int hits=0;
        for(uint32_t t=0;t<200;t+=5){hits+=uncp_sample(&cp,1,now);now+=5;}
        for(uint32_t t=0;t<600;t+=5){hits+=uncp_sample(&cp,0,now);now+=5;}
        for(uint32_t t=0;t<50;t+=5){hits+=uncp_sample(&cp,1,now);now+=5;}
        assert(hits==1);
        /* Boundary & disjointness checks */
        for(uint32_t low=20;low<=950;low+=5){
            UnLinkPulse p2={0,0};
            int h=0;
            for(uint32_t t=0;t<200;t+=5){h+=uncp_sample(&p2,1,now);now+=5;}
            for(uint32_t t=0;t<low;t+=5){h+=uncp_sample(&p2,0,now);now+=5;}
            for(uint32_t t=0;t<50;t+=5){h+=uncp_sample(&p2,1,now);now+=5;}
            int want=(low>=500 && low<=900);
            assert(h==want);
            if(want){assert(entry(200,low)==0);assert(pulse(200,low)==0);}
        }
        /* Wrap-around mid-pulse */
        now=0xfffffe00u;
        UnLinkPulse p3={0,0};
        int h3=0;
        for(uint32_t t=0;t<200;t+=5){h3+=uncp_sample(&p3,1,now);now+=5;}
        for(uint32_t t=0;t<600;t+=5){h3+=uncp_sample(&p3,0,now);now+=5;}
        for(uint32_t t=0;t<50;t+=5){h3+=uncp_sample(&p3,1,now);now+=5;}
        assert(h3==1);
    }
    /* Boot: hold only an enabled link, and only with deferral on. */
    {
        uint8_t on[144]={1},off[144]={0};
        assert(unsl_hold(1,on));
        assert(!unsl_hold(0,on));
        assert(!unsl_hold(1,off));
        assert(!unsl_hold(1,0));
    }
    /* Session entry: a held link is asked to start once, then entry waits
     * for passthrough, a failed start, or 50 ms. */
    {
        UnLinkEntry e={0,0};
        assert(unsl_entry(&e,UNSL_BOOT,1,0)==UNSL_ENTER);
        assert(unsl_entry(&e,UNSL_NONE,0,0)==UNSL_ENTER);
        assert(unsl_entry(&e,UNSL_STARTED,0,0)==UNSL_ENTER && !e.asked);
        assert(unsl_entry(&e,UNSL_HELD,0,1000)==UNSL_REQUEST);
        assert(unsl_entry(&e,UNSL_HELD,0,1010)==UNSL_WAIT);      /* never asks twice */
        assert(unsl_entry(&e,UNSL_STARTING,0,1020)==UNSL_WAIT);
        assert(unsl_entry(&e,UNSL_STARTED,0,1030)==UNSL_WAIT);   /* AT task not in passthrough yet */
        assert(unsl_entry(&e,UNSL_STARTED,1,1040)==UNSL_ENTER && !e.asked);
        assert(unsl_entry(&e,UNSL_HELD,0,2000)==UNSL_REQUEST);
        assert(unsl_entry(&e,UNSL_FAILED,0,2010)==UNSL_ENTER);
        assert(unsl_entry(&e,UNSL_HELD,0,0xfffffff0u)==UNSL_REQUEST);
        assert(unsl_entry(&e,UNSL_HELD,0,0xfffffff0u+49u)==UNSL_WAIT);
        assert(unsl_entry(&e,UNSL_HELD,0,0xfffffff0u+50u)==UNSL_ENTER); /* wrap; held on: enter anyway */
    }
    /* Separate UzeNet-only record validation, conversion, and migration. */
    {
        uint8_t stock[UN_LINK_RECORD_BYTES]={0};
        UnLinkRecord rec={0},loaded={0};
        stock[0]=1;stock[1]=0;stock[2]=2;
        stock[4]='u';stock[5]='z';stock[6]='e';stock[7]='n';stock[8]='e';stock[9]='t';stock[10]='.';stock[11]='u';stock[12]='s';
        stock[72]=34567u&0xffu;stock[73]=34567u>>8;stock[76]=60;stock[77]=0;
        assert(unsl_from_stock(stock,&rec));
        assert(rec.version==UN_LINK_VERSION && rec.kind==UN_LINK_KIND_SSL && rec.port==34567u && rec.keepalive==60u && rec.auth==3u && rec.ca==1u);
        assert(unsl_valid(&rec));
        uint8_t back[UN_LINK_RECORD_BYTES];
        unsl_to_stock(&rec,back);
        assert(back[0]==1 && back[1]==0 && back[2]==2 && back[72]==(34567u&0xffu) && back[73]==(34567u>>8) && back[76]==60);
        /* SSLv6 migration */
        stock[2]=5;assert(unsl_from_stock(stock,&loaded) && loaded.kind==UN_LINK_KIND_SSLV6);
        unsl_to_stock(&loaded,back);assert(back[2]==5);
        /* Non-UzeNet stock records are never migrated. */
        stock[72]=443u&0xffu;stock[73]=443u>>8;assert(!unsl_from_stock(stock,&loaded));
        stock[72]=34567u&0xffu;stock[73]=34567u>>8;stock[2]=0;assert(!unsl_from_stock(stock,&loaded));
        stock[2]=2;stock[0]=0;assert(!unsl_from_stock(stock,&loaded));
        rec.auth=4;assert(!unsl_valid(&rec));
        /* Fast initial reconnect interval vs steady saved reconnect backoff. */
        rec.auth=3;rec.reconnect=15u;
        assert(unsl_reconnect_100ms(&rec,1)==UN_LINK_FAST_RETRY_100MS);
        assert(unsl_reconnect_100ms(&rec,0)==15u);
        rec.reconnect=0u;
        assert(unsl_reconnect_100ms(&rec,0)==10u);
    }
    /* Fast Wi-Fi reconnect hint (BSSID + channel) validation & fallback. */
    {
        UnWifiFastState wf={0};
        const uint8_t ssid[]="HomeNet";
        const uint8_t other[]="OtherNet";
        const uint8_t bssid[6]={0xaa,0xbb,0xcc,0xdd,0xee,0x01};
        const uint8_t bssid2[6]={0xaa,0xbb,0xcc,0xdd,0xee,0x02};
        assert(!unwf_should_apply(&wf,ssid,7,0,0));
        assert(unwf_on_connected(&wf,ssid,7,bssid,6)==1);
        assert(wf.loaded && wf.save_pending && unwf_valid(&wf.hint));
        /* Identical reconnect does not rewrite NVS. */
        wf.save_pending=0;
        assert(unwf_on_connected(&wf,ssid,7,bssid,6)==0 && !wf.save_pending);
        /* Next boot: hint applies for matching SSID when user did not pin. */
        wf.connected=0;wf.applied=0;
        assert(unwf_should_apply(&wf,ssid,7,0,0)==1);
        assert(unwf_should_apply(&wf,other,8,0,0)==0);
        assert(unwf_should_apply(&wf,ssid,7,1,0)==0);
        assert(unwf_should_apply(&wf,ssid,7,0,11)==0);
        /* Disconnect before connecting clears RAM hint for full-scan fallback. */
        wf.applied=1;
        assert(unwf_on_disconnected(&wf)==1 && !wf.applied);
        assert(unwf_on_disconnected(&wf)==0);
        /* Channel/BSSID change updates hint and queues one NVS save. */
        assert(unwf_on_connected(&wf,ssid,7,bssid2,11)==1 && wf.save_pending && wf.hint.channel==11);
        /* Corrupt checksum is rejected. */
        wf.connected=0;wf.hint.check^=1u;
        assert(!unwf_valid(&wf.hint) && !unwf_should_apply(&wf,ssid,7,0,0));
    }
    /* TLS 1.2 persisted session ticket framing, host-binding, and corruption checks. */
    {
        uint8_t packed[128], body[24];
        for(unsigned i=0;i<sizeof(body);++i)body[i]=(uint8_t)(0x41u+i);
        uint32_t h1=unts_endpoint_hash("uzenet.us",34567u,3u,0u,1u);
        uint32_t h2=unts_endpoint_hash("other.us",34567u,3u,0u,1u);
        uint32_t h3=unts_endpoint_hash("uzenet.us",34568u,3u,0u,1u);
        assert(h1!=h2 && h1!=h3);
        size_t n=unts_pack(packed,sizeof(packed),h1,body,sizeof(body));
        assert(n==sizeof(UnTlsTicketHeader)+sizeof(body));
        const uint8_t *out=NULL;size_t out_len=0;
        assert(unts_unpack(packed,n,h1,&out,&out_len)==1);
        assert(out_len==sizeof(body) && memcmp(out,body,sizeof(body))==0);
        assert(unts_unpack(packed,n,h2,&out,&out_len)==0);
        assert(unts_unpack(packed,n-1u,h1,&out,&out_len)==0);
        packed[sizeof(UnTlsTicketHeader)+3]^=0x80u;
        assert(unts_unpack(packed,n,h1,&out,&out_len)==0);
        assert(unts_pack(packed,sizeof(UnTlsTicketHeader)+4u,h1,body,sizeof(body))==0);
    }
    puts("PASS: a UN session entry starts a held link once and enters on passthrough, a failed start or after 50 ms");
    puts("PASS: saved-link start pulse 150..400 ms after 100 ms high, one per pulse, wrap-safe, disjoint from the 20..100 ms entry pulse; boot holds only an enabled link with deferral on");
    puts("PASS: separate uzenet/link record validation, stock conversion, SSL/SSLv6 migration filter, fast reconnect interval, and Wi-Fi BSSID/channel fast-connect fallback");
    return 0;
}
