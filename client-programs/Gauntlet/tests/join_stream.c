/* Production endpoint/OOB, full Gauntlet state, small ESP buffers. */
#define main legacy_main
#include "test_dropin.c"
#undef main
static void stream(unsigned total){
    static uint8_t source[32528];
    uint8_t packet[UR_PACKET_MAX],address[6];
    for(unsigned i=0;i<total;i++)source[i]=(i*37)^(i>>8)^0x7e;
    tag[0]=tag[1]=0;setup(0);setup(1);
    uint8_t begin[4]={254,255,total&255,total>>8};
    uint8_t done[4]={255,255,total&255,total>>8};
    command(0,UE_JOIN,0,0,0);assert(rx.data[2]==UE_OK && rx.data[3]==2 && rx.data[4]==16);
    command(0,UE_JOIN,begin,4,0);assert(rx.data[2]==UE_OK);
    unsigned written=0,read=0,blocked=0,lost=0,host_finish=0,read_retry=0;
    uint32_t now;
    for(now=20;now<120000 && read<total;now+=20){
        /* Client explicitly opts in after data has already reached its ESP. */
        if(now==500){uint8_t automatic[4]={254,255,255,255};command(1,UE_JOIN,automatic,4,now);assert(rx.data[2]==UE_OK);}
        for(unsigned i=0;i<16 && written<total;i++){
            uint8_t p[18]={written,written>>8};memcpy(p+2,source+written,16);
            command(0,UE_JOIN,p,18,now);
            if(rx.data[2]==UE_OK)written+=16;else{assert(!rx.data[2]);blocked++;break;}
        }
        if(written==total && !host_finish){
            command(0,UE_JOIN,done,4,now);assert(!rx.data[2]);host_finish=1;
        }
        for(unsigned peer=0;peer<2;peer++){
            UrClient *c=clients+peer;ue_tick(endpoints+peer,c,now);
            if(uo_next(c,now,packet,address)){
                if((peer==0 && !lost)||(peer==1 && lost==1)){lost++;continue;}
                assert(uo_receive(clients+(peer^1),peer,1u<<peer,packet[4]==UR_OOB_ACK,
                                  ur_get32(packet+18),packet+24,now));
            }
        }
        if(now<4000){assert(clients[1].join.received<=1536);continue;}
        for(unsigned i=0;i<16 && read<total;i++){
            uint8_t p[2]={read,read>>8};unsigned n=command(1,UE_JOIN,p,2,now);
            if(rx.data[2]!=UE_OK){assert(!rx.data[2]);break;}
            assert(n==19 && !memcmp(rx.data+3,source+read,16));
            if((read/16)%29==0){
                /* Retry same UART tag after the read cursor has advanced. */
                uint16_t cursor=clients[1].join.read;--tag[1];
                n=command(1,UE_JOIN,p,2,now);
                assert(n==19 && !memcmp(rx.data+3,source+read,16) && clients[1].join.read==cursor);
                read_retry++;
            }
            read+=16;
        }
        assert(clients[1].join.received-clients[1].join.read<=1536);
        assert(clients[0].join.used-clients[0].join.sent<=1536);
    }
    fprintf(stderr,"stream %u read %u written %u blocked %u lost %u retry %u client %u/%u\n",total,read,written,blocked,lost,read_retry,clients[1].state,clients[1].error);
    assert(read==total && written==total && (blocked||total<=3072) && lost==2 && read_retry);
    command(1,UE_JOIN,done,4,now);assert(!rx.data[2] && clients[1].join.ready);
    for(unsigned peer=0;peer<2;peer++){
        clients[peer].lobby.phase=2;ue_tick(endpoints+peer,clients+peer,now+1);
        command(peer,UE_JOIN,done,4,now+1);assert(rx.data[2]==UE_OK);
        assert(endpoints[peer].frame==1000 && clients[peer].join.primed==2);
    }
    printf("PASS: %u-byte stream, bounded 1536-byte rings, delayed opt-in/reader, %u backpressure waits, data/ACK loss, %u idempotent read retries, joint commit (%u simulated ms)\n",total,blocked,read_retry,now);
 }
int main(void){
 legacy_main();const unsigned sizes[]={32,256,1536,1552,30608,32528};
 for(unsigned i=0;i<sizeof sizes/sizeof *sizes;i++)stream(sizes[i]);
 return 0;
}
