/* Two consoles over a bounded, delayed byte stream. No AVR hardware required. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rcp_link.h"
#include "car_physics.h"
#include "rcp_contact.h"
#include "rcp_ai.h"

#define FRAMES 66000u
static uint8_t log_inputs[2][FRAMES][2];
static uint32_t log_hash[2][FRAMES];
static uint32_t count[2];
static RcpCar cars[2][4];
static const RcpCarSetup setup={0,0,0,0};
void RcpMapReadWindow(uint8_t x,uint8_t y,uint8_t *dst){
    (void)x; (void)y; memset(dst,0,16);
}

static void reset_cars(unsigned side){
    for(unsigned i=0;i<4;i++) RcpCarInit(&cars[side][i],400+i*12,400,0xc0);
}

static void simulate(unsigned side,const uint8_t input[2]){
    unsigned n=count[side]; assert(n<FRAMES);
    memcpy(log_inputs[side][n],input,2);
    if((input[0]|input[1])&RCP_LINK_RESET) reset_cars(side);
    for(unsigned i=0;i<4;i++)
        RcpCarUpdate(&cars[side][i],&setup,i<2?(input[i]&7u):4u,(uint8_t)n);
    uint8_t hits; RcpCarsCollide(cars[side],4,&hits);
    uint32_t hash=2166136261u;
    const uint8_t *p=(const uint8_t *)cars[side];
    for(unsigned i=0;i<sizeof(cars[side]);i++) hash=(hash^p[i])*16777619u;
    log_hash[side][n]=hash; count[side]++;
}

static void replay_ai(void){
    uint32_t hashes[6000];
    for(unsigned side=0;side<2;side++){
        RcpCar car[4]; RcpProgress progress[4]; RcpAi ai[2];
        uint8_t frame=0, difficulty=2;
        for(unsigned n=0;n<6000;n++){
            uint8_t *input=log_inputs[side][n];
            if(!n || ((input[0]|input[1])&RCP_LINK_RESET)){
                frame=0; RcpAiSeed(0xACE1u);
                for(unsigned i=0;i<4;i++){
                    RcpCarInit(&car[i],590+i*12,976,0x40);
                    RcpProgressInit(&progress[i],&car[i]);
                }
                RcpAiInit(&ai[0],1); RcpAiInit(&ai[1],2);
            }
            if((input[0]|input[1])&RCP_LINK_DIFFICULTY) difficulty=(difficulty+1u)%3u;
            RcpAiSetDifficulty(difficulty);
            int16_t player=RcpProgressValue(&progress[0]);
            for(unsigned i=0;i<4;i++){
                uint8_t in=i<2?(input[i]&7u):
                    RcpAiDrive(&ai[i-2],car,progress,(uint8_t)i,4,player);
                RcpCarUpdate(&car[i],&setup,in,frame);
            }
            uint8_t hits; RcpCarsCollide(car,4,&hits);
            for(unsigned i=0;i<4;i++) RcpProgressUpdate(&progress[i],&car[i]);
            frame++;
            uint32_t hash=2166136261u;
            const uint8_t *p=(const uint8_t *)car;
            for(unsigned i=0;i<sizeof(car);i++) hash=(hash^p[i])*16777619u;
            if(!side) hashes[n]=hash; else assert(hashes[n]==hash);
        }
    }
    puts("PASS two human inputs + two real AI drivers, synchronized RNG/restarts/difficulty");
}

static void run(unsigned faults){
    RcpLink s[2];
    uint8_t wire[2][8], length[2]={0,0};
    unsigned starts[2]={0,0}, packets[2]={0,0};
    count[0]=count[1]=0;
    RcpLinkBegin(&s[0],RCP_LINK_HOST,0xa75a,2);
    s[0].track=6;
    RcpLinkBegin(&s[1],RCP_LINK_JOIN,0,0);
    unsigned t;
    for(t=0;t<1000000u && (count[0]<FRAMES || count[1]<FRAMES);t++){
        for(unsigned side=0;side<2;side++){
            unsigned peer=side^1;
            for(unsigned j=0;j<length[peer];j++) RcpLinkFeed(&s[side],wire[peer][j]);
        }
        length[0]=length[1]=0;
        for(unsigned side=0;side<2;side++){
            /* Different foreground pacing; no network or simulation work
             * at all on one console during this interruption. */
            if(faults && side==1 && t>=1000 && t<1120) continue;
            uint8_t input=(uint8_t)(4u|((t/(side+11u))%3u));
            if(t==4000+side*7) input|=RCP_LINK_RESET;
            if(t==5000+side*7) input|=RCP_LINK_DIFFICULTY;
            if(t==4100+side*7) input|=32;
            if(t==4200+side*7) input|=64;
            if(t==4300+side*7) input|=128;
            uint8_t out[2];
            uint8_t result=RcpLinkTick(&s[side],input,out);
            if(result==RCP_LINK_START){ assert(s[side].track==6); starts[side]++; reset_cars(side); }
            if(result==RCP_LINK_FRAME && count[side]<FRAMES) simulate(side,out);
            uint8_t b;
            while(RcpLinkTxByte(&s[side],&b)){
                assert(length[side]<8); wire[side][length[side]++]=b;
            }
            if(length[side]){
                packets[side]++;
                if(faults){
                    /* Burst loss of the host's gameplay acknowledgement,
                     * whole packets, dropped bytes, and CRC errors. */
                    if((side==0 && packets[side]>=2 && packets[side]<=5) ||
                       packets[side]%97==0) length[side]=0;
                    else if(packets[side]%131==0){
                        memmove(wire[side]+3,wire[side]+4,4); length[side]=7;
                    }else if(packets[side]%173==0) wire[side][5]^=0x40;
                }
            }
        }
        /* UART delivery can continue during a foreground interruption.
         * Flush the simulated backlog there to model ring overflow/loss. */
        if(faults && t>=1000 && t<1120) length[0]=0;
        unsigned common=count[0]<count[1]?count[0]:count[1];
        if(common){
            assert(!memcmp(log_inputs[0][common-1],log_inputs[1][common-1],2));
            assert(log_hash[0][common-1]==log_hash[1][common-1]);
        }
    }
    if(count[0]!=FRAMES || count[1]!=FRAMES){
        fprintf(stderr,"stalled: faults=%u tick=%u frames=%u/%u net=%u/%u\n",
                faults,t,count[0],count[1],s[0].frame,s[1].frame); exit(1);
    }
    assert(starts[0]==1 && starts[1]==1);
    assert(s[0].difficulty==2 && s[1].difficulty==2);
    assert(!memcmp(log_inputs[0],log_inputs[1],sizeof(log_inputs[0])));
    assert(!memcmp(log_hash[0],log_hash[1],sizeof(log_hash[0])));
    unsigned resets=0, difficulty=0;
    for(unsigned n=0;n<FRAMES;n++){
        resets+=!!((log_inputs[0][n][0]|log_inputs[0][n][1])&RCP_LINK_RESET);
        difficulty+=!!((log_inputs[0][n][0]|log_inputs[0][n][1])&RCP_LINK_DIFFICULTY);
    }
    assert(resets==2 && difficulty==2);
    for(unsigned bit=32;bit<=128;bit<<=1){
        unsigned events=0;for(unsigned n=0;n<FRAMES;n++) events+=!!((log_inputs[0][n][0]|log_inputs[0][n][1])&bit);
        assert(events==2);
    }
    replay_ai();
    if(!faults) assert(t<FRAMES+20u); /* Full rate with a two-frame pipeline. */
    printf("PASS %u identical physics/contact frames, %s, %u wall ticks\n",
           FRAMES,faults?"loss/corruption/interruption and frame wrap":"9600-baud pipeline",t);
}

