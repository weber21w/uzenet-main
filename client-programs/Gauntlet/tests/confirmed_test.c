/* Real v4 framing/parser, modeled endpoint grants. No server/hardware claim. */
#include "confirmed.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#ifdef __AVR__
volatile uint8_t passed;
volatile uint16_t failure;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#undef assert
#define assert(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
#endif
static uint8_t wire[128];static unsigned count;
void um_drive(uint8_t low){(void)low;}
uint8_t um_pin(void){return 1;}
uint8_t um_write(uint8_t b){assert(count<sizeof wire);wire[count++]=b;return 1;}
void un_put(uint8_t b){assert(um_write(b));}
static void sent(UnMinimal *s){
    count=0;um_poll(s,0,100);assert(!s->length && s->pending);
    UnRx rx={0};uint8_t n=0;
    for(unsigned i=0;i<count;++i){uint8_t v=un_receive(&rx,wire[i]);if(v)n=v;}
    assert(n>=3 && rx.data[0]==UM_REQUEST && rx.data[1]==s->tag);
}
static void reply(GnConfirmed *g,UnMinimal *s,uint8_t status,const uint8_t *p,uint8_t n){
    uint8_t payload[24];payload[0]=s->tag;payload[1]=status;
    if(n)memcpy(payload+2,p,n);
    count=0;un_send(UM_REPLY,payload,n+2);
    for(unsigned i=0;i<count;++i){uint8_t k=um_byte(s,wire[i]);if(k)GnAccept(g,s,k);}
}
static void start(GnConfirmed *g,UnMinimal *s,uint8_t seat){
    memset(g,0,sizeof(*g));memset(s,0,sizeof(*s));s->phase=UM_READY;
    assert(GnMatch(g,s,0x12345678,0,2));
    assert(g->request[21]==(UM_DEFER|2) && g->request[22]==2 && !g->request[23]);
    assert(!GnSubmit(g,s,0xffff));sent(s);
    reply(g,s,0,0,0);assert(g->phase==GN_MATCH);
    assert(GnRetryWait(g,s));assert(g->request[2]==UM_POLL);sent(s);
    uint8_t room[]={1u<<seat,3,2,0,0,0,0};reply(g,s,UM_OK,room,sizeof room);
    assert(g->phase==GN_ROOM && g->seat==seat);
    assert(!GnSubmit(g,s,0xffff));assert(GnLoaded(g,s));sent(s);
    reply(g,s,0,0,0);assert(GnRetryWait(g,s));sent(s);
    reply(g,s,UM_OK,0,0);assert(g->phase==GN_READY);
}
int main(void){
    GnConfirmed g[2];UnMinimal s[2];
    start(g,s,0);start(g+1,s+1,1);
    uint32_t hash[2]={0,0};unsigned waits=0,retries=0;
    for(unsigned tick=0;tick<1000;++tick){
        for(unsigned i=0;i<2;++i){
            uint16_t local=(uint16_t)(tick*71+i*317+1);
            assert(GnSubmit(g+i,s+i,local));
            uint8_t retained[25];memcpy(retained,g[i].request,25);
            assert(!GnSubmit(g+i,s+i,~local));assert(!memcmp(retained,g[i].request,25));
            sent(s+i);
            if((tick+i)%7==0){
                reply(g+i,s+i,0,0,0);uint16_t a=0,b=0;
                assert(!GnTake(g+i,s+i,&a,&b));assert(!GnSubmit(g+i,s+i,~local));
                assert(GnRetryWait(g+i,s+i));
                assert(g[i].request[3]==(uint8_t)local && g[i].request[4]==local>>8);
                sent(s+i);++waits;
            }
            if((tick+i)%11==0){assert(um_retry(s+i));sent(s+i);++retries;}
        }
        uint16_t expected0=tick<2?0:(uint16_t)((tick-2)*71+1);
        uint16_t expected1=tick<2?0:(uint16_t)((tick-2)*71+318);
        uint8_t pads[]={expected0,expected0>>8,expected1,expected1>>8};
        /* Different arrival order cannot change granted inputs or step count. */
        for(unsigned j=0;j<2;++j){
            unsigned i=j^(tick&1);reply(g+i,s+i,UM_OK,pads,4);
            assert(g[i].phase==GN_GRANT);
            uint16_t a,b;assert(GnTake(g+i,s+i,&a,&b));
            assert(a==expected0 && b==expected1);
            assert(!GnTake(g+i,s+i,&a,&b));assert(!GnSubmit(g+i,s+i,0xffff));
            hash[i]=hash[i]*33+a*17+b;
            GnComplete(g+i);assert(g[i].frame==tick+1);
        }
        assert(hash[0]==hash[1]);
    }
    /* A valid response during a partially encoded retry may not release the
     * shared request storage or run gameplay early. */
    assert(GnSubmit(g,s,123));sent(s);assert(um_retry(s));
    uint8_t p[]={1,2,3,4};reply(g,s,UM_OK,p,4);
    uint16_t a,b;assert(!GnTake(g,s,&a,&b));count=0;um_poll(s,0,100);
    assert(GnTake(g,s,&a,&b));GnComplete(g);
    /* Reject prediction, incorrect widths, malformed grants and double steps. */
    for(unsigned which=0;which<4;++which){
        start(g,s,0);assert(GnSubmit(g,s,1));sent(s);
        if(which==0)reply(g,s,UM_REPAIR,p,4);
        if(which==1)reply(g,s,UM_OK,p,3);
        if(which==2)reply(g,s,UM_ERROR,p,1);
        if(which==3){reply(g,s,UM_OK,p,4);assert(GnTake(g,s,&a,&b));GnComplete(g);GnComplete(g);}
        assert(g->phase==GN_FAILED);
    }
#ifdef __AVR__
    assert(waits==285 && retries==181);passed=1;test_done();for(;;);
#else
    printf("equal-delay policy: 1000 paired steps, %u WAITs, %u retries; passed\n",waits,retries);
#endif
    return 0;
}
