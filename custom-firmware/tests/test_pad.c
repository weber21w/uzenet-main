/* Portable client policy against the real ESP endpoint, including loss,
 * bounded UART rings, held RUN, four seats, delayed peers and tag wrap. */
#include "un_pad.h"
#include "un_endpoint.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static UnMinimal serial;
static UnPad pad;
static UnEndpoint endpoint;
static UrGame game;
static UrClient client;
static UnRx esp_rx;
static uint8_t tx[8],rx[32],wire[54],setup[25],body[12],low;
static unsigned th,tt,rh,rt,wp,wn,now,tail,pauses,peak,drop;
void um_drive(uint8_t v){if(low&&!v)pauses++;low=v;}
uint8_t um_pin(void){return !low;}
uint8_t um_write(uint8_t b){
    unsigned next=(th+1)&7;if(next==tt)return 0;
    tx[th]=b;th=next;return 1;
}
void un_put(uint8_t b){assert(wn<54);wire[wn++]=b;}
uint8_t ue_start(const uint8_t p[19],uint32_t t){
    (void)t;assert(!(p[18]&UE_DEFER));client.state=UC_TICKET;return 0;
}
static void service(void){
    now++;
    if(!wn && th!=tt){
        uint8_t b=tx[tt];tt=(tt+1)&7;
        uint8_t n=un_receive(&esp_rx,b);
        if(n){assert(esp_rx.data[0]==UE_REQUEST);ue_command(&endpoint,&game,&client,esp_rx.data+1,n-1,now);}
    }
    if(!wn)ue_service(&endpoint,&game,&client,now);
    if(wn && drop){wp=wn=0;drop=0;}
    if(wp<wn && (low||tail)){
        if(tail)tail--;
        unsigned next=(rh+1)&31;assert(next!=rt);rx[rh]=wire[wp++];rh=next;
        unsigned count=(rh-rt)&31;if(count>peak)peak=count;
        uint8_t was=low;um_flow(&serial,31-count);
        if(was&&!low)tail=serial.reserve;
        if(wp==wn)wp=wn=0;
    }
    ump_poll(&serial,&pad,(uint16_t)now,7);
    if(pad.phase<UMP_ROOM && now%3==0 && rh!=rt){
        uint8_t b=rx[rt];rt=(rt+1)&31;uint8_t n=um_byte(&serial,b);
        if(n)ump_accept(&serial,&pad,n);
    }
    um_flow(&serial,31-((rh-rt)&31));
    assert(pad.phase!=UMP_FAILED);
}
static void wait_event(unsigned event){
    unsigned until=now+3000;while((pad.phase!=event||serial.length) && now<until)service();
    if(pad.phase!=event||serial.length)fprintf(stderr,"event %u phase %u wire %u/%u RX %u/%u TX %u/%u pending %u frame %u next %u now %u awaiting %u granted %u\n",event,pad.phase,wp,wn,rt,rh,tt,th,serial.pending,(unsigned)endpoint.frame,(unsigned)client.next,now,endpoint.awaiting,endpoint.granted);
    assert(pad.phase==event && !serial.length);
}
static void topology(unsigned all,unsigned local,unsigned width,unsigned delay){
    memset(&serial,0,sizeof serial);memset(&pad,0,sizeof pad);memset(&esp_rx,0,sizeof esp_rx);
    ue_reset(&endpoint);ug_reset(&game);uc_reset(&client);
    th=tt=rh=rt=wp=wn=now=tail=drop=low=0;
    memset(setup,0,sizeof setup);setup[19]=__builtin_popcount(local);
    setup[20]=__builtin_popcount(all);setup[21]=width|0x80;setup[22]=delay;
    ump_begin(&serial,&pad,setup,0,13,2);
    /* Electrical handshake is covered by test_minimal_protocol + AVR tests. */
    serial.phase=UM_READY;
    for(unsigned i=0;i<300;i++)service();
    assert(pad.phase==UMP_CONNECT && endpoint.awaiting);
    assert(ur_history_init(&client.history,all,local,width));client.state=UC_READY;
    drop=1;wait_event(UMP_ROOM);
    assert(serial.rx.data[3]==local && serial.rx.data[4]==all);
    for(unsigned s=0;s<4;s++)if((all&~local)&(1u<<s)){
        client.pace.peer[s].mask=1u<<s;client.peers[s].mask=1u<<s;client.peers[s].known=1;
    }
    memset(setup,0xcc,sizeof setup); /* START borrow is now finished. */
    uint8_t samples[8];
    for(unsigned f=0;f<600;f++){
        unsigned at=0;for(unsigned s=0;s<4;s++)if(local&(1u<<s)){
            samples[at++]=(uint8_t)(f+s);if(width==2)samples[at++]=0x7e;
        }
        assert(ump_exchange(&serial,&pad,body,samples));
        for(unsigned i=0;i<25;i++)service();
        /* Remote arrival may be late; the ESP retains our submitted sample. */
        client.history.floor=client.acked=client.released;
        uint8_t actual[8]={0};for(unsigned s=0;s<4;s++)if((all&~local)&(1u<<s)){
            actual[2*s]=f+s;actual[2*s+1]=width==2?0x7d:0;
            client.pace.peer[s].seen_at=now;client.pace.peer[s].frame=f;
        }
        assert(ur_merge(&client.history,f,all&~local,actual));
        if(f%71==0)drop=1;
        wait_event(UMP_RUN);assert(endpoint.frame==f);
        at=3;for(unsigned s=0;s<4;s++)if(all&(1u<<s)){
            unsigned expected=(local&(1u<<s))?(f<delay?0:f-delay+s):f+s;
            assert(serial.rx.data[at++]==(uint8_t)expected);
            if(width==2)assert(serial.rx.data[at++]==((local&(1u<<s))?(f<delay?0:0x7e):0x7d));
        }
        uint8_t held[26];memcpy(held,serial.rx.data,26);
        for(unsigned i=0;i<30;i++)service();
        assert(endpoint.frame==f && !memcmp(held,serial.rx.data,26)); /* no automatic step ACK */
    }
}
int main(void){
    topology(3,1,2,0);topology(3,2,2,2);topology(15,3,2,2);topology(15,8,1,0);
    /* Reject impossible configurations before allocating/sending a request. */
    for(unsigned n=0;n<8;n++){
        memset(setup,0,sizeof setup);setup[19]=1;setup[20]=2;setup[21]=2;
        if(n==0)setup[19]=0;
        if(n==1)setup[19]=3;
        if(n==2)setup[20]=5;
        if(n==3)setup[21]=0;
        if(n==4)setup[21]=3;
        if(n==5)setup[21]=0x22;
        if(n==6)setup[22]=9;
        if(n==7)setup[23]=1;
        ump_begin(&serial,&pad,setup,0,13,2);assert(pad.phase==UMP_FAILED);
    }
    for(unsigned maximum=0;maximum<=8;maximum++){
        memset(setup,0,sizeof setup);setup[19]=1;setup[20]=2;setup[21]=2;
        setup[22]=UM_AUTO_DELAY|maximum;
        ump_begin(&serial,&pad,setup,0,13,2);assert(pad.phase!=UMP_FAILED);
    }
    setup[22]=UM_AUTO_DELAY|9;
    ump_begin(&serial,&pad,setup,0,13,2);assert(pad.phase==UMP_FAILED);
    printf("PASS: simple client/ESP, 2400 lockstep steps, 2/4 seats, delay, CRC-reply loss/retry, held RUN; RX peak %u, pauses %u\n",peak,pauses);
}
