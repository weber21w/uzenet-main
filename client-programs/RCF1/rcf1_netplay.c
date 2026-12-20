#include "rcf1_netplay.h"
#include "un_snapshot.h"
#include <string.h>
#if RCP_NET_RECOVERY
/* Write the wire record directly; no intermediate fourteen-byte copy. */
static __attribute__((noinline)) void race_compact(uint8_t car,uint8_t *v){
    uint16_t x=phys[car].x,y=phys[car].y;
    v[0]=car|(race_prog[car].lap<<2)|((results.done&(1u<<car))?32u:0u);
    v[1]=x;v[2]=(x>>8)|(y<<2);v[3]=y>>6;
    v[4]=phys[car].heading;v[5]=phys[car].speed;v[6]=race_prog[car].wp;
    memcpy(v+7,((results.done&(1u<<car))?results.total:results.start)+car,2);memcpy(v+9,results.best+car,2);
}
#else
static void race_record(uint8_t car,uint8_t *v){
    v[0]=car;v[1]=0;memcpy(v+2,&phys[car].x,4);
    v[6]=phys[car].heading;v[7]=phys[car].speed;
    v[8]=race_prog[car].wp;v[9]=race_prog[car].lap;
    uint16_t total=(results.done&(1u<<car))?results.total[car]:0u;
    memcpy(v+10,&total,2);memcpy(v+12,results.best+car,2);
}
#endif
uint8_t RcpOnlineCapture(RcpOnline *s,uint8_t *v){
    uint8_t car=rcp_series.local,owned=RcpOnlineOwned(s);
    if(ui.screen==RCP_UI_RACE || ui.screen==RCP_UI_PAUSE){
        /* Every batch includes the local driver. A second record rotates
         * through host-owned CPUs, never taking the driver's send slot. */
#if RCP_NET_RECOVERY
        race_compact(car,v);
#else
        uint8_t record[14];race_record(car,record);
        un_snapshot_pack(v,record);
#endif
        for(uint8_t n=0;n<4;n++){
            uint8_t other=s->slot=(s->slot+1u)&3u;
            if(other!=car && (owned&(1u<<other))){
#if RCP_NET_RECOVERY
                race_compact(other,v+11);
#else
                race_record(other,record);
                un_snapshot_pack(v+11,record);
#endif
                return 22;
            }
        }
        return 11;
    }
    uint8_t initial=(uint8_t)(
#if !RCP_NET_RECOVERY
        ui.screen==RCP_UI_CAR &&
#endif
        RcpOnlineHost(s) && s->sync<4u);
    if(initial){
        car=s->sync++;
    }else{
        for(uint8_t n=0;n<4;n++){
            car=s->slot=(s->slot+1u)&3u;
            if(owned&(1u<<car))break;
        }
    }
    memset(v,0,RCP_NET_PACKET);v[0]=car;
#if !RCP_NET_RECOVERY
    if(ui.screen==RCP_UI_CAR)
#endif
    {
        v[0]|=initial?RCP_NET_SYNC:RCP_NET_SETUP;
        v[2]=rcp_series.car[car].tire_level;
        v[3]=rcp_series.car[car].accel_level;
        v[4]=rcp_series.car[car].engine_level;
        v[5]=rcp_series.credit[car];v[13]=(rcp_series.ready&(1u<<car))?128u:0;
        memcpy(v+6,results.points+car,2);
    }
#if !RCP_NET_RECOVERY
    else{
        race_record(car,v);
    }
#endif
    return 14;
}
void RcpOnlineApplyCompact(RcpOnline *s,const uint8_t *v){
    uint8_t record[14];
    if(!
#if RCP_NET_RECOVERY
       un_snapshot_recovery_unpack(record,v)
#else
       un_snapshot_unpack(record,v)
#endif
       ){s->stage=RCP_NET_ERROR;return;}
    RcpOnlineApply(s,record);
}
void RcpOnlineApply(RcpOnline *s,const uint8_t v[RCP_NET_PACKET]){
    uint8_t car=v[0]&3u;
    if(v[0]==RCP_NET_CONFIG){
        /* Retransmitted configuration must not restart an active menu or
         * blank/reload its atlas. A new round enters from intermission. */
        if(s->stage==RCP_NET_PLAY && (ui.screen==RCP_UI_CAR || ui.screen==RCP_UI_RACE || ui.screen==RCP_UI_PAUSE) &&
           s->round==v[4] && s->track==v[3] && s->difficulty==v[2])return;
        s->difficulty=ui.difficulty=v[2];s->track=ui.track=v[3];s->round=v[4];
        if(ui.screen!=RCP_UI_CAR){
            if(!s->round || (ui.screen!=RCP_UI_ANALYSIS && ui.screen!=RCP_UI_POSTMENU)){RcpSeriesBegin(1,ui.track);memset(results.points,0,sizeof results.points);}
            rcp_series.round=s->round;rcp_series.local=0;
            while(!(s->local&(1u<<rcp_series.local)))rcp_series.local++;
            RcpSeriesTune(s->mask);
        }
        RcpOnlineRound(s,s->round);s->stage=RCP_NET_PLAY;
        ui.screen=RCP_UI_CAR;ui.cursor=0;ui.dirty=1;return;
    }
    if(v[0]&RCP_NET_SETUP){
        if(ui.screen!=RCP_UI_CAR)return;
        /* An inherited initial setup is accepted once. Afterwards this
         * console owns its purchases: delayed echoes cannot undo them. */
        if((s->local&(1u<<car)) && ((v[0]&0xc0u)!=RCP_NET_SYNC || (s->seen&(1u<<car))))return;
        if(v[2]>4u || v[3]>4u || v[4]>4u){s->stage=RCP_NET_ERROR;return;}
        uint8_t changed=(uint8_t)(rcp_series.car[car].tire_level!=v[2] ||
            rcp_series.car[car].accel_level!=v[3] || rcp_series.car[car].engine_level!=v[4] ||
            rcp_series.credit[car]!=v[5] || ((v[13]&128u) && !(rcp_series.ready&(1u<<car))));
        rcp_series.car[car].tire_level=v[2];rcp_series.car[car].accel_level=v[3];rcp_series.car[car].engine_level=v[4];
        rcp_series.credit[car]=v[5];
        if((v[0]&0xc0u)==RCP_NET_SYNC){memcpy(results.points+car,v+6,2);s->seen|=1u<<car;}
        if(v[13]&128u)rcp_series.ready|=1u<<car;
        if(changed && car==rcp_series.local)ui.dirty|=RCP_UI_DIRTY_DATA;
    }else{
        if(results.complete)return;
        if(ui.screen!=RCP_UI_RACE && ui.screen!=RCP_UI_PAUSE && ui.screen!=RCP_UI_ANALYSIS)return;
        uint16_t x,y;memcpy(&x,v+2,2);memcpy(&y,v+4,2);
        if(x>=1024u || y>=1024u || v[8]>=237u || v[9]>4u){s->stage=RCP_NET_ERROR;return;}
        phys[car].x=x;phys[car].y=y;phys[car].x_frac=phys[car].y_frac=0;
        phys[car].heading=v[6];phys[car].speed=v[7];
        int8_t dx,dy;RcpPolar(v[6],&dx,&dy);phys[car].vx=((int16_t)dx*v[7])>>7;phys[car].vy=((int16_t)dy*v[7])>>7;phys[car].map_ok=0;
        race_prog[car].wp=v[8];race_prog[car].lap=results.lap[car]=v[9];
        uint16_t total;memcpy(&total,v+10,2);memcpy(results.best+car,v+12,2);
        if(
#if RCP_NET_RECOVERY
           v[1]
#else
           total
#endif
        ){results.total[car]=total;results.done|=1u<<car;results.place[car]=1;}
#if RCP_NET_RECOVERY
        else if(!(results.done&(1u<<car)))results.start[car]=total;
#endif
    }
}
