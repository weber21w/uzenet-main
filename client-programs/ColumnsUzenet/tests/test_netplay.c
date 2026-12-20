#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "columns_netplay.h"
static uint16_t keys(uint16_t tick, unsigned seat) { return (tick*17u+seat*139u)&31u; }
int main(void) {
    ColumnsNetplay a[2];uint16_t record;unsigned steps[2]={0,0};
    CN_Init(a,0);CN_Init(a+1,1);
    /* Different owner rates, asymmetric delay, duplicates, catch-up and wrap. */
    for(unsigned frame=0;frame<240000;frame++) {
        for(unsigned p=0;p<2;p++) {
            if(frame%(p?3:2)==0) {
                assert(CN_Capture(a+p,keys(a[p].captured,p)));CN_Flush(a+p);
            }
            while(a[p].tx_length && frame%(p?5:7)==0 &&
               (uint16_t)(a[p^1].received-a[p^1].tick)<CN_QUEUE) {
                assert(CN_Receive(a+(p^1),a[p].tx,a[p].tx_length));
                assert(CN_Receive(a+(p^1),a[p].tx,a[p].tx_length));a[p].tx_length=0;
                CN_Flush(a+p);
            }
            if(frame%13!=0) for(unsigned i=0;i<2;i++) {
                uint16_t tick=a[p].tick;
                if(CN_Remote(a+p,&record)) { assert(record==keys(tick,p^1));steps[p]++; }
            }
            assert(!a[p].failed);
        }
    }
    assert(steps[0]>65536 && steps[1]>65536);
    /* A local board advances with NO received input, provided uploads drain. */
    CN_Init(a,0);
    for(unsigned i=0;i<1000;i++) { assert(CN_Capture(a,0));CN_Flush(a);a->tx_length=0; }
    assert(a->captured==1000 && !a->received && !a->tick);
    /* Garbage and every curse are separately accepted, exactly once. */
    CN_Init(a,0);
    CN_Offer(a,1,27,0);
    for(unsigned c=1;c<=6;c++) { CN_Offer(a,1,0,c);CN_Offer(a,1,0,c); }
    unsigned garbage=0, curses=0;
    for(unsigned i=0;i<12;i++) {
        record=CN_Effects(a);garbage+=(record>>6)&15;assert(((record>>10)&7)==i/2+1);
        assert(CN_Accept(a,0,record));curses++;
    }
    assert(garbage==27 && curses==12 && CN_Effects(a)==0);
    assert(!CN_Accept(a,0,64)); /* Unfunded effect rejected. */
    /* Packed curse counts must not leak credit between the two players. */
    CN_Init(a,0);
    for(unsigned i=0;i<15;i++) { CN_Offer(a,0,0,1);CN_Offer(a,1,0,1); }
    for(unsigned p=0;p<2;p++) for(unsigned i=0;i<15;i++) assert(CN_Accept(a,p,1u<<10));
    assert(!CN_Accept(a,1,1u<<10));
    CN_Init(a,0);
    for(unsigned i=0;i<16;i++) CN_Offer(a,0,0,1);
    assert(a->failed);
    CN_Init(a,0);for(unsigned i=0;i<CN_LOCAL_QUEUE;i++)assert(CN_Capture(a,0));
    assert(!CN_Capture(a,0) && a->failed); /* Congestion never silently drops inputs. */
    for(unsigned kind=0;kind<5;kind++) {
        CN_Init(a,0);CN_Init(a+1,1);
        CN_Capture(a,0);
        CN_Flush(a);
        assert(a[0].tx_length==4); /* First input is immediately sendable. */
        if(kind==0) a[0].tx[0]=1;
        if(kind==1) a[0].tx[1]=4;
        if(kind==2) a[0].tx[3]=0x80;
        if(kind==3) a[0].tx[3]=0x40; /* Loss without final. */
        assert(!CN_Receive(a+1,a[0].tx,kind==4?CN_PACKET-1:CN_PACKET));
        assert(a[1].failed);
    }
    printf("Independent owners, delayed replay, effects, duplicates, bounds and wrap: %u/%u ticks OK\n",steps[0],steps[1]);
}

