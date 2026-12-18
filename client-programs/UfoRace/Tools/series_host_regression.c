#define UFORACE_SERIES_TEST_ONLY 1
#include "ufo_game_logic_host.c"
#include <assert.h>

typedef struct {UfoRaceSeries series;UfoRacePlayer players[4];UfoRaceState state;} Replay;
static void replay_save(Replay* s){s->series=g_series;memcpy(s->players,g_players,sizeof g_players);s->state=g_state;}
static void replay_load(const Replay* s,uint8_t local){g_series=s->series;memcpy(g_players,s->players,sizeof g_players);g_state=s->state;g_local_player_id=local;}
static void replay_step(Replay* s,uint8_t local,const uint8_t pads[8]){replay_load(s,local);UfSeriesStep(pads);replay_save(s);}

int main(void){
    for(uint8_t difficulty=0;difficulty<3;difficulty++)for(uint8_t mirrored=0;mirrored<2;mirrored++)for(uint8_t track=0;track<3;track++){
        memset(&g_series,0,sizeof g_series);g_series.active=1;g_series.selection=track;
        g_series.difficulty=difficulty;g_series.laps=1;
        UfSeriesPrepare();g_series.track=track|(mirrored?4:0);
        for(uint8_t i=0;i<4;i++)UfSeriesResetPlayer(&g_players[i],i);
        g_series.phase=UF_PHASE_RACE;g_state=UFORACE_STATE_PLAY;
        uint8_t pads[8]={0};
        while(g_series.phase==UF_PHASE_RACE)UfSeriesStep(pads);
        if(g_series.done!=15){
            fprintf(stderr,"AI failed track=%u mirror=%u difficulty=%u done=%u clock=%u\n",track,mirrored,difficulty,g_series.done,g_series.clock);
            for(uint8_t i=0;i<4;i++)fprintf(stderr," seat %u xy=%ld,%ld waypoint=%u angle=%u\n",i,(long)(g_players[i].x>>8),(long)(g_players[i].y>>8),g_series.waypoint[i],UfPlayerAngle(&g_players[i]));
            return 1;
        }
        for(uint8_t i=0;i<4;i++)assert(g_series.lap[i]==1 && g_series.total[i]>0);
    }
    puts("AI completes all three courses and mirrors at every difficulty");

    /* Drive every human through the real bot controller too, so full-event
     * replay covers the same physics with one through four human seats. */
    for(uint8_t mask=1;mask<=15;mask++)if(mask==1 || mask==3 || mask==7 || mask==15){
        for(uint8_t cup=0;cup<3;cup++){
            g_local_player_id=0;g_transport=UFORACE_TRANSPORT_NONE;
            UfSeriesBegin(mask,1);
            uint8_t pads[8]={UF_GP_FLAG|cup,0xc5,0,0,0,0,0,0};
            UfSeriesStep(pads);
            assert(g_series.phase==UF_PHASE_READY && g_series.laps==3);
            for(uint8_t round=0;round<3;round++){
                assert(g_series.round==round);
                uint8_t stale[8]={0};
                for(uint8_t i=0;i<4;i++){stale[i*2]=UF_CONFIRM;stale[i*2+1]=0x80;}
                UfSeriesStep(stale);assert(g_series.phase==UF_PHASE_READY);
                memset(pads,0,8);
                for(uint8_t i=0;i<4;i++)if(mask&(1<<i)){pads[i*2]=UF_CONFIRM;pads[i*2+1]=UfSeriesTag();}
                UfSeriesStep(pads);assert(g_series.phase==UF_PHASE_COUNTDOWN);
                memset(pads,0,8);
                for(uint16_t i=0;i<180;i++)UfSeriesStep(pads);
                assert(g_series.phase==UF_PHASE_RACE);
                while(g_series.phase==UF_PHASE_RACE){
                    for(uint8_t i=0;i<4;i++){
                        pads[i*2]=UfPackNetworkInput(UfSeriesAi(i));pads[i*2+1]=UfSeriesTag();
                    }
                    UfSeriesStep(pads);
                }
                assert(g_series.done==15);
                uint8_t total=0;
                for(uint8_t i=0;i<4;i++){assert(g_series.lap[i]==3);total+=g_series.points[i];}
                assert(total==22*(round+1));
                for(uint8_t i=0;i<30;i++)UfSeriesStep(pads);
                for(uint8_t i=0;i<4;i++){pads[i*2]=UF_CONFIRM;pads[i*2+1]=UfSeriesTag();}
                UfSeriesStep(pads);
            }
            assert(g_series.phase==UF_PHASE_LOAD && g_state==UFORACE_STATE_EVENT_SETUP);
        }
    }
    puts("All three GPs: three laps per race, one-to-four humans, ready/countdown fences, stale commands, points, finals and new-event flow OK");

    /* Independently retained console states must remain equal even when the
     * local seat is different and human seats have gaps. */
    g_local_player_id=0;UfSeriesBegin(5,1);
    Replay a,b;replay_save(&a);b=a;b.state=UFORACE_STATE_EVENT_SYNC;
    for(unsigned step=0;step<180000;step++){
        replay_load(&a,0);uint8_t pads[8]={0};
        if(g_series.phase==UF_PHASE_LOAD){pads[0]=UF_GP_FLAG|2;pads[1]=0xc5;}
        else for(uint8_t i=0;i<4;i++){
            pads[i*2+1]=UfSeriesTag();
            if(g_series.phase==UF_PHASE_READY || g_series.phase==UF_PHASE_RESULTS)pads[i*2]=UF_CONFIRM;
            else if(g_series.phase==UF_PHASE_RACE)pads[i*2]=UfPackNetworkInput(UfSeriesAi(i));
        }
        replay_step(&a,0,pads);replay_step(&b,2,pads);
        assert(!memcmp(&a.series,&b.series,sizeof a.series));
        assert(!memcmp(a.players,b.players,sizeof a.players));
        if(a.series.phase==UF_PHASE_LOAD && a.series.round==2)break;
        assert(step<179999);
    }
    assert(a.state==UFORACE_STATE_EVENT_SETUP && b.state==UFORACE_STATE_EVENT_SYNC);
    assert(a.series.points[0]+a.series.points[1]+a.series.points[2]+a.series.points[3]==66);
    puts("Independent P1/P3 console replays remain identical through a full GP");
    /* Independent owners exchange quantized display records, with seven-tick
     * delivery gaps. Only owners integrate, so stale remote cars cannot change
     * another car's physics or make finish order depend on packet arrival. */
    for(uint8_t cup=0;cup<3;cup++){
        uint8_t points[4]={0};
        for(uint8_t round=0;round<3;round++){
            uint8_t mask=round==0?1:round==1?3:15;mock_humans=mask;
            UfSeriesBegin(mask,1);g_series.selection=UF_GP_FLAG|cup;g_series.laps=3;
            g_series.round=round;memcpy(g_series.points,points,4);
            uint8_t config[14];UfOnlineConfig(config);
            Replay peers[4];
            for(uint8_t seat=0;seat<4;seat++){
                g_local_player_id=seat;g_online_seen=0;UfOnlineApply(config);
                assert(g_online_seen && !memcmp(g_series.points,points,4));
                assert(g_series.phase==UF_PHASE_READY && g_series.humans==mask);
                g_series.phase=UF_PHASE_RACE;g_state=UFORACE_STATE_PLAY;replay_save(peers+seat);
            }
            uint8_t records[4][14];bool finished=false;
            for(unsigned tick=0;tick<20000 && !finished;tick++){
                for(uint8_t seat=0;seat<4;seat++)if(mask&(1<<seat)){
                    replay_load(peers+seat,seat);g_series.clock++;
                    for(uint8_t car=0;car<4;car++)if(car==seat || (!seat && !(mask&(1<<car)))){
                        UfSeriesCarStep(car,UfSeriesAi(car));UfOnlineMotion(car,records[car]);
                    }
                    replay_save(peers+seat);
                }
                if(tick%7==0)for(uint8_t seat=0;seat<4;seat++)if(mask&(1<<seat)){
                    replay_load(peers+seat,seat);g_online_seen=1;
                    UfoRacePlayer owned=g_players[seat];
                    for(uint8_t car=0;car<4;car++)UfOnlineApply(records[car]);
                    assert(!memcmp(&owned,g_players+seat,sizeof owned));
                    replay_save(peers+seat);
                }
                replay_load(peers,0);
                if(g_series.done==15){UfOnlineFinish();replay_save(peers);finished=true;}
            }
            assert(finished && g_series.done==15);
            uint8_t final[14];UfOnlineFinal(final);memcpy(points,g_series.points,4);
            for(uint8_t seat=1;seat<4;seat++)if(mask&(1<<seat)){
                replay_load(peers+seat,seat);g_online_seen=1;UfOnlineApply(final);UfOnlineApply(final);
                assert(g_series.phase==UF_PHASE_RESULTS && !memcmp(points,g_series.points,4));
                assert(!memcmp(peers[0].series.place,g_series.place,4));
                assert(!memcmp(peers[0].series.total,g_series.total,sizeof g_series.total));
            }
            assert(points[0]+points[1]+points[2]+points[3]==22*(round+1));
        }
    }
    puts("Profile 8: all cups with independent owners, delayed snapshots, CPU takeover 1->2->4 humans, preserved points, host podium by finish ticks and idempotent final records OK");
    return 0;
}