static void partial_and_stale(void){
    RcpLink host,join;
    uint8_t packet[8], out[2];
    RcpLinkBegin(&host,RCP_LINK_HOST,0x1234,1);host.track=134;
    RcpLinkBegin(&join,RCP_LINK_JOIN,0,0);
    for(unsigned i=0;i<4;i++) RcpLinkTick(&host,0,out);
    for(unsigned i=0;i<8;i++) assert(RcpLinkTxByte(&host,&packet[i]));
    RcpLinkFeed(&join,0x55);
    for(unsigned i=0;i<7;i++) RcpLinkFeed(&join,packet[i]);
    assert(!join.session);
    RcpLinkFeed(&join,packet[7]); assert(join.session==0x1234 && join.track==134);
    /* Clear protocol/transport on an explicit new lobby. */
    RcpLinkBegin(&host,RCP_LINK_HOST,0x5678,0);
    for(unsigned i=0;i<8;i++) RcpLinkFeed(&host,packet[i]);
    assert(!host.running && host.session==0x5678);
    RcpLinkBegin(&join,RCP_LINK_SOLO,0,0);
    for(unsigned i=0;i<8;i++) RcpLinkFeed(&join,packet[i]);
    assert(!join.session && !join.running);
    puts("PASS partial packets, unrelated bytes, stale session and solo exit");
}

static void slow_transport(void){
    RcpLink s[2]; uint8_t bytes[2][2], lengths[2]={0,0};
    unsigned frames[2]={0,0}, starts[2]={0,0};
    uint8_t history[2][1000][2];
    RcpLinkBegin(&s[0],RCP_LINK_HOST,23,0);
    RcpLinkBegin(&s[1],RCP_LINK_JOIN,0,0);
    for(unsigned t=0;t<2500;t++){
        for(unsigned side=0;side<2;side++)
            for(unsigned b=0;b<lengths[side^1];b++) RcpLinkFeed(&s[side],bytes[side^1][b]);
        for(unsigned side=0;side<2;side++){
            uint8_t out[2];
            uint8_t result=RcpLinkTick(&s[side],4u,out);
            starts[side]+=result==RCP_LINK_START;
            if(result==RCP_LINK_FRAME){
                assert(frames[side]<1000);
                memcpy(history[side][frames[side]++],out,2);
            }
            lengths[side]=0;
            /* Backpressure permits only a packet fragment per tick. */
            while(lengths[side]<2 && RcpLinkTxByte(&s[side],&bytes[side][lengths[side]]))
                lengths[side]++;
        }
    }
    assert(starts[0]==1 && starts[1]==1 && frames[0]>300 && frames[1]>300);
    unsigned n=frames[0]<frames[1]?frames[0]:frames[1];
    assert(!memcmp(history[0],history[1],n*2));
    puts("PASS partial TX queues and slow byte-stream backpressure");
}

int main(void){ partial_and_stale(); slow_transport(); run(0); run(1); return 0; }
