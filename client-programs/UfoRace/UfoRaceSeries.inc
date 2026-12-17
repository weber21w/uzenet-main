/* Four-driver events. Local/cable use canonical input steps; profile 8
 * uses the same physics only on each car owner and exchanges snapshots. */
static u8 UfSeriesHost(void){
    for(u8 i=0;i<4;i++) if(g_series.humans&(1<<i)) return i;
    return 0;
}
static u8 UfSeriesTag(void){return UF_EVENT_TAG|(g_series.round<<3)|g_series.phase;}
static u8 UfSeriesPointCount(void){return pgm_read_byte(uf_track_counts+(g_series.track&3));}
static void UfSeriesPoint(u8 point,s16* x,s16* y){
    *x=pgm_read_word(&uf_track_points[g_series.track&3][point][0]);
    *y=pgm_read_word(&uf_track_points[g_series.track&3][point][1]);
    if(g_series.track&4)*x=WORLD_W*TILE_SIZE-1-*x;
}
static u8 UfSeriesTile(s16 x,s16 y){
    if(x<0 || x>=WORLD_W || y<0 || y>=WORLD_H)return 9;
    if(g_series.track&4)x=WORLD_W-1-x;
    u8 b=pgm_read_byte(&uf_track_maps[g_series.track&3][y*(WORLD_W/2)+(x>>1)]);
    return x&1?b&15:b>>4;
}
static void UfSeriesResetPlayer(UfoRacePlayer* p,u8 id){
    s16 x,y;UfSeriesPoint(0,&x,&y);memset(p,0,sizeof *p);
    x+=(g_series.track&4?1:-1)*(id/2)*10;
    p->x=(s32)x*FX_ONE;p->y=(s32)(y+(id&1?7:-7))*FX_ONE;
    p->radius=3;p->angle_fp=g_series.track&4?32768U:0;
    p->cam_x=(s32)(x-64)*FX_ONE;p->cam_y=(s32)(y-32)*FX_ONE;
    if(p->cam_x<0)p->cam_x=0;
    if(p->cam_y<0)p->cam_y=0;
}
static void UfSeriesPrepare(void){
    g_render_frames=g_render_misses=0;g_render_max_ticks=0;
    static const u8 cups[9] PROGMEM={0,1,2,5,6,4,2,4,1};
    g_series.track=g_series.selection&UF_GP_FLAG?
        pgm_read_byte(cups+(g_series.selection&3)*3+g_series.round):g_series.selection&3;
    g_series.clock=g_series.deadline=0;g_series.done=0;
    memset(g_series.total,0,sizeof g_series.total);memset(g_series.best,255,sizeof g_series.best);
    memset(g_series.lap,0,sizeof g_series.lap);memset(g_series.place,0,sizeof g_series.place);
    for(u8 i=0;i<4;i++){g_series.waypoint[i]=1;UfSeriesResetPlayer(&g_players[i],i);}
    g_series.phase=UF_PHASE_READY;g_series.ready=(u8)(~g_series.humans)&15;
    g_series.pending&=UF_EXIT;g_state=UFORACE_STATE_EVENT_READY;
}
static u16 g_online_epoch;
static u8 g_online_seen,g_online_sent,g_online_cursor,g_online_vote;
static void UfSeriesBegin(u8 humans,u8 host_setup){
    g_online_epoch=65535;g_online_seen=g_online_sent=g_online_cursor=g_online_vote=0;
    memset(&g_series,0,sizeof g_series);g_series.active=1;g_series.humans=humans;
    g_series.selection=UF_GP_FLAG;g_series.difficulty=1;g_series.laps=3;
    g_network_frame=0;g_link_lost_frames=0;g_series.phase=UF_PHASE_LOAD;
#if UFORACE_ENABLE_GHOST
    g_record_ghost=g_play_ghost=0;
#endif
    g_state=host_setup && g_local_player_id==UfSeriesHost()?UFORACE_STATE_EVENT_SETUP:UFORACE_STATE_EVENT_SYNC;
}
static s16 UfAbs(s16 n){return n<0?-n:n;}
static u16 UfSeriesAi(u8 id){
    UfoRacePlayer* p=&g_players[id];s16 x,y;UfSeriesPoint(g_series.waypoint[id],&x,&y);
    s16 dx=x-(s16)((p->x+(s32)p->vx*8)>>FX_SHIFT);
    s16 dy=y-(s16)((p->y+(s32)p->vy*8)>>FX_SHIFT);
    s16 c=UfCos(UfPlayerAngle(p)),s=UfSin(UfPlayerAngle(p));
    s32 cross=(s32)c*dy-(s32)s*dx,dot=(s32)c*dx+(s32)s*dy;
    u16 input=0;
    if(cross>768 || (dot<0 && cross>=0))input|=UFORACE_BTN_RIGHT;
    if(cross< -768 || (dot<0 && cross<0))input|=UFORACE_BTN_LEFT;
    s16 speed=UfAbs(p->vx)+UfAbs(p->vy);
    s16 limit=320+g_series.difficulty*96;
    s16 distance=UfAbs(x-(s16)(p->x>>8))+UfAbs(y-(s16)(p->y>>8));
    if(distance<70 || dot<0 || cross>dot || -cross>dot)limit=210;
    if(speed>limit)input|=UFORACE_BTN_BRAKE;
    else if(dot>0)input|=UFORACE_BTN_THRUST;
    return input;
}
static u16 UfSeriesProgress(u8 id){
    u8 count=UfSeriesPointCount(),p=g_series.waypoint[id];
    return (u16)g_series.lap[id]*count+(p?p:count);
}
static void UfSeriesFinish(void){
    u8 count=0;for(u8 i=0;i<4;i++)if(g_series.place[i])count++;
    while(count<4){
        u8 best=255;
        for(u8 i=0;i<4;i++)if(!g_series.place[i]){
            if(best==255 || UfSeriesProgress(i)>UfSeriesProgress(best))best=i;
        }
        g_series.place[best]=++count;
    }
    static const u8 awards[4] PROGMEM={10,6,4,2};
    for(u8 i=0;i<4;i++)g_series.points[i]+=pgm_read_byte(awards+g_series.place[i]-1);
    g_series.phase=UF_PHASE_RESULTS;g_series.ready=(u8)(~g_series.humans)&15;
    g_series.pending&=UF_EXIT;g_series.result_timer=30;g_state=UFORACE_STATE_EVENT_RESULT;
}
static void UfSeriesCarStep(u8 i,u16 input){
    if(g_series.done&(1<<i))return;
        UfUpdatePlayerPhysics(&g_players[i],input);g_players[i].lap_time++;
        s16 x,y;UfSeriesPoint(g_series.waypoint[i],&x,&y);
        s16 dx=x-(s16)(g_players[i].x>>8),dy=y-(s16)(g_players[i].y>>8);
        if(UfAbs(dx)<23 && UfAbs(dy)<23){
            if(!g_series.waypoint[i]){
                g_series.lap[i]++;
                if(g_players[i].lap_time<g_series.best[i])g_series.best[i]=g_players[i].lap_time;
                g_players[i].lap_time=0;
                if(g_series.lap[i]>=g_series.laps){
                    g_series.total[i]=g_series.clock;g_series.done|=1<<i;g_players[i].lap_finished=1;
                    u8 place=0;for(u8 k=0;k<4;k++)if(g_series.done&(1<<k))place++;
                    g_series.place[i]=place;
                    if(!g_series.deadline)g_series.deadline=g_series.clock+1800;
                }
            }
            g_series.waypoint[i]++;
            if(g_series.waypoint[i]>=UfSeriesPointCount())g_series.waypoint[i]=0;
        }
}
static void UfSeriesRaceStep(const u8 pads[8]){
    g_series.clock++;
    for(u8 i=0;i<4;i++)UfSeriesCarStep(i,g_series.humans&(1<<i)?
        (pads[i*2+1]==UfSeriesTag()?UfUnpackNetworkInput(pads[i*2]):0):UfSeriesAi(i));
    if(g_series.done==15 || g_series.clock>=18000 ||
       (g_series.deadline && g_series.clock>=g_series.deadline))UfSeriesFinish();
}
static void UfSeriesQuit(void){UfStopNetwork();g_series.active=0;g_state=UFORACE_STATE_MENU;}
static void UfSeriesStep(const u8 pads[8]){
    u8 tag=UfSeriesTag(),host=UfSeriesHost();
    for(u8 i=0;i<4;i++)if((g_series.humans&(1<<i)) && pads[i*2+1]==tag && (pads[i*2]&UF_EXIT)){
        UfSeriesQuit();return;
    }
    if(g_series.phase==UF_PHASE_LOAD){
        u8 config=pads[host*2+1],selection=pads[host*2];
        if((config&0xf0)==0xc0 && (config&3)<3 && ((config>>2)&3)<3 &&
           !(selection&~(UF_GP_FLAG|3)) && (selection&3)<3){
            g_series.selection=selection;g_series.difficulty=(config>>2)&3;g_series.laps=1+2*(config&3);
            g_series.round=0;memset(g_series.points,0,sizeof g_series.points);
            g_series.config_ready=0;UfSeriesPrepare();
        }
    }else if(g_series.phase==UF_PHASE_READY || g_series.phase==UF_PHASE_RESULTS){
        if(g_series.result_timer){g_series.result_timer--;return;}
        for(u8 i=0;i<4;i++)if((g_series.humans&(1<<i)) && pads[i*2+1]==tag && (pads[i*2]&UF_CONFIRM)){
            g_series.ready|=1<<i;if(i==g_local_player_id)g_series.pending&=(u8)~UF_CONFIRM;
        }
        if(g_series.ready!=15)return;
        g_series.pending&=UF_EXIT;
        if(g_series.phase==UF_PHASE_READY){
            g_series.phase=UF_PHASE_COUNTDOWN;g_series.countdown=180;g_state=UFORACE_STATE_EVENT_COUNTDOWN;
        }else if((g_series.selection&UF_GP_FLAG) && g_series.round<2){
            g_series.round++;UfSeriesPrepare();
        }else{
            g_series.phase=UF_PHASE_LOAD;g_series.config_ready=0;g_series.cursor=0;
            g_state=g_local_player_id==host?UFORACE_STATE_EVENT_SETUP:UFORACE_STATE_EVENT_SYNC;
        }
    }else if(g_series.phase==UF_PHASE_COUNTDOWN){
        if(!--g_series.countdown){g_series.phase=UF_PHASE_RACE;g_state=UFORACE_STATE_PLAY;}
    }else if(g_series.phase==UF_PHASE_RACE)UfSeriesRaceStep(pads);
}
static void UfSeriesMenuInput(void){
    if(g_state==UFORACE_STATE_EVENT_SETUP){
        if(UfPressed(UFORACE_BTN_UP))g_series.cursor=(g_series.cursor+2)%3;
        if(UfPressed(UFORACE_BTN_DOWN))g_series.cursor=(g_series.cursor+1)%3;
        if(UfPressed(UFORACE_BTN_LEFT|UFORACE_BTN_RIGHT)){
            if(!g_series.cursor)g_series.selection^=UF_GP_FLAG;
            else if(g_series.cursor==1)g_series.difficulty=(g_series.difficulty+(UfPressed(UFORACE_BTN_LEFT)?2:1))%3;
            else g_series.laps=g_series.laps==5?1:g_series.laps+2;
        }
        if(UfPressed(UFORACE_BTN_THRUST|UFORACE_BTN_MENU))g_state=UFORACE_STATE_EVENT_PREVIEW;
        if(UfPressed(UFORACE_BTN_BRAKE))g_series.pending|=UF_EXIT;
    }else if(g_state==UFORACE_STATE_EVENT_PREVIEW){
        if(UfPressed(UFORACE_BTN_LEFT|UFORACE_BTN_RIGHT)){
            u8 index=(g_series.selection&3)+(UfPressed(UFORACE_BTN_LEFT)?2:1);
            g_series.selection=(g_series.selection&UF_GP_FLAG)|(index%3);
        }
        if(UfPressed(UFORACE_BTN_BRAKE))g_state=UFORACE_STATE_EVENT_SETUP;
        if(UfPressed(UFORACE_BTN_THRUST|UFORACE_BTN_MENU)){
            g_series.config_ready=1;g_state=UFORACE_STATE_EVENT_SYNC;
        }
    }else{
        if(g_series.phase!=UF_PHASE_RACE && UfPressed(UFORACE_BTN_BRAKE|UFORACE_BTN_MENU))g_series.pending|=UF_EXIT;
        if(g_series.phase==UF_PHASE_RACE && UfPressed(UFORACE_BTN_MENU))g_series.pending|=UF_EXIT;
        if((g_series.phase==UF_PHASE_READY || g_series.phase==UF_PHASE_RESULTS) &&
           !g_series.result_timer && UfPressed(UFORACE_BTN_THRUST))g_series.pending|=UF_CONFIRM;
    }
}
static void UfSeriesSample(u8* input,u8* command){
    *input=g_series.pending;*command=UfSeriesTag();
    if(g_series.phase==UF_PHASE_RACE)*input|=UfPackNetworkInput(g_btn_cur)&15;
    if(g_series.phase==UF_PHASE_LOAD && g_series.config_ready && g_local_player_id==UfSeriesHost() && !(*input&UF_EXIT)){
        *input=g_series.selection;*command=0xc0|(g_series.difficulty<<2)|((g_series.laps-1)/2);
    }
}
/* Profile 8's generic records are opaque to the firmware. First-byte kinds
 * retain its existing authenticated ownership: motion=car, final=0x80 (P1),
 * immutable round CONFIG=0x40 (host). No RCF1-specific compact codec is used.
 * Remote positions are pixel snapshots; only their owner integrates physics. */
