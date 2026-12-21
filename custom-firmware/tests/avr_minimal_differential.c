/* Execute both implementations on the AVR instruction simulator. Compare
 * every state byte, output byte, return value, PA7 direction/latch and I bit.
 * This deliberately retains the C reference and is NOT a size benchmark. */
#include <avr/io.h>
#include <stdint.h>
#include <string.h>
#include "un_minimal.h"
#include "un_pa7.h"
void ref_start(UnMinimal *,uint16_t,uint8_t,uint8_t);
void ref_abort(UnMinimal *);
void ref_flow(UnMinimal *,uint8_t);
uint8_t ref_request(UnMinimal *,uint8_t *,uint8_t);
uint8_t ref_snapshot(UnMinimal *,uint8_t *,uint8_t,uint16_t);
uint8_t ref_datagram(UnMinimal *,uint8_t *,uint8_t);
uint8_t ref_cancel(UnMinimal *,uint8_t *);
uint8_t ref_set_baud(UnMinimal *,uint8_t *,uint32_t);
uint8_t ref_retry(UnMinimal *);
void ref_poll(UnMinimal *,uint16_t,uint8_t);
uint8_t ref_byte(UnMinimal *,uint8_t);
struct Guarded {uint8_t before[4];UnMinimal s;uint8_t after[4];};
static struct Guarded a,c;
static uint8_t ab[26],cb[26],aw[54],cw[54],an,cn,ac,cc;
static uint8_t wire[54],used;
volatile uint16_t failure,case_id,action_id;
volatile uint32_t comparisons;
volatile uint8_t passed;
__attribute__((noinline,used)) void test_done(void){asm volatile("nop");for(;;);}
#define CHECK(v) do{if(!(v)){failure=__LINE__;test_done();}}while(0)
void un_put(uint8_t b){CHECK(used<54);wire[used++]=b;}
void ref_drive(uint8_t low){if(low)UnPa7Assert();else UnPa7Release();}
uint8_t ref_pin(void){return UnPa7IsHigh();}
uint8_t um_write(uint8_t b){if(!ac)return 0;ac--;CHECK(an<54);aw[an++]=b;return 1;}
uint8_t ref_write(uint8_t b){if(!cc)return 0;cc--;CHECK(cn<54);cw[cn++]=b;return 1;}
static uint8_t saved_ddr,saved_port,saved_i,adir,aport,ai;
static void before(void){saved_ddr=DDRA;saved_port=PORTA;saved_i=SREG&128;}
static void between(void){adir=DDRA;aport=PORTA;ai=SREG&128;DDRA=saved_ddr;PORTA=saved_port;SREG=(SREG&127)|saved_i;}
static void after(void){
    action_id++;
    CHECK(DDRA==adir && PORTA==aport && (SREG&128)==ai && ai==saved_i);
    CHECK(an==cn && ac==cc && !memcmp(aw,cw,an));
    CHECK(!memcmp(ab,cb,sizeof ab));
    CHECK(!memcmp(a.before,c.before,4) && !memcmp(a.after,c.after,4));
    /* Borrowed pointers have distinct addresses, but must name their own body. */
    CHECK((a.s.tx==ab)==(c.s.tx==cb));
    uint8_t *old=c.s.tx;c.s.tx=a.s.tx;
    CHECK(!memcmp(&a.s,&c.s,sizeof a.s));c.s.tx=old;
    comparisons++;
}
static void start(uint16_t t,uint8_t tail,uint8_t hw){before();um_start(&a.s,t,tail,hw);between();ref_start(&c.s,t,tail,hw);after();}
static void poll(uint16_t t,uint8_t budget){before();um_poll(&a.s,t,budget);between();ref_poll(&c.s,t,budget);after();}
static void flow(uint8_t n){before();um_flow(&a.s,n);between();ref_flow(&c.s,n);after();}
static uint8_t byte(uint8_t b){before();uint8_t r=um_byte(&a.s,b);between();uint8_t q=ref_byte(&c.s,b);after();CHECK(r==q);return r;}
static uint8_t request(uint8_t n){before();uint8_t r=um_request(&a.s,ab,n);between();uint8_t q=ref_request(&c.s,cb,n);after();CHECK(r==q);return r;}
static uint8_t datagram(uint8_t n){before();uint8_t r=um_datagram(&a.s,ab,n);between();uint8_t q=ref_datagram(&c.s,cb,n);after();CHECK(r==q);return r;}
static uint8_t cancel(void){before();uint8_t r=um_cancel(&a.s,ab);between();uint8_t q=ref_cancel(&c.s,cb);after();CHECK(r==q);return r;}
static uint8_t set_baud(uint32_t baud){before();uint8_t r=um_set_baud(&a.s,ab,baud);between();uint8_t q=ref_set_baud(&c.s,cb,baud);after();CHECK(r==q);return r;}
static uint8_t snapshot(uint8_t n,uint16_t epoch){before();uint8_t r=um_snapshot(&a.s,ab,n,epoch);between();uint8_t q=ref_snapshot(&c.s,cb,n,epoch);after();CHECK(r==q);return r;}
static uint8_t retry(void){before();uint8_t r=um_retry(&a.s);between();uint8_t q=ref_retry(&c.s);after();CHECK(r==q);return r;}
static void abort_session(void){before();um_abort(&a.s);between();ref_abort(&c.s);after();}
static void pin(uint8_t high){/* CPU simulator uses memory-backed I/O. */PINA=high?128:0;}
static uint8_t deliver(uint8_t type,const uint8_t *p,uint8_t n){used=0;CHECK(un_send(type,p,n));uint8_t result=0;for(uint8_t i=0;i<used;i++){uint8_t r=byte(wire[i]);if(r)result=r;}return result;}
static void ready(uint16_t t){
    pin(1);start(t,13,2);poll(t+99,1);poll(t+100,1);CHECK(a.s.phase==UM_PULSE);
    poll(t+132,1);poll(t+133,1);pin(0);poll(t+134,1);pin(1);poll(t+174,1);
    uint8_t entry[10]={'U','N',4,2,255,1,0,13,12,40};deliver(0x80,entry,10);CHECK(a.s.phase==UM_READY);
}
static void drain(uint8_t capacity,uint8_t budget){
    uint8_t watchdog=120;
    while(a.s.length){CHECK(watchdog--);ac=cc=capacity;poll(0,budget);ac=cc=0;poll(0,budget);}
}
int main(void){
    memset(&a,0xa5,sizeof a);memset(&c,0xa5,sizeof c);DDRA=0x55;PORTA=0x37;
    /* Every payload length, all byte values, including canonical escapes and
     * escaped CRC. Repeated tags wrap; TX capacity and budget vary separately. */
    for(uint8_t n=0;n<=22;n++)for(uint16_t seed=0;seed<256;seed++){
        case_id++;action_id=0;ready(65500);ab[2]=cb[2]=seed;
        for(uint8_t i=0;i<n;i++)ab[3+i]=cb[3+i]=seed+i*13;
        CHECK(request(n));CHECK(!request(n));used=0;CHECK(un_send(UM_REQUEST,ab+1,n+2));
        an=cn=0;drain(1,4);CHECK(an==used && !memcmp(aw,wire,used));
        CHECK(retry());an=cn=0;drain(4,1);CHECK(an==used && !memcmp(aw,wire,used));
        uint8_t reply[2]={a.s.tag,UM_OK};CHECK(deliver(UM_REPLY,reply,2)==3);CHECK(!retry());CHECK(!deliver(UM_REPLY,reply,2));
    }
    /* Streaming has no outstanding reply and does not advance control tags.
     * Exercise every byte value/epoch escaping, tiny TX windows and interleaved
     * incoming events while a reliable command remains outstanding. */
    for(uint16_t seed=0;seed<256;seed++)for(uint8_t n=11;n<=22;n+=11){
        ready(0);case_id++;action_id=0;
        for(uint8_t i=0;i<n;i++)ab[3+i]=cb[3+i]=seed+i*13;
        uint8_t tag=a.s.tag;CHECK(snapshot(n,seed*257));CHECK(!snapshot(n,0));
        used=0;CHECK(un_send(UN_SNAPSHOT_WRITE,ab+1,n+2));an=cn=0;drain(1,1);
        CHECK(an==used && !memcmp(aw,wire,used) && !a.s.pending && a.s.tag==tag);
        for(uint8_t bad=0;bad<24;bad++)if(bad!=11 && bad!=22)CHECK(!snapshot(bad,1));
        ab[2]=cb[2]=UM_POLL;CHECK(request(0));CHECK(!snapshot(n,1));an=cn=0;drain(4,4);
        uint8_t event[24]={0x7d,0x7e};
        CHECK(deliver(UN_SNAPSHOT_FRAME,event,2)==3 && a.s.pending);
        CHECK(deliver(UN_SNAPSHOT_FRAME,event,3)==4 && a.s.pending);
        CHECK(deliver(UN_SNAPSHOT_FRAME,event,13)==14 && a.s.pending);
        CHECK(deliver(UN_SNAPSHOT_FRAME,event,24)==25 && a.s.pending);
        CHECK(!deliver(UN_SNAPSHOT_FRAME,event,4) && a.s.pending);
        uint8_t reply[2]={a.s.tag,UM_OK};CHECK(deliver(UM_REPLY,reply,2)==3);
    }
    /* Optional datagrams borrow no extra state and never complete a tagged
     * transaction. Every byte/length includes escaped payloads and CRCs. */
    for(uint8_t type=UN_INPUT_WRITE;type<=UN_TIMED_WRITE;type++)for(uint8_t n=0;n<=24;n++)for(uint16_t seed=0;seed<256;seed++){
        ready(65500);case_id++;action_id=0;ab[0]=cb[0]=type;
        for(uint8_t i=0;i<n;i++)ab[1+i]=cb[1+i]=seed+i*13;
        CHECK(datagram(n));CHECK(!datagram(n));used=0;CHECK(un_send(type,ab+1,n));
        an=cn=0;drain(1,1);CHECK(an==used && !memcmp(aw,wire,used) && !a.s.pending && !a.s.tag);
        for(uint8_t bad=25;bad<30;bad++)CHECK(!datagram(bad));
    }
    ready(0);ab[2]=cb[2]=UM_POLL;CHECK(request(0));an=cn=0;drain(4,4);
    uint8_t events[24]={0};
    for(uint8_t n=0;n<=24;n++){
        CHECK(deliver(UN_INPUT_FRAME,events,n)==((n==2 || n>=10)?n+1:0));
        CHECK(deliver(UN_TIMED_FRAME,events,n)==((n==2 || n==3 || n==19)?n+1:0));
        CHECK(a.s.pending==1);
    }
    CHECK(cancel());an=cn=0;drain(1,1);CHECK(a.s.pending==2);
    CHECK(deliver(UN_INPUT_FRAME,events,10)==11 && a.s.pending==2);
    events[0]=0;CHECK(deliver(UN_CANCEL_REPLY,events,1)==2 && a.s.pending==2);
    events[0]=1;CHECK(deliver(UN_CANCEL_REPLY,events,1)==2 && !a.s.pending && !a.s.tag);
    /* In-session UN_SET_BAUD command, reply tail/reserve update, error & invalid batch fault. */
    CHECK(set_baud(115200UL));CHECK(!set_baud(57600UL));
    { uint8_t req[4]={0x00,0xc2,0x01,0x00}; used=0;CHECK(un_send(UN_SET_BAUD,req,4)); }
    an=cn=0;drain(1,1);CHECK(an==used && !memcmp(aw,wire,used) && a.s.pending==3);
    { uint8_t rep[5]={0x00,0xc2,0x01,0x00,20}; CHECK(deliver(UN_SET_BAUD_REPLY,rep,5)==6 && !a.s.pending && a.s.tail==21 && a.s.reserve==23); }
    CHECK(set_baud(57600UL));an=cn=0;drain(4,4);
    { uint8_t err[2]={UN_SET_BAUD,1}; CHECK(deliver(UN_ERROR,err,2)==3 && !a.s.pending); }
    CHECK(set_baud(57600UL));an=cn=0;drain(4,4);
    { uint8_t bad[5]={0x00,0xe1,0x00,0x00,0}; CHECK(!deliver(UN_SET_BAUD_REPLY,bad,5) && a.s.phase==UM_FAULT); }
    /* All tail/hardware combinations; overflow must fail, never wrap. */
    for(uint16_t tail=0;tail<256;tail++)for(uint16_t hw=0;hw<256;hw++)start(65535,tail,hw);
    /* Every free-space threshold and phase; unrelated pins must survive. */
    for(uint8_t phase=0;phase<8;phase++)for(uint16_t f=0;f<256;f++)for(uint8_t r=0;r<2;r++){
        start(0,13,2);a.s.phase=c.s.phase=phase;a.s.ready=c.s.ready=r;flow(f);
    }
    /* Timer boundaries, rollover, lost high qualification, ACK edges. */
    for(uint8_t phase=0;phase<8;phase++)for(uint16_t elapsed=0;elapsed<=2100;elapsed++)for(uint8_t p=0;p<2;p++){
        start(65500,13,2);a.s.phase=c.s.phase=phase;pin(p);poll((uint16_t)(65500+elapsed),0);
    }
    /* Entry signature/capability/bounds validation, every replacement value. */
    for(uint8_t field=0;field<10;field++)for(uint16_t value=0;value<256;value++){
        start(0,13,2);a.s.phase=c.s.phase=UM_ENTRY;
        uint8_t entry[10]={'U','N',4,2,255,1,0,13,12,40};entry[field]=value;deliver(0x80,entry,10);
    }
    /* Wrap transaction tags without resetting the session. */
    ready(0);
    for(uint16_t i=0;i<520;i++){
        an=cn=0;ab[2]=cb[2]=UM_POLL;CHECK(request(0));drain(4,4);
        uint8_t reply[2]={a.s.tag,UM_OK};CHECK(deliver(UM_REPLY,reply,2)==3);
    }
    /* Invalid commands, noise, noncanonical escapes, overlong body, CRC and
     * recovery at delimiters. Complete replies while retry is half encoded. */
    ready(0);an=cn=0;ab[2]=cb[2]=3;ab[3]=cb[3]=0x7e;ab[4]=cb[4]=0x7d;
    for(uint16_t n=23;n<256;n++)CHECK(!request(n));
    CHECK(request(2));drain(1,1);CHECK(retry());an=cn=0;ac=cc=2;poll(200,2);
    uint8_t reply[2]={a.s.tag,UM_OK};CHECK(deliver(UM_REPLY,reply,2)==3);CHECK(!request(2));
    drain(1,1);CHECK(request(2));
    uint8_t push[4]={0,0,1,0};CHECK(deliver(UN_FRAME,push,4)==5 && a.s.pending);
    uint16_t rng=12345;
    for(uint16_t i=0;i<12000;i++){rng=(uint16_t)(rng*109+89);byte(rng>>8);}
    for(uint16_t b=0;b<256;b++){byte(0x7e);byte(0x7d);byte(b);byte(0x7e);}
    byte(0x7e);for(uint8_t i=0;i<40;i++)byte(1);byte(0x7e);
    reply[0]=a.s.tag;CHECK(deliver(UM_REPLY,reply,2)==3);
    uint8_t entry[10]={'U','N',4,2,255,1,0,13,12,40};deliver(0x80,entry,10);CHECK(a.s.phase==UM_FAULT);
    abort_session();passed=1;test_done();
}
