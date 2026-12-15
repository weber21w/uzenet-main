/* Reuse the real authenticated snapshot/relay fixture and run its RCF1
 * regressions too: this opt-in extension must not change existing rooms. */
#define main rcf_snapshot_regressions
#include "../../../custom-firmware/tests/test_snapshot_stream.c"
#undef main
#include "../network/jnb_stream.h"
static void codec(void){
    const int16_t ys[]={-32768,-32767,-1025,-65,-64,-1,0,1,63,64,16383,17408};
    unsigned cases=0;
    for(unsigned x=0;x<=21567;x++)for(unsigned j=0;j<sizeof ys/sizeof ys[0];j++){
        uint8_t raw[8],decoded[8],packed[11],legacy[14],again[11];int16_t y=ys[j];
        memcpy(raw,&x,2);memcpy(raw+2,&y,2);raw[4]=x;raw[5]=x>>4;raw[6]=0x31;raw[7]=255;
        jnb_stream_pack(packed,x&3,raw,x%6,x);assert(jnb_stream_unpack(decoded,packed));
        assert(!memcmp(raw,decoded,8));assert(un_snapshot_unpack(legacy,packed));
        un_snapshot_pack(again,legacy);assert(!memcmp(packed,again,11));cases++;
    }
    printf("PASS %u lossless Q10.6 compact state/legacy envelope round trips\n",cases);
}
static void jnb_rate(unsigned players,int loss){
    init(players,0);unsigned updates[4][4]={{0}},inputs[4]={0},sent=0;
    for(unsigned who=0;who<players;who++){
        memcpy(c[who].config,"JNBBOT01",8);c[who].config[12]='J';c[who].config[13]='B';c[who].config[14]=1;
        e[who].snapshot_stream=1;e[who].snapshot_epoch=1;
    }
    for(unsigned ms=1;ms<=1100;ms++){
        if(ms<=1000 && (ms*60/1000)!=((ms-1)*60/1000)){
            unsigned frame=ms*60/1000;
            for(unsigned pair=0;pair<4;pair+=2){
                uint8_t p[24]={1,0};
                for(unsigned n=0;n<2;n++){
                    unsigned car=pair+n;uint8_t state[8]={0};uint16_t x=frame*64+car;int16_t y=-65+car;
                    memcpy(state,&x,2);memcpy(state+2,&y,2);state[4]=frame;state[5]=0x80;state[6]=1;state[7]=frame&3;
                    jnb_stream_pack(p+2+n*11,car,state,frame%6,frame);
                }
                ue_snapshot_write(e,c,p,24,ms);assert(!e[0].snapshot_error);
            }
            for(unsigned who=1;who<players;who++){
                uint8_t p[13]={1,0};p[2]=who;p[9]=frame&7;
                ue_snapshot_write(e+who,c+who,p,13,ms);assert(!e[who].snapshot_error);
                assert(c[who].snapshots.data[4+who][10]==(frame&7));
            }
        }
        for(unsigned who=0;who<players;who++){
            uint8_t p[UR_PACKET_MAX],dest[6];
            if(uo_next(c+who,ms,p,dest)){
                unsigned target=0;while(p[22]!=(1u<<target))target++;
                assert(target<players && target!=who);sent++;
                if(!loss || sent%17)assert(deliver(who,target,p,ms,0));
                if(sent%13==0)assert(deliver(who,target,p,ms,0)); /* duplicate state is harmless */
            }
        }
        for(unsigned who=0;who<players;who++){
            capture=1;uart_n=0;
            if(ue_service(e+who,g+who,c+who,ms)){
                UnRx rx;unsigned n=decode(&rx);assert(rx.data[0]==UN_SNAPSHOT_FRAME && n!=4);
                for(unsigned at=3;at<n;at+=11){
                    unsigned car=rx.data[at];if(car==255){assert(rx.data[at+1]==(1u<<players)-1u);continue;}assert(car<4);
                    if(who){uint8_t raw[8];assert(jnb_stream_unpack(raw,rx.data+at));updates[who][car]++;}
                    else{assert(car && car<players);inputs[car]++;}
                }
            }
            capture=0;assert(!c[who].oob.pending);
        }
    }
    for(unsigned who=1;who<players;who++){
        for(unsigned car=0;car<4;car++)assert(updates[who][car]>=(loss?45u:59u));
        assert(inputs[who]>=(loss?45u:59u));
        printf("PASS %u-player %s: client %u delivered rabbits %u/%u/%u/%u Hz, host inputs %u Hz\n",
            players,loss?"packet loss":"lossless",who,updates[who][0],updates[who][1],updates[who][2],updates[who][3],inputs[who]);
    }
    /* A client cannot upload another player's record. */
    uint8_t p[13]={1,0,0};ue_snapshot_write(e+1,c+1,p,13,1200);assert(e[1].snapshot_error==UE_BAD_REQUEST);
}
int main(void){
    rcf_snapshot_regressions();codec();jnb_rate(2,0);jnb_rate(4,0);jnb_rate(4,1);return 0;
}