static u16 UfNetWord(const u8* p){return (u16)p[0]|(u16)p[1]<<8;}
static void UfNetPut(u8* p,u16 n){p[0]=n;p[1]=n>>8;}
static void UfOnlineConfig(u8 v[14]){
    memset(v,0,14);v[0]=0x40;v[1]=1;v[2]=g_series.selection;
    v[3]=g_series.difficulty;v[4]=g_series.laps;v[5]=g_series.round;
    memcpy(v+6,g_series.points,4);
}
static void UfOnlineFinal(u8 v[14]){
    memset(v,0,14);v[0]=0x80;v[1]=g_series.done;v[13]=0xa1;
    for(u8 i=0;i<4;i++){v[2]|=(g_series.place[i]-1)<<(i*2);UfNetPut(v+3+i*2,g_series.total[i]);}
    UfNetPut(v+11,g_series.clock);
}
static void UfOnlineMotion(u8 i,u8 v[14]){
    UfoRacePlayer* p=&g_players[i];v[0]=i;
    UfNetPut(v+1,p->x>>8);UfNetPut(v+3,p->y>>8);
    UfNetPut(v+5,(u16)p->vx);UfNetPut(v+7,(u16)p->vy);v[9]=UfPlayerAngle(p);
    v[10]=g_series.waypoint[i]|(g_series.lap[i]<<4);UfNetPut(v+11,g_series.total[i]);v[13]=0;
}
static void UfOnlineApply(const u8 v[14]){
    if(v[0]==0x40){
        if(g_online_seen)return;
        if(v[1]!=1 || (v[2]&~(UF_GP_FLAG|3)) || (v[2]&3)>2 || v[3]>2 ||
           (v[4]!=1 && v[4]!=3 && v[4]!=5) || v[5]>2){UfNetworkFailure(str_protocol_error);return;}
        g_series.selection=v[2];g_series.difficulty=v[3];g_series.laps=v[4];g_series.round=v[5];
        memcpy(g_series.points,v+6,4);g_series.humans=UzeNet_GetHumanMask();
        UfSeriesPrepare();g_online_seen=1;return;
    }
    if(!g_online_seen)return;
    if(v[0]==0x80){
        if(v[13]!=0xa1 || g_series.phase==UF_PHASE_RESULTS || g_series.phase<UF_PHASE_COUNTDOWN)return;
        u8 seen=0;
        for(u8 i=0;i<4;i++){u8 place=(v[2]>>(i*2))&3;seen|=1<<place;}
        if(seen!=15)return;
        g_series.done=v[1]&15;g_series.clock=UfNetWord(v+11);
        for(u8 i=0;i<4;i++){g_series.place[i]=1+((v[2]>>(i*2))&3);g_series.total[i]=UfNetWord(v+3+i*2);}
        UfSeriesFinish();return;
    }
    u8 i=v[0],owned=(1<<g_local_player_id)|(g_local_player_id==0?((u8)~g_series.humans&15):0);
    if(i>3 || (owned&(1<<i)) || g_series.phase!=UF_PHASE_RACE)return;
    u16 x=UfNetWord(v+1),y=UfNetWord(v+3);u8 waypoint=v[10]&15,lap=v[10]>>4;
    if(x>=WORLD_W*TILE_SIZE || y>=WORLD_H*TILE_SIZE || waypoint>=UfSeriesPointCount() || lap>g_series.laps)return;
    UfoRacePlayer* p=&g_players[i];p->x=(s32)x<<8;p->y=(s32)y<<8;
    p->vx=(s16)UfNetWord(v+5);p->vy=(s16)UfNetWord(v+7);p->angle_fp=(u16)v[9]<<8;
    g_series.waypoint[i]=waypoint;g_series.lap[i]=lap;g_series.total[i]=UfNetWord(v+11);
    if(g_series.total[i]){g_series.done|=1<<i;p->lap_finished=1;if(!g_series.deadline)g_series.deadline=g_series.clock+1800;}
}
static void UfOnlineFinish(void){
    /* Arrival order does not determine the podium. Owner finish ticks, then
     * slot break ties; DNFs rank by progress, then slot. Host commits once. */
    memset(g_series.place,0,4);
    for(u8 rank=1;rank<=4;rank++){
        u8 best=255;
        for(u8 i=0;i<4;i++)if(!g_series.place[i]){
            if(best==255 || (g_series.total[i] && (!g_series.total[best] || g_series.total[i]<g_series.total[best])) ||
               (!g_series.total[i] && !g_series.total[best] && UfSeriesProgress(i)>UfSeriesProgress(best)))best=i;
        }
        g_series.place[best]=rank;
    }
    UfSeriesFinish();
}
static void UfOnlineUpdate(void){
    u8 v[14];UzeNet_Pump();
    if(UzeNet_HasError()){UfNetworkFailure(UfUzeNetErrorText());return;}
    u8 phase=UzeNet_RoundPhase();u16 epoch=UzeNet_Epoch();
    if(epoch!=g_online_epoch){
        g_online_epoch=epoch;g_online_seen=g_online_sent=g_online_cursor=g_online_vote=0;
        if(phase && !g_local_player_id){UfOnlineConfig(v);UfOnlineApply(v);}
    }
    if(UzeNet_TakeSnapshot(v))UfOnlineApply(v);
    UfSeriesMenuInput();
    if(g_series.pending&UF_EXIT){UfSeriesQuit();return;}
    if(!phase){
        if(g_series.phase==UF_PHASE_RESULTS && g_online_vote==3){
            g_online_vote=4;g_series.pending=0;g_series.phase=UF_PHASE_LOAD;
            if(!g_local_player_id){
                if((g_series.selection&UF_GP_FLAG) && g_series.round<2){g_series.round++;g_series.config_ready=1;g_state=UFORACE_STATE_EVENT_SYNC;}
                else{g_series.config_ready=0;g_series.cursor=0;memset(g_series.points,0,4);g_series.round=0;g_state=UFORACE_STATE_EVENT_SETUP;}
            }else g_state=UFORACE_STATE_EVENT_SYNC;
        }
        if(!g_local_player_id && g_series.config_ready)UzeNet_Action(1);
        return;
    }
    if(g_online_seen && g_series.phase==UF_PHASE_READY){
        g_series.ready=((u8)~g_series.humans&15)|UzeNet_GetReadyMask();
        if((g_series.pending&UF_CONFIRM) && !g_online_vote){UzeNet_Action(2);g_online_vote=2;}
        if(phase==2){g_series.pending=0;g_series.phase=UF_PHASE_COUNTDOWN;g_series.countdown=180;g_state=UFORACE_STATE_EVENT_COUNTDOWN;}
    }else if(g_series.phase==UF_PHASE_COUNTDOWN){
        if(!--g_series.countdown){g_series.phase=UF_PHASE_RACE;g_state=UFORACE_STATE_PLAY;}
    }else if(g_series.phase==UF_PHASE_RACE){
        g_series.clock++;g_network_frame++;
        for(u8 i=0;i<4;i++)if(i==g_local_player_id || (!g_local_player_id && !(g_series.humans&(1<<i))))
            UfSeriesCarStep(i,i==g_local_player_id?g_btn_cur:UfSeriesAi(i));
        if(!g_local_player_id && (g_series.done==15 || g_series.clock>=18000 ||
           (g_series.deadline && g_series.clock>=g_series.deadline)))UfOnlineFinish();
    }else if(g_series.phase==UF_PHASE_RESULTS){
        if(g_series.result_timer)g_series.result_timer--;
        if((g_series.pending&UF_CONFIRM) && g_online_vote!=3){UzeNet_Action(3);g_online_vote=3;g_series.pending=0;}
    }
    const u8* record=0;
    if(!g_local_player_id && !g_online_sent){UfOnlineConfig(v);record=v;}
    else if(g_series.phase==UF_PHASE_RACE){
        for(u8 n=0;n<4;n++){
            u8 i=(g_online_cursor+n)&3;
            if(i==g_local_player_id || (!g_local_player_id && !(g_series.humans&(1<<i)))){UfOnlineMotion(i,v);record=v;break;}
        }
    }else if(!g_local_player_id && g_series.phase==UF_PHASE_RESULTS){UfOnlineFinal(v);record=v;}
    if(UzeNet_SendSnapshot(record)){
        if(!g_online_sent && !g_local_player_id)g_online_sent=1;
        if(record && record[0]<4)g_online_cursor=(record[0]+1)&3;
    }
}
static void UfSeriesUpdate(void){
    if(g_transport==UFORACE_TRANSPORT_UZENET){UfOnlineUpdate();return;}
    UfSeriesMenuInput();
    u8 input,command,pads[8]={0};UfSeriesSample(&input,&command);
    if(g_transport==UFORACE_TRANSPORT_SERIAL){
        u8 local,remote;s8 lc,rc;
        if(!SerialLink_ExchangeInputs(g_network_frame,input,(s8)command,&local,&lc,&remote,&rc)){
            if(++g_link_lost_frames>=UFORACE_LINK_TIMEOUT_FRAMES)UfNetworkFailure(str_link_lost);
            return;
        }
        pads[g_local_player_id*2]=local;pads[g_local_player_id*2+1]=(u8)lc;
        pads[(g_local_player_id^1)*2]=remote;pads[(g_local_player_id^1)*2+1]=(u8)rc;
    }else{pads[g_local_player_id*2]=input;pads[g_local_player_id*2+1]=command;}
    g_link_lost_frames=0;g_network_frame++;UfSeriesStep(pads);

}
/* Menu text stays in flash, preserving the AVR stack reserve. */
static void UfSeriesPrintAt(s16 x,s16 y,const char* text){
    char c[2]={0,0};
    while((c[0]=pgm_read_byte(text++))){UfPrintAt(x,y,c);x+=UFORACE_TEXT_W;}
}
static void UfSeriesPrintCentered(s16 y,const char* text){
    u8 n=0;while(pgm_read_byte(text+n))n++;
    s16 x=(128-(s16)n*UFORACE_TEXT_W)/2;
    UfSeriesPrintAt(x<0?0:x,y,text);
}
static const char* UfSeriesLabel(u8 id){
    u8 human=g_series.humans&(1<<id);
    switch(id){
        case 0:return human?PSTR("P1"):PSTR("CPU1");
        case 1:return human?PSTR("P2"):PSTR("CPU2");
        case 2:return human?PSTR("P3"):PSTR("CPU3");
        default:return human?PSTR("P4"):PSTR("CPU4");
    }
}
static const char* UfSeriesName(void){
    u8 gp=g_series.selection&UF_GP_FLAG;
    switch(g_series.selection&3){
        case 0:return gp?PSTR("ORBIT CUP"):PSTR("ORBIT OVAL");
        case 1:return gp?PSTR("MIRROR CUP"):PSTR("DUST CHICANE");
        default:return gp?PSTR("NOVA CUP"):PSTR("ICE SWITCHBACK");
    }
}
static u8 UfSeriesStanding(u8 car){
    u8 place=1;
    for(u8 i=0;i<4;i++)if(g_series.points[i]>g_series.points[car] ||
        (g_series.points[i]==g_series.points[car] && i<car))place++;
    return place;
}
static void UfSeriesDraw(void){
    if(g_series.phase==UF_PHASE_COUNTDOWN){
        UfDrawPlay();UfFillRect(46,21,36,24,0);UfPrintNumAt(60,29,(g_series.countdown+59)/60);return;
    }
    UfClearBlack();UfFrameRect(0,0,128,64,1);
    if(g_state==UFORACE_STATE_EVENT_SETUP){
        const char* difficulty=g_series.difficulty==0?PSTR("EASY"):g_series.difficulty==1?PSTR("NORMAL"):PSTR("HARD");
        UfSeriesPrintCentered(4,PSTR("EVENT SETUP"));
        UfSeriesPrintAt(12,18,PSTR("TYPE"));UfSeriesPrintAt(50,18,g_series.selection&UF_GP_FLAG?PSTR("GP 3 RACES"):PSTR("SINGLE RACE"));
        UfSeriesPrintAt(12,30,PSTR("AI"));UfSeriesPrintAt(50,30,difficulty);
        UfSeriesPrintAt(12,42,PSTR("LAPS"));UfPrintNumAt(50,42,g_series.laps);
        UfSeriesPrintAt(3,18+g_series.cursor*12,PSTR(">"));UfSeriesPrintCentered(55,PSTR("A PREVIEW  B QUIT"));
    }else if(g_state==UFORACE_STATE_EVENT_PREVIEW){
        UfSeriesPrintCentered(3,UfSeriesName());
        /* Preview the first course of the selected GP, using the same map. */
        static const u8 first[3] PROGMEM={0,5,2};
        u8 saved=g_series.track;
        g_series.track=g_series.selection&UF_GP_FLAG?pgm_read_byte(first+(g_series.selection&3)):g_series.selection&3;
        for(s16 y=0;y<16;y++)for(s16 x=0;x<32;x++)if(UfSeriesTile(x,y)<8)UfFillRect(16+x*3,12+y*2,3,2,1);
        g_series.track=saved;UfSeriesPrintCentered(48,PSTR("L/R SELECT COURSE"));UfSeriesPrintCentered(56,PSTR("A CONFIRM  B BACK"));
    }else if(g_state==UFORACE_STATE_EVENT_SYNC){
        UfSeriesPrintCentered(12,g_series.config_ready?PSTR("SYNCING EVENT"):PSTR("WAITING FOR HOST"));UfSeriesPrintCentered(30,PSTR("SETTING UP EVENT"));UfSeriesPrintCentered(53,PSTR("B QUIT"));
    }else if(g_state==UFORACE_STATE_EVENT_READY){
        UfSeriesPrintCentered(3,PSTR("RACE READY"));
        for(u8 i=0;i<4;i++){
            if(i==g_local_player_id)UfSeriesPrintAt(3,15+i*9,PSTR(">"));
            UfSeriesPrintAt(12,15+i*9,UfSeriesLabel(i));
            UfSeriesPrintAt(62,15+i*9,g_series.ready&(1<<i)?PSTR("READY"):PSTR("WAIT"));
        }
        UfSeriesPrintCentered(55,PSTR("A READY  B QUIT"));
    }else{
        u8 final=!(g_series.selection&UF_GP_FLAG) || g_series.round==2;
        UfSeriesPrintCentered(3,final?PSTR("FINAL STANDINGS"):PSTR("RACE RESULTS"));
        UfSeriesPrintAt(18,12,PSTR("DRIVER"));UfSeriesPrintAt(62,12,PSTR("SEC"));UfSeriesPrintAt(98,12,PSTR("PTS"));
        for(u8 row=1;row<=4;row++)for(u8 i=0;i<4;i++)if((final?UfSeriesStanding(i):g_series.place[i])==row){
            u8 y=14+row*8;UfPrintNumAt(5,y,row);UfSeriesPrintAt(18,y,UfSeriesLabel(i));
            if(g_series.total[i])UfPrintNumAt(62,y,g_series.total[i]/60);else UfSeriesPrintAt(62,y,PSTR("DNF"));
            UfPrintNumAt(98,y,g_series.points[i]);
        }
        UfSeriesPrintCentered(55,final?PSTR("A NEW EVENT B QUIT"):PSTR("A NEXT RACE B QUIT"));
    }
}
