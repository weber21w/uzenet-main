from pathlib import Path
r=Path('/mnt/c/uzenet-master/client-programs/ColumnsUzenet')
p=r/'columns_netplay.h';s=p.read_text().replace('curses[2]','curses[2][6]');p.write_text(s)
p=r/'columns_netplay.c';s=p.read_text().replace('if(curse) n->curses[target]|=(uint8_t)(1u<<(curse-1u));','if(curse) { if(n->curses[target][curse-1u]==255u) n->failed=1; else ++n->curses[target][curse-1u]; }').replace('n->curses[p]&(1u<<i)','n->curses[p][i]').replace('!(n->curses[p]&(1u<<(c-1u)))','!n->curses[p][c-1u]').replace('n->curses[p]&=(uint8_t)~(1u<<(c-1u));','--n->curses[p][c-1u];');p.write_text(s)
p=r/'main.c';s=p.read_text().replace('for(uint8_t p=0;p<MAX_PLAYERS;p++){\n#if COLUMNS_NET\n            if(network_active)', '''for(uint8_t iteration=0;iteration<
#if COLUMNS_NET
            (network_active?3u:MAX_PLAYERS)
#else
            MAX_PLAYERS
#endif
            ;iteration++) {
            uint8_t p=iteration;
#if COLUMNS_NET
            if(network_active) p=iteration?ColumnsNetworkSeat()^1u:ColumnsNetworkSeat();
            if(network_active)''').replace('p--;//run through this player again','iteration--;//run through this player again');# restore original offline return semantics
s=s.replace('SetLosing(p);\n\t\t\t\t\t\t\tcontinue;', '''SetLosing(p);
#if COLUMNS_NET
                            if(network_active) continue;
#endif
                            return;''');p.write_text(s)
p=r/'tests/test_network_endpoint.c';s=p.read_text().replace('static u16 local_pads[2], peer_pads[2];','static u16 local_record, peer_record;').replace('ColumnsNetworkStep(frames%2u?BTN_LEFT:BTN_RIGHT,local_pads);','ColumnsNetworkLocal(frames%2u?1:2,&local_record);\n            ColumnsNetworkRemote(&local_record);').replace('CN_Capture(&peer,frames%2u?BTN_RIGHT:BTN_LEFT);','CN_Capture(&peer,frames%2u?2:1);').replace('CN_Step(&peer,peer_pads)','CN_Remote(&peer,&peer_record)');p.write_text(s)
(r/'tests/test_netplay.c').write_text('''#include <assert.h>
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
            if(a[p].tx_length && frame%(p?7:11)==0 &&
               (uint16_t)(a[p^1].received-a[p^1].tick)<=CN_QUEUE-CN_BATCH) {
                assert(CN_Receive(a+(p^1),a[p].tx,a[p].tx_length));
                assert(CN_Receive(a+(p^1),a[p].tx,a[p].tx_length));a[p].tx_length=0;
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
    CN_Init(a,0);for(unsigned i=0;i<CN_QUEUE;i++)assert(CN_Capture(a,0));
    assert(!CN_Capture(a,0) && a->failed); /* Congestion never silently drops inputs. */
    for(unsigned kind=0;kind<5;kind++) {
        CN_Init(a,0);CN_Init(a+1,1);
        for(unsigned i=0;i<CN_BATCH;i++) CN_Capture(a,0);CN_Flush(a);
        if(kind==0) a[0].tx[0]=1;
        if(kind==1) a[0].tx[1]=4;
        if(kind==2) a[0].tx[5]=0x80;
        if(kind==3) a[0].tx[5]=0x40; /* Loss without final. */
        assert(!CN_Receive(a+1,a[0].tx,kind==4?CN_PACKET-1:CN_PACKET));
        assert(a[1].failed);
    }
    printf("Independent owners, delayed replay, effects, duplicates, bounds and wrap: %u/%u ticks OK\\n",steps[0],steps[1]);
}
''')
