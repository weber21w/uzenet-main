
/* Adapted unit: ram.c */
#include "ram.h"
#ifndef NHL_NATIVE_ARENA_STATE
struct G g;
#endif
uint8_t native_period_pending;


/* Adapted unit: entry.c */
/* Native bridge around the original NHL94 C gameplay routines.
 * Original C: iDNi Studios (MIT), based on Abdul Ahmad's NHL94SNES.
 * See ATTRIBUTIONS.md. No guest CPU or SNES hardware is executed here. */
#include "game.h"
#include "presentation.h"
#define NHL_SNAPSHOT_BYTES 280
uint8_t host_input[28],snapshot[NHL_SNAPSHOT_BYTES];
uint8_t native_initialized,native_humans,native_start_block,native_finished,native_pause_state;
uint8_t native_stoppage,native_sfx_cue,native_sfx_organ;
uint8_t native_so_home[8],native_so_away[8],native_so_round,native_so_turn;
uint8_t native_goal_flags,native_goal_scorer,native_goal_a1,native_goal_a2;
uint8_t native_inj_flags,native_inj_num,native_series_w[2];
uint8_t native_edit_line,native_edit_slot,native_intermission;
uint16_t native_interm_timer;
uint8_t native_cup_mode,native_cup_round,native_cup_user,native_cup_teams[16];
uint8_t native_pen_count,native_pen_codes[32],native_pen_players[32],native_pen_numbers[32],native_pen_terms[32];
uint16_t native_pen_mark;
extern uint8_t native_period_pending;
uint32_t native_ticks,native_checkpoint;
/* Alternating video field, independent of counters reset by a new period. */
uint8_t native_field_phase;
uint32_t native_sim_fields;
uint16_t native_wait_fields;
/* Silent stream transfer bookkeeping; no sample bytes or sound CPU. */
uint16_t native_stream_left;
void native_stream_restore(uint16_t remaining){native_stream_left=remaining;}
void native_timing_restore(uint8_t phase){native_field_phase=phase&1;}
extern uint32_t model_ro_base,model_fault;
extern uint8_t model_ro_ready;
extern uint16_t native_music_left;
extern uint32_t native_music_cursor;
void native_fieldticks(uint16_t count);
static uint16_t input16(unsigned at){return host_input[at]|(uint16_t)host_input[at+1]<<8;}
static uint32_t input32(unsigned at){return (uint32_t)input16(at)|(uint32_t)input16(at+2)<<16;}
static void native_snapshot_word(unsigned at,uint16_t v){snapshot[at]=v;snapshot[at+1]=v>>8;}
void native_request_period_end(void){native_period_pending=1;}
static void native_start_period(void){
    g.BA_Sktr_SCnum=0xffff;
    reenergizeteam(0);reenergizeteam(2);
    g.brightness=0;g.fadein=0;g.Oldrow=0x3e7;
    defaultsprites_0();
    if(g.gmode&gmdir)for(int i=0;i<12;i++)g.pfgoal[i]^=1;
    g.sflags&=(uint16_t)~sfpz;g.Hpos=g.Vpos=0;g.pregamepause=0;
    ResetClock();InitCrowdExcite();
    g.fox=g.foy=0;assreplace(14,pfaceoff);g.sflags|=0x400;
    g.recsfx=g.recsfx2=0xffff;g.percue=0xffff;
    if(g.OptPlayMode!=4)g.sflags&=(uint16_t)~0x10;
    g.Vcount[0]=g.Vcount[1]=0;g.OldVcount=0;FadeIn();
}
static uint8_t native_jersey_num(unsigned side,unsigned player){
    if(side>1||player>=26)return 255;
    uint32_t bank=SYM_TeamList&0xff0000;uint16_t team=g.tmdata[side];
    uint16_t rec=(uint16_t)(team+m16(bank|team));
    for(unsigned n=0;n<=player;n++){
        uint16_t len=m16(bank|rec);if(len==2||len<2||len>64)return 255;
        if(n==player){uint8_t b=m8(bank|(uint16_t)(rec+len));return (uint8_t)((b>>4)*10+(b&15));}
        uint32_t sum=(uint32_t)rec+len;rec=(uint16_t)(sum+8+(sum>>16));
    }
    return 255;
}
static const uint8_t native_slot_off[5]={3,4,5,1,2}; /* LW, C, RW, LD, RD */
static void native_cup_init(uint8_t user,uint32_t seed){
    native_cup_mode=1;native_cup_round=0;native_cup_user=user<28?user:11;
    uint8_t pool[26],n=0;
    for(uint8_t t=0;t<26;t++)if(t!=native_cup_user)pool[n++]=t;
    uint32_t s=seed?seed:1;
    native_cup_teams[0]=native_cup_user;
    for(uint8_t i=1;i<16;i++){
        s=s*1664525u+1013904223u;
        uint8_t pick=(uint8_t)((s>>16)%n);
        native_cup_teams[i]=pool[pick];
        pool[pick]=pool[--n];
    }
}
static void native_cup_advance(uint32_t seed){
    if(native_cup_round>=3){native_cup_init(native_cup_user,seed);return;}
    native_cup_round++;
    uint8_t rem=(uint8_t)(16>>native_cup_round);
    uint32_t s=seed^((uint32_t)native_cup_round*2654435761u);
    native_cup_teams[0]=native_cup_user;
    for(uint8_t i=1;i<rem;i++){
        s=s*1664525u+1013904223u;
        native_cup_teams[i]=native_cup_teams[i*2+((s>>24)&1)];
    }
}
static void native_edit_cycle(uint16_t a2,uint8_t line,uint8_t slot,int dir){
    if(line>=7||slot>=5)return;
    uint16_t gc=GetGoalieCount(a2),pc=GetPlayerCount(a2);
    if(pc<=gc)return;
    uint16_t base=(uint16_t)((uint16_t)GetTeamLines(a2)+(uint16_t)line*8);
    uint8_t off=native_slot_off[slot],cur=m8(base+off);
    uint16_t skaters=pc-gc;
    uint16_t idx=(cur>gc&&cur<=pc)?(uint16_t)(cur-gc-1):0;
    uint8_t chosen=cur;
    for(uint16_t step=0;step<skaters;step++){
        idx=(uint16_t)((idx+skaters+(dir<0?skaters-1:1))%skaters);
        uint8_t cand=(uint8_t)(gc+1+idx);
        uint16_t st=r16(RAM_OFF_tmpdst+(uint16_t)((a2?0x34:0)+(uint16_t)((cand-1)<<1)));
        if(st!=rosterNone){chosen=cand;break;}
    }
    if(chosen==cur||!chosen)return;
    for(uint8_t k=0;k<5;k++){
        if(k!=slot&&m8(base+native_slot_off[k])==chosen){w8((uint16_t)(base+native_slot_off[k]),cur);break;}
    }
    w8((uint16_t)(base+off),chosen);
    setpersonel(a2);
}
static void native_init_shooters(uint16_t a2){
    uint8_t *dst=a2?native_so_away:native_so_home;
    uint32_t bank=SYM_TeamList&0xff0000;
    uint16_t t=r16(RAM_OFF_tmdata+a2);
    uint16_t a1=(uint16_t)(t+m16((bank|t)+0x0c));
    for(unsigned k=0;k<8;k++)dst[k]=m8(bank|(uint16_t)(a1+k));
    g.tmgoalie[a2>>1]=dst[0]?(uint16_t)(dst[0]-1):0;
}
static void native_shootout_turn(uint16_t a2){
    g.shootoutstop=0;g.shootoutturnover=0;native_period_pending=0;
    native_stoppage=0;native_pen_count=0;
    g.penshot=0;g.PenShotActive=0;g.penshotlive=0;
    ClearPenaltyBuffer();
    g.gmode=a2?2:0;
    g.shootoutdecider=(!a2&&native_so_round>=5)?1:0;
    native_start_period();
    g.BA_Sktr_SCnum=a2?0x000c:0;
    g.pspad[0]=0xffff;
    for(uint16_t y=0;y<0x0a;y+=2)if(r16(RAM_OFF_padside+y)==a2){g.pspad[0]=y;break;}
    StartPenaltyShot();
    uint16_t r=native_so_round;
    while(r>=6)r=(uint16_t)(r-5);
    if(a2){g.BA_Skater_Offset=(uint16_t)(native_so_away[r]-1);g.BA_Sktr_SCnum=0x000c;g.BA_Team=2;}
    else{g.BA_Skater_Offset=(uint16_t)(native_so_home[r]-1);g.BA_Sktr_SCnum=0;g.BA_Team=0;}
}
static void native_shootout_advance(void){
    native_period_pending=0;
    if(native_so_turn){native_so_turn=0;native_shootout_turn(0);return;}
    if(native_so_round>=5&&g.tmscore[0]!=g.tmscore[1]){native_finished=1;return;}
    native_so_round++;native_so_turn=1;native_shootout_turn(2);
}
static void native_reset(uint32_t seed){
    memset(&g,0,sizeof(g));cf=0;
    native_ticks=0;native_field_phase=0;native_sim_fields=0;native_wait_fields=0;native_stream_left=0;native_pause_state=0;native_finished=native_period_pending=0;native_start_block=15;native_stoppage=0;native_sfx_cue=0;native_sfx_organ=0;native_pen_count=0;
    native_goal_flags=0;native_goal_scorer=native_goal_a1=native_goal_a2=255;native_inj_flags=0;native_inj_num=255;
    native_edit_line=0;native_edit_slot=0;native_intermission=0;native_interm_timer=0;
    if(host_input[8]==1){
        native_series_w[0]=native_series_w[1]=0;native_cup_mode=0;native_cup_round=0;
        if(host_input[25]&NHL_FEATURE_CUP)native_cup_init(host_input[18]<28?host_input[18]:11,seed);
    }
    memset(native_so_home,0,sizeof(native_so_home));memset(native_so_away,0,sizeof(native_so_away));native_so_round=0;native_so_turn=0;
    native_humans=host_input[9]&15;if(!native_humans)native_humans=1;
    g.seed[0]=seed;g.seed[1]=seed>>16;
    g.HomeTeam=native_cup_mode?native_cup_user:(host_input[18]<28?host_input[18]:11);
    g.VisTeam[0]=native_cup_mode?native_cup_teams[1]:(host_input[19]<28?host_input[19]:10);
    g.Optperlen=host_input[20]<3?host_input[20]:0;
    g.OptPen=host_input[21]<3?host_input[21]:1;
    g.OptLine=host_input[22]<3?host_input[22]:0;
    g.OptGoalie=host_input[23]&1;
    g.goaliemode1=g.goaliemode2=g.OptGoalie;
    if(g.OptPen==1)g.gmode|=gmoffs;
    g.mp5present=1;g.tmgoalie[0]=g.tmgoalie[1]=0;
    clearTeamStats();g.tmtimeouts[0]=g.tmtimeouts[1]=1;restoreteams();LoadTeamLines(0);LoadTeamLines(2);
    Create_HotCold_Table();
    for(unsigned i=0;i<5;i++){
        uint16_t side=0xfffe,control=0;
        if(i<4&&(native_humans&(1<<i))){side=(i&1)?2:0;control=(side+2)>>1;g.teampads[i&1]++;}
        g.padside[i]=side;w16(RAM_OFF_cont1team+i*2,control);
    }
    g.newperiod=1;g.BA_Sktr_SCnum=0xffff;SoundInit();
    if(host_input[25]&NHL_FEATURE_SHOOTOUT){
        g.OptPlayMode=4;g.OptLine=0;g.shootoutmode=1;
        native_init_shooters(0);native_init_shooters(2);
        native_so_round=1;native_so_turn=1;
        native_shootout_turn(2);
    }else if(native_cup_mode){
        g.OptPlayMode=1;g.playoffRoundIdx=native_cup_round;g.gamenum=0;g.gsflags[0]=0;
        g.bosgames=(native_cup_round==3)?7:0;
        native_start_period();
    }else if(host_input[25]&NHL_FEATURE_PLAYOFF){
        if(native_series_w[0]>=4||native_series_w[1]>=4){native_series_w[0]=native_series_w[1]=0;}
        g.OptPlayMode=1;g.playoffRoundIdx=3;g.gamenum=0;g.gsflags[0]=0;
        g.gspotwins[0]=native_series_w[0];
        native_start_period();
    }else native_start_period();
    native_initialized=1;
}
static void native_next_period(void){
    native_period_pending=0;
    g.cursong=0;g.streamloaded=0;native_stream_left=0;
    g.gmode^=gmdir;
    for(int i=0;i<52;i++)if(g.tmpdst[i]==0xfffd)g.tmpdst[i]=TMPDBENCH;
    SetHor();
    g.brightness=15;g.fadein=0;
    g.gsp++;
    if(g.gsp>3){g.gsp=3;if(!g.OptPlayMode)g.gsp=4;}
    if(g.gsp>=3&&g.tmscore[0]!=g.tmscore[1])g.gsp=4;
    ResetClock();
    SetupTeamForIntermission();
    for(int i=0;i<16;i++)g.Xpos[i]=0;
    if(g.gsp==4){
        if(g.OptPlayMode==1&&!native_cup_mode&&!native_finished&&g.tmscore[0]!=g.tmscore[1])
            native_series_w[g.tmscore[0]>g.tmscore[1]?0:1]++;
        native_finished=1;return;
    }
    g.lastperiod=g.gsp;
    if(host_input[25]&NHL_FEATURE_INTERMISSION){
        native_intermission=1;native_interm_timer=0;g.InIntermission=1;return;
    }
    SoundInit();
    native_start_period();
}
static void native_pause(void){
    unsigned owner=g.sfpj>>1;
    if(owner>=4){
        for(owner=0;owner<4;owner++)if((native_humans&(1<<owner))&&g.PadRaw1[owner])break;
        if(owner==4)return;g.sfpj=owner*2;g.pausepadidle=60;
    }
    uint16_t keys=g.padnew1[owner];
    if(g.PadRaw1[owner])g.pausepadidle=60;
    else if(g.pausepadidle>3)g.pausepadidle-=3;
    else {g.pausepadidle=0;g.sfpj=(uint16_t)-(int16_t)r16(RAM_OFF_cont1team+owner*2);}
    if(keys&0x1000){g.sflags&=(uint16_t)~sfpz;native_start_block|=1<<owner;g.OldVcount=g.Vcount[0];native_pause_state=0;return;}
    if(native_pause_state==6){
        if(keys&0x40){native_pause_state=5;return;}
        if(keys&0x4010){native_edit_line=(uint8_t)((native_edit_line+1)%7);return;}
        if(keys&0x20){native_edit_line=native_edit_line?(uint8_t)(native_edit_line-1):6;return;}
        if(keys&0x800){native_edit_slot=native_edit_slot?(uint8_t)(native_edit_slot-1):4;return;}
        if(keys&0x400){native_edit_slot=(uint8_t)((native_edit_slot+1)%5);return;}
        if(keys&0x200){native_edit_cycle(seta2(),native_edit_line,native_edit_slot,-1);return;}
        if(keys&0x8180){native_edit_cycle(seta2(),native_edit_line,native_edit_slot,1);return;}
        return;
    }
    if(keys&0x40)native_pause_state=native_pause_state?0:1;
    if(!native_pause_state)return;
    if(keys&0x800)native_pause_state=native_pause_state==1?5:native_pause_state-1;
    if(keys&0x400)native_pause_state=native_pause_state==5?1:native_pause_state+1;
    if(!(keys&0x8380))return;
    if(native_pause_state==1)ManualGoalieMenu(keys);
    else if(native_pause_state==2)PauseDefControl(keys);
    else if(native_pause_state==3)Pausemode_go(keys);
    else if(native_pause_state==4){if(g.gmclock&&!g.InIntermission)TimeoutMenu(keys);}
    else if(keys&0x8180){native_pause_state=6;native_edit_line=(uint8_t)(g.tmline[seta2()>>1]%7);native_edit_slot=0;}
}
static void native_game_step(uint16_t elapsed){
    native_fieldticks(elapsed);
    if(!native_finished&&!(g.sflags&sfpz)){
        if(g.gsp==2&&!g.MusicOn&&!(RandomWord()&0xfff))PlayTeamSong(5);
        RandomWord();
    }
    /* Gameloop commits its time sample before ReadPads. A field interrupt
     * during controller reads belongs to the following step. */
    frame_steps((uint16_t)(g.Vcount[0]-g.OldVcount));
    if(!native_finished&&!(g.sflags&sfpz))g.OldVcount=g.Vcount[0];
    for(unsigned i=0;i<5;i++){
        uint16_t p=i<4?input16(i*2):0;
        if(!(p&0x1000))native_start_block&=(uint8_t)~(1<<i);
        if(native_start_block&(1<<i))p&=(uint16_t)~0x1000;
        g.PadRaw1[i]=p;
    }
    ReadPads();
    if(native_finished){
        for(unsigned i=0;i<4;i++)if(g.padnew1[i]&0x1000){
            uint32_t sd=(uint32_t)g.seed[0]|((uint32_t)g.seed[1]<<16);
            if(native_cup_mode){
                if(g.tmscore[0]>g.tmscore[1]&&native_cup_round<3)native_cup_advance(sd);
                else native_cup_init(native_cup_user,sd);
            }
            native_reset(sd);return;
        }
        return;
    }
    if(native_intermission){
        native_interm_timer++;
        int skip=(native_interm_timer>=180);
        if(native_interm_timer>=15){
            for(unsigned i=0;i<4;i++)if(g.padnew1[i]&0x1000){skip=1;native_start_block|=(uint8_t)(1<<i);}
        }
        if(skip){native_intermission=0;native_interm_timer=0;g.InIntermission=0;SoundInit();native_start_period();}
        return;
    }
    if(g.sflags&sfpz){native_pause();return;}
    if(!g.gmclock){native_goal_scorer=255;native_inj_flags=0;}
    if(!g.gmclock){
        if(!g.shootoutmode&&g.PenShotActive){g.pstimer-=g.d7;if(!g.pstimer)EndPenaltyShotPlay(g.d7>>1);}
        else for(unsigned i=0;i<g.d7;i++)if(g.gameclock[0]){
            uint16_t fraction=g.gameclock[1];g.gameclock[1]-=0xaaa;
            if(fraction<0xaaa){g.gameclock[0]--;uint16_t excite=g.CwdExciteLvl-3;if(!(excite&0x8000))g.CwdExciteLvl=excite;Crowd_Noise();}
        }
    }
    if(g.cheercnt&&(uint16_t)(g.Vcount[0]-g.cheervc)>=150){g.cheercnt--;g.cheervc+=150;}
    UpdateBenchCheer();periodicevents();updateplayers();
    if(g.shootoutmode&&(g.shootoutturnover||native_period_pending)){native_shootout_advance();return;}
    if(native_period_pending){native_next_period();return;}
    checkwindow();
    for(unsigned o=0;o<12;o++)if(g.frame[o]==368||g.frame[o]==369)g.frame[o]=g.sfhormode?368:369;
    showcrowd();g.sflags&=(uint16_t)~sf2refref;
}
/* Each confirmed input packet owns two video fields. A blocking fade advances
 * virtual NMI fields inside an update; subsequent packets spend that elapsed
 * time before running more gameplay. Period counter resets do not erase it. */
static void native_frame(void){
    native_ticks++;
    native_sfx_cue=0;native_sfx_organ=0;
    uint16_t budget=2;
    if(native_wait_fields>=budget){native_wait_fields-=budget;return;}
    budget-=native_wait_fields;native_wait_fields=0;
    uint32_t began=native_sim_fields;
    if((g.gmclock || (!g.shootoutmode&&g.PenShotActive)) && !(g.sflags&sfpz) && !native_finished){
        native_game_step(1);
        if(native_ticks&&!native_finished&&native_sim_fields-began<budget)native_game_step(1);
    }else native_game_step(budget);
    /* Start on the final screen may reset the simulation's time origin. */
    if(!native_ticks)return;
    uint32_t spent=native_sim_fields-began;
    if(spent>budget)native_wait_fields=(uint16_t)(spent-budget);
    else if(spent<budget)native_fieldticks((uint16_t)(budget-spent));
}
static uint8_t screen_y(int y,int height,int offset){
    int s=48-(y-g.Vpos)/2-height/2;return s<-32||s>143?255:(uint8_t)(s+offset);
}
static const uint16_t native_stat_offsets[]={RAM_OFF_tmscore,RAM_OFF_tmPerShots+16,RAM_OFF_tmchecks,RAM_OFF_tmpassatt,RAM_OFF_tmpasscomp,RAM_OFF_tmfowon,RAM_OFF_tmPenalties,RAM_OFF_tmPenmin,RAM_OFF_tmPwrGoals,RAM_OFF_tmPwrPlays,RAM_OFF_tmPPShots,RAM_OFF_tmSHGoals,RAM_OFF_tmATOP,RAM_OFF_tmBreakaways,RAM_OFF_tmOneTimers,RAM_OFF_tmPenShots,RAM_OFF_tmPwrPlayTime,RAM_OFF_tmSHShots,RAM_OFF_tmBreakawayGoals,RAM_OFF_tmOneTimerGoals,RAM_OFF_tmPenShotGoals,RAM_OFF_tmOneTimerSwings};
static void native_team_stats(unsigned team){
    unsigned page=host_input[24]&64?16:0;
    for(unsigned i=0;i<16;i++){
        unsigned n=page+i;uint16_t v=0;
        if(n<22)v=r16(native_stat_offsets[n]+team*2);
        else if(n==22)v=g.tmPerShots[(g.gsp<4?g.gsp:3)*2+team];
        native_snapshot_word(96+i*4+team*2,v);
    }
}
static void native_roster_stats(void){
    unsigned side=host_input[24]&128?1:0,page=host_input[24]&7;if(page>6)page=0;
    unsigned first=page*4;uint32_t bank=SYM_TeamList&0xff0000;uint16_t team=g.tmdata[side];
    uint16_t record=(uint16_t)(team+m16(bank|team));unsigned n=0;
    for(;n<first&&n<26&&m16(bank|record)!=2;n++){
        uint32_t sum=(uint32_t)record+m16(bank|record);record=(uint16_t)(sum+8+(sum>>16));
    }
    for(unsigned row=0;row<4;row++){
        unsigned at=160+row*24;memset(snapshot+at,255,24);
        uint16_t length=m16(bank|record);if(n>=26||length==2)continue;
        if(length<2||length>64){model_fault=0xb00000|record;return;}
        uint16_t q=(uint16_t)(record+length);uint8_t b[8];for(unsigned k=0;k<8;k++)b[k]=m8(bank|(uint16_t)(q+k));
        unsigned player=n+(side?26:0);snapshot[at]=n;snapshot[at+1]=b[0];
        snapshot[at+2]=g.tmgoals[player];snapshot[at+3]=g.tmassists[player];snapshot[at+4]=g.tmpshots[player];snapshot[at+5]=g.ppenmin[player];
        native_snapshot_word(at+6,g.tmpde[player]);snapshot[at+8]=b[1]>>4;
        snapshot[at+9]=b[1]&7;snapshot[at+10]=(b[2]>>4)&7;snapshot[at+11]=b[2]&7;
        snapshot[at+12]=(b[3]>>4)&7;snapshot[at+13]=b[3]&7;snapshot[at+14]=(b[4]>>4)&7;
        snapshot[at+15]=(b[5]>>4)&7;snapshot[at+16]=b[5]&7;snapshot[at+17]=(b[6]>>4)&7;
        snapshot[at+18]=b[6]&7;snapshot[at+19]=(b[7]>>4)&7;snapshot[at+20]=b[7]&7;
        snapshot[at+21]=b[4]&1;snapshot[at+22]=(b[4]&14)|(n<GetGoalieCount(side*2)?128:0);
        for(unsigned o=side*6;o<side*6+6;o++)if((g.pnum[o]&255)==n&&!(g.position[o]&0x8000))snapshot[at+23]=o;
        uint32_t sum=(uint32_t)record+length;record=(uint16_t)(sum+8+(sum>>16));n++;
    }
}
/* Stable B/A/Y/X assignment by on-ice object slot, shared by the input and
 * display paths. Goalies, the carrier, benched and unavailable players are
 * excluded. Choosing a recipient still uses the original pass launch. */
int native_icon_target(int passer,unsigned slot){
    if(passer<0||passer>=12)return -1;
    unsigned first=passer>=6?6:0;
    for(unsigned o=first;o<first+6;o++){
        if(o==(unsigned)passer||!g.position[o]||(g.position[o]&0x8000)||(g.pflags[o]&0x1000))continue;
        if(!slot)return o;slot--;
    }
    return -1;
}
static int native_icon_owner(int o){
    if(!(host_input[25]&NHL_FEATURE_ICON_PASS))return -1;
    if(o<0||o>=12||g.gmclock||(g.sflags&(sfpz|0x100|sfspdir|8))||g.pfalock[o]||g.dumpinplayer==2*o)return -1;
    unsigned pad=g.playerpad[o];
    if(pad>=8||(pad&1)||!(native_humans&(1<<(pad/2)))||g.c1playernum[pad/2]!=2*o||!(g.PadRaw1[pad/2]&0x20))return -1;
    return pad/2;
}
static void native_pen_note(unsigned o,unsigned code,unsigned minutes){
    if(o>=12||minutes<2||minutes>127)return;
    unsigned n=0;
    for(;n<native_pen_count;n++)if(native_pen_players[n]==o&&native_pen_codes[n]==code)break;
    if(n==native_pen_count){if(n>=32)return;native_pen_count++;}
    unsigned b=r8(RAM_OFF_rostnum+o*2);
    native_pen_players[n]=o;native_pen_codes[n]=code;native_pen_numbers[n]=(b>>4)*10+(b&15);
    native_pen_terms[n]=minutes|(g.pfteam[o]?128:0);
}
static void native_pen_pending(void){
    for(unsigned n=0;n<32;n++){
        unsigned entry=r16(PenBuf+n*2),code=entry&255,o=(entry>>8)&127;
        if(!code)break;if(code==0x34||o>=12||!(g.pflags[o]&0x4000))continue;
        unsigned at=(uint16_t)(SYM_Penaltylist+m16(SYM_Penaltylist+code));
        native_pen_note(o,code,m8((SYM_Penaltylist&0xff0000)|at));
    }
}
static void native_presentation(void){
    int airborne=g.puckz>0;
    snapshot[VIEW_FLAGS]=(g.gmclock?VIEW_STOPPED:0)|((g.sflags&0x100)&&!g.penshot?VIEW_FACEOFF:0)|(airborne?VIEW_AIRBORNE:0);
    snapshot[VIEW_WHISTLE]=g.gmclock?native_stoppage:0;
    snapshot[VIEW_GROUND_Y]=screen_y(g.pucky[0],0,8);
    snapshot[VIEW_PUCK_HEIGHT]=airborne?(g.puckz>254?127:g.puckz/2):0;
    snapshot[VIEW_FACE_HOME]=g.fofdata2[0];snapshot[VIEW_FACE_AWAY]=g.fofdata2[2];snapshot[VIEW_FACE_REF]=g.fofdata[0];
    snapshot[VIEW_FACE_FLIPS]=((g.fofdata2[1]&0x800)?1:0)|((g.fofdata2[3]&0x800)?2:0)|((g.fofdata[1]&0x800)?4:0);
    snapshot[VIEW_ICON_SEAT]=255;snapshot[VIEW_ICON_BA]=snapshot[VIEW_ICON_YX]=255;
    {
        uint8_t pp=0;
        if(!g.shootoutmode&&g.tmap[0]!=g.tmap[1])pp=g.tmap[0]>g.tmap[1]?VIEW_SFX_PP_HOME:VIEW_SFX_PP_AWAY;
        snapshot[VIEW_SFX]=(native_sfx_cue&15)|pp|(native_sfx_organ?VIEW_SFX_ORGAN:0);
    }
    if(!(g.puckc&0x8000)&&g.puckc<24){
        int o=g.puckc/2,seat=native_icon_owner(o);
        if(seat>=0){
            snapshot[VIEW_ICON_SEAT]=seat;snapshot[VIEW_FLAGS]|=VIEW_ICON_PASS;
            for(unsigned i=0;i<4;i++){
                int target=native_icon_target(o,i);unsigned at=i<2?VIEW_ICON_BA:VIEW_ICON_YX;
                unsigned shift=(i&1)*4,mask=15u<<shift;
                snapshot[at]=(snapshot[at]&~mask)|((target<0?15:target)<<shift);
            }
        }
    }
    if(g.gmclock&&!(g.sflags&(sfpz|0x100))&&native_pen_count){
        unsigned pages=(native_pen_count+2)/3,page=((uint16_t)(g.Vcount[0]-native_pen_mark)/120)%pages,first=page*3,count=native_pen_count-first;
        if(count>3)count=3;
        snapshot[VIEW_FLAGS]|=VIEW_PENALTIES|(count<<VIEW_PENALTY_COUNT_SHIFT)|(pages>1?VIEW_PENALTY_MORE:0);
        for(unsigned i=0;i<count;i++){
            unsigned at=VIEW_PENALTY_BASE+i*12,n=first+i;
            snapshot[at]=native_pen_codes[n];snapshot[at+4]=native_pen_numbers[n];snapshot[at+8]=native_pen_terms[n];
        }
    }else if(g.gmclock&&!(g.sflags&(sfpz|0x100))){
        if(native_stoppage==14&&native_goal_scorer!=255){
            snapshot[VIEW_FLAGS]|=VIEW_STOP_DETAIL;
            snapshot[26]=native_goal_flags;snapshot[30]=native_goal_scorer;snapshot[34]=native_goal_a1;snapshot[38]=native_goal_a2;
        }else if(native_inj_flags&0x80){
            snapshot[VIEW_FLAGS]|=VIEW_STOP_DETAIL;
            snapshot[26]=native_inj_flags;snapshot[30]=native_inj_num;
        }
    }else if(!g.gmclock&&!(g.sflags&(sfpz|0x100))){
        unsigned t=(g.tmflags[0]&8)?0:((g.tmflags[1]&8)?1:255);
        if(t<2){
            snapshot[VIEW_FLAGS]|=VIEW_LINE_CHANGE;
            snapshot[30]=(uint8_t)((t<<7)|(g.tmline[t]&7));
            for(unsigned k=0;k<3;k++){
                uint16_t ch=getlchoice((uint16_t)(t*2),(uint16_t)k);
                snapshot[34+k*4]=(ch&0x8000)?255:(uint8_t)ch;
            }
        }
    }
}
static void native_three_stars(void){
    uint16_t best_sc[3]={0,0,0};
    uint8_t best_fl[3]={0,0,0},best_jn[3]={0,0,0},best_st[3]={0,0,0};
    unsigned win_side=g.tmscore[0]>g.tmscore[1]?0:(g.tmscore[1]>g.tmscore[0]?1:2);
    uint32_t bank=SYM_TeamList&0xff0000;
    for(unsigned side=0;side<2;side++){
        uint16_t team=g.tmdata[side],rec=(uint16_t)(team+m16(bank|team));
        unsigned gc=GetGoalieCount((uint16_t)(side*2));
        for(unsigned n=0;n<26;n++){
            uint16_t len=m16(bank|rec);if(len==2||len<2||len>64)break;
            uint8_t jb=m8(bank|(uint16_t)(rec+len)),jn=(uint8_t)((jb>>4)*10+(jb&15));
            unsigned p=n+(side?26:0);
            uint16_t sc=0;uint8_t fl=0,st=0;
            if(n<gc){
                uint8_t sa=g.tmpshots[p],ga=g.tmgoals[p];
                if(sa>0){
                    uint8_t sv=sa>ga?(uint8_t)(sa-ga):0;
                    sc=(uint16_t)(sv/4+(ga==0?6:(ga==1?3:0))+(win_side==side?1:0));
                    if(!sc&&sv>0)sc=1;
                    fl=(uint8_t)(128|2|side);st=sv;
                }
            }else{
                uint8_t gl=g.tmgoals[p],as=g.tmassists[p],sh=g.tmpshots[p];
                sc=(uint16_t)(gl*3+as*2+(sh>=5?1:0));
                if(sc&&win_side==side)sc++;
                fl=(uint8_t)(128|side);st=(uint8_t)(((gl>15?15:gl)<<4)|(as>15?15:as));
            }
            if(sc>best_sc[2]){
                unsigned pos=sc>best_sc[0]?0:(sc>best_sc[1]?1:2);
                for(unsigned k=2;k>pos;k--){best_sc[k]=best_sc[k-1];best_fl[k]=best_fl[k-1];best_jn[k]=best_jn[k-1];best_st[k]=best_st[k-1];}
                best_sc[pos]=sc;best_fl[pos]=fl;best_jn[pos]=jn;best_st[pos]=st;
            }
            uint32_t sum=(uint32_t)rec+len;rec=(uint16_t)(sum+8+(sum>>16));
        }
    }
    for(unsigned s=0;s<3;s++){
        snapshot[22+s*12]=best_fl[s];snapshot[26+s*12]=best_jn[s];snapshot[30+s*12]=best_st[s];
    }
}
static void native_publish(void){
    memset(snapshot,0,sizeof(snapshot));snapshot[0]=78;snapshot[1]=host_input[24];
    snapshot[2]=((g.sflags&sfpz)?1:0)|(native_pause_state?8:0)|((g.sflags&0x100)?2:0)|(native_finished?4:0)|(g.shootoutmode?16:0)|(g.OptPlayMode==1?32:0)|(native_intermission?64:0)|(native_cup_mode?128:0);snapshot[3]=native_humans;
    native_snapshot_word(4,(uint16_t)g.Vpos);snapshot[6]=g.tmscore[0];snapshot[7]=g.tmscore[1];
    snapshot[8]=g.shootoutmode?(native_so_round<10?native_so_round:9):(g.gsp<4?g.gsp+1:g.lastperiod+1);native_snapshot_word(9,g.gameclock[0]);snapshot[11]=(g.puckc&0x8000)?255:g.puckc/2;
    for(unsigned o=0;o<12;o++){
        snapshot[12+o*4]=(uint8_t)((g.Xpos[o]-g.Hpos)/2+64);
        snapshot[13+o*4]=(g.position[o]&0x8000)?255:screen_y(g.Ypos[o],0,32);
        snapshot[14+o*4]=(g.position[o]?((g.facedir[o]&7)*4+((g.SPAnum[o]>>2)&3)):32)+(o>=6?33:0);
        snapshot[15+o*4]=(g.attribute[o]>>11)&3;native_snapshot_word(72+o*2,g.frame[o]);
    }
    snapshot[60]=(uint8_t)((g.Xpos[14]-g.Hpos)/2+64);snapshot[61]=screen_y(g.pucky[0],g.puckz>0?g.puckz:0,8);
    for(unsigned s=0;s<4;s++)snapshot[62+s]=g.c1playernum[s]<24?g.c1playernum[s]/2:255;
    native_presentation();
    if(native_finished){
        snapshot[14]=native_cup_mode?native_cup_round:native_series_w[0];
        snapshot[18]=native_cup_mode?native_cup_teams[1]:native_series_w[1];
        if(!g.shootoutmode)native_three_stars();
    }else if(native_pause_state==6){
        uint16_t a2=seta2();unsigned side=a2>>1;
        uint16_t base=(uint16_t)((uint16_t)GetTeamLines(a2)+(uint16_t)native_edit_line*8);
        snapshot[14]=5;snapshot[18]=(uint8_t)((side<<7)|(native_edit_line&7));snapshot[22]=native_edit_slot;
        for(unsigned k=0;k<5;k++){
            uint8_t p1=m8(base+native_slot_off[k]);
            snapshot[26+k*4]=(p1>0&&p1<=26)?native_jersey_num(side,p1-1):255;
        }
        uint8_t sp=m8(base+native_slot_off[native_edit_slot]);
        snapshot[46]=snapshot[50]=snapshot[54]=0;
        if(sp>0&&sp<=26){
            uint32_t bank=SYM_TeamList&0xff0000;uint16_t rec=(uint16_t)(g.tmdata[side]+m16(bank|g.tmdata[side]));
            for(unsigned n=0;n<(unsigned)(sp-1);n++){
                uint16_t len=m16(bank|rec);if(len==2||len<2||len>64)break;
                uint32_t sum=(uint32_t)rec+len;rec=(uint16_t)(sum+8+(sum>>16));
            }
            uint16_t len=m16(bank|rec);
            if(len>=2&&len<=64){
                uint16_t q=(uint16_t)(rec+len);
                uint8_t spd=m8(bank|(uint16_t)(q+2))&7,sht=(m8(bank|(uint16_t)(q+3))>>4)&7;
                uint8_t chk=m8(bank|(uint16_t)(q+5))&7,pas=m8(bank|(uint16_t)(q+6))&7;
                snapshot[46]=(uint8_t)((spd<<4)|sht);snapshot[50]=(uint8_t)((chk<<4)|pas);
            }
            uint16_t en=g.tmpde[(side?26:0)+(sp-1)];
            snapshot[54]=(uint8_t)(en>=0x1000?100:((uint32_t)en*100u)>>12);
        }
    }else if(native_pause_state){
        unsigned team=seta2()/2;snapshot[14]=native_pause_state-1;
        snapshot[18]=team?g.goaliemode2:g.goaliemode1;snapshot[22]=g.defcontrol[team];
        snapshot[26]=g.tmgoalie[team];snapshot[30]=g.tmtimeouts[team];
    }
    native_snapshot_word(66,(uint16_t)native_ticks);
    if(native_ticks%120==0){
        uint32_t hash=2166136261u;const uint8_t *bytes=(const uint8_t*)&g;
        for(unsigned i=0;i<sizeof(g);i++)hash=(hash^bytes[i])*16777619u;
        hash=(hash^cf)*16777619u;hash=(hash^native_music_left)*16777619u;hash=(hash^native_music_cursor)*16777619u;hash=(hash^native_stream_left)*16777619u;hash=(hash^native_start_block)*16777619u;
        hash=(hash^native_finished)*16777619u;hash=(hash^native_pause_state)*16777619u;hash=(hash^native_ticks)*16777619u;
        hash=(hash^native_field_phase)*16777619u;
        hash=(hash^native_sim_fields)*16777619u;
        hash=(hash^native_wait_fields)*16777619u;
        hash=(hash^native_so_round)*16777619u;
        hash=(hash^native_so_turn)*16777619u;
        hash=(hash^native_series_w[0])*16777619u;
        hash=(hash^native_series_w[1])*16777619u;
        hash=(hash^native_edit_line)*16777619u;
        hash=(hash^native_edit_slot)*16777619u;
        hash=(hash^native_intermission)*16777619u;
        hash=(hash^native_interm_timer)*16777619u;
        hash=(hash^native_cup_mode)*16777619u;
        hash=(hash^native_cup_round)*16777619u;native_checkpoint=hash;
    }
    for(unsigned i=0;i<4;i++)snapshot[68+i]=native_checkpoint>>(i*8);
    native_team_stats(0);native_team_stats(1);native_roster_stats();native_snapshot_word(256,(uint16_t)g.Hpos);
    for(unsigned i=0;i<4;i++)snapshot[258+i]=model_fault>>(i*8);
    native_snapshot_word(262,(uint16_t)native_ticks);
    for(unsigned i=0;i<2;i++){
        snapshot[264+i*2]=(uint8_t)((g.Xpos[12+i]-g.Hpos)/2+64);
        snapshot[265+i*2]=screen_y(g.Ypos[12+i],0,32);
    }
    snapshot[268]=(uint8_t)((g.Xpos[15]-g.Hpos)/2+64);snapshot[269]=screen_y(g.pucky[1],0,8);
    snapshot[270]=g.HomeTeam;snapshot[271]=g.VisTeam[0];
    if(g.shootoutmode)snapshot[272]=native_so_round;
    else for(unsigned p=0;p<4;p++)for(unsigned t=0;t<2;t++)snapshot[272+p*2+t]=g.tmPerGoals[p*2+t];
}
int main(void){
    if(host_input[8]==1||!native_initialized){model_ro_base=input32(14);model_ro_ready=0;native_ro_prepare();native_reset(input32(10));}
    else native_frame();
    native_publish();return 0;
}


/* Adapted unit: address.c */
#include "game.h"
static uint32_t cached_lo=0xffffffff,cached_hi;static int32_t cached_bias;
static const uint16_t ram_ranges[][3]={
{0,8,0},
{100,4,8},
{129,6,12},
{137,4,20},
{149,4,24},
{165,4,28},
{173,4,32},
{193,2,36},
{215,2,38},
{228,28,40},
{1892,2,68},
{1910,10,70},
{1938,4,80},
{2021,2,84},
{2029,2,86},
{2035,8,88},
{2256,17,96},
{2290,16,113},
{2322,8,129},
{2330,64,138},
{2410,16,202},
{2602,32,218},
{2714,42,250},
{2758,4,292},
{2767,6,296},
{2777,466,302},
{3245,4,768},
{3251,2,772},
{3257,2,774},
{3265,4,776},
{3285,14,780},
{3301,20,794},
{3329,20,814},
{3351,8,834},
{3363,12,842},
{3383,8,854},
{3403,6,862},
{3413,2175,868},
{5588,1082,3044},
{6672,837,4126},
{7509,8,4964},
{7533,4,4972},
{7553,4,4976},
{7559,4,4980},
{7817,38,4984},
{7863,6,5022},
{12532,862,5028},
{13408,2,5890},
{13500,2,5892},
{13506,8,5894},
{13640,16,5902},
{13720,20,5918},
{13750,2,5938},
{13754,2,5940},
{13768,6,5942},
{13776,2,5948},
{13780,4,5950},
{13792,2,5954},
{13798,6,5956}};
uint8_t *ram_address_slow(uint32_t off){
 unsigned lo=0,hi=sizeof(ram_ranges)/sizeof(ram_ranges[0]);
 while(lo<hi){unsigned mid=(lo+hi)/2;
  if(off<ram_ranges[mid][0])hi=mid;
  else if(off>=(uint32_t)ram_ranges[mid][0]+ram_ranges[mid][1])lo=mid+1;
  else {cached_lo=ram_ranges[mid][0];cached_hi=cached_lo+ram_ranges[mid][1];cached_bias=(int32_t)ram_ranges[mid][2]-(int32_t)cached_lo;return WRAM_BYTES+off+cached_bias;}
 }
 return 0;
}

uint8_t *ram_address(uint32_t off){if(off>=cached_lo&&off<cached_hi)return WRAM_BYTES+off+cached_bias;return ram_address_slow(off);}

uint8_t *ram_span(uint32_t off,unsigned length){
 if(off>=cached_lo&&off<cached_hi&&length<=cached_hi-off)return WRAM_BYTES+off+cached_bias;
 uint8_t *p=ram_address_slow(off);return p&&length<=cached_hi-off?p:0;
}


/* Adapted unit: cards.c */
/* cards: player cards and ratings (src/routines/cards). */
#include "game.h"

/* Add base to every word of the map unpacked at picboxmap (its width and height first, the words from +6) */


/* The six starters' roster bytes of team a2 (its team data + the word at +$C) */


/* (PlayerCards: whether roster player p is one of the six starters at a3, whose cards come first) */


/* Draw string [a1] with the small letter sprites from x, y: letters, digits and '.' (2 wide), a space 3
 * wide, other characters skipped */


/* The player cards of the pausing team: right / left the next / previous card (the team card, the six line
 * slots, then the roster without the starters), Y the other team, Start leaves */


/* (print string a1 centred on column 16 at row y; a1 past it) */


/* (DrawPlayerCard: the strengths label, then the names (from list a1) of up to three strengths, the
 * second and third only when rated 80 or more) */


/* Draw the current card of team a2: curitem 0 the team card (the team name, the six line slots and the
 * team rating), 1-6 a line slot's player, 7 and up roster player curitem - 7 (the number and name, the
 * position group, the strengths and the overall rating); then the picture and the card colours */


/* The short name of team a2's player in line slot y (a3) in small letter sprites centred on x, at printy */


/* Copy the card team's two colours (a2 nonzero: colours $67-$68, else $77-$78) to colours $4E-$4F */


/* The player card strengths of skater curplayer of team a2: the best three of eleven rating columns */


/* The player card strengths of goalie curplayer of team a2: the best three goalie rating columns
 * (columns 8 and 9, or 7 and 10 when column 4 is under 50) */


/* Insert rating column d1 of player curplayer of team a2 (GetPlayerRating) into the best-three list
 * strengths (column, rating pairs) */


/* The player card screen's graphics: the team logo sprites, the screen registers, the fonts (remapped), the
 * team block, card back and frame tiles to VRAM, the card picture map, the card back map into text map 2,
 * the palettes, the "switch cards" text, the sprites and the scroll */


/* (DrawPlayerPicture's .8: 1 when curplayer of team a2 is a goalie (below the goalie count)) */


/* (.9: 0 when curplayer is one of the six players of team a2's first line (team data +12), else 1) */


/* (.6: whether the picture is mirrored: a first line player never; else bit 0 of his overall
 * rating (column 4 for a goalie, 5 for a skater; inverted for a goalie)) */


/* (.5: paste map [p0] into the map at [p1] (r7 entries a row) at column x, row y, mirrored (each row
 * from the right, the flip bit set), adding a to each entry) */


/* (DrawPlayerPicture: the photo map in the text map at x, y (tiles from picchars, the visitors' $30
 * on), then the team's photo palette (colours $50 home, $10 visitors)) */


/* Draw the picture of player d0 of team a2 at column x, row y: his photo (PlayerPhotoTable, 26 a
 * team) unpacked and made planar in the team's picture buffer ($7F6F00 home, $7F6900 visitors),
 * mirrored for some players; with matchupphotos the matchup photos (LoadMatchupPhotos) instead */


/* Draw the logo of team a as sprites at x, y with its LogoPaletteTable palette */


/* The rating (0-100) of player d0 of team a2 (0 home, 2 visitors) from the attributes of mask d4+2
 * (bit 15: the weighted overall rating, r2 = 0 skater / 16 goalie weights; otherwise the one
 * attribute), with the hot / cold table when usehotcold is set. Attribute bits 6 and 13 counted
 * (*count, d0+2) keep the rating as it is; otherwise it is clamped to 100 and under 50 compressed
 * (d0 / 2 + 25). */


/* Print string a1 centred on column 16; returns a1 past it */



/* Adapted unit: collide.c */
/* Later contacts in one puck-collision pass see the team offset left by a
 * pickup/touch. Keep that value in the caller's local context, rather than
 * reusing the animation pointer that was present when the pass started.
 * The pointer is restored before returning; no extra match state is retained. */
static uint16_t *native_contact_a0;
/* collide: collisions, checks and the players' energy (src/routines/collide). */
#include "game.h"

#define NEG(a, b) (((uint16_t)((a) - (b))) & 0x8000)   /* cmp, then bmi */

static uint16_t collide_abs16(uint16_t v) { return v & 0x8000 ? (uint16_t)-v : v; }

/* (ResetBench for team a0 = 0 / 2 with box count unit d1: every player counted, and taken off
 * again when on the ice or the bench (who goes to the bench) or injured with no time left) */
static void collide_rb(uint16_t a0, uint16_t d1)
{
    for (int d0 = 0x32; d0 >= 0; d0 -= 2) {
        uint32_t s = (uint32_t)g.PBnum + d1;
        g.PBnum = (uint16_t)s;
        uint16_t idx = (uint16_t)((a0 ? 0x34 : 0) + d0 + (s >> 16));   /* (the carry of the add) */
        uint16_t st = r16(RAM_OFF_tmpdst + idx);
        if ((st & 0x8000) || !st) {
            g.PBnum = (uint16_t)(g.PBnum - d1);
            if (st == TMPDOUT || st == rosterNone) continue;
            w16(RAM_OFF_tmpdst + idx, TMPDBENCH);
        } else if ((st & TMPDINJ) && !(st & 0x07FF)) {
            g.PBnum = (uint16_t)(g.PBnum - d1);
        }
    }
}

/* (setplayer's rating: 3 bits scaled by 5/2) */
static uint16_t collide_sp_scale(uint16_t n) { return (uint16_t)((n << 2) + n) >> 1; }

/* (setplayer's .8: rating a plus the player's hot / cold byte for stat k (/ 4), 0-15, in 8 bits) */
static uint16_t collide_sp_adj(uint16_t a, uint16_t r3, uint16_t k)
{
    uint8_t v = (uint8_t)((g.HotColdTable[(uint16_t)(k + r3)] >> 2) + (uint8_t)a);
    if (v & 0x80) v = 0;
    if (v >= 0x0F) v = 0x0F;
    return v;
}

/* (checkgoalp: a cosine / sine of the bounce off the goal kept to -$FF .. $FF) */
static uint16_t collide_clamp_ff(uint16_t v)
{
    if (!NEG(v, 0xFF)) v = 0xFF;
    if (NEG(v, 0xFF01)) v = 0xFF01;
    return v;
}

/* (checkgoal: the puck's speed on one axis made at least $800 either way) */
static int16_t collide_at_least_800(int16_t v)
{
    if (!NEG((uint16_t)v, 0x800) || NEG((uint16_t)v, 0xF800)) return v;
    return v < 0 ? (int16_t)0xF800 : 0x800;
}

/* (a coordinate's move this frame from the old position, in 1/256: (pos:frac - old) >> 8) */
static uint16_t collide_move_hi(uint32_t pos, uint32_t frac, uint32_t opos, uint32_t ofrac)
{
    uint16_t f = (uint16_t)(r16(frac) - r16(ofrac));
    unsigned b = r16(frac) < r16(ofrac);
    uint16_t i = (uint16_t)(r16(pos) - r16(opos) - b);
    return (uint16_t)((i & 0xFF) << 8 | f >> 8);
}

/* (checkwallcoll: DivX8S's quotient kept in -$FF..$FF, the lower limit first) */
static uint16_t collide_clamp_ff2(uint16_t v)
{
    if (NEG(v, 0xFF01)) v = 0xFF01;
    if (!NEG(v, 0xFF)) v = 0xFF;
    return v;
}

/* Raise the crowd's excitement CwdExciteLvl by n (a hit, a fall), unless it would go negative */
static void collide_excite(uint16_t n)
{
    uint16_t v = (uint16_t)(g.CwdExciteLvl + n);
    if (!(v & 0x8000)) g.CwdExciteLvl = v;
}

/* (checkint's .ci: goalie a2 against player x (a3): with the clock running and x's impact past 26
 * (past 3 when a3 has the puck), x falls (FallDown by the goalie); a hard hit on the goalie (past
 * 31) may be interference on x (by his aggression), unless he is out of his crease) */
static uint16_t collide_check_int(int x, int a2, int a3, uint16_t d4)
{
    if (g.position[a2] || g.gmclock) return d4;
    if (g.puckc != 2 * a3 && ((uint16_t)(g.impact[x] - 0x1A) & 0x8000)) return d4;
    if ((uint16_t)(g.impact[x] - 3) & 0x8000) return d4;
    d4 = FallDown(a2, a3, a2, d4);
    if ((uint16_t)(g.impact[a2] - 0x1F) & 0x8000) return d4;
    if (g.pflags[a3] & 0x4000) return d4;
    if (randoma8((uint16_t)(0x14 - g.aggress[a3])) >= 2) return d4;
    if ((g.gmode & gmhl) || (g.goalieflags[a2] & 4)) return d4;
    AddPenalty(a3, PenInterference);
    return d4;
}

/* (a foul on player a2 when he is the carrier on a breakaway and no shooter is set: a penalty shot
 * (on x) for him; nonzero then) */
static int collide_penshot_foul(int x, int a2)
{
    if (!PenShotChk((uint16_t)(2 * a2)) || !(g.BA_Sktr_SCnum & 0x8000)) return 0;
    g.BA_Sktr_SCnum = (uint16_t)(2 * a2);
    g.pspad[0] = g.playerpad[a2];
    AddPenalty(x, PenShot);
    return 1;
}

/* (checkcheck's .cc: x checking a2: a2 holding or hooking is holdcheck, sweep checking Bcheck;
 * otherwise x bursting into a2 plays a check by the direction (from the table .4, a shoulder or
 * hip check, or at random the next one), and a skater a2 hit hard enough (d4, the impact, past
 * $20) goes down on a roll against x's checking, with charging, roughing or a penalty shot by x's
 * aggression; returns d4 as left) */
static uint16_t collide_check_check(int x, int a2, int a3, uint16_t d4)
{
    uint16_t s = g.SPA[a2], y, d0;
    if (s == (uint16_t)SYM_SPAHold || s == (uint16_t)SYM_SPAhook) { holdcheck(x, a2, a3); return d4; }
    if (s == (uint16_t)SYM_SPAsweepchk) return Bcheck(x, a2, a3, d4);
    if (g.SPA[x] != (uint16_t)SYM_SPAburst) return d4;
    if (g.gmclock) { g.impact[x] = 0x100; g.impact[a2] = 0x100; }
    d0 = vtoa((uint16_t)(g.Xpos[a2] - g.Xpos[x]), (uint16_t)(g.Ypos[a2] - ((int16_t)r16(RAM_OFF_Ypos+2*x))));
    y = (uint16_t)(((uint16_t)(d0 - g.facedir[x]) & 7) << 1);
    g.pf2aip[x] = (uint16_t)SYM_checkcheck_4;
    if (!y) {
        uint16_t px = (uint16_t)g.Xpos[x], py = (uint16_t)((int16_t)r16(RAM_OFF_Ypos+2*x));
        if (!NEG(px, 0x50) || NEG(px, 0xA057) || !NEG(py, 0xF8) || !NEG(py, 0xFF08) ? (g.seed[0] & 0x30) : (g.seed[0] & 0xF0))
            y += 2;
    }
    SetSPAFromA(x, m16(SYM_checkcheck_4 + y));
    if (!g.position[a2] || ((uint16_t)(d4 - 0x20) & 0x8000)) return d4;
    d0 = (uint16_t)(((uint16_t)(0x78 - g.weight[x] + g.weight[a2]) >> 1) - g.impact[a2]);
    if (d0 && !(d0 & 0x8000)) {
        d0 = randomd0(d0);
        if (!((uint16_t)(d0 - g.checking[x]) & 0x8000)) {
            if (checkagr(x) < 1 && !(g.gmode & gmhl)) AddPenalty(x, (uint16_t)((r16(RAM_OFF_seed + 1) & 2) + PenCharging));
            return d4;
        }
    }
    if (checkagr(x) < 1 && !(g.gmode & gmhl)) AddPenalty(x, (uint16_t)((r16(RAM_OFF_seed + 1) & 2) + PenRoughing));
    collide_penshot_foul(x, a2);
    return FallDown(x, a2, a3, d4);
}

static int collide_in_hold(uint16_t s) { return s >= (uint16_t)SYM_SPAHold2 && s < 0xF46B; }

static int collide_in_sweep(uint16_t s) { return s >= (uint16_t)SYM_SPAsweepchk && s < 0xF343; }

/* (checkplcoll's .t3: players x (a3) and y touch (within $10) while closing in: any hold between
 * them or their partners is broken; opponents take the impact (the closing speed / 16, at least 5,
 * half again in a sweep check; the collision sound when hard with the carrier), then checkint and
 * checkcheck; unless that set collflag, they bounce apart by their weights (+$8C), collflag set) */
static void collide_pl_pair(int x, int y, int a3)
{
    uint16_t d2 = (uint16_t)(g.Xpos[y] - g.Xpos[x]), d3 = (uint16_t)(g.Ypos[y] - ((int16_t)r16(RAM_OFF_Ypos+2*x)));
    if (!NEG(ApproxLength(d3, d2), 0x10)) return;
    uint16_t d0 = (uint16_t)(g.Xvel[x] - g.Xvel[y]), d1 = (uint16_t)(g.Yvel[x] - g.Yvel[y]);
    if (!(d0 | d1)) return;
    uint16_t v0 = d0, v1 = d1, d4, d5;
    uint32_t p = Mul16x8S(d1, d3);
    p = (uint32_t)(Mul16x8S(d0, d2) + p);
    x = a3;
    if (p & 0x80000000u) return;
    if (collide_in_hold(g.SPA[x])) {
        g.pfalock[x] = 0; g.pf2aip[x] = 0;
        uint16_t z = (uint16_t)g.impactp[x];
        if (collide_in_hold(r16(RAM_OFF_SPA + z))) { w16(RAM_OFF_pfalock + z, 0); w16(RAM_OFF_pf2aip + z, 0); }
    }
    if (collide_in_hold(g.SPA[y])) {
        g.pfalock[y] = 0; g.pf2aip[y] = 0;
        uint16_t z = (uint16_t)g.impactp[y];
        if (collide_in_hold(r16(RAM_OFF_SPA + z))) { w16(RAM_OFF_pfalock + z, 0); w16(RAM_OFF_pf2aip + z, 0); }
    }
    d1 = (uint16_t)(p >> 8);
    if (g.pfteam[x] != g.pfteam[y]) {
        d4 = d1 >> 4;
        if (d4 < 5) d4 = 5;
        if (collide_in_sweep(g.SPA[x]) || collide_in_sweep(g.SPA[y])) d4 = (uint16_t)((d4 >> 1) + d4 + (d4 & 1));   /* (lsr's carry into the adc) */
        g.impact[x] = (int16_t)(d4 + g.impact[x]);
        g.impact[y] = (int16_t)(d4 + g.impact[y]);
        g.impactp[y] = (int16_t)(2 * x);
        g.impactp[x] = (int16_t)(2 * y);
        if (d4 >= 0x14 && (g.puckc == 2 * x || g.puckc == 2 * y)) CollisionSfx(x, y);
        d4 = checkint(x, y, a3, d4);
        checkcheck(a3, y, a3, d4);
    }
    d4 = d1;
    d0 = v0; d1 = v1;
    if (g.collflag & 0x8000) return;
    p = Mul16x8S(d1, d2);
    p = (uint32_t)(Mul16x8S(d0, d3) - p);
    d5 = (uint16_t)(p >> 8);
    x = a3;
    d0 = (uint16_t)(g.weight[x] + 0x8C);
    d1 = (uint16_t)(g.weight[y] + 0x8C + d0);
    d0 = d1 = Div32S(Mul16x8XS(d4, d0), d1);
    uint16_t t = (uint16_t)Mul16x8S(d5, d3);
    g.Xvel[x] = (int16_t)((uint16_t)Mul16x8S(d0, d2) + t + g.Xvel[y]);
    t = (uint16_t)Mul16x8S(d5, d2);
    g.Yvel[x] = (int16_t)((uint16_t)Mul16x8S(d0, d3) - t + g.Yvel[y]);
    g.Xvel[y] = (int16_t)((uint16_t)Mul16x8S(d1, d2) + g.Xvel[y]);
    g.Yvel[y] = (int16_t)((uint16_t)Mul16x8S(d1, d3) + g.Yvel[y]);
    g.collflag = 0xFFFF;
}

/* (checkplcoll: object z of OOlist can touch x, at new x d2: in play, within 15 in x, no flag 15 /
 * pfnc, a player) */
static int collide_pl_near(uint16_t z, uint16_t d2)
{
    if (r16(RAM_OFF_position + z) & 0x8000) return 0;
    uint16_t dx = (uint16_t)(r16(RAM_OFF_Xpos + z) - d2);
    if (NEG(dx, 0xFFF1) || !NEG(dx, 0xF)) return 0;
    if ((r16(RAM_OFF_pflags + z) & 0x8000) | r16(RAM_OFF_pfnc + z)) return 0;
    return z < 0x18;
}

static void collide_inc16(uint32_t off) { w16(off, (uint16_t)(r16(off) + 1)); }

/* Object x moves to d2 / d3 (swapped on the horizontal screen): the walls (at its hot spot, and a
 * player's stick end too when the body hits none) and the players (checkplcoll), unless it skips
 * collisions; after a player collision it goes back to its old place (but into the boards);
 * otherwise it moves along OOlist (kept in y order) and its Ylist y is the new one. */
void checkcoll(int x, uint16_t d2, uint16_t d3, int a3)
{
    g.collflag = 0;
    if (g.sfhormode) { uint16_t t = d2; d2 = d3; d3 = t; }
    g.d2[0] = d2;
    if (!g.pfnc[x]) {
        g.wcradiusx = (uint16_t)g.radiusx[x];
        g.wcradiusy = (uint16_t)g.radiusy[x];
        checkwallcoll(x, (uint16_t)g.Xpos[x], r16(RAM_OFF_Ypos+2*x), a3);
        if (!(g.Wallcos[x] | g.Wallsin[x]) && x < 12) {
            int16_t hx, hy;
            GetHot(x, &hx, &hy);
            g.wcradiusx = g.wcradiusy = 1;
            checkwallcoll(x, (uint16_t)(g.Xpos[x] + hx), (uint16_t)(((int16_t)r16(RAM_OFF_Ypos+2*x)) + hy), a3);
        }
        if (!(g.position[x] & 0x8000)) checkplcoll(x, d2, d3, a3);
    }
    if (g.collflag) {
        if (g.SPA[x] >= (uint16_t)SYM_SPAboardfront) return;
        g.Xpos[x] = g.OldXpos[x];
        w16(RAM_OFF_Ypos+2*x,(uint16_t)g.OldYpos[x]);
        return;
    }
    uint16_t d1 = g.OOlistpos[x], d4;
    for (; d1 != 0xF; d1++) {
        d4 = g.OOlist[d1 + 1];
        uint16_t t = (uint16_t)(d3 - r16(RAM_OFF_Ylist + d4));
        if (!t || (t & 0x8000)) break;
        g.OOlistpos[x]++;
        w16(RAM_OFF_OOlistpos + d4, (uint16_t)(r16(RAM_OFF_OOlistpos + d4) - 1));
        g.OOlist[d1] = (uint8_t)d4;
        g.OOlist[d1 + 1] = (uint8_t)(2 * x);
    }
    if (g.OOlistpos[x]) {
        for (d1 = g.OOlistpos[x]; d1; d1--) {
            d4 = g.OOlist[d1 - 1];
            if (!((uint16_t)(d3 - r16(RAM_OFF_Ylist + d4)) & 0x8000)) break;
            g.OOlistpos[x]--;
            w16(RAM_OFF_OOlistpos + d4, (uint16_t)(r16(RAM_OFF_OOlistpos + d4) + 1));
            g.OOlist[d1] = (uint8_t)d4;
            g.OOlist[d1 - 1] = (uint8_t)(2 * x);
        }
    }
    g.Ylist[x] = d3;
}

/* Object o at d2 / d3 against the rink: in an end zone's corner circle (64 in from the boards, by
 * its radius) a bounce off the curve (wallcollb, the normal from the circle's centre); between the
 * corners at the ends the goals (checkgoal); then, when nothing hit, the straight boards. */
void checkwallcoll(int o, uint16_t d2, uint16_t d3, int a3)
{
    uint16_t sy = (uint16_t)(0x12A - g.wcradiusy), sx = (uint16_t)(sideline - g.wcradiusx);
    uint16_t d5 = (uint16_t)(-sy + 0x40), d4 = (uint16_t)(-sx + 0x40);
    int x = o;
    if (NEG((uint16_t)(d3 - 1), d5)) {
        if (NEG(d2, d4)) goto corner;
        d4 = (uint16_t)-d4;
        if (NEG(d4, d2)) goto corner;
        checkgoal(o, 0x1A, d2, d3, a3);
        goto boards;
    }
    d5 = (uint16_t)-d5;
    if (!NEG(d5, d3)) goto boards;
    if (NEG(d2, d4)) goto corner;
    d4 = (uint16_t)-d4;
    if (NEG(d4, d2)) goto corner;
    checkgoal(o, 0x18, d2, d3, a3);
    goto boards;
corner:
    {
        uint16_t e2 = (uint16_t)(d2 - d4);
        uint16_t e1 = (uint16_t)-e2;
        uint16_t t4 = e1 & 0x8000 ? (uint16_t)-e1 : e1;
        uint16_t e0 = (uint16_t)(d3 - d5);
        uint16_t cd = e0 & 0x8000 ? (uint16_t)-e0 : e0;
        w16(RAM_OFF_cornerdy, cd);
        uint16_t len = cd >= t4 ? (uint16_t)((t4 >> 2) + cd + (t4 >> 1 & 1)) : (uint16_t)((cd >> 2) + t4 + (cd >> 1 & 1));   /* (lsr's carry into the adc) */
        if (len < 0x41) goto boards;
        uint16_t c = collide_clamp_ff2(DivX8S((uint16_t)((e0 & 0xFF) << 8), len));
        uint16_t s = collide_clamp_ff2(DivX8S((uint16_t)((e1 & 0xFF) << 8), len));
        x = a3;
        wallcollb(a3, c, s, a3);
    }
boards:
    d4 = sx; d5 = sy;
    if (r16(RAM_OFF_Wallcos + 2 * x) | r16(RAM_OFF_Wallsin + 2 * x)) return;
    if (!NEG((uint16_t)(d3 - 1), d5)) { wallcollb(x, 0xFF, 0, a3); return; }
    if (!NEG((uint16_t)(-d5 - 1), d3)) { wallcollb(x, 0xFF01, 0, a3); return; }
    if (!NEG((uint16_t)(d2 - 1), d4)) { wallcollb(x, 0, 0xFF01, a3); return; }
    if (!NEG((uint16_t)(-d4 - 1), d2)) { wallcollb(x, 0, 0xFF, a3); return; }
}

/* Object o hits a wall (cos / sin, a3 for the bounce): a high puck, or a fast one rising into the
 * net's top behind the goal, goes over the glass (the shadow's glass animation, stream 6, the crowd)
 * and out of play; anything else bounces. */
void wallcollb(int o, uint16_t cos, uint16_t sin, int a3)
{
    uint16_t z = (uint16_t)g.puckz, px = (uint16_t)g.Xpos[14];
    if (o != 14) goto bounce;
    if (!NEG(z, 0x21)) goto out;
    if (z < 0x16) goto bounce;
    if (NEG(g.pucky[0], 0x112)) goto out;
    if (NEG(px, 0xD) || !NEG(px, 0x10) || NEG(g.puckvy[0], 0xFA0)) goto bounce;
    g.puckvy[0] = (int16_t)(g.puckvy[0] >> 1);
    SetSPA(15, (uint16_t)SYM_SPAbglass);
    StreamSfx(6);
    g.Crowdlevel = (uint16_t)(g.Crowdlevel + 0x258);
    g.crowdhold = 0x5A;
    uint16_t v = (uint16_t)(g.CwdExciteLvl + 0xF);
    if (!(v & 0x8000)) g.CwdExciteLvl = v;
out:
    wallcollb_out();
    return;
bounce:
    wallcoll(o, cos, sin, a3);
}

/* The puck is out of play: the screen locked, the puck out of collisions (pfnc = $40), flipped at
 * the bottom end, its shadow gone; with the clock running the last toucher's shootout result
 * (ShootoutWonBy 6); a penalty shot over. */
void wallcollb_out(void)
{
    g.sflags |= 0x40;
    g.pfnc[14] = 0x40;
    if (g.pucky[0] < 0) g.attribute[14] |= 0x8000;
    g.frame[15] = 0;
    if (!g.gmclock) ShootoutWonBy((uint16_t)(g.ltplayer << 1) >> 1, 6);   /* (the last toucher) */
    EndPenaltyShotPlay(14);                                   /* (X the puck: wallcollb comes here only for it) */
    g.breakaway = 0;
    g.onetimer = 0;
}

#define ASR(v, n) ((uint16_t)((int16_t)(v) >> (n)))   /* (lsr n, then the sign put back) */
#define HI(p) ((uint16_t)((p) >> 8))                  /* (r2+1: the product / 256) */

/* Object o bounces off a wall of angle cos / sin (kept in Wallcos / Wallsin): its velocity split into
 * v1n (into the wall) and v1t (along it), each cut, rotated back into a3's velocity. A puck hitting
 * hard pops up and spins (sound $0A, 4 when low); a player hitting hard plays the boards ($0D). Not
 * moving into it: nothing. A loose puck ends a penalty shot. */
void wallcoll(int o, uint16_t cos, uint16_t sin, int a3)
{
    w16(RAM_OFF_Wallcos + 2 * o, cos);
    w16(RAM_OFF_Wallsin + 2 * o, sin);
    uint16_t vx = r16(RAM_OFF_Xvel + 2 * o), vy = r16(RAM_OFF_Yvel + 2 * o);
    uint16_t d0 = HI(Mul16x8S(vy, cos));
    uint16_t d2 = (uint16_t)-(uint16_t)(d0 - HI(Mul16x8S(vx, sin)));
    d0 = HI(Mul16x8S(vx, cos));
    uint16_t d3 = (uint16_t)(HI(Mul16x8S(vy, sin)) + d0);
    int x = o;
    if (o == 14) {
        g.sflags &= (uint16_t)~0x1000;
        if (!(d2 & 0x8000)) goto done;
        d2 = ASR(d2, 2);
        if (NEG(d2, 0xFC00)) {
            uint16_t z = (uint16_t)-(RandomWord() & 0x7FF);
            g.puckvz = (int16_t)z;
            puckflip(z);
            PuckSfx((uint16_t)g.puckz >= 0xB ? 0xA : 4);
        }
        uint16_t a = ASR(d3, 6);
        d3 = (uint16_t)(d3 - a - ASR(a, 1));
    } else {
        if (!NEG(d2, 0x3E8)) goto done;
        if (NEG(d2, 0xF000) && !NEG(g.impact[o], 0xA)) sfx(0xD, (uint16_t)g.Xvel[o], (uint16_t)g.Yvel[o]);
        d2 = ASR(d2, 2);
        if (!NEG(d2, 0xFC7C)) d2 = 0xFC18;
    }
    x = a3;
    w16(RAM_OFF_Xvel + 2 * x, (uint16_t)(HI(Mul16x8S(d3, cos)) - HI(Mul16x8S(d2, sin))));
    w16(RAM_OFF_Yvel + 2 * x, (uint16_t)(HI(Mul16x8S(d2, cos)) + HI(Mul16x8S(d3, sin))));
    if (!(g.puckvz & 0x8000)) g.puckvz = 0;
done:
    if (x != 14 || !(g.puckc & 0x8000)) return;
    EndPenaltyShotPlay(14);
    g.breakaway = 0;
    g.onetimer = 0;
}

/* Object o meets goal a2 at d2 / d3 (a3 as for wallcoll): players by checkgoalp. A low puck (not
 * held by a goalie) inside the net's box: over the top when it was high before; into the net from
 * the front (Goal), unless it was going out or came in own-goal-wise or along the goal line, which
 * makes a save off the post (the shot counted, the crowd, a random rebound); off the side or back
 * (its speed along at least $800) a bounce. */
void checkgoal(int o, uint16_t a2, uint16_t d2, uint16_t d3, int a3)
{
    if (o != 14) { checkgoalp(o, a2, d2, d3, a3); return; }
    uint16_t y = (uint16_t)g.puckc;
    if (!(y & 0x8000) && !r16(RAM_OFF_position + y)) return;
    if (!NEG(g.puckz, 0xD)) return;
    y = a2;
    d2 = (uint16_t)(d2 - r16(RAM_OFF_Xpos + y));
    if (!NEG(d2, 0x17) || NEG(d2, 0xFFEA)) return;
    uint16_t d5 = 9;
    d3 = (uint16_t)(d3 - r16(RAM_OFF_Ypos + y));
    if (!NEG(d3, 0xA)) return;
    d5 = (uint16_t)-d5;
    if (NEG(d3, 0xFFF7)) return;
    g.collflag = 0xFFFF;
    if (!NEG(g.puckoldz, 0xD)) {
        g.puckz = g.puckoldz;
        if (g.puckvz & 0x8000) g.puckvz = (int16_t)-g.puckvz;
        return;
    }
    g.pfgoal[14] = 0;
    if (!(g.puckc & 0x8000)) {
        uint16_t c = (uint16_t)g.puckc;
        g.puckc = -1;
        w16(RAM_OFF_nopuck + c, 8);
        uint16_t d1 = (uint16_t)g.pucky[0];
        if (!r16(RAM_OFF_pfgoal + c)) d1 = (uint16_t)-d1;
        if (d1 & 0x8000) g.pfgoal[14] = 1;
    }
    int x = o;
    uint16_t d0 = 0xFF01, p0 = 0xFF01;
    uint16_t d1 = collide_move_hi(RAM_OFF_Ypos + 2 * o, RAM_OFF_Yfrac + 2 * o, RAM_OFF_OldYpos + 2 * o, RAM_OFF_OldYfrac + 2 * o);
    if (!d1) goto side;
    if (!(d1 & 0x8000)) { d0 = 0xFF; p0 = 0xFF; d5 = (uint16_t)-d5; }
    d5 = (uint16_t)(d5 + d3);
    {
        uint16_t mx = collide_move_hi(RAM_OFF_Xpos + 2 * o, RAM_OFF_Xfrac + 2 * o, RAM_OFF_OldXpos + 2 * o, RAM_OFF_OldXfrac + 2 * o);
        uint32_t p = Mul16S(mx, d5);
        x = a3;
        uint16_t r1 = d1 & 0x8000 ? (uint16_t)-d1 : d1;
        uint16_t h = (uint16_t)(p >> 16);
        if (h & 0x8000) h = (uint16_t)-h;
        if (h >= r1) goto side;
        d5 = Div32S(p, d1);
        d2 = (uint16_t)(d2 - d5);
        if (NEG(d2, 0xFFEA) || !NEG(d2, 0x17)) goto side;
    }
    d1 = 0;
    if (!(((uint16_t)g.pucky[0] ^ p0) & 0x8000)) {
        d0 = (uint16_t)-d0;
        if (!g.pfgoal[14]) {
            if (g.puckz != 0xD && NEG(d2, 0x12) && !NEG(d2, 0xFFEF)) { Goal(a3); return; }
            ChkShotStat();
            g.breakaway = 0;
            g.onetimer = 0;
            PuckSfx(9);
            g.Crowdlevel = (uint16_t)(g.Crowdlevel + 0x12C);
            g.crowdhold = 0x3C;
            uint16_t v = (uint16_t)(g.CwdExciteLvl + 0x28);
            if (!(v & 0x8000)) g.CwdExciteLvl = v;
            uint16_t r = RandomWord() & 0xFFF;
            if (!(g.pucky[0] & 0x8000)) r = (uint16_t)-r;
            g.puckvy[0] = (int16_t)r;
            g.puckvx[0] = (int16_t)((RandomWord() & 0x1FFF) - 0x1000);
            g.puckvz = (int16_t)((RandomWord() & 0x1FFF) - 0x1000);
            puckflip(r);
            return;
        }
    }
    g.puckvy[0] = collide_at_least_800(g.puckvy[0]);
    wallcoll(x, d0, d1, a3);
    return;
side:
    g.puckvx[0] = collide_at_least_800(g.puckvx[0]);
    d1 = (uint16_t)(g.Xpos[14] - g.OldXpos[14]) & 0x8000 ? 0xFF : 0xFF01;
    wallcoll(x, 0, d1, a3);
}

/* Player o (a3 from the first test on) runs into goal a2 at d2 / d3 (wcradius around it): close to
 * its back he bounces off it (wallcoll, the angle from the goal's centre). A bursting player hitting
 * it fast at the front sometimes moves the net (half his speed again, he stops, the screen locks)
 * and with the clock running gets a goalie-holding penalty (PenGhold), which ends this. */
void checkgoalp(int o, uint16_t a2, uint16_t d2, uint16_t d3, int a3)
{
    if ((g.pflags[o] & 0x8000) || 2 * o >= 0x17) return;
    uint16_t y = a2;
    if (y != 0x18) { if (!NEG((uint16_t)(d3 - g.wcradiusy), 0xFF16)) return; }
    else if (NEG((uint16_t)(d3 + g.wcradiusy), 0xEA)) return;
    uint16_t a = d2 & 0x8000 ? (uint16_t)-d2 : d2;
    if (!NEG((uint16_t)(a - g.wcradiusx), 0x40)) return;
    uint16_t dy = (uint16_t)(d3 - r16(RAM_OFF_Ypos + y));
    uint16_t d0 = (uint16_t)-dy;
    uint16_t d1 = (uint16_t)(d2 - r16(RAM_OFF_Xpos + y));
    uint16_t v = Mul8S(d1, d1) >> 2;
    if (v >= 0x101) return;
    if ((uint16_t)((uint16_t)(Mul8S(dy, dy) << 1) + v) >= 0x101) return;
    int x = a3;
    if (!(g.seed[0] & 0x1C0) && g.SPA[x] == (uint16_t)SYM_SPAburst) {
        uint16_t py = (uint16_t)(g.pucky[0] - r16(RAM_OFF_Ypos + y));
        if (!NEG(py, 0xFF80) && NEG(py, 0x80)) {
            uint16_t e0 = (uint16_t)g.Xvel[x], e1 = (uint16_t)g.Yvel[x];
            if (NEG(e1, 0xDFFF) || !NEG(e1, 0x2001) || NEG(e0, 0xDFFF) || !NEG(e0, 0x2001)) {
                e0 = ASR(e0, 3);
                e0 = (uint16_t)(ASR(e0, 1) + e0);
                w16(RAM_OFF_Xvel + y, e0);
                e1 = ASR(e1, 3);
                e1 = (uint16_t)(ASR(e1, 1) + e1);
                w16(RAM_OFF_Yvel + y, e1);
                g.Xvel[x] = 0;
                g.Yvel[x] = 0;
                g.sflags |= 0x40;
                if (!g.gmclock) { AddPenalty2(x, PenGhold); return; }
                d0 = e0; d1 = e1;
            }
        }
    }
    uint16_t len = (uint16_t)(ApproxLength(d1, dy) + 1);
    uint16_t c = collide_clamp_ff(DivX8S((uint16_t)((d0 & 0xFF) << 8), len));
    uint16_t s = collide_clamp_ff(DivX8S((uint16_t)((d1 & 0xFF) << 8), len));
    wallcoll(a3, c, s, a3);
}

/* Player x (a3) at his new place d2 / d3 against the players near him in y (OOlist, up then down,
 * within $0E): collide_pl_pair. */
void checkplcoll(int x, uint16_t d2, uint16_t d3, int a3)
{
    if ((g.pflags[x] & 0x8000) || x >= 12) return;
    uint16_t d1 = g.OOlistpos[x], z;
    for (; d1 != 0xF; d1++) {
        z = g.OOlist[d1 + 1];
        if (!((uint16_t)(r16(RAM_OFF_Ylist + z) - d3 - 0xE) & 0x8000)) break;
        if (collide_pl_near(z, d2)) collide_pl_pair(x, z >> 1, a3);
    }
    if (!g.OOlistpos[x]) return;
    for (d1 = g.OOlistpos[x]; d1; d1--) {
        z = g.OOlist[d1 - 1];
        if (!((uint16_t)(d3 - r16(RAM_OFF_Ylist + z) - 0xE) & 0x8000)) return;
        if (collide_pl_near(z, d2)) collide_pl_pair(x, z >> 1, a3);
    }
}

/* The puck (x, low: under $10) against the objects near it in y (OOlist, up then down, within
 * $28): checkpuckcoll_ccx for each (a0 as the caller left it, for puckstick). */
void checkpuckcoll(int x, int a3, uint16_t a0)
{
    if (!((uint16_t)(g.puckz - 0x10) & 0x8000)) return;
    uint16_t *previous = native_contact_a0;
    native_contact_a0 = &a0;
    uint16_t d1, z;
    for (d1 = g.OOlistpos[14]; d1 != 0xF; d1++) {
        z = g.OOlist[d1 + 1];
        if (!((uint16_t)(r16(RAM_OFF_Ylist + z) - g.pucky[0] - 0x28) & 0x8000)) break;
        checkpuckcoll_ccx(x, z >> 1, a3, a0);
    }
    for (d1 = g.OOlistpos[14]; d1; d1--) {
        z = g.OOlist[d1 - 1];
        if (!((uint16_t)(g.pucky[0] - r16(RAM_OFF_Ylist + z) - 0x28) & 0x8000)) goto done;
        checkpuckcoll_ccx(x, z >> 1, a3, a0);
    }
done:
    native_contact_a0 = previous;
}

/* The puck x against player y (a2): unless he carries it, is past the skaters, off the ice or not
 * colliding. A goalie: within his stick's reach (his stick hot spot, the height by the
 * checkpuckcoll_ccx_8 table) the stick (puckstick); then his body within 11 (puckgoalie). A skater,
 * puck low and slow: within $C4 squared of his stick (a quarter while the puck is not to be
 * touched) the stick; otherwise within 9 and $41 squared his body (puckbody, the original's X
 * being a3). */
void checkpuckcoll_ccx(int x, int y, int a3, uint16_t a0)
{
    int a2 = y;
    uint16_t body_y=(uint16_t)(2*y);
    uint16_t d0, d1, d2, d3, d4;
    int16_t hx, hy;
    if (2 * y == g.puckc || y >= 12 || (g.position[y] & 0x8000) || (g.pfnc[y] | g.nopuck[y])) return;
    if (g.pflags[a2] & 0x1000) goto l5;
    if (!g.position[a2]) goto l9;
    if (!((uint16_t)(g.puckz - 5) & 0x8000) || !((uint16_t)(g.puckvz - 0x100) & 0x8000)) goto l5;
    GetHot(a2, &hx, &hy);
    d0 = collide_abs16((uint16_t)((uint16_t)hx + g.Xpos[a2] - g.Xpos[14]));
    if (d0 >= 0xF) goto l5;
    d1 = collide_abs16((uint16_t)((uint16_t)hy + g.Ypos[a2] - g.pucky[0]));
    if (d1 >= 0xF) goto l5;
    d0 = (uint16_t)(Mul8U(d0, d0) + Mul8U(d1, d1));
    d1 = 0xC4;
    if (!(g.nopuck[14] & 0x8000) && g.nopuck[14]) d1 >>= 2;
    if (d1 < d0) goto l5;
    puckstick(g.curobj >> 1, a2, a3, d0, a0);
    return;
l5:
    if (!g.position[a2]) goto l7;
    d0 = collide_abs16((uint16_t)(g.Xpos[a2] - g.Xpos[14]));
    if (d0 >= 9) return;
    d1 = collide_abs16((uint16_t)(g.Ypos[a2] - g.pucky[0]));
    if (d1 >= 9) return;
    d0 = (uint16_t)(Mul8U(d0, d0) + Mul8U(d1, d1));
    if (d0 >= 0x41) return;
    puckbody(a3, a2, a3, d0);
    return;
l9:
    GetFrameHot(a2, &d0, &d1);
    d2 = collide_abs16(d0);
    d4 = rom16(SYM_checkpuckcoll_ccx_8 + (uint16_t)(d2 << 1));
    d3 = rom16(SYM_checkpuckcoll_ccx_8 + (uint16_t)(collide_abs16(d1) << 1));
    x = g.curobj >> 1;
    GetHot(a2, &hx, &hy);
    d0 = collide_abs16((uint16_t)((uint16_t)hx + g.Xpos[a2] - g.Xpos[14]));
    if (d0 >= d2) goto l7;
    d1 = collide_abs16((uint16_t)((uint16_t)hy + g.Ypos[a2] - g.pucky[0]));
    if (d1 >= d2) goto l7;
    {
        uint16_t t = (uint16_t)(d3 + d4);
        if ((uint16_t)(t - 5) & 0x8000) t = 5;
        if (t < (uint16_t)g.puckz) goto l7;
        t = (uint16_t)(d3 - d4);
        if (!(t & 0x8000) && t >= (uint16_t)g.puckz) goto l7;
    }
    d0 = (uint16_t)(Mul8U(d0, d0) + Mul8U(d1, d1));
    d1 = Mul8U(d2, d2);
    if (!(g.nopuck[14] & 0x8000) && g.nopuck[14]) d1 >>= 2;
    if (d1 >= d0) body_y=puckstick(x, a2, a3, d0, a0);
l7:
    /* The original continues with the Y left by the stick/pad routines. */
    d0 = (uint16_t)(r16(RAM_OFF_Xpos+body_y) - g.Xpos[14]);
    if ((uint16_t)(d0 - 0xFFF5) & 0x8000 || !((uint16_t)(d0 - 0xB) & 0x8000)) return;
    d1 = (uint16_t)(r16(RAM_OFF_Ypos+body_y) - g.pucky[0]);
    if ((uint16_t)(d1 - 0xFFF5) & 0x8000 || !((uint16_t)(d1 - 0xB) & 0x8000)) return;
    puckgoalie(x, a2, a3, d0, d1);
}

/* Player a2 takes the puck (a new carrier: the puck sound 3, a penalty shot over): the other team's
 * touches cleared (flag 4), a face off won counted (the crowd), a completed pass counted; a goalie
 * catching it makes a save (ChkShotStat) and holds it (temp5 140, 5 after a dive); the pass
 * receiver's pad goes to him, or the next pad of his team (PuckCarrierPad). Returns that routine's Y. */
uint16_t puckglue(int o, uint16_t a2)
{
    if (a2 != (uint16_t)g.puckc) {
        PuckSfx(3);
        EndPenaltyShotPlay(o);                                /* (o: the X it was called with) */
        g.breakaway = 0;
        g.onetimer = 0;
    }
    g.puckc = (int16_t)a2;
    int t = r16(RAM_OFF_pfteam + a2) != 0;
    int other = !t;
    if (native_contact_a0) *native_contact_a0 = (uint16_t)(2 * other);
    g.tmtouch2[other] = 0xFFFF;
    g.tmtouch3[other] = 0xFFFF;
    g.tmflags[other] |= 4;
    if (g.sflags3[0] & 0x10) {
        g.sflags3[0] &= (uint16_t)~0x10;
        g.tmfowon[t]++;
        g.Crowdlevel = (uint16_t)(g.Crowdlevel + 0xC8);
        g.crowdhold = 0x14;
    }
    if (!g.gmclock && a2 == g.passReceiverPlayerNum) g.tmpasscomp[t]++;
    g.sflags &= (uint16_t)~0xC;
    if (!r16(RAM_OFF_position + a2)) {
        ChkShotStat();
        w16(RAM_OFF_temp5 + a2, r16(RAM_OFF_SPA + a2) == (uint16_t)SYM_SPAgdive ? 5 : 0x8C);
    }
    uint16_t d4,y;
    if (a2 == g.passReceiverPlayerNum && !((d4 = g.passpad[t]) & 0x8000)) y=AssignPadIfFree(a2, d4);
    else y=PuckCarrierPad(a2);
    g.passReceiverPlayerNum = 0xFFFF;
    return y;
}

/* Player y (a2) falls or stumbles from a hit by x (a3 the hitter after it; the team check counted
 * for x): near the boards he goes into them (by where he is and where the hit came from, put
 * against the boards or the corner's curve), by the bench over it; otherwise he falls back (hit
 * from the front), forward or flips (a strong checker); a skater with the puck stick-handling
 * well and no lockout only stumbles. Then the crowd and benches react, and a hard hit on a
 * carrier falling back may injure him (the puck loose, the hitter bounced off, an injuring or
 * roughing penalty, the latter stopping play); else he may lose the puck. Returns d4 as left
 * (the corner's distance when it was measured), which the callers go on using. (a0 is the direct
 * page's as it was where the original reads it unset: Stop4Pen's.) */
uint16_t FallDown(int x, int y, int a3, uint16_t d4)
{
    uint16_t d0, d1, d2, d3, d5, d0h, d1h, d2h, a;
    uint16_t a0 = native_contact_a0 ? *native_contact_a0 : r16(RAM_OFF_a0);
    collide_excite(0xF);
    if (y >= 12) return d4;
    a = g.SPA[y];
    if (a == (uint16_t)SYM_SPAinjury1 || a == (uint16_t)SYM_SPAstumble || a == (uint16_t)SYM_SPAfallfwd
        || a == (uint16_t)SYM_SPAfallback || a == (uint16_t)SYM_SPAflip) return d4;
    d1 = (uint16_t)SYM_SPAstumble;
    if (!g.gmclock && g.stickhand[y] >= 0xC && !g.nopuckb[y]) {
        d0 = (uint16_t)((g.seed[0] & 0xF) + 0xA + 1);    /* (adc: the carry of the cmp) */
        if (!((uint16_t)(d0 - g.impact[y]) & 0x8000)) {
            g.nopuckb[y] = 0x3C;
            goto l21;
        }
    }
    if (g.position[x]) {
        a0 = g.pfteam[x] ? 2 : 0;
        if (!g.gmclock) g.tmchecks[a0 >> 1]++;
    }
    g.nopuck[y] = 0x78;
    d0 = vtoa((uint16_t)(g.Xpos[x] - g.Xpos[y]), (uint16_t)(((int16_t)r16(RAM_OFF_Ypos+2*x)) - g.Ypos[y]));
    if (!NEG(g.Xpos[y], 0x68)) {
        if (!NEG(g.Ypos[y], 0xF0) || NEG(g.Ypos[y], 0xFF0A)) goto l27;
        if (d0 < 5) goto l20;
        g.Xpos[y] = 0x82;
        g.Xvel[y] = 0;
        goto l8;
    }
    if (NEG(g.Xpos[y], 0xFF98)) {
        if (!NEG(g.Ypos[y], 0xF0) || NEG(g.Ypos[y], 0xFF0A)) goto l27;
        if ((uint16_t)(d0 - 1) >= 3) goto l20;
        g.Xpos[y] = (int16_t)0xFF7E;
        g.Xvel[y] = 0;
        if (NEG(g.Ypos[y], 0x58) && !NEG(g.Ypos[y], 0xFFA8)) goto l26;
        goto l11;
    }
    if (!NEG(g.Ypos[y], 0x112)) goto l15;
    if (NEG(g.Ypos[y], 0xFEED)) goto l17;
    goto l20;
l8:
    if (g.attribute[y] & 0x0800) goto l12;
l9:
    a = (uint16_t)SYM_SPAboardright;
    goto l13;
l11:
    if (g.attribute[y] & 0x0800) goto l9;
l12:
    a = (uint16_t)SYM_SPAboardleft;
l13:
    g.pfalock[y] = a;
    SetSPAUpdate(y, a);
    collide_excite(0xA);
    g.benchcheer = 0;
    StartBenchCheer((uint16_t)((g.pfteam[y] ? 2 : 0) + 6));
    g.benchrounds = 2;
    x = a3;
    goto l24;
l15:
    if (!NEG(g.Xpos[y], 0x50) || NEG(g.Xpos[y], 0xFFB0)) goto l27;
    if (((d0 + 2) & 7) < 5) goto l20;
    g.Ypos[y] = 0x128;
    g.Yvel[y] = 0;
l16:
    a = (uint16_t)SYM_SPAboardfront;
    goto l13;
l17:
    if (!NEG(g.Xpos[y], 0x50) || NEG(g.Xpos[y], 0xFFB0)) goto l27;
    if (((d0 + 1) & 7) >= 3) goto l20;
    g.Ypos[y] = (int16_t)0xFED8;
    g.Yvel[y] = 0;
l18:
    a = (uint16_t)SYM_SPAboardback;
    goto l13;
l20:
    StartBenchCheer((uint16_t)((g.pfteam[a3] ? 2 : 0) + 2));
    g.benchrounds = 2;
    d1 = (uint16_t)SYM_SPAfallback;
    if (((uint16_t)(d0 - g.facedir[y] + 1) & 7) >= 3) {
        d1 = (uint16_t)SYM_SPAfallfwd;
        if (!(g.facedir[y] & 3) && !((uint16_t)(g.checking[x] - 0xA) & 0x8000) && x < 12) d1 = (uint16_t)SYM_SPAflip;
    }
l21:
    g.pfalock[y] = 1;
    SetSPA(y, d1);
    x = a3;
l24:
    g.Crowdlevel = (uint16_t)(g.Crowdlevel + 0x12C);
    g.crowdhold = 0x2D;
    if ((g.puckc & 0x8000) || 2 * y != g.puckc) { CollisionSfx(x, y); return d4; }
    if ((g.gmode & gmhl) || g.OptPlayMode == 4 || !g.position[x] || g.SPA[y] != (uint16_t)SYM_SPAfallback
        || (g.facedir[y] & 3) || (g.pflags[y] & 0x4000)) goto l25;
    a = (uint16_t)(randoma8(0x96) << 1);
    if (!((uint16_t)(a - g.impact[y]) & 0x8000) || g.gmclock) goto l25;
    if ((g.position[y] & 0x8000) || !g.position[y]) goto l25;
    g.puckc = -1;
    g.benchcheer = 0;
    StartBenchCheer((uint16_t)((g.pfteam[y] ? 2 : 0) + 6));
    SetSPAFromA(y, (uint16_t)SYM_SPAinjury1);
    x = a3;
    w16(RAM_OFF_Xvel+2*x,(uint16_t)((int16_t)-(int16_t)r16(RAM_OFF_Xvel+2*x) >> 1));     /* (cmp #$8000, ror) */
    w16(RAM_OFF_Yvel+2*x,(uint16_t)((int16_t)-(int16_t)r16(RAM_OFF_Yvel+2*x) >> 1));
    setInjuryType((uint16_t)(2 * y));
    g.InjCntDown = 4;
    collide_excite(0x1E);
    if (!g.position[x] || !g.OptPen) { AddPenalty2(x, 0x16); return d4; }
    AddPenalty2(x, PenRoughing2);
    Stop4Pen(a0);
    return d4;
l25:
    if (g.SPA[y] != (uint16_t)SYM_SPAstumble) g.puckc = -1;
    if (!g.pfteam[y]) { StreamSfx(3); return d4; }
    g.Crowdlevel = (uint16_t)(g.Crowdlevel + 0x258);
    g.crowdhold = 0x2D;
    return d4;
l26:
    collide_excite(0xA);
    g.Xpos[y] = (int16_t)0xFF7E;
    g.Xvel[y] = 0;
    a = g.attribute[y] & 0x0800 ? (uint16_t)SYM_SPAbenchcheckr : (uint16_t)SYM_SPAbenchcheckl;
    g.pfalock[y] = a;
    SetSPAFromA(y, a);
    x = a3;
    goto l24;
l27:
    d5 = d0;
    d2 = (uint16_t)g.Xpos[y];
    d3 = (uint16_t)g.Ypos[y];
    d0h = d2 & 0x8000 ? 0xFFB8 : 0x48;
    d1h = d3 & 0x8000 ? 0xFF16 : 0xEA;
    d0 = (uint16_t)(d2 - d0h);
    d1 = (uint16_t)(d3 - d1h);
    d4 = ApproxLength(d1, d0);
    if (d4 < 0x14) { x = a3; goto l20; }
    a = (uint16_t)(DivX8S((uint16_t)(d0 << 8 | d0 >> 8), d4) >> 2);
    if (a & 0x2000) a |= 0xC000;
    d0 = a;
    d2h = collide_abs16(d0);
    a = (uint16_t)(DivX8S((uint16_t)(d1 << 8 | d1 >> 8), d4) >> 2);
    x = a3;
    if (a & 0x2000) a |= 0xC000;
    d1 = a;
    if (collide_abs16(d1) < d2h) {
        if (d0h & 0x8000) {
            if ((uint16_t)(d5 - 1) >= 3) goto l20;
            g.Xpos[y] = (int16_t)(d0 + 6 + d0h);
            g.Ypos[y] = (int16_t)(d1 + d1h);
            g.Xvel[y] = g.Yvel[y] = 0;
            goto l11;
        }
        if (d5 < 5) goto l20;
        g.Xpos[y] = (int16_t)(d0 - 6 + d0h);
        g.Ypos[y] = (int16_t)(d1 + d1h);
        g.Xvel[y] = g.Yvel[y] = 0;
        goto l8;
    }
    if (d1h & 0x8000) {
        if (((d5 + 1) & 7) >= 3) goto l20;
        g.Xpos[y] = (int16_t)(d0 + d0h);
        g.Ypos[y] = (int16_t)(d1 + d1h);
        g.Xvel[y] = g.Yvel[y] = 0;
        goto l18;
    }
    if (((d5 + 2) & 7) < 5) goto l20;
    g.Xpos[y] = (int16_t)(d0 + d0h);
    g.Ypos[y] = (int16_t)(d1 + d1h);
    g.Xvel[y] = g.Yvel[y] = 0;
    goto l16;
}

/* Two players in contact: what happens each way (collide_check_check of a3 on a2, then of a2 on a3). */
void checkcheck(int x, int a2, int a3, uint16_t d4)
{
    d4 = collide_check_check(x, a2, a3, d4);
    collide_check_check(a2, a3, a2, d4);
}

/* Player a2 holds or hooks x (a3), who is in front of him: a2 turns to him, both take half their
 * summed velocity, x flails (pfalock) and a2 holds (SPAHold2, or hooks), each the other's impactp;
 * the carrier's shot is off; then a penalty shot or (by aggression) holding / hooking; collflag
 * set. */
void holdcheck(int x, int a2, int a3)
{
    if (!g.position[x] || g.pfalock[x]) return;
    uint16_t d0 = vtoa((uint16_t)(g.Xpos[x] - g.Xpos[a2]), (uint16_t)(((int16_t)r16(RAM_OFF_Ypos+2*x)) - g.Ypos[a2]));
    if (((uint16_t)(d0 - g.facedir[a2] + 1) & 7) >= 3) return;
    if (g.puckc == 2 * a3) g.sflags &= 0xFFF7;
    g.facedir[a2] = d0;
    g.Xvel[x] = g.Xvel[a2] = (int16_t)((int16_t)(g.Xvel[x] + g.Xvel[a2]) >> 1);   /* (asl, ror: the sign kept) */
    g.Yvel[x] = g.Yvel[a2] = (int16_t)((int16_t)(g.Yvel[x] + g.Yvel[a2]) >> 1);
    g.impactp[x] = (int16_t)(2 * a2);
    g.pfalock[x] = (uint16_t)SYM_SPAflail;
    SetSPAFromA(x, (uint16_t)SYM_SPAflail);
    g.impactp[a2] = (int16_t)(2 * a3);
    g.pfalock[a2] = (uint16_t)SYM_SPAHold2;
    SetSPAFromA(a2, g.SPA[a2] == (uint16_t)SYM_SPAHold ? (uint16_t)SYM_SPAHold2 : (uint16_t)SYM_SPAhook2);
    if (!collide_penshot_foul(a2, a3) && checkagr(a2) < 1)
        AddPenalty(a2, g.SPA[a2] == (uint16_t)SYM_SPAHold2 ? 0x28 : PenHooking);
    g.collflag = 0xFFFF;
}

/* A goalie and another player collide (x and a2 / a3 each way: collide_check_int): the skater falls, and
 * interference may be called. Returns d4 as FallDown left it. */
uint16_t checkint(int x, int a2, int a3, uint16_t d4)
{
    d4 = collide_check_int(x, a2, a3, d4);
    return collide_check_int(a2, a3, a2, d4);
}

/* Player a2, sweep checking, body checks x (a3): unless x is locked or a goalie (or, with
 * penalties off, a human checker loses a roll on checking against x's legs), when x is in front
 * of him a3 falls (FallDown by a2), then a penalty shot or (by aggression) tripping; collflag set.
 * Returns d4 as FallDown left it. */
uint16_t Bcheck(int x, int a2, int a3, uint16_t d4)
{
    if (g.pfalock[x] || !g.position[x]) return d4;
    if (!g.OptPen && !(g.playerpad[a2] & 0x8000)
        && randoma8((uint16_t)(0x10 + g.checking[a2] - g.legstr[x])) < 0xC) return d4;
    uint16_t d0 = vtoa((uint16_t)(g.Xpos[x] - g.Xpos[a2]), (uint16_t)(((int16_t)r16(RAM_OFF_Ypos+2*x)) - g.Ypos[a2]));
    if (((uint16_t)(d0 - g.facedir[a2] + 1) & 7) >= 3) return d4;
    d4 = FallDown(a2, a3, a2, d4);
    if (!collide_penshot_foul(a2, a3) && checkagr(a2) < 5) AddPenalty(a2, PenTripping);
    g.collflag = 0xFFFF;
    return d4;
}

/* Player o's penalty roll: random below (20 - aggress) * 16, doubled on a pad, halved within 40 of
 * the puck. */
uint16_t checkagr(int o)
{
    uint16_t d0 = (uint16_t)((uint16_t)(0x14 - g.aggress[o]) << 4);
    if (!(g.playerpad[o] & 0x8000)) d0 = (uint16_t)(d0 << 1);
    uint16_t v = (uint16_t)(g.Xpos[o] - g.Xpos[14]);
    if (!NEG(v, 0xFFD7) && NEG(v, 0x29)) {
        v = (uint16_t)(g.Ypos[o] - g.pucky[0]);
        if (!NEG(v, 0xFFD7) && NEG(v, 0x29)) d0 >>= 1;
    }
    return randomd0(d0);
}

/* Player a2 is injured: pf2inj, the crowd louder (held 60 frames) and groaning (stream 4), the screen
 * locked on him, his roster slot out of the game (1 in 8 rosterNone, TempPlOffset bit $4000), who it
 * is in TempPlOffset. */
void setInjuryType(uint16_t a2)
{
    w16(RAM_OFF_pflags + a2, r16(RAM_OFF_pflags + a2) | 0x1000);
    g.Crowdlevel = (uint16_t)(g.Crowdlevel + 0x12C);
    g.crowdhold = 0x3C;
    StreamSfx(4);
    g.xc1 = (int16_t)r16(RAM_OFF_Xpos + a2);
    g.yc1 = (int16_t)r16(RAM_OFF_Ypos + a2);
    g.sflags |= 0x40;
    int team = r16(RAM_OFF_pfteam + a2) != 0;
    g.TempPlOffset = (uint16_t)((r16(RAM_OFF_pnum + a2) & 0xFF) | (team ? 0x8000 : 0));
    uint16_t v = (uint16_t)(int8_t)(uint8_t)g.TempPlOffset;
    uint16_t idx = (uint16_t)((team ? 0x34 : 0) + (uint16_t)(v << 1) + (v >> 15));   /* (asl's carry into the adc) */
    w16(RAM_OFF_tmpdst + idx, TMPDOUT);
    if (randoma8(7)) return;
    w16(RAM_OFF_tmpdst + idx, rosterNone);
    g.TempPlOffset |= 0x4000;
}

/* The puck x hits player a2's body (d0 the squared distance from ccx): unless it is low and off
 * by $10's remainder, he touches it with the puck sound 8 (the original compares a2touchpuck's A,
 * never $E or more, where it meant the puck's height), the puck takes his offset (or his hot spot)
 * as its velocity's high bytes and flips; a fast high puck (speed squared $0900 0000 or more, $C
 * up) knocks him down (FallDown by a3), a slower one is caught. Returns a3 as a2touchpuck left
 * it. */
int puckbody(int x, int a2, int a3, uint16_t d0)
{
    if (NEG(g.puckz, 8) && (d0 & 0xF)) return a3;
    a3 = a2touchpuck((uint16_t)(2 * a2), a3, x, &d0);
    PuckSfx(8);
    g.puckvz = 0;
    g.nopuck[a2] = 8;
    d0 = (uint16_t)(g.Xpos[x] - g.Xpos[a2]);
    uint16_t d1 = (uint16_t)(r16(RAM_OFF_Ypos+2*x) - g.Ypos[a2]);
    if (!d1) {
        int16_t hx, hy;
        GetHot(a2, &hx, &hy);
        d0 = (uint16_t)hx; d1 = (uint16_t)hy;
    }
    uint16_t d2 = r16(RAM_OFF_Xvel+2*x), d3 = r16(RAM_OFF_Yvel+2*x);
    w8(RAM_OFF_Xvel + 2 * x + 1, (uint8_t)d0);
    w8(RAM_OFF_Yvel + 2 * x + 1, (uint8_t)d1);
    puckflip(d0);
    if (NEG(g.puckz, 8)) return a3;
    uint32_t p = Mul16S(d2, d2);
    p = (uint32_t)(Mul16S(d3, d3) + p);
    if ((p >> 16) >= 0x900) {
        if (NEG(g.puckz, 0xC)) return a3;
        FallDown(a3, a2, a3, 0);
        return a3;
    }
    if (g.pfalock[a2]) return a3;
    g.pf2aip[a2] = 1;
    SetSPAFromA(a2, (uint16_t)SYM_SPAcatch);
    return a3;
}

/* The puck x hits goalie a2 (d0 / d1 its offset from ccx): the save rating of the side it comes
 * at (low: glove or stick, by his facing; high: the other two), unless he is diving and it is high;
 * then the shot counts, he touches it (the sound, the crowd for a hard one); a carrier loses it.
 * A loose slow puck (by his shot speed rating) he covers (puckglue); otherwise it bounces off him
 * (its velocity's high bytes his offset, y away from his movement) and flips. (The original
 * indexes the shot speed rating by the Y the sound left when the puck was slow.) */
void puckgoalie(int x, int a2, int a3, uint16_t d0, uint16_t d1)
{
    if (g.gmode & gmhl) return;
    uint16_t d2 = NEG(g.puckz, 8) ? 2 : 0;
    d0 = vtoa((uint16_t)-d0, (uint16_t)-d1);
    d0 = (uint16_t)(d0 - g.facedir[a2]) & 7;
    d1 = d0 & 3;
    if (!d1) d0 = g.seed[0];
    d2 = (uint16_t)(((((d0 & 4) >> 2) ^ 1) + d2) << 1);
    if (g.attribute[a2] & 0x0800) d2 ^= 2;
    if ((uint16_t)(g.frame[a2] - 662) < 0x10 && !NEG(g.puckz, 5)) return;   /* (SPFgdive: diving) */
    ChkShotStat();
    a2touchpuck((uint16_t)(2 * a2), a3, x, &d0);
    uint16_t y = PuckSfx(6);   /* (Y: the sound's voice for a slow puck) */
    if (!NEG(g.puckvy[0], 0x3000) || NEG(g.puckvy[0], 0xD000)) {
        y = (uint16_t)(2 * a2);
        collide_excite(0xA);
        if (g.pfteam[a2]) StreamSfx(4);
        else {
            g.Crowdlevel = (uint16_t)(g.Crowdlevel + 0x258);
            g.crowdhold = 0x3C;
        }
    }
    {
        uint16_t pc = (uint16_t)g.puckc;
        if (!(pc & 0x8000)) pc >>= 1;
        if ((pc & 0x8000) || 2 * x == g.puckc) {
            d0 = (uint16_t)(randomd0A((uint16_t)((uint16_t)((2 + r16(RAM_OFF_shotspd + y)) << 8) << 1)) + 0x2000);
            if (!NEG(d0, g.puckvx[0]) && !NEG(d0, g.puckvy[0])) {
                d0 = (uint16_t)-d0;
                if (NEG(d0, g.puckvx[0]) && NEG(d0, g.puckvy[0]) && !(g.pflags[a2] & 0x1000)) {
                    g.puckvz = 0;
                    puckglue(x, (uint16_t)(2 * a2));
                    return;
                }
            }
        } else {
            g.puckc = (int16_t)(g.puckc | 0xFF00);
            pc <<= 1;
            w16(RAM_OFF_nopuck + pc, 0x14);
            g.lastplayer[0] = pc >> 1;
            g.sflags &= 0xFFF3;
        }
    }
    g.puckvz = 0;
    g.nopuck[a2] = 0xA;
    g.temp4[a2] = 4;
    d0 = (uint16_t)(g.Xpos[x] - g.Xpos[a2]);
    d1 = (uint16_t)(r16(RAM_OFF_Ypos+2*x) - g.Ypos[a2]);
    if (!d1) {
        int16_t hx, hy;
        GetHot(a2, &hx, &hy);
        d0 = (uint16_t)hx; d1 = (uint16_t)hy;
    }
    d1 = (uint16_t)(int8_t)d1;
    if (d1) d1++;
    if (!((g.Yvel[a2] ^ d1) & 0x8000)) d1 = (uint16_t)-d1;
    w8(RAM_OFF_Xvel + 2 * x + 1, (uint8_t)d0);
    w8(RAM_OFF_Yvel + 2 * x + 1, (uint8_t)d1);
    puckflip(d0);
}

/* The puck is in the net (o, the puck): the score and team stats, the siren and the crowd, the score
 * summary and the players' goals and assists, the scoreboard, the scorers celebrate, the puck pops up at
 * the goal line and the goal whistle. A stopped clock only stops the puck; a penalty shot at the wrong net
 * (by the end and gmdir, against BA_Team) ends without a goal. */
void Goal(int o)
{
    if (g.gmclock) {
        g.puckvz = 0;
        g.puckvx[0] = 0;
        g.puckvy[0] = 0;
        return;
    }
    if (g.PenShotActive) {
        int right = !(g.pucky[0] & 0x8000) == !!(g.gmode & gmdir);
        if (right ? !g.BA_Team : g.BA_Team) { EndPenaltyShotPlay(o); return; }
    }
    ChkShotStat();
    freezewindow();
    g.replaydelay = 0x1E;
    uint16_t a2 = 0, a1 = 2;
    if (g.pucky[0] & 0x8000) { a1 = 0; a2 = 2; }
    if (g.gmode & gmdir) { a2 = a1; a1 ^= 2; }
    collide_inc16(RAM_OFF_tmscore + a2);
    uint16_t d = (uint16_t)(g.tmap[0] - g.tmap[1]);
    if (d && (d & 0x8000 ? !a2 : a2)) collide_inc16(RAM_OFF_tmSHGoals + a2);
    if (g.penshot) collide_inc16(RAM_OFF_tmPenShotGoals + a2);
    else if (g.breakaway) collide_inc16(RAM_OFF_tmBreakawayGoals + a2);
    if (g.onetimer) collide_inc16(RAM_OFF_tmOneTimerGoals + a2);
    MusicStop();
    uint16_t a = g.streamsfx == 1 ? 1 : 2;   /* (StreamSfx's A: the stream asked for, or 1 still playing) */
    StreamSfx(2);
    g.benchcheer = 0;
    if (a2) {
        StartBenchCheer(4);
        uint16_t c = (uint16_t)(g.Crowdlevel - 0x300);
        g.Crowdlevel = c & 0x8000 ? 0 : c;
    } else {
        StartBenchCheer((uint16_t)(a + 2));
        g.Crowdlevel = (uint16_t)(g.Crowdlevel + 0x1F4);
        g.crowdhold = 0x78;
        PlayTeamSong(3);
    }
    g.sfxmutetime = g.Vcount[0];
    EndPenaltyShotPlay(o);
    g.breakaway = 0;
    g.onetimer = 0;
    uint16_t x = (uint16_t)(g.gsp << 2);
    uint16_t c = (uint16_t)(g.CwdExciteLvl + 0x1E);
    if (!(c & 0x8000)) g.CwdExciteLvl = c;
    if (a2) {
        x += 2;
        c = (uint16_t)(g.CwdExciteLvl + 0xFFCE);
        if (!(c & 0x8000)) g.CwdExciteLvl = c;
    }
    collide_inc16(RAM_OFF_tmPerGoals + x);
    if (g.ScoreSumbytes[0] == 0x258) g.ScoreSumbytes[0] -= 6;
    uint32_t s = (uint32_t)(uint16_t)ScoreSum + g.ScoreSumbytes[0];
    uint32_t a0 = (ScoreSum & 0xFF0000) | (uint16_t)s;
    g.ScoreSumbytes[0] = (uint16_t)(g.ScoreSumbytes[0] + 6 + (s >> 16));   /* (the first add's carry) */
    put16(a0, GetPeriodTimeRemaining());
    a0 += 2;
    uint16_t v = (uint16_t)(2 + r16(RAM_OFF_tmap + a2) - r16(RAM_OFF_tmap + a1));
    if (a2) v |= 0x80;
    put16(a0, v);
    a0++;
    uint16_t d0 = r16(RAM_OFF_tmtouch1 + a2);
    put16(a0, d0);
    a0++;
    put16(a0, 0xFFFF);
    uint16_t base = a2 ? 0x1A : 0;
    if (r16(RAM_OFF_tmgoalie + a2) != d0) {
        uint32_t t = RAM_OFF_tmgoals + (uint16_t)(base + d0);
        w8(t, (uint8_t)(r8(t) + 1));
    }
    d0 = r16(RAM_OFF_tmtouch2 + a2);
    if (!(d0 & 0x8000)) {
        put8(a0, (uint8_t)d0);
        uint32_t t = RAM_OFF_tmassists + (uint16_t)(base + d0);
        w8(t, (uint8_t)(r8(t) + 1));
        a0++;
        d0 = r16(RAM_OFF_tmtouch3 + a2);
        if (!(d0 & 0x8000)) {
            put8(a0, (uint8_t)d0);
            t = RAM_OFF_tmassists + (uint16_t)(base + d0);
            w8(t, (uint8_t)(r8(t) + 1));
        }
    }
    d0 = r16(RAM_OFF_tmgoalie + a1);
    if (!(d0 & 0x8000)) collide_inc16(RAM_OFF_tmgoals + (uint16_t)((a1 ? 0x1A : 0) + d0));   /* (a word: the next player's byte takes the carry) */
    PenGoalStuff(a1, a2);
    printscores1();
    for (int k = 0, p = r16(RAM_OFF_tmsort + a2) >> 1; k < 6; k++, p++) {
        if (g.position[p] <= 0) continue;
        g.pfnc[p] = 0;
        assinsert(p, ascore);
    }
    g.collflag = 0;
    g.puckvx[0] = 0;
    g.puckvy[0] = 0;
    g.Xpos[14] = g.Xpos[14] & 0x8000 ? (int16_t)-6 : 6;
    g.pucky[0] = g.pucky[0] & 0x8000 ? (int16_t)0xFEF0 : 0x110;
    g.puckvz = 0x600;
    g.puckz = 0;
    g.puckcross[1] = 0xFFFF;
    g.puckcross[3] = 0xFFFF;
    g.pfnc[14] = 0xFFFF;
    assreplace(o, pnothing);
    SetSPAFromA(o + 1, (uint16_t)SYM_SPAsiren);
    AddPenalty2(r16(RAM_OFF_tmsort + a2) >> 1, PenGoal);
}

/* The puck x hits player a2's stick (d0 the squared distance, a0 the carrier as the original has
 * it: what a2touchpuck left there, the carrier's team offset; read as the original leaves it, as an earlier
 * puckstick of the same checkpuckcoll may have changed it). With the puck carried by the other
 * team (close, under $25): a skater may poke it loose on a roll by both players' stick handling
 * (energy-scaled), both lose the puck for a while; with the puck loose he takes it (puckglue)
 * unless it is too fast for his stick handling (with a pass to him or for a goalie, slower), when
 * it deflects off his stick. */
uint16_t puckstick(int x, int a2, int a3, uint16_t d0, uint16_t a0)
{
    if (!g.position[a2] && (g.gmode & gmhl)) return (uint16_t)(2*a2);
    g.pflags[a2] &= 0xFFFE;
    uint16_t y = (uint16_t)g.puckc, c;
    if (!(y & 0x8000)) {
        if (r16(RAM_OFF_pfteam + y) == g.pfteam[a2] || d0 >= 0x25) return y;
        if (g.position[a2]) {
            if (!r16(RAM_OFF_position + a0)) return y;
            c = makepde(r16(RAM_OFF_stickhand + a0), a0 >> 1);
            if (randomd0A((uint16_t)(c - makepde(g.stickhand[a2], a2) + 0x24)) >= 3) return (uint16_t)(2*a2);
        }
        c = makepde(r16(RAM_OFF_stickhand + a0), a0 >> 1);
        w16(RAM_OFF_nopuck + a0, (uint16_t)(c + 0x14 + cf));   /* (adc: makepde's carry) */
        d0 = makepde(g.stickhand[a2], a2);
        g.nopuck[a2] = (uint16_t)(d0 + 0x14 + cf);
        g.lastplayer[0] = a0 >> 1;
        g.sflags &= 0xFFF3;
        goto l3;
    }
    {
        uint16_t d2 = d0;
        uint32_t s = Mul16S((uint16_t)g.puckvx[0], (uint16_t)g.puckvx[0]);
        s = (uint32_t)(Mul16S((uint16_t)g.puckvy[0], (uint16_t)g.puckvy[0]) + s);
        d0 = (uint16_t)s;
        uint16_t d1 = 0;
        if (!(g.sflags & 0x1000)) d1 = (uint16_t)Mul16x8U(0x2BC, g.stickhand[a2]);
        uint32_t a = (uint32_t)d1 + 0x2710;
        if (!g.position[x] || 2 * x == g.passReceiverPlayerNum) a = (a & 0xFFFF) + 0xBB8 + (a >> 16);   /* (adc: the carry of the add) */
        if (Mul16U((uint16_t)a, (uint16_t)a) >= s) return puckglue(x, (uint16_t)(2 * a2));
        if (g.position[x] && d2 >= 0x25) return g.position[x];
        g.nopuck[a2] = 8;
    }
l3:
    PuckSfx(3);
    a2touchpuck((uint16_t)(2 * a2), a3, x, &d0);
    deflect(d0);
    return (uint16_t)(2*a2);
}

/* The puck is deflected: loose, a random velocity (x, y within +-$1000, height up to $FFF), spun. */
void deflect(uint16_t d0)
{
    g.puckc = -1;
    g.puckvy[0] = (int16_t)((RandomWord() & 0x1FFF) - 0x1000);
    g.puckvx[0] = (int16_t)((RandomWord() & 0x1FFF) - 0x1000);
    g.puckvz = (int16_t)(RandomWord() & 0xFFF);
    puckflip(d0);
}

/* The period (gsp, in bits 14-15) and the time into it, for the goal and penalty logs. */
uint16_t GetPeriodTimeRemaining(void)
{
    return (uint16_t)((uint16_t)((g.gsp & 0xFF) << 14 | g.PerTimeTotal) - g.gameclock[0]);
}

/* Set up a penalty shot: the puck at centre ice and still; each skater of the shooting team
 * (BA_Team) takes assignment $10 eight times over (puckc him meanwhile); with manual goalies the
 * other team's pad takes its goalie; the shooting team's touches cleared, the crowd excited; the
 * shooter (BA_Sktr_SCnum) has the puck (and the pad pspad); PenShotActive, penshotlive, the time
 * limit pstimer 1000; the penalty buffer cleared. */
void SetupPenaltyShot(void)
{
    g.Xpos[14] = 0;
    g.pucky[0] = 0;
    g.puckz = 0;
    g.puckvx[0] = 0;
    g.puckvy[0] = 0;
    g.puckvz = 0;
    uint16_t x = g.BA_Team ? 0xC : 0, d4 = g.BA_Team ? 0 : 2;
    for (int k = 0; k < 6; k++, x += 2) {
        g.puckc = (int16_t)x;
        for (int n = 0; n < 8; n++) assinsert(x >> 1, abreakaway);
    }
    if (r16(RAM_OFF_teampads + d4) && r16(RAM_OFF_goaliemode1 + d4)) {
        for (uint16_t y = 0; y < 0xA; y += 2) {
            uint16_t s = r16(RAM_OFF_padside + y);
            if (!(s & 0x8000) && s == d4) { PadTakeGoalie(y); break; }
        }
    }
    uint16_t y = g.BA_Team;
    w16(RAM_OFF_tmtouch1 + y, 0xFFFF);
    w16(RAM_OFF_tmtouch2 + y, 0xFFFF);
    w16(RAM_OFF_tmtouch3 + y, 0xFFFF);
    collide_excite(0x14);
    g.puckc = (int16_t)g.BA_Sktr_SCnum;
    if (!(g.pspad[0] & 0x8000)) w16(RAM_OFF_playerpad + g.BA_Sktr_SCnum, g.pspad[0]);
    g.PenShotActive = 1;
    g.penshotlive = 1;
    g.pstimer = 0x3E8;
    ClearPenaltyBuffer();
}

/* Empty the penalty boxes and put every player on his own bench. */
void ResetBench(void)
{
    g.PBnum = 0;
    collide_rb(0, 0x10);
    collide_rb(2, 1);
}

/* At a face off: team a2's six players take their new positions (newpos, a byte) straight away,
 * with their assignments (and a centre the face off one, $12), and their new roster players
 * (newpnum) on the ice. */
void forcepldata(uint16_t a2)
{
    uint16_t a3 = r16(RAM_OFF_tmsort + a2);
    for (int d4 = 5; d4 >= 0; d4--, a3 += 2) {
        int o = a3 >> 1;
        uint16_t p = (uint16_t)(int8_t)(uint8_t)g.newpos[o];
        g.position[o] = (int16_t)p;
        if (!(p & 0x8000)) {
            Setplass(o);
            if (g.position[o] == 4) assinsert(o, anearest);
            uint16_t d3 = (uint16_t)(((uint16_t)g.newpnum[o] & 0xFF) << 1);
            w16(RAM_OFF_tmpdst + (uint16_t)((a2 ? 0x34 : 0) + d3), TMPDICE);
            setplayer(o, d3 >> 1);
        }
        g.newpnum[o] = -1;
        g.newpos[o] = -1;
    }
}

/* Player o's first assignment, from his position (none off the ice). */
void Setplass(int o)
{
    uint16_t p = (uint16_t)g.position[o];
    if (p & 0x8000) return;
    assreplace(o, m8((SYM_Setplass_1 + p) & 0xFFFFFF));
}

/* Bring roster player d3 onto the ice as object o: off the injured list, out of the box (assignment
 * $0B) or off the bench ($0A), on the ice; his 12 ratings from his roster record with the power
 * play, penalty kill, home / visitor and late third period bonuses (none for a goalie) and his hot /
 * cold bytes. */
void setplayer(int o, uint16_t d3)
{
    g.pflags[o] &= (uint16_t)~pf2inj;
    uint16_t a0 = g.pfteam[o] ? 2 : 0;
    g.pnum[o] = d3 & 0xFF;
    d3 = (uint16_t)((d3 & 0xFF) << 1);
    uint16_t y = (uint16_t)((a0 ? 0x34 : 0) + d3);
    uint16_t d1 = r16(RAM_OFF_tmpdst + y);
    uint16_t r3 = (uint16_t)(y * 6);
    if (!(d1 & 0x8000) || d1 == TMPDBENCH) {
        assinsert(o, d1 & 0x8000 ? aeben : aepen);
        g.pfalock[o] = 0;
        g.SPA[o] = 0;
    }
    w16(RAM_OFF_tmpdst + (uint16_t)((a0 ? 0x34 : 0) + d3), TMPDICE);
    d3 >>= 1;
    uint32_t bank = SYM_TeamList >> 16;
    uint16_t team = r16(RAM_OFF_tmdata + a0);
    uint16_t b = (uint16_t)(m16((bank << 16 | team) + 8) + team);   /* (the bonus bytes) */
    g.PPBonus = 0; g.PKBonus = 0; g.ThirdPBonus = 0; g.HmAwBonus = 0;
    if (g.position[o]) {
        if (g.sflags & 0x2000) {
            uint16_t w = m16((bank << 16 | b) + 1);
            if (!chkpk2(o)) g.PPBonus = w & 0xF;
            else g.PKBonus = (int16_t)-(w >> 4 & 0xF);
        }
        uint16_t w = m16((bank << 16 | b) + 2);
        g.HmAwBonus = g.pfteam[o] ? (uint16_t)-(w & 0xF) : (w >> 4 & 0xF);
        uint16_t p = (uint16_t)(g.gsp - 2);
        int bonus = 0;
        if (!(p & 0x8000)) {
            int score = 1;
            if (!p) {
                uint16_t v = (uint16_t)((GetPeriodTime() >> 1) - g.gameclock[0]);
                score = !v || (v & 0x8000);
            }
            if (score) {
                uint16_t t = (uint16_t)(g.tmscore[0] - g.tmscore[1]);
                if (t && g.pfteam[o]) t = (uint16_t)-t;
                bonus = !t || (t & 0x8000);
            }
        }
        if (bonus) g.ThirdPBonus = 2;
    }
    uint16_t a = (uint16_t)(m16(bank << 16 | team) + team);   /* (the roster records) */
    do {
        uint32_t s = (uint32_t)m16(bank << 16 | a) + a;
        a = (uint16_t)(s + 8 + (s >> 16 & 1));           /* (the first add's carry into the second) */
    } while (!((d3 = (uint16_t)(d3 - 1)) & 0x8000));
    a = (uint16_t)(a - 8);
#define B(k) m16((bank << 16 | a) + (k))
    w16(RAM_OFF_rostnum + 2 * o, m8(bank << 16 | a));
    uint16_t pp = g.PPBonus, pk = (uint16_t)g.PKBonus, ha = g.HmAwBonus, tp = g.ThirdPBonus;
    g.weight[o] = (B(1) & 0xF0) >> 1;
    g.legstr[o] = collide_sp_adj(collide_sp_scale(B(1) & 7), r3, 0);
    g.legspd[o] = collide_sp_adj(collide_sp_scale(B(2) >> 4 & 7), r3, 1);
    g.aioff[o] = (uint16_t)((collide_sp_adj((uint16_t)(collide_sp_scale(B(2) & 7) + pp + pk + ha + tp), r3, 2) ^ 0xF) + 0xF) >> 1;
    uint16_t t = collide_sp_adj((uint16_t)(collide_sp_scale(B(3) >> 4 & 7) + ha), r3, 3) ^ 0xF;
    g.aidef[o] = g.position[o] ? (uint16_t)(t + 7) : (uint16_t)(t + 0xF) >> 1;
    g.shotspd[o] = collide_sp_adj(collide_sp_scale(B(3) & 7), r3, 4);
    g.checking[o] = collide_sp_adj((uint16_t)(collide_sp_scale(B(4) >> 4 & 7) + tp), r3, 5);
    g.attribute[o] &= 0xF7FF;
    g.handed[o] = (B(4) & 1) ^ 1;
    if (!g.handed[o]) g.attribute[o] |= 0x0800;
    g.fighting[o] = B(4) & 0xE;
    g.stickhand[o] = collide_sp_adj((uint16_t)(collide_sp_scale(B(5) >> 4 & 7) + pp + pk + ha), r3, 6);
    g.shotacc[o] = collide_sp_adj((uint16_t)(collide_sp_scale(B(5) & 7) + pp + pk + ha), r3, 7);
    g.endurance[o] = collide_sp_adj(collide_sp_scale(B(6) >> 4 & 7), r3, 8);
    g.spodds[o] = collide_sp_adj((uint16_t)(collide_sp_scale(B(6) & 7) + tp + tp), r3, 9);
    g.passacc[o] = collide_sp_adj((uint16_t)(collide_sp_scale(B(7) >> 4 & 7) + pp + ha), r3, 10);
    g.aggress[o] = collide_sp_adj(collide_sp_scale(B(7) & 7), r3, 11);
#undef B
}

/* Put team a2's wanted players (SetPlList) on the ice: the newpos / newpnum requests of its six
 * objects cleared, then a wanted player already on the ice keeps his object, and each other one
 * takes a free object (the last free one found, one in play preferred). (The original leaves X =
 * its caller's a3.) */
void setpersonel(uint16_t a2)
{
    uint16_t x = r16(RAM_OFF_tmsort + a2), a0 = 0, d5;
    int d3;
    for (int k = 0; k < 6; k++, x += 2) {
        w16(RAM_OFF_newpos + x, 0xFFFF);
        w16(RAM_OFF_newpnum + x, 0xFFFF);
    }
    SetPlList(a2);
    for (int d4 = 5; d4 >= 0; d4--) {
        d5 = m8(PlList + d4);
        if (!d5) continue;
        d5--;
        x = (uint16_t)(r16(RAM_OFF_tmsort + a2) - 2);
        for (d3 = 5; d3 >= 0; d3--) {
            x += 2;
            if ((d5 & 0xFF) != (r16(RAM_OFF_pnum + x) & 0xFF)) continue;
            w16(RAM_OFF_newpos + x, (uint16_t)(int8_t)m8(PlList + d4 + 6));
            w16(RAM_OFF_newpnum + x, (uint16_t)(int8_t)d5);
            mset8(PlList + d4, 0);
            break;
        }
    }
    for (int d4 = 5; d4 >= 0; d4--) {
        d5 = m8(PlList + d4);
        if (!d5) continue;
        d5--;
        x = (uint16_t)(r16(RAM_OFF_tmsort + a2) - 2);
        d3 = 5;
        for (;;) {
            x += 2;
            if (r16(RAM_OFF_newpnum + x) & 0x80) {
                a0 = x;
                if (!(r16(RAM_OFF_position + x) & 0x8000) || --d3 < 0) break;
                continue;
            }
            if (--d3 < 0) break;
        }
        w16(RAM_OFF_newpos + a0, (uint16_t)(int8_t)m8(PlList + d4 + 6));
        w16(RAM_OFF_newpnum + a0, (uint16_t)(int8_t)d5);
        mset8(PlList + d4, 0);
    }
}

/* The list of the players team a2 wants on the ice now (PlList: six roster numbers, then the six
 * positions they take): from its current line in priolist's order for the men it has (a penalty
 * shot: the shooter and the goalie; no goalie when he is pulled), each one not available replaced
 * by the first available of his position's substitutes (sublist; $80: anyone, from the last
 * roster player down). */
void SetPlList(uint16_t a2)
{
    uint32_t a4 = PlList, a0, a1;
    uint16_t d0, d1, d3, d4, d5;
    for (int k = 0; k < 6; k++) mset8(a4 + k, 0);
    a0 = SYM_priolist;
    if (g.penshot) {
        a0 = SYM_priolist + 7;
        if (a2 == g.BA_Team) a0++;
    } else if (r16(RAM_OFF_tmgoalie + a2) & 0x8000) a0++;
    a1 = GetTeamLines(a2);
    {
        uint16_t l = r16(RAM_OFF_tmline + a2);
        d0 = (uint16_t)(l << 3);
        a1 = (a1 & 0xFF0000) | (uint16_t)(d0 + (uint16_t)a1 + (l >> 13 & 1));   /* (asl's carry into the adc) */
    }
    d4 = r16(RAM_OFF_tmap + a2);
    while (!((d4 = (uint16_t)(d4 - 1)) & 0x8000)) {
        d5 = m8((a0 + d4) & 0xFFFFFF);
        mset8(a4 + d4, m8((a1 + d5) & 0xFFFFFF));
        if (d5 && g.penshot) mset8(a4 + d4, (uint8_t)(g.BA_Skater_Offset + 1));
        mset8(a4 + d4 + 6, (uint8_t)d5);
        if (d5) continue;
        d3 = (uint16_t)(r16(RAM_OFF_tmgoalie + a2) + 1);
        if (!d3 && g.penshot) d3++;
        mset8(a4 + d4, (uint8_t)d3);
    }
    for (d4 = 5; !(d4 & 0x8000); d4--) {
        d3 = m8(a4 + d4);
        if (!d3) continue;
        d3 = (uint16_t)(((uint16_t)(int8_t)d3 - 1) << 1);
        uint16_t st = r16(RAM_OFF_tmpdst + (uint16_t)((a2 ? 0x34 : 0) + d3));
        if (st != 0xFFFD && st != 0xFFFC && ((st & 0x8000) || !st)) continue;
        a1 = GetTeamLines(a2);
        d0 = (uint16_t)(m8(a4 + d4 + 6) << 1);
        a0 = (SYM_sublist & 0xFF0000) | (uint16_t)(rom16(SYM_sublist + d0) + (uint16_t)SYM_sublist);
        for (;;) {
            d0 = m8(a0);
            a0 = (a0 & 0xFF0000) | (uint16_t)(a0 + 1);
            if (d0 & 0x80) break;
            d0 = m8((a1 + d0) & 0xFFFFFF);
            if (TryAddPlayerToList(d0, d4, a2, a4, &d1)) goto next;
        }
        d3 = GetPlayerCount(a2);
        for (;;) {
            d0 = d3;
            d3 = (uint16_t)(d3 - 1);
            if (d3 & 0x8000) break;
            if (TryAddPlayerToList(d0, d4, a2, a4, &d1)) break;
        }
next:;
    }
}

/* Roster player d0 of team a2 into slot d4 of the list at a4 if he is available (on the ice, on the
 * bench or not yet there, and not in the list): returns him (Z clear), or 0 (*d1 = 0). */
uint16_t TryAddPlayerToList(uint16_t d0, uint16_t d4, uint16_t a2, uint32_t a4, uint16_t *d1)
{
    *d1 = d0;
    uint16_t k = (uint16_t)(d0 - 1);
    uint16_t idx = (uint16_t)((a2 ? 0x34 : 0) + (uint16_t)(k << 1) + (k >> 15));   /* (asl's carry into the adc) */
    uint16_t st = r16(RAM_OFF_tmpdst + idx);
    if (st && !(st & 0x8000)) goto no;
    if (st == TMPDOUT || st == rosterNone) goto no;
    for (int e = 5; e >= 0; e--)
        if (m8((a4 + e) & 0xFFFFFF) == (d0 & 0xFF)) goto no;
    {
        uint32_t a = (a4 + d4) & 0xFFFFFF;
        if (is_wram(a)) w8(wram_off(a), (uint8_t)d0);
    }
    return d0 & 0xFF;
no:
    *d1 = 0;
    return 0;
}

/* The energy of player o (getpde leaves the team, nonzero for the visitors, in a2 and the
 * player number * 2 in d1: setpde's arguments) */
uint16_t getpde(int o)
{
    /* A sentinel roster number can index beyond tmpde in the original RAM.
     * Preserve that address rather than indexing outside the compact array. */
    return r16(RAM_OFF_tmpde + (uint16_t)((g.pfteam[o] ? 0x34 : 0) + ((g.pnum[o] & 0xFF) << 1)));
}

/* Set the energy of player num2 / 2 of team (nonzero: the visitors) to energy, 0 when negative */
void setpde(int team, uint16_t num2, uint16_t energy)
{
    w16(RAM_OFF_tmpde + (uint16_t)((team ? 0x34 : 0) + num2), energy & 0x8000 ? 0 : energy);   /* (num2 as given: by address) */
}

/* Rating a scaled by the energy of player o (a0) (product / $1000); the carry is left clear. */
uint16_t makepde(uint16_t a, int o)
{
    uint32_t p = Mul16S(a, getpde(o));
    cf = 0;
    return (uint16_t)(p >> 12);
}


/* Adapted unit: control_programs.c */
/* Anonymous resource requests: no keys, pitches, samples or playback code. */
#include "game.h"
#include "control_layout.h"
extern uint32_t model_ro_base,model_fault;
extern uint16_t native_music_left;
uint32_t native_music_cursor;
static uint8_t control_cache[64];
static uint32_t control_cache_page=0xffffffff;
int __flash_read(unsigned,void*,unsigned);
uint8_t native_slot_start(unsigned,uint16_t,uint8_t);
void native_slot_sustain(unsigned,uint8_t);
static uint32_t control_u32(const uint8_t *b){return (uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;}
static uint16_t control_u16(const uint8_t *b){return b[0]|(uint16_t)b[1]<<8;}
static uint8_t control_read(uint32_t offset,void *p,unsigned n){
    if(offset>NATIVE_CONTROL_END||n>NATIVE_CONTROL_END-offset){model_fault=0xc60000;return 0;}
    for(unsigned i=0;i<n;i++){
        uint32_t absolute=model_ro_base+offset+i,page=absolute&~63UL;
        if(page!=control_cache_page){
            if(__flash_read(page,control_cache,64)){model_fault=0xc60000;return 0;}
            control_cache_page=page;
        }
        ((uint8_t*)p)[i]=control_cache[absolute&63];
    }
    return 1;
}
uint8_t native_control_start(uint32_t pointer){
    uint8_t row[12];
    for(unsigned i=0;i<NATIVE_CONTROL_PROGRAMS;i++){
        if(!control_read(NATIVE_CONTROL_INDEX+i*12,row,12))return 0;
        if(control_u32(row)==pointer){native_music_cursor=control_u32(row+4);native_music_left=control_u16(row+8);g.TempoTick=row[10];return 1;}
    }
    model_fault=0xc70000|(pointer&65535);return 0;
}
void native_control_tick(void){
    uint8_t n,event[5];if(!control_read(native_music_cursor++,&n,1))return;
    while(n--){
        if(!control_read(native_music_cursor,event,5))return;native_music_cursor+=5;
        if(event[0]&128)native_slot_sustain(event[0]&127,event[4]);
        else native_slot_start(event[1],control_u16(event+2),event[0]);
    }
}
/* Reference-only restored-state checks use the aggregate remaining tick count.
 * The runtime advances the cursor directly and never calls this helper. */
void native_control_restore(uint16_t remaining){
    /* Legacy first-period fixtures anchor the field to Vcount. New timing
     * fixtures may override this with native_timing_restore after loading. */
    native_timing_restore((uint8_t)g.Vcount[0]);
    if(!g.MusicOn){native_music_cursor=0;native_music_left=remaining;return;}
    uint8_t row[12];
    for(unsigned i=0;i<NATIVE_CONTROL_PROGRAMS;i++){
        if(!control_read(NATIVE_CONTROL_INDEX+i*12,row,12))return;
        if((uint16_t)control_u32(row)==g.SongPtr){
            native_music_cursor=control_u32(row+4);uint16_t ticks=control_u16(row+8);
            if(remaining>ticks){model_fault=0xc80000;return;}
            for(unsigned k=0;k<ticks-remaining;k++){
                uint8_t n;if(!control_read(native_music_cursor++,&n,1))return;native_music_cursor+=(uint32_t)n*5;
            }
            native_music_left=remaining;return;
        }
    }
    model_fault=0xc90000|g.SongPtr;
}


/* Adapted unit: crowd.c */
/* crowd: the hot / cold table (src/routines/crowd). */
#include "game.h"

/* At a period start (not overtime): crowd excitement $10 per playoff stage */
void InitCrowdExcite(void)
{
    if (g.gsp == 3) return;
    uint16_t r0 = 0;
    if (g.OptPlayMode != 0 && g.OptPlayMode != 4) {
        r0 = 1;
        if (!((uint16_t)(g.playoffRoundIdx - 2) & 0x8000)) {
            r0 = 2;
            if (!((uint16_t)(g.playoffRoundIdx - 3) & 0x8000)) r0 = 3;
        }
    }
    g.CwdExciteLvl = (uint16_t)(r0 << 4);
}

/* The crowd meter (d0): sqrt(CwdExciteLvl * 4) + 65, at most 128; the peak and the running average */
uint16_t Crowd_Noise_meter(void)
{
    uint16_t d0 = (uint16_t)(Sroot((uint16_t)(g.CwdExciteLvl << 2)) + 0x41);
    if (d0 >= 0x80) d0 = 0x80;
    if (!((uint16_t)(d0 - g.CrowdPeak) & 0x8000)) g.CrowdPeak = d0;
    uint32_t sum = (g.CrowdMeterSum[0] | (uint32_t)g.CrowdMeterSum[1] << 16) + d0;
    g.CrowdMeterSum[0] = (uint16_t)sum;
    g.CrowdMeterSum[1] = (uint16_t)(sum >> 16);
    g.CrowdMeterCount++;
    g.CrowdAvg = Div32U(sum, g.CrowdMeterCount);
    return d0;
}

/* The crowd meter into CurCrowdMeter: 110 dB or more sets CrowdLoud; under 105 dB a loud crowd's raised
 * hot / cold values come down */
void Crowd_Noise(void)
{
    uint16_t d0 = Crowd_Noise_meter();
    g.CurCrowdMeter = d0;
    if ((uint16_t)(d0 - 0x69) & 0x8000) {
        if (g.CrowdLoud) { LowerHotColdTable(); g.CrowdLoud = 0; }
    } else if (!((uint16_t)(d0 - 0x6E) & 0x8000)) g.CrowdLoud = 1;
}

/* While HotColdRaised is not 0: the first four bytes of each of the 52 hot / cold entries go down by 2 */
void LowerHotColdTable(void)
{
    if (!g.HotColdRaised) return;
    for (int k = 0; k < 52; k++)
        for (int b = 0; b < 4; b++) g.HotColdTable[k * 12 + b] -= 2;
    g.HotColdRaised--;
}

/* Start bench a cheering, unless one already is */
void StartBenchCheer(uint16_t a)
{
    if (g.benchcheer) return;
    g.benchcheer = a;
    g.benchframe = (uint16_t)(a << 3);
    g.benchtimer = 0x0B;
    g.benchrounds = 0;
}

/* Each frame: step the cheering bench through its frames, and end it ($FFFF) after its rounds */
void UpdateBenchCheer(void)
{
    if (!g.benchcheer) { g.benchframe = 0xFFFF; return; }
    g.benchframe &= 7;
    uint16_t t = (uint16_t)(g.benchtimer - g.timestep);
    if (!(t & 0x8000)) g.benchtimer = t;
    else {
        g.benchtimer = (uint16_t)(t + 0x0B);
        if (g.benchrounds == 4) {
            uint16_t f = (uint16_t)(g.benchframe - 1);
            if (f & 0x8000) { g.benchcheer = 0; g.benchframe = 0xFFFF; return; }
            g.benchframe = f;
        } else {
            uint16_t f = (uint16_t)(g.benchframe + 1);
            if (f != 6) g.benchframe = f;
            else if (++g.benchrounds != 4) g.benchframe = 2;
        }
    }
    g.benchframe = (uint16_t)((uint16_t)(g.benchcheer << 3) + g.benchframe + (g.benchcheer >> 13 & 1));   /* (asl's carry) */
}

/* Fill the hot / cold table (both teams, 624 bytes, from the end down) with random values -12 to 12: a
 * random 0-13 limited to 12, negative when bit 4 of the seed is clear after it */
void Create_HotCold_Table(void)
{
    for (int x = 0x26F; x >= 0; x--) {
        uint16_t r3 = randoma8(0x0E);
        if (r3 >= 0x0C) r3 = 0x0C;
        g.HotColdTable[x] = (uint8_t)(g.seed[0] & 0x10 ? r3 : -r3);
    }
}


/* Adapted unit: decompress.c */
/* decompress: the unpackers: run-length, LZ, byte pairs and Huffman, and Decompress (src/routines/decompress). */
#include "game.h"

/* (a byte to WRAM through the port, $2180: the console writes it at the address in $2181-$2183) */


/* (a byte at an absolute address in data bank db, as lda.w / sta.w reach it) */




/* LZ data at [p0] (its commands from +5) to WRAM through the port (LZOutAddr follows it, from p1; copies come
 * from the WRAM already written, at LZCopySrc). The four command forms by the top bits: a short and
 * a long copy after up to 3 literals, a copy with a 16-bit distance, a literal run; a run of $71 or
 * more ends it after up to 3 literals. The command bytes' words keep their zeroed high bytes. */


/* (DecompressLZ: a copy of n bytes to the port from the output already written, at LZCopySrc) */




/* (DecompressLZ: a copy's distance into LZDistance, and its source LZCopySrc dist + 1 bytes back
 * from LZOutAddr) */


/* Byte pair data at y (data bank db) to WRAM through the port: an escape byte (flag 1) takes the
 * next byte as a literal (0 ends), a pair code (flag $FF, from the table after the header)
 * expands to its two bytes, recursively; DecompBuf holds the flags, DecompTab1 / DecompTab2 the
 * pairs. The expansion is unrolled two levels as in the original, which takes an escape code met
 * as a pair's first byte at those levels for a literal. */
static uint8_t pr_db;






/* ---- the Huffman unpacker and Decompress ---- */

/* (the WRAM port's address registers) */






/* The bit stream: a 16-bit window A (its high byte the next 8 bits, then the bits left of the current
 * byte, counted by Y in the header and by X = 2 * bits in the data) refilled a byte at a time from
 * (p0) in the data bank when its low byte runs out */
static struct { uint8_t db; uint16_t p0, a; uint8_t x, y; } hf;












/* (a bit counted by Y / by X, the refill when it runs out) */




/* (.149 / .150: a number of the stream: 1 and 2 bits (0-3), or k zeros, a 1 and k + 3 bits over the
 * base of .151; HuffBits the window after it) */


/* (.152: skip y bits of the window) */


/* Decompress's format $FB10: the LZ data at [p0] to WRAM at p1, command by command until the end
 * run */



/* Decompress's format $FB46: y the data after the format word (from y+3 the escape code, the pair
 * count and the pairs: code, first, second; then the packed bytes), expanded to WRAM */


/* Huffman data at (p0) + 5 in data bank db to WRAM at p1 through the port. The header: the escape
 * symbol, then per code length the number of codes (HuffCount / HuffOffset / HuffLimit), the
 * symbols in order of their codes as skip counts over the ones not taken (into DecompBuf through
 * the port), from which the 256-entry lookup of the codes up to 8 bits (DecompTab1 the symbol,
 * DecompTab2 its length * 2; $10 longer, $12 the escape) is built. The data: symbols; the escape
 * followed by a count repeats the last symbol, by 0 and a 0 bit a literal byte, by 0 and a 1 bit
 * ends it. Longer codes are told by HuffLimit (the chain HuffLongVec picks by the longest length). */


/* Run-length data at y (data bank db; its header word at +3 is $0101 for bytes, else byte pairs)
 * to WRAM through the port: a negative count n copies ~n + 1 literals, a positive one repeats the
 * next byte (pair) n + 1 times, 0 ends */


/* Unpack the data at [p0] to WRAM at [p1] (through the WRAM port, once the DMA queue is empty) by
 * its format word: $FB10 LZ, $FB46 pairs, $FB30 Huffman, $FB7A run-length; the unpacked size from
 * the header (its big-endian word at +3), or 1 for an unknown format */



/* Adapted unit: hockey.c */
/* hockey: the game loop, the pause menus, the stats screens and the title (src/routines/hockey). */
#include "game.h"

/* Append a pause item's value (the goalie or defense control setting of the side that paused) when item
 * d0 is the one PmenuValueItems names for this menu */


/* SetupPauseScreen's goalie item: when item d0 is the menu's goalie item, the side's goalie's last name (or None) */


/* The MultiPlayer 5 warning box for warning bits a (1 the multitap, 2 the Super Scope, 4 the mouse) */


/* In the demo: Start pauses, any other button ends it (Opening2); in mode 4 with pads on teams, Start on
 * any of them pauses from that pad */


/* The handler at addr (jmlvector) */


/* The pause menu's screens: A / B show one, then the rink comes back (A = 1); other buttons go on polling */


/* Start a period: the teams' energy, the rink and the clock, the pregame pause (owned by the first pad on a
 * team), the faceoff, the replay buffer, the frame counters and the sprites; then the game loop (in the
 * shootout the caller runs it) */


/* UpdateCwdExcite. emptied in 94 */
void UpdateCwdExcite(void) {}

/* a byte or word written at a 24-bit address (only WRAM takes it) */
void put8(uint32_t a, uint8_t v) { if (is_wram(a)) w8(wram_off(a), v); }

void put16(uint32_t a, uint16_t v) { put8(a, (uint8_t)v); put8(a + 1, (uint8_t)(v >> 8)); }

/* Do nothing */
void CheckLateGameSong(void) {}

/* Every game loop: the crowd's hold counts down (at most 60), then its level (at most $480) falls by
 * impactstep, to 0 */
void updatecrowdf(void)
{
    if (g.crowdhold) {
        uint16_t h = g.crowdhold < 0x3C ? g.crowdhold : 0x3C;
        h = (uint16_t)(h - g.d7);
        g.crowdhold = h & 0x8000 ? 0 : h;
        return;
    }
    uint16_t c = g.Crowdlevel < 0x480 ? g.Crowdlevel : 0x480;
    c = (uint16_t)(c - g.impactstep);
    g.Crowdlevel = c & 0x8000 ? 0 : c;
}

/* Once a second: the count down to the next injury, its box at 0 */
void CheckInjury(void)
{
    if (--g.InjCntDown) return;
    ShowInjuryBox();
}

/* A new game: the playoff screen, the scouting report, then the first period */


/* A new game from the hot / cold table and the scouting report on */


/* A new game from its start: game RAM cleared, the options in force, the teams, scores and lines, the pads'
 * teams and sides, then the first period (StartPer; in the shootout the caller starts it) */


/* Start the next period (hockey_start_period); outside the shootout the stack is reset first, since the game
 * loop never returns */


/* The game loop, a pass per frame elapsed: the frames per second, a team song now and then in the third
 * period without music, the step sizes, the pads, the clock (or the penalty shot timer: its end), the
 * crowd's cheers, a frame of the game, the demo's pads, the pause (forced by a MultiPlayer 5 warning).
 * Returns after a shootout turnover. */


/* One frame of game logic */


/* Every game loop: the penalties, the crowd, the sound and the clock; once a second of play (not on the
 * horizontal rink: lldisp counts 24 frames) the goalies, the bench energy, the injuries, the power play */
void periodicevents(void)
{
    PenaltyManager();
    updatecrowdf();
    updatesound();
    clockcont();
    if (g.sfhormode) return;
    g.lldisp = (uint16_t)(g.lldisp - g.d7);
    if (!(g.lldisp & 0x8000)) return;
    g.lldisp = (uint16_t)(g.lldisp + 0x18);
    ChkGoalies();
    UpdateCwdExcite();
    CheckLateGameSong();
    RestoreBenchEnergy();
    CheckInjury();
    updatepwrplay();
}

/* The end of a period: the puck's whistle assignment and the horn; from the third period on, unless tied,
 * the skaters of the team ahead celebrate (the first of them with assignment 9 and every pad flag cleared
 * after a won Stanley Cup final in a playoff mode), the game is over: the crowd, the end of game message
 * (and the cup's). Tied, or before the third period: the shootout's whistle (ShootoutWonBy), unless an
 * overtime of a regular game ends the game. (In a final not yet won the team ahead's skaters and the
 * pad flags are taken from gamenum * 2 on, and the messages' player is wherever that count ended.) */
void clockcont_0(void)
{
    uint16_t x = 0x1C, d0 = pnorm;
    int p0 = 0;
    assinsert(14, pnorm);
    StreamSfx(1);
    if (g.gsp < 2) goto tied;
    d0 = ascore;
    x = 0;
    if (g.playoffRoundIdx == 3) {
        int won = g.bosgames == 7;
        if (!won) {
            uint16_t a0 = (uint16_t)(g.gamenum << 1);
            x = a0;
            uint16_t d3 = r16(RAM_OFF_gsflags + x) & 1 ? 0x10 : 0;
            if ((uint16_t)(g.tmscore[0] - g.tmscore[1]) & 0x8000) d3 ^= 0x10;
            /* The native two-team series keeps both sides in its own state.
             * The compact gspotwins table has no ninth entry/opponent table. */
            if (host_input[25] & NHL_FEATURE_PLAYOFF)
                won = g.tmscore[0] != g.tmscore[1] &&
                    native_series_w[g.tmscore[0] < g.tmscore[1]] == 3;
            else
                won = r16(RAM_OFF_gspotwins + (uint16_t)(a0 + d3)) == 3;
        }
        if (won && g.OptPlayMode) {
            p0 = 1;
            d0 = astanley;
            for (int k = 0; k < 12; k++, x += 2) w16(RAM_OFF_pflags + x, r16(RAM_OFF_pflags + x) & 0xFFF7);
            x = 0;
        }
    }
    {
        uint16_t d = (uint16_t)(g.tmscore[0] - g.tmscore[1]);
        if (!d) goto tied;
        if (d & 0x8000) x = 0x0C;
        for (int k = 0; k < 6; k++, x += 2) {
            if ((int16_t)r16(RAM_OFF_position + x) <= 0) continue;
            assinsert(x >> 1, (uint8_t)d0);
            d0 = ascore;
        }
    }
over:
    ClearPenaltyBuffer();
    g.Crowdlevel = (uint16_t)(g.Crowdlevel + 0x03E8);
    g.crowdhold = 0x3C;
    g.gmclock = 0x40;
    g.gmode |= 0x40;
    if (!((uint16_t)(g.tmscore[0] - g.tmscore[1]) & 0x8000)) {
        g.Crowdlevel = 0;
        g.cheercnt = 3;
        g.cheervc = (uint16_t)(g.Vcount[0] - 0x96);
    }
    AddPenalty2(x >> 1, PenEOG);
    if (p0) AddPenalty2(x >> 1, PenNoText3);
    return;
tied:
    if (g.gsp == 3 && !g.OptPlayMode) goto over;
    EndPenaltyShotPlay(x >> 1);
    ShootoutWonBy(x >> 1, 2);
}

/* Start a pause (sflags sfpz) */
void startpause(void) { g.sflags |= sfpz; }

/* The window and COLDATA HDMA (channels 2 and 3): window 1 from left to right, the tables in bank $9D */


/* Pause for pad a / from controller 1 */
void startpause_pad(uint16_t a) { g.sfpj = a; startpause(); }

/* startpause1. pause from pad 1 */


/* Pause mode: the text map saved, the sound stopped, the scoreboard screen with the pause menu until it is
 * left, then the text map and the screen back, the pause sounds, the frame clock restarted */


/* The game loop's pad check after each frame: in the demo a button pauses or ends it (hockey_demo_read) */


/* The period length in seconds for the period length option (d0) */
uint16_t GetPeriodTime(void) { return rom16(SYM_GetPeriodTime_timetab + (uint16_t)(g.Optperlen << 1)); }

/* Once a game loop: when the clock has run out, freeze the view and end the period */
void clockcont(void)
{
    if (g.gmclock | g.gameclock[0]) return;
    freezewindow();
    clockcont_0();
}

/* Set the period length (a shootout $19, overtime of a regular season game 300) and stop the clock */
void ResetClock(void)
{
    uint16_t d0 = GetPeriodTime();
    if (g.shootoutmode) d0 = 0x19;
    else if (!((uint16_t)(g.gsp - 3) & 0x8000) && !g.OptPlayMode) d0 = 0x012C;
    g.gameclock[0] = d0;
    g.PerTimeTotal = d0;
    g.gmclock = d0;
}

/* The title's busy-wait (no RAM changes) */

/* Put both teams' players on the bench (tmap 6) */
void restoreteams(void)
{
    for (uint16_t a2 = 0; a2 <= 2; a2 += 2) {
        w16(RAM_OFF_tmap + a2, 6);
        for (int d0 = 0x32; d0 >= 0; d0 -= 2) g.tmpdst[((a2 ? 0x34 : 0) + d0) >> 1] = TMPDBENCH;
    }
}

/* The team of the controller that paused (a2: 0 home, 2 visitors); a negative sfpj is minus the side
 * whose first controller counts */
uint16_t seta2(void)
{
    uint16_t x = g.sfpj;
    if (x & 0x8000) {
        uint16_t side = (uint16_t)-x;
        for (x = 0; x < 0x0A; x += 2)
            if (r16(RAM_OFF_cont1team + x) == side) break;
        if (x >= 0x0A) return 0;
    }
    return r16(RAM_OFF_cont1team + x) == 1 ? 0 : 2;
}

/* With line changes on, the benched players of both teams get 10 energy back, up to $1000 */
void RestoreBenchEnergy(void)
{
    if (!g.OptLine) return;
    for (int a2 = 0; a2 <= 2; a2 += 2)
        for (int d0 = 0x32; d0 >= 0; d0 -= 2) {
            int i = ((a2 ? 0x34 : 0) + d0) >> 1;
            if (g.tmpdst[i] != 0xFFFE) continue;
            uint16_t e = (uint16_t)(g.tmpde[i] + 0x0A);
            g.tmpde[i] = (uint16_t)(e - 0x1000) & 0x8000 ? e : 0x1000;
        }
}

/* Pick the pause menu (a shootout: 4, or 3 before the game; the overtime period: 1; before the game: 2;
 * else ChoosePauseMenu's), a frame of sprites, both sides' colours white, then the menu */


/* The pause menu: the items shown, the pause controller's buttons (Start resumes), up / down move the
 * item (five shown from psfirst), another button runs it (its handler from PauseMenuHandlers through the
 * RAM trampoline, by menu list) */
uint16_t PauseMenuPoll(void)
{return 0;}

/* Instant replay: A / B fade out to the replay (ReplayMode, the music noted in replaymusic) and back,
 * the frame count kept */


/* The end of a pause submenu: the whole text map redrawn, A = 1 */


/* A summary list's rows shown (from listtop, listrows of them, 3 text rows each) to VRAM y, or the none
 * message when the list has `empty` entries */


/* PauseGameStats. called from PauseMenuHandlers */


/* Shootout setup from the pause menu: A / B open the shooter order (ShootoutShooters), then the rink is
 * reloaded */


/* PauseTeamRoster. called from PauseMenuHandlers */


/* Edit lines from the pause menu: A / B open the line editor (LineEditor), then the rink is reloaded */


/* PausePlayerStats. called from PauseMenuHandlers */


/* PauseScoringSummary. called from PauseMenuHandlers */


/* PausePenaltySummary. called from PauseMenuHandlers */


/* PausePlayerCards. called from PauseMenuHandlers */


/* PauseOtherScores. called from PauseMenuHandlers */


/* PausePeriodStats. called from PauseMenuHandlers */


/* PauseCrowdLevel. called from PauseMenuHandlers */


/* Defense control: A / B / left / right turn it on or off for the pause controller's team */
uint16_t PauseDefControl(uint16_t d1)
{
    if (d1 & 0x8380) {
        uint16_t a2 = seta2();
        w16(RAM_OFF_defcontrol + a2, r16(RAM_OFF_defcontrol + a2) ^ 1);
    }
    return PauseDefStore();
}

/* PauseDefStore. called from PauseDefControl, TimeoutMenu */
uint16_t PauseDefStore(void) { return PauseMenuPoll(); }

/* The longer pause menu when this side still has a timeout (clock stopped, not the intermission), else the
 * standard one; the first item shown kept inside it */
void ChoosePauseMenu(void)
{
    uint16_t x = g.sfpj;
    if (!(x & 0x8000) && g.gmclock && !g.InIntermission && r16(RAM_OFF_tmtimeouts + (r16(RAM_OFF_cont1team + x) & 2))) {
        g.pmenucount = 0x11;
        g.pmenulist = 5;
    } else {
        g.pmenucount = 0x10;
        g.pmenulist = 0;
    }
    if ((uint16_t)(g.psfirst + 5) >= g.pmenucount) g.psfirst--;
}

/* The pause controller: the pad that has it (a negative sfpj: the first pad of that side to press a
 * button takes it, the menu rebuilt), its buttons with repeat in *d1 / *d3; it is given up after a while
 * idle; in the intermission's demo the pause times out (Start). Returns once a button is down. */


/* The pause menu handlers (the item chosen, with the pad's new presses d1); A: 0 leaves the menu */


/* The pause menu's resume: A = 0 */


/* Exit game: A / B ask to be sure (AskExitGame), then the game is abandoned for the option screens
 * (Opening2) */


/* Pulse the colour of the pausing pad's side (colourbuf+$1DE or +$1FE), the other side white; both white
 * in a demo or with no side */


/* While the pause pad holds A or B: pulse its side's colour and send it to CGRAM each frame */


/* Draw the pause menu: five items of the current list from psfirst, the selected one (psitem)
 * highlighted, each with its value, centred on column $11 */


/* Erase the braces at stats page rows top and bottom (column x) */


/* Append string a4's characters from y + 1 to the pause item text in mesarea (a word at a time, its length
 * byte counted one up each) */


/* PmenuGoalieValue. called from SetupPauseScreen */


/* PmenuDefValue. called from SetupPauseScreen */


/* Append "None" to the pause item text */


/* The frame step sizes from the frames elapsed d7: timestep, impactstep (x2), velstep (x16), gravstep (x96) */
void frame_steps(uint16_t d7)
{
    g.d7 = d7;
    g.timestep = d7;
    g.impactstep = (uint16_t)(d7 << 1);
    g.velstep = (uint16_t)(d7 << 4);
    g.gravstep = (uint16_t)(d7 << 5);
    g.gravstep = (uint16_t)((uint16_t)(d7 << 6) + g.gravstep + (g.gravstep >> 15));   /* (asl's carry) */
}

/* Ask "exit game?": up / down choose (curitem 0 or 1), A / B take it, Start cancels (0); returns it */


/* Draw the exit question (game or shootout) and the No / Yes lines, the one at curitem highlighted */


/* Show the MultiPlayer 5 warning while there is one, then the pause menu again */


/* The MultiPlayer 5 warning lines: print the line's position, then string a1 centred */


/* PrintMP5Line2. called from ShowMP5Warning */


/* PrintMP5Line3. called from ShowMP5Warning */


/* PrintMP5Line4. called from ShowMP5Warning */



/* Adapted unit: logic.c */
extern unsigned char native_period_pending;
/* logic: the game's decisions (src/routines/logic). */
#include "game.h"

#define NEG(a, b) (((uint16_t)((a) - (b))) & 0x8000)   /* cmp, then bmi */
#define YPOS(o) r16(RAM_OFF_Ypos + 2 * (o))           /* (objects past the array: by address) */

#define SPFPen 361
#define SPFpuck 396
/* avdgoal's working set: p0 = where the player is, p1 = where he skates to (d0 / d1), r3 / r3+2
 * the goal's sides, r6 the goalie at that end and r6+2 its goal line, tmp0 / tmp1 the zones of
 * p0 / p1, tmp2 the number of goals on the path; y is the 65816's Y (a goal side value, not an
 * object, on one path: Xpos,y then reads past the array) */
typedef struct { uint16_t p0x, p0y, p1x, p1y, r3a, r3b, r6, r6b, tmp0, tmp1, tmp2, d0, d1, y; } Avd;
static uint16_t logic_asspuckc_chkdir(int o, uint16_t d0);

/* (FaceoffPads: a pad of the team (padside low byte side) whose side was moved off ($80xx) comes
 * back when the team has fewer pads on its side than skaters on the ice, counted against the
 * home team's pads (for both teams), from padsitnext on) */
static void logic_fp_side(int t, uint16_t side, uint16_t xlo, uint16_t xhi)
{
    if (g.teampads[t] < 4) return;
    uint16_t cnt = 0, n = 0;
    for (uint16_t x = xhi; ; x = (uint16_t)(x - 2)) {
        uint16_t p = r16(RAM_OFF_position + x);
        if (p && !(p & 0x8000)) cnt++;
        if (x == xlo) break;
    }
    for (int x = 8; x >= 0; x -= 2) if (r16(RAM_OFF_padside + x) == side) n++;
    if (n >= cnt || n == g.teampads[0]) return;
    uint16_t y = g.padsitnext[t];
    for (;;) {
        y = (uint16_t)(y + 2);
        if (y == 0xA) y = 0;
        uint16_t ps = r16(RAM_OFF_padside + y);
        if (!(ps & 0x8000) || (ps & 0xFF) == 0x80 || (ps & 0xFF) != side) continue;
        w16(RAM_OFF_padside + y, side);
        w16(RAM_OFF_cont1team + y, (uint16_t)((side + 2) >> 1));
        return;
    }
}

/* (FaceoffPads: each pad of the team in turn from the one after fopadfirst gets a player
 * (findpc, run with the pad's index as the player); fopadfirst = the first) */
static void logic_fp_pads(int t, uint16_t side, int a3)
{
    if (!g.teampads[t]) return;
    uint16_t x = (uint16_t)(g.fopadfirst[t] - 2);
    g.fopadfirst[t] = 0xFFFF;
    if (x & 0x8000) x = 8;
    for (int p0 = 5; p0; p0--) {
        if (r16(RAM_OFF_padside + x) == side) {
            if (g.fopadfirst[t] & 0x8000) g.fopadfirst[t] = x;
            findpc(x >> 1, x, a3);
        }
        x = (uint16_t)(x - 2);
        if (x & 0x8000) x = 8;
    }
}

/* (assdumpin's lob: aimed at the target's spot spread at random (more for a worse passer), its
 * speed from the distance (at least $10, a goalie $20, at most $60), lifted and spun; the carrier
 * (g.curobj) lets go of it and swings) */
static void logic_dumpin_lob(int o, int a3)
{
    uint16_t d4 = (uint16_t)((uint16_t)(0xF - g.passacc[o]) << 1);
    uint16_t y = g.dumpintarget;
    uint16_t d0 = (uint16_t)(randomas((uint16_t)(rom16(SYM_assdumpin_6 + y) + d4)) + rom16(SYM_assdumpin_8 + y) - g.Xpos[14]);
    uint16_t d1 = (uint16_t)(randomas((uint16_t)(rom16(SYM_assdumpin_7 + y) + d4)) + rom16(SYM_assdumpin_ytab + y) - g.pucky[0]);
    uint16_t d2 = ApproxLength(d1, d0);
    uint16_t a = DivX8U((uint16_t)(d2 << 4), 0x78);
    if (a >= 0x60) a = 0x60;
    uint16_t lo = r16(RAM_OFF_position + g.curobj) ? 0x10 : 0x20;
    if (a < lo) a = lo;
    uint16_t d3 = a;
    g.puckvx[0] = (int16_t)(Div32S(Mul16x8XS(d0, d3), d2) << 8);
    g.puckvy[0] = (int16_t)(Div32S(Mul16x8XS(d1, d3), d2) << 8);
    g.puckvz = (int16_t)(randomd0A((uint16_t)(0x3C0 - d4)) + 0x10E0);
    puckflip(d0);
    int x = g.curobj >> 1;
    g.dumpinplayer = 0xFFFF;
    g.puckc = -1;
    w16(RAM_OFF_nopuck + g.curobj, 0x1E);
    g.lastplayer[0] = g.curobj >> 1;
    dopass_swing(x, a3);
}

/* (Div32S's carry, which assgoalie adds in after it: by the divide's path; the long loops leave
 * bit 0 of r0 as it was, the 8-bit one bit 8, the hardware divider the carry it came with) */
static int logic_div32u_carry(uint32_t n, uint16_t d, uint16_t r0, int cin)
{
    unsigned b3 = n >> 24, b2 = n >> 16 & 0xFF, b1 = n >> 8 & 0xFF, dh = d >> 8, dl = d & 0xFF;
    if (b3) return b3 >= dh ? 1 : r0 & 1;
    if (!dh) return b2 ? b2 >= dl : cin;
    if (!b2) return b1 >= dh ? r0 >> 8 & 1 : 0;
    return b2 < dh ? r0 >> 8 & 1 : r0 & 1;
}

/* (assgoalie: the carry Div32S leaves for n / d; a negative divisor or dividend is turned positive
 * first, and a quotient of 0 from that gives 1) */
static int logic_div32s_carry(uint32_t n, uint16_t d, uint16_t r0, int cin)
{
    if (d & 0x8000) {
        d = (uint16_t)-d;
        if (!(n & 0x80000000u)) return Div32U(n, d) == 0;
        return logic_div32u_carry((uint32_t)-(int32_t)n, d, r0, 0);
    }
    if (n & 0x80000000u) return Div32U((uint32_t)-(int32_t)n, d) == 0;
    return logic_div32u_carry(n, d, r0, cin);
}

static uint16_t logic_abs16(uint16_t v) { return v & 0x8000 ? (uint16_t)-v : v; }

/* (assgoalie's .49: a goalie between the goal lines clamps the aim's y to the crease ($FEFD-$103;
 * x 0 with the puck); then y made relative to the goal line d3) */
static void logic_ag_clamp(int o, uint16_t *d0, uint16_t *d1, uint16_t d3)
{
    if (NEG(g.Ypos[o], 0x108) && !NEG(g.Ypos[o], 0xFEF8)) {
        if (2 * o == g.puckc) *d0 = 0;
        if (!NEG(*d1, 0x103)) *d1 = 0x103;
        if (NEG(*d1, 0xFEFD)) *d1 = 0xFEFD;
    }
    *d1 = (uint16_t)(*d1 - d3);
}

/* (assgoalie's lead of the puck by half its velocity's high byte again: r3 + r3 / 2 + bit 0) */
static uint16_t logic_ag_lead(uint16_t r3) { return (uint16_t)((uint16_t)((int16_t)r3 >> 1) + r3 + (r3 & 1)); }

/* (assdefo / asswingd / assdefd's start, as asswingo's: on offense the carrier gets asspuckc ($11)
 * on top and the other team's puck makes it assignment def, on defense his own team's does; the
 * clock stopped: donothing; check4bench; a human is left alone; the first time, the timers reset.
 * Nonzero: go on.) */
static int logic_ass_start(int o, int a3, uint8_t def, int offense)
{
    uint16_t pc = (uint16_t)g.puckc;
    if (offense && 2 * o == g.puckc) { assinsert(o, apuckc); return 0; }
    if (!(pc & 0x8000) && (g.pfteam[o] == r16(RAM_OFF_pfteam + pc)) != offense) { assreplace(o, def); return 0; }
    if (g.gmclock) { donothing(o, a3); return 0; }
    if (check4bench(o)) return 0;
    if (!(g.playerpad[o] & 0x8000)) return 0;
    if (g.pflags[o] & pfna) {
        g.pflags[o] &= 0xFFFD;
        g.temp1[o] = 0;
        g.temp2[o] = 0;
        g.temp2b[o] = 8;
    }
    return 1;
}

/* (temp1 -= d7; when it runs out, plus add, at least 0; nonzero then) */
static int logic_ass_timer(int o, uint16_t add)
{
    uint16_t t = (uint16_t)(g.temp1[o] - g.d7);
    g.temp1[o] = (int16_t)t;
    if (!(t & 0x8000)) return 0;
    t = (uint16_t)(t + add);
    g.temp1[o] = (int16_t)(t & 0x8000 ? 0 : t);
    return 1;
}

/* (assbench's .8: the new position (newpos) and its assignment; the requests cleared) */
static void logic_bench_pos(int o)
{
    g.position[o] = g.newpos[o];
    Setplass(o);
    g.newpnum[o] = -1;
    g.newpos[o] = -1;
}

/* (asspenalty / assepen: from team a2's padsitnext on, round robin, the next pad moved off it for a
 * penalty (high byte set) whose team is a2; it goes back to the team (padside, cont1team); the
 * original loops for ever when there is none) */
static uint16_t logic_pad_back(uint16_t a2)
{
    uint16_t y = r16(RAM_OFF_padsitnext + a2), s;
    for (;;) {
        y += 2;
        if (y == 0xA) y = 0;
        s = r16(RAM_OFF_padside + y);
        if (!(s & 0x8000)) continue;
        s &= 0xFF;
        if (s == a2) break;
    }
    w16(RAM_OFF_padside + y, s);
    w16(RAM_OFF_cont1team + y, (uint16_t)((s + 2) >> 1));
    return y;
}

/* (asspenalty's .9: with 4 pads or more on team a2 and as many skaters left or fewer, a pad sits
 * out (from padsitnext on; with 3 skaters first one comes back): its player loses it; then
 * player o, still with a pad, passes it to a teammate) */
static void logic_pen_pads(int o, uint16_t a2)
{
    uint16_t d1 = r16(RAM_OFF_teampads + a2);
    if (d1 >= 4) {
        uint16_t x = r16(RAM_OFF_tmsort + a2), n = 0;
        for (int k = 0; k < 6; k++, x += 2) {
            uint16_t p = r16(RAM_OFF_position + x);
            if (!(p & 0x8000) && p) n++;
        }
        if (n <= d1) {
            if (n == 3) logic_pad_back(a2);
            uint16_t y = r16(RAM_OFF_padsitnext + a2);
            while (r16(RAM_OFF_padside + y) != a2) {
                y += 2;
                if (y == 0xA) y = 0;
            }
            w16(RAM_OFF_padside + y, a2 | 0xFF00);
            w16(RAM_OFF_cont1team + y, 0);
            uint16_t ny = (uint16_t)(y + 2);
            if (ny == 0xA) ny = 0;
            w16(RAM_OFF_padsitnext + a2, ny);
            uint16_t px = r16(RAM_OFF_c1playernum + y);
            w16(RAM_OFF_c1playernum + y, 0xFFFF);
            w16(RAM_OFF_playerpad + px, 0xFFFF);
        }
    }
    o = g.curobj >> 1;
    if (!(g.playerpad[o] & 0x8000)) PassPadToTeammate(o, g.playerpad[o]);
}

static uint16_t logic_avd_xpos(uint16_t y) { return m16((SYM_avdgoal & 0xFF0000) + RAM_OFF_Xpos + y); }

/* (.27 for a skater, .48 for a goalie: lim is $2C or $24) */
static void logic_avd_zones(Avd *s, uint16_t rx, uint16_t ry, uint16_t lim)
{
    s->r3a = rx; s->r3b = ry;
    s->tmp0 = s->tmp1 = 0;
    uint16_t x = s->p0y, y = s->p1y;
    if (!NEG(x, s->r3a)) goto l4;
    s->tmp0 = 8;
    if (!NEG(y, s->r3a)) goto l5;
    return;
l2: if (NEG(y, s->r3b)) goto l6;
    s->tmp1 = 2;
    goto l6;
l3: if (NEG(y, lim)) goto l7;
    s->tmp1 |= 4;
    goto l7;
l4: if (!NEG(y, s->r3a)) goto l5;
    s->tmp1 = 8;
l5: if (NEG(x, s->r3b)) goto l2;
    s->tmp0 = 2;
    if (!NEG(y, s->r3b)) return;
l6: x = s->p0x; y = s->p1x;
    if (NEG(x, lim)) goto l3;
    s->tmp0 |= 4;
    if (!NEG(y, lim)) return;
l7: if (!NEG(x, (uint16_t)-lim)) goto l2x;
    s->tmp0 |= 0x10;
    if (NEG(y, (uint16_t)-lim)) return;
    s->tmp2++;
    return;
l2x:if (!NEG(y, (uint16_t)-lim)) { s->tmp2++; return; }
    s->tmp1 |= 0x10;
    s->tmp2++;
}

/* (the skater's cases: .t2x when tmp1 = 0, else the table .26 by tmp0) */
static void logic_avd_skater(Avd *s)
{
    uint16_t pushed;
    if (s->tmp1) {
        switch (s->tmp0) {
        case 0: goto l7;
        case 2: goto l11;
        case 4: goto l18;
        case 6: goto l15;
        case 8: goto l21;
        case 12: goto l19;
        case 16: goto l24;
        case 18: goto l25;
        case 24: goto l22;
        default: return;                                 /* (a zero table entry: never taken) */
        }
    }
    if (!NEG(s->p0y, 0xFEF8)) goto t1xx;
    if (NEG(s->p1y, 0xFEF8)) return;
    goto l8;
t1xx:
    if (NEG(s->p1y, 0xFEF8)) goto l5;
    s->y = s->r6;
    if (s->y & 0x8000) return;
    if (NEG(s->p0x, s->p1x)) goto l4;
    if (NEG(s->p0x, logic_avd_xpos(s->y))) return;
    s->d1 = s->r3b;
    return;
l4: if (!NEG(s->p0x, logic_avd_xpos(s->y))) return;
    s->d1 = s->r3b;
    return;
l5: s->d1 = s->r3b;
    goto l10;
l6: s->d0 = 0xFFCA;
    return;
l7: if (!NEG(s->p0y, 0xFEF8)) goto l9;
l8: if (NEG(s->p0x, 0xFFCB)) goto l6;
    if (!NEG(s->p0x, 0x36)) goto l17;
    s->d1 = s->r3a;
    goto l12;
l9: if (!NEG(s->p1y, 0xFEF8)) goto t1xxx;
    s->d1 = s->r6b;
    s->y = s->r6;
    if (s->y & 0x8000) goto l12;
    if (NEG(s->p0x, logic_avd_xpos(s->y))) goto l6;
    goto l17;
t1xxx:
    s->y = s->r6;
    if (s->y & 0x8000) return;
l10:pushed = (uint16_t)(s->p1x - logic_avd_xpos(s->y));
    if (!(((uint16_t)(s->p0x - s->p1x) ^ pushed) & 0x8000)) return;
    if (!NEG(s->p0x, logic_avd_xpos(s->y))) goto l17;
    goto l23;
l11:s->d1 = s->r3b;
    if (s->tmp1 & 8) return;
l12:if (!(s->p1x & 0x8000)) {
        if (!NEG(s->p1x, 0x36)) return;
        s->d0 = 0x36;
        return;
    }
    if (NEG(s->p1x, 0xFFCB)) return;
    s->d0 = 0xFFCA;
    return;
l15:if (s->tmp1 != 0x10) goto l17;
l16:s->d1 = s->r3b;
    return;
l17:s->d0 = 0x36;
    return;
l18:s->d0 = 0x36;
    if (!(s->tmp1 & 0xA)) goto l16;
    return;
l19:if (s->tmp1 != 0x10) goto l17;
l20:s->d1 = s->r3a;
    return;
l21:s->d1 = s->r3a;
    if (s->tmp1 & 2) goto l12;
    return;
l22:if (s->tmp1 == 4) goto l20;
l23:s->d0 = 0xFFCA;
    return;
l24:s->d0 = 0xFFCA;
    if (!(s->tmp1 & 0xA)) goto l16;
    return;
l25:if (s->tmp1 == 4) goto l16;
    s->d0 = 0xFFCA;
}

/* (the goalie's cases: .t3 when tmp1 = 0, else the table .47 by tmp0) */
static void logic_avd_goalie(Avd *s)
{
    if (s->tmp1) {
        switch (s->tmp0) {
        case 0: goto l30;
        case 2: goto l34;
        case 4: goto l40;
        case 6: goto l37;
        case 8: goto l43;
        case 12: goto l41;
        case 16: goto l45;
        case 18: goto l46;
        case 24: goto l44;
        default: return;                                 /* (a zero table entry: never taken) */
        }
    }
    if (!NEG(s->p0y, 0xFEF8)) {
        if (!NEG(s->p1y, 0xFEF8)) return;
        goto l33;
    }
    if (NEG(s->p1y, 0xFEF8)) return;
    goto l31;
l29:s->d0 = 0xFFDA;
    return;
l30:if (!NEG(s->p0y, 0xFEF8)) goto l32;
l31:if (NEG(s->p0x, 0xFFDB)) goto l29;
    if (!NEG(s->p0x, 0x26)) goto l39;
    s->d1 = s->r3a;
    goto l35;
l32:if (s->tmp1 & 2) return;
l33:s->d1 = s->r3b;
    goto l35;
l34:s->d1 = s->r3b;
    if (s->tmp1 & 8) return;
l35:if (!(s->p1x & 0x8000)) {
        if (!NEG(s->p1x, 0x26)) return;
        s->d0 = 0x26;
        return;
    }
    if (NEG(s->p1x, 0xFFDB)) return;
    s->d0 = 0xFFDA;
    return;
l37:if (s->tmp1 != 0x10) goto l39;
l38:s->d1 = s->r3b;
    return;
l39:s->d0 = 0x26;
    return;
l40:s->d0 = 0x26;
    if (!(s->tmp1 & 0xA)) goto l38;
    return;
l41:if (s->tmp1 != 0x10) goto l39;
l42:s->d1 = s->r3a;
    return;
l43:s->d1 = s->r3a;
    if (s->tmp1 & 2) goto l35;
    return;
l44:if (s->tmp1 == 4) goto l42;
    s->d0 = 0xFFDA;
    return;
l45:s->d0 = 0xFFDA;
    if (!(s->tmp1 & 0xA)) goto l38;
    return;
l46:if (s->tmp1 == 4) goto l38;
    s->d0 = 0xFFDA;
}

/* (a path crossing the top goal: mirrored onto the bottom one) */
static void logic_avd_mirror(Avd *s)
{
    uint16_t t = s->r3a; s->r3a = s->r3b; s->r3b = t;
    s->y = s->r3a;
    s->p0y = (uint16_t)-s->p0y;
    s->p1y = (uint16_t)-s->p1y;
    if (s->tmp0 & 0xA) s->tmp0 ^= 0xA;
    if (s->tmp1 & 0xA) s->tmp1 ^= 0xA;
}

/* (skateto's avoidance routine, a0: run through the RAM trampoline jmlvector, which is set) */
static uint16_t logic_skate_avoid(int o, uint32_t a0, uint16_t d0)
{
    w16(RAM_OFF_jmlvector + 1, (uint16_t)a0);
    w16(RAM_OFF_jmlvector + 2, (uint16_t)(a0 >> 8));
    switch (a0 & 0xFFFFFF) {
    case SYM_EvadePC: return EvadePC(o, d0);
    case SYM_rtss: return d0;
    case SYM_assbreakaway_nocallback: return d0;
    case SYM_asspuckc_chkdir: return logic_asspuckc_chkdir(o, d0);
    }
    w16(RAM_OFF_d0, d0);                                  /* (a routine not ported yet, through the trampoline) */
    if (call_long_other) call_long_other(RAM_OFF_jmlvector);   /* ($00:1D59, in RAM) */
    return r16(RAM_OFF_d0);
}

/* (asswingo / asscentero: a new spot from the table row d2 (x, x spread, y, y spread) in temp3 /
 * temp4, unless the row is the same as last time and the random word is not small) */
static void logic_off_spot(int o, uint32_t tab, uint16_t d2, uint16_t seed)
{
    if (d2 == (uint16_t)g.temp5[o] && seed >= 0x200) return;
    g.temp5[o] = (int16_t)d2;
    g.temp3[o] = (int16_t)(randomas(m16(tab + d2 + 2)) + m16(tab + d2));
    g.temp4[o] = (int16_t)(randomas(m16(tab + d2 + 6)) + m16(tab + d2 + 4));
}

/* (asswingo / asscentero: d2 = the zone of puck y d0 (lead d3) seen from the player's goal: 0 back,
 * 8 mid, 16 past the blue line (unless offside), 24 past the goal line) */
static uint16_t logic_off_zone(uint16_t a2, uint16_t d0, uint16_t d3)
{
    if (NEG(d3, 0xFFA8)) return 0;
    if (NEG(d0, 0x58) || (r16(RAM_OFF_tmflags + a2) & tmfoside)) return 8;
    if (NEG(d3, 0x108)) return 16;
    return 0x18;
}

/* (asswingo / asscentero / asscenterd's start: on offense the carrier gets asspuckc ($11) on top
 * and the other team's puck makes it assignment def, on defense his own team's does; the clock
 * stopped: donothing; then check4bench; a human is left alone; the first time, the timers (and
 * with spots the last spot row) reset.
 * Nonzero: go on.) */
static int logic_asswingo_start(int o, int a3, uint8_t def, int carrier, int spots)
{
    uint16_t pc = (uint16_t)g.puckc;
    if (carrier && 2 * o == g.puckc) { assinsert(o, apuckc); return 0; }
    if (!(pc & 0x8000) && (g.pfteam[o] == r16(RAM_OFF_pfteam + pc)) != carrier) { assreplace(o, def); return 0; }
    if (g.gmclock) { donothing(o, a3); return 0; }
    if (check4bench(o)) return 0;
    if (!(g.playerpad[o] & 0x8000)) return 0;
    if (g.pflags[o] & pfna) {
        g.pflags[o] &= 0xFFFD;
        if (spots) g.temp5[o] = -1;
        g.temp1[o] = 0;
        g.temp2[o] = 0;
        g.temp2b[o] = 8;
    }
    return 1;
}

/* (assbreakaway's .9: the next point of the path (x signed by its side), the distance for the one
 * after) */
static void logic_sopath_next(void)
{
    uint32_t t = SYM_assbreakaway_10 + (uint16_t)(g.sopathpoint * 6);
    uint16_t d0 = m16(t);
    if (g.sopathside & 0x8000) d0 = (uint16_t)-d0;
    g.sopathx = d0;
    g.sopathy = m16(t + 2);
    g.sopathnext = m16(t + 4);
    g.sopathpoint++;
}

/* (assbreakaway's .11 / .4x: the side to go in on, at random or by his stick hand, signed by his
 * goal; close in (d0, his distance from his own end, past $2C) the path starts at its third point,
 * straight in when he is near the middle. The second roll is left in d0, which the caller compares
 * next.) */
static void logic_sopath_start(int o, uint16_t *d0)
{
    uint16_t a;
    if (NEG(*d0, 0x2C)) {
        if (RandomWord() & 0xC0) a = g.attribute[o] & 0x0800 ? 0x2D : 0xFFD3;
        else {
            *d0 = RandomWord() & 0xF0;
            a = ((uint16_t)(0x7F - *d0) & 0x8000) ? 0xFFD3 : 0x2D;
        }
        if (!g.pfgoal[o]) a = (uint16_t)-a;
        g.sopathside = a;
        g.sopathx = a;
        g.sopathy = 0x28;
        g.sopathnext = 0x1E;
        return;
    }
    uint16_t px = (uint16_t)g.Xpos[o];
    if (!NEG(px, 0x20) || NEG(px, 0xFFE0)) {
        g.sopathside = px;
        g.sopathx = 0;
    } else {
        if (RandomWord() & 0xC0) a = g.attribute[o] & 0x0800 ? 0x2C : 0xFFD4;
        else {
            *d0 = RandomWord() & 0xF0;
            a = ((uint16_t)(0x7F - *d0) & 0x8000) ? 0xFFD4 : 0x2C;
        }
        if (!g.pfgoal[o]) a = (uint16_t)-a;
        g.sopathside = a;
        g.sopathx = a;
    }
    g.sopathpoint = 2;
    g.sopathy = 0x97;
    g.sopathnext = 0x86;
}

/* (Endfaceoff's .13: the player of team y0's six in position p, -1 for none) */
static uint16_t logic_fo_find(uint16_t p, uint16_t y)
{
    for (int n = 6; n; n--, y = (uint16_t)(y + 2))
        if (p == r16(RAM_OFF_position + y)) return y;
    return 0xFFFF;
}

/* (ReturnGoalies' .1: team a2's pulled goalie back, unless a pad is on the team: then CPgoalie
 * with the faceoff spot's y) */
static void logic_return_goalie(uint16_t a2, uint16_t a1)
{
    uint16_t t = r16(RAM_OFF_tmgoalie + a2);
    if (!(t & 0x8000)) return;
    t &= 0xFF;
    if (t >= 0xA) return;
    w16(RAM_OFF_tmgoalie + a2, t);
    if (r16(RAM_OFF_teampads + a2)) return;
    CPgoalie(a2, a1, g.foy);
}

/* (ChkGoalies' .1: team a2 with the puck pulls its goalie on a delayed penalty, or a computer
 * team by CPgoalie) */
static void logic_chk_goalie(uint16_t a2, uint16_t a1)
{
    if (r16(RAM_OFF_tmgoalie + a2) & 0x8000) return;
    uint16_t x = r16(RAM_OFF_tmsort + a2), y = (uint16_t)g.puckc;
    if (y & 0x8000) return;
    if (r16(RAM_OFF_pfteam + y) != r16(RAM_OFF_pfteam + x)) return;
    if (g.gmode & 8) {
        w16(RAM_OFF_tmgoalie + a2, r16(RAM_OFF_tmgoalie + a2) | 0xFF00);
        setpersonel(a2);
        return;
    }
    if (r16(RAM_OFF_teampads + a2)) return;
    CPgoalie(a2, a1, (uint16_t)g.pucky[0]);
}

/* (pucknorm_move's .16: where and in how many frames the puck crosses the goal line d4 (the entry
 * at y of puckcross: x clamped to the sidelines, frames; $FFFF frames when it moves away or
 * not at all); returns d0 as left) */
static uint16_t logic_puck_cross(uint16_t d4, uint16_t y)
{
    uint16_t d0 = (uint16_t)(d4 - g.pucky[0]), vy = (uint16_t)g.puckvy[0];
    if (!vy || ((vy ^ d0) & 0x8000)) {
        w16(RAM_OFF_puckcross + 2 + y, 0xFFFF);
        return d0;
    }
    uint16_t q = Div32S((uint32_t)((int32_t)(int16_t)d0 << 12), vy);
    w16(RAM_OFF_puckcross + 2 + y, q);
    cf = q >> 12 & 1;                                     /* (the last asl's carry, kept by a zero product) */
    uint16_t hi = (uint16_t)(Mul16XS((uint16_t)(q << 4), (uint16_t)g.puckvx[0]) >> 16);
    d0 = (uint16_t)(hi + g.Xpos[14] + cf);                /* (adc: the multiply's carry) */
    if (!NEG(d0, sideline)) d0 = sideline;
    if (NEG(d0, 0xFF78)) d0 = 0xFF78;
    w16(RAM_OFF_puckcross + y, d0);
    return d0;
}

/* (asspuckc's .chkdir, a skateto callback: when an opponent (led by his velocity) will be within
 * $15 of where the puck goes (threat counted), the direction away from him, turned a step at
 * random when that is right behind player o; otherwise d0's low byte as it was) */
static uint16_t logic_asspuckc_chkdir(int o, uint16_t d0)
{
    d0 = (uint16_t)(int8_t)d0;
    uint16_t d2 = (uint16_t)((uint16_t)(int8_t)((uint16_t)g.Xvel[o] >> 8) + g.Xpos[14]);
    uint16_t d3 = (uint16_t)((uint16_t)(int8_t)((uint16_t)g.Yvel[o] >> 8) + g.pucky[0]);
    g.threat = 0;
    uint16_t y = 2 * o >= 0xC ? 0 : 0xC;
    for (int d4 = 5; d4 >= 0; d4--, y += 2) {
        uint16_t t = (uint16_t)((uint16_t)(int8_t)(r16(RAM_OFF_Xvel + y) >> 8) + r16(RAM_OFF_Xpos + y) - d2);
        if (NEG(t, 0xFFEB) || !NEG(t, 0x15)) continue;
        t = (uint16_t)((uint16_t)(int8_t)(r16(RAM_OFF_Yvel + y) >> 8) + r16(RAM_OFF_Ypos + y) - d3);
        if (NEG(t, 0xFFEB) || !NEG(t, 0x15)) continue;
        g.threat++;
        d0 = vtoa((uint16_t)(g.Xpos[o] - r16(RAM_OFF_Xpos + y)), (uint16_t)(g.Ypos[o] - r16(RAM_OFF_Ypos + y)));
        if ((g.facedir[o] ^ 4) == d0) d0 = (uint16_t)((g.seed[1] & 1) + d0) & 7;
    }
    return d0;
}

/* (puckfaceoff2: a player's faceoff spot, d1 his position: from the table .19 (by how many his team
 * has on the ice; the penalty shot's .20) into the offsets .21, his end's way round; the skaters'
 * near the faceoff spot pulled toward the middle) */
static void logic_fo_spot(int o, uint16_t d1, uint16_t *px, uint16_t *py)
{
    uint16_t d4 = r16(RAM_OFF_tmap + (g.pfteam[o] ? 2 : 0));
    d4 = (uint16_t)((uint16_t)(6 - d4) << 3);
    uint32_t a1 = (SYM_puckfaceoff2_19 & 0xFF0000) | (uint16_t)(SYM_puckfaceoff2_19 + d4);
    if (g.penshot) a1 = SYM_puckfaceoff2_20;
    d4 = (uint16_t)((m8((a1 + d1) & 0xFFFFFF)) << 2);
    uint16_t d0 = m16(SYM_puckfaceoff2_21 + d4);
    d1 = m16(SYM_puckfaceoff2_21 + d4 + 2);
    if (!g.pfgoal[o]) { d0 = (uint16_t)-d0; d1 = (uint16_t)-d1; }
    if (g.position[o]) {
        if (NEG(d4, 9)) {
            if ((g.fox ^ d0) & 0x8000) {
                uint16_t t = g.foy >> 3;
                if (t & 0x1000) t |= 0xE000;
                d1 = (uint16_t)(-t + d1);
            }
            uint16_t d3 = g.fox >> 2;
            if (d3 & 0x2000) d3 |= 0xC000;
            d0 = (uint16_t)(d0 - d3);
        }
        d0 = (uint16_t)(d0 + g.fox);
        d1 = (uint16_t)(d1 + g.foy);
    }
    *px = d0; *py = d1;
}

/* (puckfaceoff2: every pad of team t but the one kept (keep) moved off it) */
static void logic_pads_off(uint16_t t, uint16_t keep)
{
    for (int x = 8; x >= 0; x -= 2) {
        uint16_t s = r16(RAM_OFF_padside + x);
        if (s != t || x == keep) continue;
        w16(RAM_OFF_padside + x, s | 0x8000);
        w16(RAM_OFF_cont1team + x, 0);
    }
}

/* (puckfaceoff's .4: the computer picks team a2's line (a1 the other), puts it on, the scoreboard) */
static void logic_fo_compline(uint16_t a2, uint16_t a1)
{
    CompLine(a2, a1);
    setpersonel(a2);
    printscores1();
}

/* (puckfaceoff's .1: with line changes on and no pad on team d0 (1 home, 2 visitors), logic_fo_compline) */
static void logic_fo_line(uint16_t a2, uint16_t a1, uint16_t d0)
{
    if (!g.OptLine) return;
    for (int k = 0; k < 5; k++) if (d0 == r16(RAM_OFF_cont1team + 2 * k)) return;
    logic_fo_compline(a2, a1);
}

/* (puckfaceoff's .5 / .6: automatic changes: the computer's line for team a2; else player p (an
 * object * 2) opens his team's box, and when it is open its timer (home temp1 / temp3 of the puck
 * a3 $258, visitors temp2 / temp4 $168) starts with him as its owner) */
static void logic_fo_pad_line(uint16_t a2, uint16_t a1, uint16_t p, int a3)
{
    if (g.OptLine == 2) { logic_fo_compline(a2, a1); return; }
    w16(RAM_OFF_lcpad + (r16(RAM_OFF_pfteam + p) ? 2 : 0), 0xFFFF);
    SetLCmode(p >> 1);
    if (!(r16(RAM_OFF_tmflags + (r16(RAM_OFF_pfteam + p) ? 2 : 0)) & 8)) return;
    if (r16(RAM_OFF_pfteam + p)) {
        g.temp2[a3] = 0x168;
        g.temp4[a3] = (int16_t)(p >> 1);
    } else {
        g.temp1[a3] = 0x258;
        g.temp3[a3] = (int16_t)(p >> 1);
    }
}

/* (puckfaceoff's .10-.12: the player of the first pad of team a2 (c1playernum by padside)) */
static uint16_t logic_fo_pad_player(uint16_t a2)
{
    uint16_t y = 0xFFFF;
    for (uint16_t k = 0; k < 0xA; k += 2)
        if (r16(RAM_OFF_padside + k) == a2) { y = k; break; }
    return r16(RAM_OFF_c1playernum + y);
}

/* (puckfaceoff's .t1xxxxxxx: the line change box timer of the puck a3 at d0 (0: temp1 / temp3 for
 * the home team, $20: temp2 / temp4 for the visitors): its owner's box closed meanwhile: the timer
 * stopped and the box drawn again; run out: the box still open makes his choice row 0 (lcfound) and
 * draws it again) */
static void logic_fo_box_timer(int a3, uint16_t d0)
{
    uint16_t y = (uint16_t)(2 * a3 + d0);
    uint16_t t = r16(RAM_OFF_temp1 + y);
    if (t & 0x8000) return;
    uint16_t d1 = (uint16_t)(r16(RAM_OFF_temp3 + y) << 1);
    uint16_t a2 = r16(RAM_OFF_pfteam + d1) ? 2 : 0;
    if (!(r16(RAM_OFF_tmflags + a2) & 8)) {
        w16(RAM_OFF_temp1 + y, t | 0xFF00);
        SetLCmode2(a2);
        return;
    }
    t = (uint16_t)(t - g.d7);
    w16(RAM_OFF_temp1 + y, t);
    if (!(t & 0x8000)) return;
    if (!(r16(RAM_OFF_tmflags + a2) & 8)) return;
    lcfound(a2, d1 >> 1, 0);
    SetLCmode2(loadTeamStruct(d1 >> 1));
}

/* (dopass_count / its tail: the pass's speed d5 (spread by the passer's accuracy) along d2 / d3 over
 * the distance d4, the target, the waits, the pad) */
static void logic_pass_launch(uint16_t a0, uint16_t a2, uint16_t d2, uint16_t d3, uint16_t d4, uint16_t d5, uint16_t d6, int a3)
{
    g.passspeed = d5;
    int x = g.curobj >> 1;
    d5 = (uint16_t)(randomas((uint16_t)(0x10 - g.passacc[x])) + d5);
    g.puckvx[0] = (int16_t)(Div32S(Mul16x8XS(d2, d5), d4) << 8);
    g.puckvy[0] = (int16_t)(Div32S(Mul16x8XS(d3, d5), d4) << 8);
    g.passtargetx = (uint16_t)(d2 + g.Xpos[14]);
    g.passtargety = (uint16_t)(d3 + g.pucky[0]);
    g.puckvz = (int16_t)(d4 << 3);
    g.nopuck[14] = 0xA;
    w16(RAM_OFF_passwait + a0, (uint16_t)(d6 + 6));
    g.nopuck[x] = d6;
    w16(RAM_OFF_passpad + a2, g.playerpad[x]);
    if (g.position[x] || (g.playerpad[x] & 0x8000)) return;
    g.Xvel[x] = 0;
    g.Yvel[x] = 0;
    uint16_t d4p = g.playerpad[x];
    AssignPadIfFree(g.passReceiverPlayerNum, d4p);
    if (g.playerpad[x] & 0x8000) return;
    findpc(x, d4p, a3);
}

/* (doinput's .13: a goalie skates unless his flags say he is out of his crease, not covering) */
static void logic_goalie_input(int o, uint16_t d0, int a3)
{
    if (!(g.goalieflags[o] & 1) && (g.goalieflags[o] & 2)) return;
    doplayeracc(o, d0, a3);
}

/* (doinput's .17: the pad d4 takes its team's goalie, with manual goalies) */
static void logic_take_goalie(int o, uint16_t d4)
{
    if (!r16(RAM_OFF_goaliemode1 + (NEG(2 * o, 0xC) ? 0 : 2))) return;
    PadTakeGoalie(d4);
}

/* (doinput's .22: a locked player (or the pass receiver) can only change player, take the goalie,
 * or with A give the pad to a free computer teammate the pass goes to, asking for a one-timer) */
static void logic_locked_input(int o, uint16_t d1, uint16_t d4, int a3)
{
    if (2 * o == g.puckc) return;
    if (d1 & 0x8000) { findpc(o, d4, a3); return; }
    if (d1 & 0x0040) { logic_take_goalie(o, d4); return; }
    if (!(d1 & 0x0080)) return;
    uint16_t y = g.passReceiverPlayerNum;
    if (y & 0x8000) return;
    if ((r16(RAM_OFF_pflags + y) & 0x1000) | r16(RAM_OFF_pfalock + y)) return;
    if (!(r16(RAM_OFF_playerpad + y) & 0x8000)) return;
    if (r16(RAM_OFF_pfteam + y) != g.pfteam[o]) return;
    g.onetimerreq++;
    AssignPadPlayer(y, d4);
}

/* arithmetic shift right by 4, at least 1 away from 0 (checkwindow's step toward the target) */
static uint16_t logic_view_step(uint16_t a)
{
    a = (uint16_t)(a >> 4 | (a & 0x8000 ? 0xF000 : 0));
    return a ? a : 1;
}

/* a - step, at least 0 (the count downs by timestep and impactstep) */
static uint16_t logic_count_down(uint16_t a, uint16_t step)
{
    a = (uint16_t)(a - step);
    return a & 0x8000 ? 0 : a;
}

/* (the jsl jmlvector of updateplayers: assignment addr, an asstab entry, for object o of team a2;
 * a3 = o) */
static void logic_run_assignment(uint32_t addr, int o, uint16_t a2)
{
    switch (addr) {
    case SYM_rtss: rtss(); break;
    case SYM_assdefo: assdefo(o, a2, o); break;
    case SYM_assdefd: assdefd(o, a2, o); break;
    case SYM_asswingd: asswingd(o, a2, o); break;
    case SYM_asswingo: asswingo(o, a2, o); break;
    case SYM_asscenterd: asscenterd(o, o); break;
    case SYM_asscentero: asscentero(o, a2, o); break;
    case SYM_assgoalie: assgoalie(o, a2, o); break;
    case SYM_assscore: assscore(o, a2, o); break;
    case SYM_assstanley: assstanley(o); break;
    case SYM_asseben: asseben(o); break;
    case SYM_assepen: assepen(o, a2); break;
    case SYM_assbench: assbench(o, o); break;
    case SYM_asspenalty: asspenalty(o, a2, o); break;
    case SYM_assdopen: assdopen(o); break;
    case SYM_assgoalietopuck: assgoalietopuck(o, o); break;
    case SYM_assbreakaway: assbreakaway(o, o); break;
    case SYM_asspuckc: asspuckc(o, o); break;
    case SYM_assnearest: assnearest(o, a2, o); break;
    case SYM_assshoot: assshoot(o, o); break;
    case SYM_assdumpin: assdumpin(o, o); break;
    case SYM_asspassrec: asspassrec(o, a2, o); break;
    case SYM_assfaceoff: assfaceoff(o); break;
    case SYM_assfaceoffpl: assfaceoffpl(o); break;
    case SYM_pucknorm: pucknorm(o, o, r16(RAM_OFF_d0), r16(RAM_OFF_a0)); break;   /* (d0, a0: the direct page's) */
    case SYM_puckshadow: puckshadow(o); break;
    case SYM_puckunflip: puckunflip(); break;
    case SYM_puckfaceoff: puckfaceoff(o, o, r16(RAM_OFF_d0), r16(RAM_OFF_a0)); break;   /* (d0, a0: the direct page's) */
    case SYM_puckfaceoff2: puckfaceoff2(o, o); break;
    }
}

/* The direction (0-7, 8 = none) of the vector dx / dy: its signs and two slope tests (each side
 * against twice the other, unsigned as the 65816 compares) pick it from the cartridge's table. */
uint16_t vtoa(uint16_t dx, uint16_t dy)
{
    if ((dx | dy) == 0) return 8;
    unsigned k = 0;                                     /* (built in d7+2) */
    if (dx & 0x8000) { dx = (uint16_t)-dx; k += 1; }
    if (dy & 0x8000) { dy = (uint16_t)-dy; k += 2; }
    if ((uint16_t)(dy << 1) >= dx) k |= 4;
    if ((uint16_t)(dx << 1) >= dy) k |= 8;
    return rom8(SYM_vtoa_dt + k);
}

/* The hot spot of object o's sprite frame: the frame record's signed bytes at +$12 / +$13, x
 * negated when the frame is flipped (attribute $0800), y unless it is flipped vertically ($1000);
 * on the horizontal screen turned a quarter, (x, y) -> (y, -x). */
void GetHot(int o, int16_t *hx, int16_t *hy)
{
    int16_t x=(int8_t)native_hot8(g.frame[o],0),y=(int8_t)native_hot8(g.frame[o],1);
    if (g.attribute[o] & 0x0800) x = (int16_t)-x;
    if (!(g.attribute[o] & 0x1000)) y = (int16_t)-y;
    if (g.sfhormode) { int16_t t2 = x; x = y; y = (int16_t)-t2; }
    *hx = x; *hy = y;
}

/* d0 / d1 = the stick hot spot of object o's frame (its record's bytes $14 - $12 and $13 - $15),
 * x negated when flipped, y unless flipped vertically, turned in horizontal mode. */
void GetFrameHot(int o, uint16_t *d0, uint16_t *d1)
{
    uint16_t b12=(uint16_t)(int8_t)native_hot8(g.frame[o],0),b13=(uint16_t)(int8_t)native_hot8(g.frame[o],1);
    uint16_t b14=(uint16_t)(int8_t)native_hot8(g.frame[o],2),b15=(uint16_t)(int8_t)native_hot8(g.frame[o],3);
    uint16_t x = (uint16_t)(b14 - b12), y = (uint16_t)(b13 - b15);
    if (g.attribute[o] & 0x0800) x = (uint16_t)-x;
    if (!(g.attribute[o] & 0x1000)) y = (uint16_t)-y;
    if (g.sfhormode) { uint16_t t2 = x; x = y; y = (uint16_t)-t2; }
    *d0 = x; *d1 = y;
}

/* Pad marker slot d4 follows player o (its number, stored as a word). */
void setpads(int o, uint16_t d4)
{
    w16(RAM_OFF_PadControlObj + d4, (uint16_t)o);
}

/* For each of the 16 objects (curobj each in turn): puckdist2 (about (dx^2 + dy^2) / 16 by the
 * quarters' low bytes), puckdist (ApproxLength) and puckdir (vtoa) to the puck. */
void CalcPuckDistances(void)
{
    for (int o = 0; o < 16; o++) {
        g.curobj = (uint16_t)(2 * o);
        uint16_t dx = (uint16_t)(g.Xpos[14] - g.Xpos[o]);
        uint16_t ax = dx & 0x8000 ? (uint16_t)-dx : dx;
        g.puckdist2[o] = Mul8U(ax >> 2, ax >> 2);
        uint16_t dy = (uint16_t)(g.pucky[0] - YPOS(o));
        uint16_t ay = dy & 0x8000 ? (uint16_t)-dy : dy;
        g.puckdist2[o] = (uint16_t)(Mul8U(ay >> 2, ay >> 2) + g.puckdist2[o]);
        g.puckdist[o] = ApproxLength_abs(ax, ay);
        g.puckdir[o] = vtoa(dx, dy);
    }
}

/* Glide backwards, unless player o's animation is locked. */
void GlideBack(int o)
{
    if (g.pfalock[o]) return;
    SetSPAFromA(o, (uint16_t)SYM_SPAglideback);
}

/* Assignment 1: the player nearest the puck who does not have it (a goalie: assgoalie; the
 * computer carrier: asspuckc on top). On his timer (aioff), the team's nearest player (or a
 * teammate with the puck) not him, free and in play, takes assignment $12 on top and he leaves
 * his. A computer player goes after the puck (skatetopuck), or to the blue line when the goalie
 * has it, or, on a random roll on his checking (with the team flag 2 or the temp3 timer: harder
 * far from the puck, the power play's sides adjusting it) halfway back toward his goal, then
 * looks for a check. (d2 is kept in the direct page: the original reads it at .3 unset on one path,
 * as other code left it.) */
void assnearest(int o, uint16_t a2, int a3)
{
    uint16_t d0, d1, d2, a1, y;
    if (g.pflags[o] & pfna) {
        g.pflags[o] &= 0xFFFD;
        g.temp3[o] = 0;
        g.temp2[o] = 0;
        g.temp2b[o] = 8;
        g.temp1[o] = 0;
    }
    if (!g.position[o]) { assgoalie(o, a2, a3); return; }
    if (2 * o == g.puckc) {
        if (g.playerpad[o] & 0x8000) assinsert(o, apuckc);
        return;
    }
    {
        uint16_t t = (uint16_t)g.temp1[o];
        unsigned c = t >= g.d7;
        t = (uint16_t)(t - g.d7);
        g.temp1[o] = (int16_t)t;
        if (!(t & 0x8000)) goto l9;
        t = (uint16_t)(t + g.aioff[o] + c);
        g.temp1[o] = (int16_t)(t & 0x8000 ? 0 : t);
    }
    y = (uint16_t)g.puckc;
    if (!(y & 0x8000) && r16(RAM_OFF_position + y) && r16(RAM_OFF_pfteam + y) == g.pfteam[o]) a1 = y;
    else {
        w16(RAM_OFF_d2, r16(RAM_OFF_tmnear + a2));
        a1 = r16(RAM_OFF_tmnearpl + a2);
        if (g.d2[0] & 0x8000) goto l3;
    }
    if (2 * o != a1 && !g.gmclock && !(r16(RAM_OFF_pflags + a1) & 0x1000) && r16(RAM_OFF_position + a1)
        && r16(RAM_OFF_asscur + a1) != apassrec) {
        w16(RAM_OFF_pflags + a1, r16(RAM_OFF_pflags + a1) & 0xFFFE);
        assinsert(a1 >> 1, anearest);
        assexit(g.curobj >> 1);
        return;
    }
l3:
    d1 = 2;
    d2 = g.d2[0];
    if (d2 < 0xE2) {
        d1 = 0;
        if (!g.position[o]) goto l9;
    }
    if (g.sflags & 0x2000) {
        d1 = (uint16_t)(d1 - 2);
        if (chkpk2(o)) d1 = (uint16_t)(d1 + 4);
    }
    d0 = (uint16_t)(0x14 - g.checking[o]);
    if (!(d1 & 0x8000)) d0 = (uint16_t)(d0 << d1);
    if (randomd0(d0) < 2) g.temp3[o] = 0xF0;
l9:
    if (!(g.playerpad[o] & 0x8000)) return;
    if (g.gmclock) { GlideBack(o); donothing(o, a3); return; }
    if (!(r16(RAM_OFF_tmflags + a2) & 2)) {
        if (g.puckc & 0x8000) goto l5;
        g.temp3[o] = (int16_t)(g.temp3[o] - g.d7);
        if (g.temp3[o] >= 0) goto l5;
        g.temp3[o] = 0;
    }
    {
        uint16_t s0, s1;
        skatetopuckinit(&s0, &s1);
        d0 = (uint16_t)-s0;
        d1 = (uint16_t)(-s1 + 0xF4);
        if (g.pfgoal[o]) d1 = (uint16_t)(d1 - 0x1E8);
        d0 = (uint16_t)(((int16_t)d0 >> 1) + s0);
        d1 = (uint16_t)(((int16_t)d1 >> 1) + s1);
        if (r16(RAM_OFF_tmflags + a2) & 2) {
            if (g.pfgoal[o]) { if (!((uint16_t)(d1 - 0x53) & 0x8000)) d1 = 0x44; }
            else if ((uint16_t)(d1 - 0xFFAD) & 0x8000) d1 = 0xFFBC;
        }
        skateto(o, d0, d1, SYM_rtss, a3);
        check4check(o, a3);
        return;
    }
l5:
    y = (uint16_t)g.puckc;
    if (!(y & 0x8000) && !r16(RAM_OFF_position + y)) {
        skateto(o, (uint16_t)g.Xpos[14], g.pfgoal[o] ? 0x58 : 0xFFA8, SYM_rtss, a3);
        check4check(o, a3);
        return;
    }
    skatetopuck(o, a3);
    check4check(o, a3);
}

/* Check button: a speed burst along the facing of player a3 (o, the same player, for the lock and
 * the energy): energy * $233 >> 16, after paying $CC of it with line changes on (automatic ones:
 * from a fixed $1000). */
void burst(int o, int a3)
{
    if (g.pfalock[o]) return;
    uint16_t d0 = getpde(o);
    if (g.OptLine) {
        d0 = (uint16_t)(d0 - 0xCC);
        setpde(g.pfteam[o] != 0, (uint16_t)((g.pnum[o] & 0xFF) << 1), d0);
        if (g.OptLine == 2) d0 = 0x1000;
    }
    uint16_t sp = (uint16_t)(Mul16U(d0, 0x233) >> 16);
    w16(RAM_OFF_burstspeed, sp);
    uint32_t t = SYM_dirtab + (uint16_t)(g.facedir[a3] << 2);
    g.Xvel[a3] = (int16_t)(Mul8XS(sp, rom16(t)) + g.Xvel[a3]);
    g.Yvel[a3] = (int16_t)(Mul8XS(sp, rom16(t + 2)) + g.Yvel[a3]);
    g.pfalock[a3] = (uint16_t)SYM_SPAburst;
    SetSPAFromA(a3, (uint16_t)SYM_SPAburst);
}

/* Z: player o is killing a penalty (no power play: never). */
int chkpk(int o)
{
    if (!(g.sflags & sf2pwrplay)) return 0;
    return chkpk2(o);
}

/* Z: player o is on the team a man short (sf2pwrtm is 0 for team 1). */
int chkpk2(int o)
{
    if (g.pfteam[o]) return !(g.sflags & sf2pwrtm);
    return (g.sflags & sf2pwrtm) != 0;
}

/* Assignment $11: the puck carrier (anyone else, or a human, leaves it). With the clock stopped
 * he glides back. A computer carrier on his timer (aioff): the offsides ref, on a breakaway close
 * in ($90) assbreakaway ($10); else a line change, a shot or a pass may end it; then he skates to
 * his spot of PuckcSpots (by the random temp3, or his position with a teammate offside), avoiding
 * opponents (.chkdir). (temp2b is set for object 0, not him, as the original does.) */
void asspuckc(int o, int a3)
{
    if (2 * o != g.puckc || !(g.playerpad[o] & 0x8000)) { assexit(o); return; }
    if (g.gmclock) { GlideBack(o); donothing(o, a3); return; }
    if (g.pflags[o] & pfna) {
        g.pflags[o] &= 0xFFFD;
        g.temp1[o] = 0;
        g.temp2[o] = 0;
        g.temp2b[0] = 8;
        g.temp3[o] = (int16_t)(g.seed[0] & 3);
    }
    {
        uint16_t t = (uint16_t)g.temp1[o];
        unsigned c = t >= g.d7;
        t = (uint16_t)(t - g.d7);
        g.temp1[o] = (int16_t)t;
        if (t & 0x8000) {
            t = (uint16_t)(t + g.aioff[o] + c);           /* (adc: the carry of the sbc) */
            g.temp1[o] = (int16_t)(t & 0x8000 ? 0 : t);
            checkob(o, 0);
            if (g.breakaway && NEG(logic_abs16((uint16_t)g.Ypos[o]), 0x90)) { assreplace(o, abreakaway); return; }
            if (chk4lc(o, a3) || chk4shot(o)) return;
            if (g.asscur[o] == apuckc && chk4pass(o, a3)) return;
        }
    }
    uint16_t k = (uint16_t)((g.sflags & 0x8000 ? g.position[o] : (uint16_t)(6 + g.temp3[o])) << 2);
    uint16_t d0 = m16(SYM_PuckcSpots + k), d1 = m16(SYM_PuckcSpots + k + 2);
    if (!g.pfgoal[o]) { d0 = (uint16_t)-d0; d1 = (uint16_t)-d1; }
    skateto(o, d0, d1, SYM_asspuckc_chkdir, a3);
}

/* Assignment 6: the center on offense, the same with his own spots (CenterOSpots) by the puck y. */
void asscentero(int o, uint16_t a2, int a3)
{
    if (!logic_asswingo_start(o, a3, acenterd, 1, 1)) return;
    if (logic_ass_timer(o, g.aidef[o])) {
        uint16_t d0 = (uint16_t)g.pucky[0];
        if (!g.pfgoal[o]) d0 = (uint16_t)-d0;
        logic_off_spot(o, SYM_CenterOSpots, logic_off_zone(a2, d0, d0), g.seed[1]);
    }
    uint16_t d1 = (uint16_t)g.temp4[o];
    if (!g.pfgoal[o]) d1 = (uint16_t)-d1;
    skateto(o, (uint16_t)g.temp3[o], d1, SYM_EvadePC, a3);
}

/* Assignment 5: the center on defense, halfway between the puck and his goal. */
void asscenterd(int o, int a3)
{
    if (!logic_asswingo_start(o, a3, acentero, 0, 0)) return;
    uint16_t t = (uint16_t)(g.temp1[o] - g.d7);
    g.temp1[o] = (int16_t)(t & 0x8000 ? g.aidef[o] : t);
    uint16_t d0 = (uint16_t)(g.Xpos[14] >> 1);
    uint16_t d1 = 0x80, py = (uint16_t)g.pucky[0];
    if (g.pfgoal[o]) {
        d1 = 0xFF80;
        if ((uint16_t)(0xFFA8 - py) & 0x8000) d1 = (uint16_t)((int16_t)(0xFF80 + py) >> 1);
    } else if (!((uint16_t)(0x58 - py) & 0x8000)) d1 = (uint16_t)((int16_t)(d1 + py) >> 1);
    skateto(o, d0, d1, SYM_rtss, a3);
}

/* Assignment 2: a defenseman on defense: when his timer runs out, a spot (x +-65, 0 when the puck is
 * on the other side) 40 behind the furthest attacker (led by his velocity toward the goal; at most
 * 220 out); skates there, then looks for a check. (The puck lead and carrier tests it then makes
 * are left unused.) */
void assdefd(int o, uint16_t a2, int a3)
{
    if (!logic_ass_start(o, a3, adefo, 0)) return;
    if (logic_ass_timer(o, g.aidef[o])) {
        /* (the original's test of the puck against the blue line, its results dropped: only its chkpk
         * call is kept) */
        uint16_t d1 = (uint16_t)g.pucky[0], d3 = (uint16_t)((uint16_t)g.puckvy[0] >> 6);
        if (d3 & 0x0200) d3 |= 0xFC00;
        if (!g.pfgoal[o]) { d1 = (uint16_t)-d1; d3 = (uint16_t)-d3; }
        if (d3 & 0x8000) d3 = 0;
        d3 = (uint16_t)(d3 + d1);
        if (!NEG(d3, 0x58) && !(r16(RAM_OFF_tmflags + a2) & tmfoside) && !(g.puckc & 0x8000)) chkpk(o);
        g.temp3[o] = g.position[o] == 2 ? 0x41 : (int16_t)0xFFBF;
        uint16_t y = 2 * o >= 0xC ? 0 : 0xC;
        int up = g.pfgoal[o] != 0;
        uint16_t d0 = up ? 0x3E8 : 0xFC18;
        for (int n = 0; n < 6; n++, y += 2) {
            if ((r16(RAM_OFF_pflags + y) & 0x1000) || (r16(RAM_OFF_position + y) & 0x8000)) continue;
            uint16_t v = r16(RAM_OFF_Yvel + y);
            if (up ? !(v & 0x8000) : (v & 0x8000) != 0) v = 0;
            v >>= 5;
            if (v & 0x400) v |= 0xF800;
            uint16_t ny = (uint16_t)(v + r16(RAM_OFF_Ypos + y));
            if (up ? NEG(ny, d0) != 0 : !NEG(ny, d0)) d0 = ny;
        }
        if (up) {
            d0 = (uint16_t)(d0 - 0x28);
            if (NEG(d0, 0xFF42)) d0 = 0xFF24;
        } else {
            d0 = (uint16_t)(d0 + 0x28);
            if (!NEG(d0, 0xBE)) d0 = 0xDC;
            g.temp3[o] = (int16_t)-g.temp3[o];
        }
        g.temp4[o] = (int16_t)d0;
        if (((uint16_t)g.temp3[o] ^ (uint16_t)g.Xpos[14]) & 0x8000) g.temp3[o] = 0;
    }
    skateto(o, (uint16_t)g.temp3[o], (uint16_t)g.temp4[o], SYM_rtss, a3);
    check4check(o, a3);
}

/* Assignment 1: a defenseman on offense holds the blue line on his side (x +-80, at the puck x when
 * it is on his side, halfway otherwise; y by the puck's zone, 98 when offside), avoiding the
 * carrier. */
void assdefo(int o, uint16_t a2, int a3)
{
    if (!logic_ass_start(o, a3, adefd, 1)) return;
    logic_ass_timer(o, g.aioff[o]);
    uint16_t d0 = g.position[o] == 2 ? 0x50 : 0xFFB0;
    if (!g.pfgoal[o]) d0 = (uint16_t)-d0;
    uint16_t px = (uint16_t)g.Xpos[14];
    d0 = (px ^ d0) & 0x8000 ? (uint16_t)((uint16_t)(g.Xpos[14] >> 1) + d0) : px;
    uint16_t d1;
    if (r16(RAM_OFF_tmflags + a2) & tmfoside) d1 = g.pfgoal[o] ? 0xFF9E : 0x62;
    else {
        uint16_t d2 = (uint16_t)g.pucky[0];
        if (!g.pfgoal[o]) d2 = (uint16_t)-d2;
        d1 = NEG(d2, 0xFFA8) ? 0xFF28 : NEG(d2, 0x58) ? 0xFFB2 : 0x62;
        if (!g.pfgoal[o]) d1 = (uint16_t)-d1;
    }
    skateto(o, d0, d1, SYM_EvadePC, a3);
}

/* A skateto callback: when the puck carrier will be within 40 of player o next frame on both axes,
 * the direction away from him; otherwise direction d0 as it was. */
uint16_t EvadePC(int o, uint16_t d0)
{
    if (g.puckc & 0x8000) return d0;
    uint16_t v = (uint16_t)(int8_t)(uint8_t)(((uint16_t)g.Xvel[o] >> 8) - ((uint16_t)g.puckvx[0] >> 8));
    v = (uint16_t)(v + g.Xpos[o] - g.Xpos[14]);
    if (NEG(v, 0xFFD7) || !NEG(v, 0x29)) return d0;
    v = (uint16_t)(int8_t)(uint8_t)(((uint16_t)g.Yvel[o] >> 8) - ((uint16_t)g.puckvy[0] >> 8));
    v = (uint16_t)(v + g.Ypos[o] - g.pucky[0]);
    if (NEG(v, 0xFFD7) || !NEG(v, 0x29)) return d0;
    return vtoa((uint16_t)(g.Xpos[o] - g.Xpos[14]), (uint16_t)(g.Ypos[o] - g.pucky[0]));
}

/* Assignment 3: a wing on defense covers his side (x +-100, at the puck x when it is on his side),
 * at a y following the puck between his blue line and goal line (the limit when the carrier is a
 * goalie or his team is offside). (A loose puck's carrier index reads the word before position[0]:
 * by address, in the program bank's mirror.) */
void asswingd(int o, uint16_t a2, int a3)
{
    if (!logic_ass_start(o, a3, awingo, 0)) return;
    logic_ass_timer(o, g.aidef[o]);
    uint16_t d0 = g.position[o] == 5 ? 0xFF9C : 0x64, d1, d2;
    uint16_t pcpos = r16((RAM_OFF_position + (uint16_t)g.puckc) & 0xFFFF);
    uint16_t py = (uint16_t)g.pucky[0];
    int lim;
    if (g.pfgoal[o]) {
        d0 = (uint16_t)-d0;
        d1 = 0xFF62; d2 = 0xFFB2;
        if (!pcpos || (r16(RAM_OFF_tmflags + a2) & tmfoside)) lim = 1;
        else if (!((uint16_t)(d2 - py) & 0x8000)) { d2 = 0xFEF8; lim = !((uint16_t)(d2 - py) & 0x8000); }
        else { d1 = py; lim = 0; }
    } else {
        d1 = 0x9E; d2 = 0x4E;
        if (!pcpos || (r16(RAM_OFF_tmflags + a2) & tmfoside)) lim = 1;
        else if (!((uint16_t)(d2 - py) & 0x8000)) { d1 = py; lim = 0; }
        else { d2 = 0x108; lim = ((uint16_t)(d2 - py) & 0x8000) != 0; }
    }
    if (lim) d1 = d2;
    if (!(((uint16_t)g.Xpos[14] ^ d0) & 0x8000)) d0 = (uint16_t)g.Xpos[14];
    skateto(o, d0, d1, SYM_rtss, a3);
}

/* Assignment 4: a wing on offense skates (avoiding the carrier) to a spot of the puck's zone (puck
 * y led by its velocity), picked again as the zone changes or at random when his timer runs out. */
void asswingo(int o, uint16_t a2, int a3)
{
    if (!logic_asswingo_start(o, a3, awingd, 1, 1)) return;
    if (logic_ass_timer(o, g.aidef[o])) {
        uint16_t d0 = (uint16_t)g.pucky[0];
        uint16_t l = (uint16_t)g.puckvy[0] >> 6;
        if (l & 0x200) l |= 0xFC00;
        uint16_t d3 = (uint16_t)(l + d0);
        if (!g.pfgoal[o]) { d0 = (uint16_t)-d0; d3 = (uint16_t)-d3; }
        logic_off_spot(o, SYM_asswingo_9, logic_off_zone(a2, d0, d3), g.seed[0]);
    }
    uint16_t d0 = (uint16_t)g.temp3[o];
    if (g.position[o] != 5) d0 = (uint16_t)-d0;
    uint16_t d1 = (uint16_t)g.temp4[o];
    if (!g.pfgoal[o]) { d0 = (uint16_t)-d0; d1 = (uint16_t)-d1; }
    skateto(o, d0, d1, SYM_EvadePC, a3);
}

/* A computer player stands still (doplayeracc with no direction); a human is left alone. */
void donothing(int o, int a3)
{
    if (!(g.playerpad[o] & 0x8000)) return;
    doplayeracc(o, 8, a3);
}

/* End player o's assignment and go back to the one under it. */
void assexit(int o)
{
    g.assnum[o] = (g.assnum[o] + 1) & 7;
    g.asscur[o] = g.asslist[o * 8 + g.assnum[o]];
    g.pflags[o] |= pfna;
}

/* Give player o assignment ass on top of the current one. */
void assinsert(int o, uint8_t ass)
{
    g.assnum[o] = (g.assnum[o] - 1) & 7;
    assreplace(o, ass);
}

/* Overwrite player o's current assignment with ass. */
void assreplace(int o, uint8_t ass)
{
    g.pflags[o] |= pfna;
    /* A stopped-play pass can write into assnum through the original's stale
     * Y alias. Keep its eight-slot ring addressable instead of allowing a C
     * out-of-bounds write. Insert/exit already normalize the index this way. */
    g.assnum[o]&=7;
    g.asslist[o * 8 + g.assnum[o]] = ass;
    g.asscur[o] = ass;
}

/* A chance to check: on 2 random rolls against (20 - checking) * 2 (with penalties on), an opponent
 * within 34 straight ahead of player o, not already holding / locked, is hooked or held (Acheck)
 * or burst into (burst, by player a3), by where o is and 7 in 8 of the random bits. */
void check4check(int o, int a3)
{
    uint16_t d0 = (uint16_t)(0x14 - g.checking[o]);
    if (g.OptPen) d0 = (uint16_t)(d0 << 1);
    if (randomd0A(d0) >= 4 && randomd0A(d0) >= 4) return;
    uint16_t hold2 = (uint16_t)SYM_SPAHold2;
    uint16_t y = 2 * o >= 0xC ? 0 : 0xC;
    for (int d2 = 5; d2 >= 0; d2--, y += 2) {
        if (!r16(RAM_OFF_position + y)) continue;
        uint16_t s = r16(RAM_OFF_SPA + y);
        if (!(s >= hold2 && s < 0xF46B) && r16(RAM_OFF_pfalock + y)) continue;
        uint16_t dx = (uint16_t)(r16(RAM_OFF_Xpos + y) - g.Xpos[o]);
        if (NEG(dx, 0xFFDE) || !NEG(dx, 0x22)) continue;
        uint16_t dy = (uint16_t)(r16(RAM_OFF_Ypos + y) - g.Ypos[o]);
        if (NEG(dy, 0xFFDE) || !NEG(dy, 0x22)) continue;
        if (vtoa(dx, dy) != g.facedir[o]) continue;
        uint16_t px = (uint16_t)g.Xpos[o], py = (uint16_t)g.Ypos[o];
        uint16_t rnd = r16(RAM_OFF_seed + 1) & 7;
        int zone;                                           /* (.2x: in his attacking zone) */
        if (!NEG(px, 0x4A) || NEG(px, 0xFFB6)) zone = 0;
        else if (!g.pfgoal[o]) zone = !NEG(py, 0x58) && NEG(py, 0x108);
        else zone = NEG(py, 0xFFA8) && !NEG(py, 0xFEF8);
        if (zone) {
            if ((s >= hold2 && s < 0xF46B) || !rnd) { burst(o, a3); return; }
        } else if (rnd) { burst(o, a3); return; }
        Acheck(o, y);
        return;
    }
}

/* Start a sweep check by player o (held in pf2aip). */
void Sweepcheck(int o)
{
    g.pf2aip[o] = (uint16_t)SYM_SPAsweepchk;
    SetSPAFromA(o, (uint16_t)SYM_SPAsweepchk);
}

/* Hold button: unless player o is the goalie or locked in his burst, the opponent with the lowest
 * distance + 16 * facing difference (folded to 0-4) is a0 (none: -1), and Acheck hooks or holds.
 * (A goalie or an empty spot scores the last distance, d4 as it came for the first; an empty
 * spot's position shifts in too.) */
void holdplayer(int o, uint16_t d4)
{
    if (g.position[o] == 0) return;
    if (g.pfalock[o] && g.SPA[o] == (uint16_t)SYM_SPAburst) return;
    uint16_t d3 = 0xFFFF, a0 = 0xFFFF;
    uint16_t y = 2 * o >= 0xC ? 0 : 0xC;
    for (int n = 0; n < 6; n++, y += 2) {
        uint16_t a = r16(RAM_OFF_position + y);
        unsigned c = 0;
        if (a && !(a & 0x8000)) {
            uint16_t dx = (uint16_t)(r16(RAM_OFF_Xpos + y) - g.Xpos[o]);
            uint16_t dy = (uint16_t)(r16(RAM_OFF_Ypos + y) - g.Ypos[o]);
            d4 = ApproxLength(dx, dy);
            a = (uint16_t)(vtoa(dx, dy) - g.facedir[o]) & 7;
            if (a >= 5) a = (uint16_t)(~a + 8 + 1);
        }
        c = a >> 12 & 1;                                  /* (the last asl's carry into the adc) */
        a = (uint16_t)((uint16_t)(a << 4) + d4 + c);
        if (a < d3) { d3 = a; a0 = y; }
    }
    Acheck(o, a0);
}

/* Hook or hold: player o is locked in the hook animation, or the hold when the best player a0 (if
 * any) faces within the right range of him. */
void Acheck(int o, uint16_t a0)
{
    uint16_t anim = (uint16_t)SYM_SPAhook;
    g.pfalock[o] = anim;
    if (!(a0 & 0x8000) && ((uint16_t)(g.facedir[o] - r16(RAM_OFF_facedir + a0) + 2) & 7) >= 5)
        anim = (uint16_t)SYM_SPAHold;
    SetSPA(o, anim);
}

/* Start animation anim on object o (the same one keeps going). */
void SetSPA(int o, uint16_t anim)
{
    if (anim == g.SPA[o]) return;
    g.SPA[o] = anim;
    g.SPAnum[o] = 0;
    g.SPAcnt[o] = 0xFFFF;
}

/* Start animation anim on object o (the same one keeps going). */
void SetSPAFromA(int o, uint16_t anim)
{
    if (anim == g.SPA[o]) return;
    g.SPA[o] = anim;
    g.SPAnum[o] = 0;
    g.SPAcnt[o] = 0xFFFF;
}

/* Start sprite animation anim on object o (as SetSPAFromA) and update it at once */
void SetSPAUpdate(int o, uint16_t anim)
{
    if (anim == g.SPA[o]) return;
    g.SPA[o] = anim;
    g.SPAnum[o] = 0;
    g.SPAcnt[o] = 0xFFFF;
    updateanim(o);
}

/* Step object o's sprite animation, looping or ending it: the frame list for its facing direction
 * (mirrored for flipped players, turned for the horizontal rink), the next frame when its count
 * runs out; at the end the animation is cleared (unless it loops, word $10) and the bench
 * animations take the player to the door */
void updateanim(int o)
{
    uint16_t spa = g.SPA[o];
    if (!spa) {
        g.pf2aip[o] = 0;
        g.pfalock[o] = 0;
        return;
    }
    uint32_t a0 = (SYM_SPAlist & 0xFF0000) | spa;
    uint16_t d1 = m16(a0 + 0x10), dir;
    if (g.sfhormode && o < 12)
        dir = g.attribute[o] & 0x0800 ? (uint16_t)(2 - g.facedir[o]) : (uint16_t)(g.facedir[o] - 2);
    else if (spa < (uint16_t)SYM_SPAbenchcheckr && (g.attribute[o] & 0x0800))
        dir = (uint16_t)-g.facedir[o];
    else
        dir = g.facedir[o];
    a0 = (a0 & 0xFF0000) | m16(a0 + (uint16_t)((dir & 7) << 1));
    uint16_t d0 = g.SPAnum[o];
    uint16_t d2 = m16(a0 + d0);
    if (!(g.SPAcnt[o] & 0x8000)) {
        g.SPAcnt[o] = (uint16_t)(g.SPAcnt[o] - g.timestep);
        if (!(g.SPAcnt[o] & 0x8000)) { g.frame[o] = d2; return; }
        uint16_t y = (uint16_t)(d0 + 2);
        g.SPAnum[o] = (uint16_t)(g.SPAnum[o] + 4);
        d0 = g.SPAnum[o];
        if (m16(a0 + y) & 0x8000) {
            d0 = 0;
            g.SPAnum[o] = 0;
            g.pf2aip[o] = 0;
            g.pfalock[o] = 0;
            if (spa < (uint16_t)SYM_SPAunused1 && spa >= (uint16_t)SYM_SPAbenchcheckr) {
                g.Xpos[o] = (int16_t)0xFF78;
                g.facedir[o] = 2;
                g.pfalock[o] = 2;
                SetSPAUpdate(o, (uint16_t)SYM_SPAwallright);
                return;
            }
            if (!d1) g.SPA[o] = 0;
        }
    }
    uint16_t c = m16(a0 + (uint16_t)(d0 + 2));
    if (c & 0x8000) c = (uint16_t)-c;
    g.SPAcnt[o] = c;
    g.frame[o] = d2;
}

/* Player o stops: a fast one (over $1000 on an axis) glides (backwards) or plays the stop (the
 * puck carrier with the skate stop sound $11), then slows down (stopna). */
void dostop(int o)
{
    uint16_t vx = (uint16_t)g.Xvel[o], vy = (uint16_t)g.Yvel[o];
    if (!NEG(vx, 0xEFFF) && NEG(vx, 0x1001) && !NEG(vy, 0xEFFF) && NEG(vy, 0x1001)) { stopna(o); return; }
    uint16_t anim = (uint16_t)SYM_SPAglide;
    if (!g.pfrev[o]) {
        if (2 * o == g.puckc) sfx(0x11, vx, vy);
        anim = (uint16_t)SYM_SPAstop;
        g.pf2aip[o] = anim;
    }
    SetSPAFromA(o, anim);
    stopna(o);
}

/* Slow player o down without changing his animation: a human goalie (not carrying the puck) loses
 * half his speed, everybody else ($70 + legstr) * timestep per axis, down to zero. */
void stopna(int o)
{
    if (g.position[o] == 0 && !(g.playerpad[o] & 0x8000) && 2 * o != g.puckc) {
        g.Xvel[o] = (int16_t)(g.Xvel[o] >> 1);           /* (cmp #$8000, ror: the sign kept) */
        g.Yvel[o] = (int16_t)(g.Yvel[o] >> 1);
        return;
    }
    uint16_t f = Mul8U((uint16_t)(0x70 + g.legstr[o]), g.timestep);
    uint16_t v = (uint16_t)g.Xvel[o];
    if (!(v & 0x8000)) { v = (uint16_t)(v - f); if (v & 0x8000) v = 0; }
    else { v = (uint16_t)(v + f); if (!(v & 0x8000)) v = 0; }
    g.Xvel[o] = (int16_t)v;
    v = (uint16_t)g.Yvel[o];
    if (!(v & 0x8000)) { v = (uint16_t)(v - f); if (v & 0x8000) v = 0; }
    else { v = (uint16_t)(v + f); if (!(v & 0x8000)) v = 0; }
    g.Yvel[o] = (int16_t)v;
}

/* Player o skates toward d0 / d1 (around the goals, led by his velocity), every $0C frames aiming
 * again; slowing down to a stop (direction 9) near it (within 5, or 12 when fast; goalies only with
 * goalieflags bit 1; the distance measured from the target plus the velocity's sides as
 * ApproxLength left them, not the lead); the avoidance routine a0 may change the direction;
 * standing with no direction he looks at the puck (that direction is not used). Then doplayeracc
 * (a3 as given). */
void skateto(int o, uint16_t d0, uint16_t d1, uint32_t a0, int a3)
{
    uint16_t t = (uint16_t)(g.temp2[o] - g.timestep);
    unsigned c = (uint16_t)g.temp2[o] >= g.timestep;
    g.temp2[o] = (int16_t)t;
    if (t & 0x8000) {
        g.temp2[o] = (int16_t)(t + 0xC + c);
        uint16_t tx = d0, ty = d1;
        avdgoal(o, &d0, &d1);
        uint16_t r3 = (uint16_t)-(uint16_t)(int8_t)((uint16_t)g.Xvel[o] >> 8);
        d0 = (uint16_t)(r3 + d0 - g.Xpos[o]);
        uint16_t r3b = (uint16_t)-(uint16_t)(int8_t)((uint16_t)g.Yvel[o] >> 8);
        d1 = (uint16_t)(r3b + d1 - g.Ypos[o]);
        int slow = 0, stop = 0;
        if (g.position[o] || (g.goalieflags[o] & 2)) slow = 1;
        if (slow) {
            uint16_t sp = ApproxLength((uint16_t)g.Yvel[o], (uint16_t)g.Xvel[o]);
            uint16_t ax = (uint16_t)g.Xvel[o], ay = (uint16_t)g.Yvel[o];   /* (ApproxLength leaves the shorter side in r3, the longer in r3+2) */
            if (ax & 0x8000) ax = (uint16_t)-ax;
            if (ay & 0x8000) ay = (uint16_t)-ay;
            r3 = ax < ay ? ax : ay;
            r3b = ax < ay ? ay : ax;
            uint16_t dist = ApproxLength((uint16_t)(r3b + ty - g.Ypos[o]), (uint16_t)(r3 + tx - g.Xpos[o]));
            stop = sp >= 0x1000 ? NEG(dist, 0xC) != 0 : NEG(dist, 5) != 0;
        }
        d0 = stop ? 9 : vtoa(d0, d1);
        d0 = logic_skate_avoid(o, a0, d0);
        g.temp2b[o] = (int16_t)d0;
        if (d0 >= 8 && !(g.Xvel[o] | g.Yvel[o])) vtoa((uint16_t)(g.Xpos[14] - g.Xpos[o]), (uint16_t)(g.pucky[0] - g.Ypos[o]));
    }
    doplayeracc(o, (uint16_t)g.temp2b[o], a3);
}

/* Assignment 9, the Stanley Cup: skate to the side of the screen (x +-90, the scroll y) holding
 * the cup, then face that way, locked 20 frames. */
void assstanley(int o)
{
    if (g.pflags[o] & pfna) {
        g.pflags[o] &= 0xFFFD;
        g.temp3[o] = g.Hpos < 0 ? (int16_t)0xFFA6 : 0x5A;
        g.temp4[o] = g.Vpos;
        g.pfalock[o] = (uint16_t)SYM_SPAstanley;
        SetSPAFromA(o, (uint16_t)SYM_SPAstanley);
    }
    uint16_t d = vtoa((uint16_t)(g.temp3[o] - g.Xpos[o]), (uint16_t)(g.temp4[o] - g.Ypos[o]));
    if (!NEG(d, 8)) return;
    g.facedir[o] = d;
    g.pfalock[o] = 0x14;
    playeracc(d);
}

/* Player g.curobj accelerates toward direction dir, up to his top speed: a step of the direction
 * (none into the wall he last hit), scaled by weight and leg strength and the frames elapsed (d7),
 * added to his velocity unless his speed would pass the limit for his leg speed and energy; then,
 * with line changes on, one call in 64 wears his energy down. */
void playeracc(uint16_t dir)
{
    int o = g.curobj >> 1;
    uint32_t t = SYM_playeracc_8 + (uint16_t)(dir << 2);
    uint16_t sy = rom16(t + 2), sx = rom16(t);
    if (g.Wallsin[o] && ((g.Wallsin[o] ^ sx) & 0x8000)) sx = 0;   /* (into the wall: no step) */
    if (g.Wallcos[o] && !((g.Wallcos[o] ^ sy) & 0x8000)) sy = 0;
    uint16_t f = (uint16_t)(0x20 - (g.weight[o] >> 3) + g.legstr[o]);
    f = (uint16_t)(f + (g.legstr[o] >> 1) + (g.legstr[o] & 1));   /* (lsr's carry into the adc) */
    if (g.position[o] == 0) {
        if ((g.playerpad[o] & 0x8000) || g.curobj == (uint16_t)g.puckc) {
            if (!(g.passReceiverPlayerNum & 0x8000)) f = (uint16_t)(f - g.legstr[o]);
            f = (uint16_t)(f + 8);
        } else {
            uint16_t l2 = (uint16_t)(g.legstr[o] << 1);
            unsigned c = g.legstr[o] >> 15;                       /* (asl's carry) */
            unsigned s1 = l2 + f + c;
            f = (uint16_t)(s1 + 8 + (s1 >> 16));
        }
    }
    /* the new velocity: the old plus step * factor * frames elapsed (carry from the multiply) */
    uint16_t m = Mul8XS(f, sx);
    uint32_t p = Mul16x8XS(m, g.d7);
    uint16_t vx = (uint16_t)((uint16_t)p + (uint16_t)g.Xvel[o] + cf);
    uint16_t hx = (uint16_t)(int8_t)(vx >> 8);
    uint16_t sq = Mul8S(hx, hx);
    m = Mul8XS(f, sy);
    p = Mul16x8XS(m, g.d7);
    uint16_t vy = (uint16_t)((uint16_t)p + (uint16_t)g.Yvel[o] + cf);
    uint16_t hy = (uint16_t)(int8_t)(vy >> 8);
    sq = (uint16_t)(Mul8S(hy, hy) + sq);
    /* the limit: the cartridge's table by leg speed and energy (automatic line changes: $1000) */
    uint16_t e = getpde(o);
    if (g.OptLine == 2) e = 0x1000;
    p = Mul16x8U((uint16_t)((e >> 1) + 0x800), (uint16_t)(g.legspd[o] << 4));
    uint16_t lim = rom16(SYM_MaxSpeed + (uint16_t)((uint16_t)(p >> 16) << 2) + 2);
    if (g.position[o] == 0 && !(g.playerpad[o] & 0x8000) && !(g.goalieflags[o] & 4)) {
        lim = (uint16_t)(-(lim >> 2) + lim + (lim >> 1 & 1));   /* (a computer goalie: a quarter off; lsr's carry) */
    }
    if (lim >= sq) { g.Xvel[o] = (int16_t)vx; g.Yvel[o] = (int16_t)vy; }
    if (!g.OptLine || (g.seed[0] & 0x3F)) return;
    e = (uint16_t)(getpde(o) - 0x21);
    if (!((uint16_t)(e - 0xC00) & 0x8000)) e = (uint16_t)(g.endurance[o] + e);
    setpde(g.pfteam[o] != 0, (uint16_t)((g.pnum[o] & 0xFF) << 1), e);
}

/* Player o skates toward direction d0 (low nibble: 0-7, 8 none, 9 stop): goalies by goalieacc;
 * skaters decide on skating backwards (in their own half, the puck ahead, or staying so), then turn
 * toward it at a rate falling with speed, or need no turn (noturn0), and accelerate. After the
 * choice the turn is made by player a3 (X reloaded from a3). */
void doplayeracc(int o, uint16_t d0, int a3)
{
    if (!g.position[o]) { goalieacc(o, d0); return; }
    if (g.SPA[o] == (uint16_t)SYM_SPAsweepchk) return;
    uint16_t d1 = g.pfrev[o] ? (uint16_t)SYM_SPAglideback : (uint16_t)SYM_SPAglide;
    d0 &= 0xF;
    if (d0 >= 8) {
        if (d0 == 9 && (g.Xvel[o] | g.Yvel[o])) { dostop(o); return; }
        if (g.pf2aip[o]) return;
        SetSPA(o, d1);
        return;
    }
    uint16_t want = d0, d2 = d0;
    if (2 * o == g.puckc) goto fwd;
    {
        uint16_t dx = (uint16_t)(g.Xpos[14] - g.Xpos[o]);
        uint16_t d3 = (uint16_t)g.Ypos[o];
        uint16_t dy = (uint16_t)((uint16_t)(int8_t)((uint16_t)g.puckvy[0] >> 8) + g.pucky[0] - d3);
        if (!g.pfgoal[o]) { dx = (uint16_t)-dx; dy = (uint16_t)-dy; d3 = (uint16_t)-d3; d2 ^= 4; }
        if (!g.pfrev[o]) {
            if (!(d3 & 0x8000) || d2 != 4) goto fwd;
            if (((uint16_t)(vtoa(dx, dy) + 1) & 7) >= 3) goto fwd;
        } else {
            if (((uint16_t)(d2 - 3) & 7) >= 3) goto fwd;
            if (((uint16_t)(vtoa(dx, dy) + 2) & 7) >= 5) goto fwd;
        }
        if (g.pfrev[o]) goto turn;
        uint16_t a = 0;
        if (g.Xvel[o] | g.Yvel[o]) {
            a = (uint16_t)(vtoa((uint16_t)g.Xvel[o], (uint16_t)g.Yvel[o]) - want + 1) & 7;
            if (a >= 3) goto turn;
        }
        g.pfrev[o] = (uint16_t)(a + 1);
        goto turn;
    }
fwd:
    g.pfrev[o] = 0;
turn:
    d2 = g.facedir[o];
    d0 = (uint16_t)(((uint16_t)(want - d2) & 7) << 1);
    uint16_t step = rom16(SYM_doplayeracc_10 + d0);
    if (!step) { noturn0(a3, d0, d2); return; }
    uint16_t t0 = Mul8XS(g.d7, step);
    uint16_t hx = (uint16_t)(int8_t)((uint16_t)g.Xvel[a3] >> 8);
    uint16_t d4 = Mul8S(hx, hx);
    uint16_t hy = (uint16_t)(int8_t)((uint16_t)g.Yvel[a3] >> 8);
    uint16_t d3 = (uint16_t)(Mul8S(hy, hy) + d4);
    d4 = (uint16_t)(0x300 - d3);
    if (NEG(d4, 0x180)) d4 = 0x180;
    uint32_t t = Mul16x8S(d4, t0);
    if (g.pfrev[a3]) t = (uint32_t)-(int32_t)t;
    uint32_t f = (uint32_t)g.facefrac[a3] + (uint16_t)t;
    g.facefrac[a3] = (uint16_t)f;
    g.facedir[a3] = (uint16_t)(g.facedir[a3] + (t >> 16) + (f >> 16)) & 7;
    d2 = g.facedir[a3];
    if (d3 >= 0x15) {
        d1 = t0 & 0x8000 ? 0xFFCE : 0;
        if (g.attribute[a3] & 0x0800) d1 ^= 0xFFCE;
        d1 = (uint16_t)(d1 + (uint16_t)SYM_SPAturnr);
    }
    if (!g.pf2aip[a3]) {
        SetSPA(a3, d1);
        g.pf2aip[a3] = 1;
    }
    if (d3 >= 3) noturn(a3, d2);
}

/* Player o's wanted direction needs no turn (d0 = wanted - facing, * 2; d2 the direction to skate):
 * facing it he skates (backwards, stumbling injured, with the puck), otherwise he stops when moving
 * within 90 degrees of it, else turns a step and glides. */
void noturn0(int o, uint16_t d0, uint16_t d2)
{
    uint16_t d4 = 2;
    if (g.pfrev[o]) { d4 = 6; d0 ^= 8; }
    if (d0) {
        uint16_t v = vtoa((uint16_t)g.Xvel[o], (uint16_t)g.Yvel[o]);
        if (!(v & 8) && ((uint16_t)(v - g.facedir[o] + d4) & 7) < 4) { dostop(o); return; }
        g.facedir[o]++;
        if (g.attribute[o] & 0x0800) g.facedir[o] -= 2;
        g.facedir[o] &= 7;
        if (!g.pfrev[o]) SetSPA(o, (uint16_t)SYM_SPAglide);
        else SetSPAFromA(o, (uint16_t)SYM_SPAglideback);
        return;
    }
    uint16_t y = 1, anim = (uint16_t)SYM_SPAskateback;
    if (!g.pfrev[o]) {
        y = 0; anim = (uint16_t)SYM_SPAskate;
        if (g.pflags[o] & pf2inj) { y = 1; anim = (uint16_t)SYM_SPAstumble; }
        if (2 * o == g.puckc) { y = 0; anim = (uint16_t)SYM_SPAskatewp; }
    }
    if (!g.pf2aip[o]) {
        g.pf2aip[o] = y;
        SetSPA(o, anim);
    }
    noturn(o, d2);
}

/* Flip direction dir when player o skates backwards, then accelerate toward it. */
void noturn(int o, uint16_t dir)
{
    if (g.pfrev[o]) dir ^= 4;
    playeracc(dir);
}

/* Keep player o from skating through a goal: when the path to d0 / d1 crosses a net, aim beside it
 * (the goalie keeps to his crease's sides). */
void avdgoal(int o, uint16_t *d0, uint16_t *d1)
{
    Avd s = { 0 };
    s.p0x = (uint16_t)g.Xpos[o]; s.p0y = (uint16_t)g.Ypos[o];
    s.p1x = *d0; s.p1y = *d1;
    s.d0 = *d0; s.d1 = *d1;
    if (g.position[o]) {
        logic_avd_zones(&s, 0xE5, 0x11C, 0x2C);
        s.r3a = 0xE4; s.r3b = s.y = 0x11D;
        s.r6b = 0x108; s.r6 = g.topgoalie;
        if (s.tmp2) logic_avd_mirror(&s);
        else {
            logic_avd_zones(&s, 0xFEE4, 0xFF1B, 0x2C);
            s.r3a = 0xFEE3; s.r3b = s.y = 0xFF1C;
            s.r6b = 0xFEF8; s.r6 = g.botgoalie;
            if (!s.tmp2) return;
        }
        logic_avd_skater(&s);
    } else {
        logic_avd_zones(&s, 0x102, 0x11C, 0x24);
        s.r3a = 0x101; s.r3b = s.y = 0x11D;
        if (s.tmp2) logic_avd_mirror(&s);
        else {
            logic_avd_zones(&s, 0xFEE4, 0xFEFE, 0x24);
            s.r3a = 0xFEE3; s.r3b = s.y = 0xFEFF;
            if (!s.tmp2) return;
        }
        logic_avd_goalie(&s);
    }
    *d0 = s.d0; *d1 = s.d1;
}

/* Player o skates to where the puck will be (around the goals, led by his hot spot and velocity),
 * aiming again every 5 frames; a skater facing the puck (head on to its travel) at the right range
 * from its carrier sweep checks instead (as player a3, who then also skates). */
void skatetopuck(int o, int a3)
{
    uint16_t d0, d1;
    int x = o;
    skatetopuckinit(&d0, &d1);
    uint16_t t = (uint16_t)(g.temp2[o] - g.d7);
    unsigned c = (uint16_t)g.temp2[o] >= g.d7;
    g.temp2[o] = (int16_t)t;
    if (!(t & 0x8000)) goto skate;
    g.temp2[o] = (int16_t)(t + 5 + c);
    avdgoal(o, &d0, &d1);
    {
        int16_t hx, hy;
        GetHot(o, &hx, &hy);
        uint16_t a = (uint16_t)(int8_t)(uint8_t)((uint16_t)-hx - ((uint16_t)g.Xvel[o] >> 8));
        uint16_t nx = (uint16_t)(a + d0 - g.Xpos[o]);
        a = (uint16_t)(int8_t)(uint8_t)((uint16_t)-hy - ((uint16_t)g.Yvel[o] >> 8));
        uint16_t ny = (uint16_t)(a + d1 - g.Ypos[o]);
        g.temp2b[o] = (int16_t)vtoa(nx, ny);
    }
    if (!g.position[o]) goto skate;
    {
        uint16_t h = vtoa((uint16_t)g.puckvx[0], (uint16_t)g.puckvy[0]);
        if (h != 8 && (h ^ 4) == g.facedir[o]) goto skate;
        uint16_t dy = (uint16_t)(g.pucky[0] - g.Ypos[o]);
        uint16_t dx = (uint16_t)(g.Xpos[14] - g.Xpos[o]);
        if (g.facedir[o] != vtoa(dx, dy)) goto skate;
        if (g.puckc < 0) goto skate;
        uint16_t a = dx >> 3;
        if (a & 0x1000) a |= 0xE000;
        uint16_t s = Mul8S(a, a);
        a = dy >> 3;
        if (a & 0x1000) a |= 0xE000;
        s = (uint16_t)(Mul8S(a, a) + s);
        x = a3;
        if (s >= 0xE && s < 0x28) { Sweepcheck(x); return; }
    }
skate:
    doplayeracc(x, (uint16_t)g.temp2b[x], a3);
}

/* Assignment 8: celebrating a goal (bench a2 + 2 cheers when gmode $40): unless a human holds a
 * button, player a3 (from the slow-down on: o and a3 are the same player in the game) slows to 3/4,
 * drops the puck (a carrier test that compares his number with puckc's index), skates to the side
 * of the screen and celebrates there now and then (the scorer pumps his arm). */
void assscore(int o, uint16_t a2, int a3)
{
    if (g.gmode & 0x40) StartBenchCheer((uint16_t)(a2 + 2));
    uint16_t y = g.playerpad[o];
    if (!(y & 0x8000) && (r16(RAM_OFF_JoyPad + y) & 0xFFF0)) return;
    int x = a3;
    g.Xvel[x] = (int16_t)(Mul16x8XS((uint16_t)g.Xvel[o], 0xC0) >> 8);
    g.Yvel[x] = (int16_t)(Mul16x8XS((uint16_t)g.Yvel[x], 0xC0) >> 8);
    if ((uint16_t)x == (uint16_t)g.puckc) {
        g.puckc = -1;
        g.nopuck[x] = 0x708;
    }
    if (g.pflags[x] & pfna) {
        g.pflags[x] &= 0xFFFD;
        g.temp1[x] = (int16_t)randoma8(0x78);
        g.temp2[x] = 0;
        g.temp2b[x] = 8;
        g.temp3[x] = g.Hpos < 0 ? (int16_t)0xFFA6 : 0x5A;
        g.temp4[x] = g.Vpos;
    }
    uint16_t t = (uint16_t)(g.temp1[x] - g.d7);
    g.temp1[x] = (int16_t)t;
    if (!(t & 0x8000)) { skateto(x, (uint16_t)g.temp3[x], (uint16_t)g.temp4[x], SYM_rtss, a3); return; }
    uint16_t anim = (uint16_t)SYM_SPAcelebrate;
    g.pfalock[x] = anim;
    if (2 * x == g.shotplayer) {
        anim = (uint16_t)SYM_SPApump2;
        g.shotplayer = 0xFFFF;
    }
    SetSPA(x, anim);
    g.temp1[x] = (int16_t)randoma8(0x78);
}

/* Assignment $0B: player o (of team a2) leaves the penalty box. The first time: out of the box
 * count, still at its door (by his team), facing left in the wall animation, then the sprites
 * sorted. After: facing right, no requests, flags cleared, collisions on, skating out at -$1000;
 * with 4 pads or more on the team one comes back to it and he takes it; the assignment is over. */
void assepen(int o, uint16_t a2)
{
    if (g.pflags[o] & pfna) {
        g.pflags[o] &= 0xFFFD;
        g.PBnum = (uint16_t)(g.PBnum - (g.pfteam[o] ? 1 : 0x10));
        g.Xvel[o] = 0;
        g.Yvel[o] = 0;
        g.Ypos[o] = (int16_t)(g.pfteam[o] ? 0x3C : 0xFFC4);
        g.Xpos[o] = sideline;
        g.facedir[o] = 2;
        g.pfalock[o] = 2;
        SetSPAFromA(o, (uint16_t)SYM_SPAwallleft);
        SprSort();
        return;
    }
    g.facedir[o] = 4;
    g.newpnum[o] = -1;
    g.newpos[o] = -1;
    g.pflags[o] &= 0x6FF7;
    g.pfnc[o] = 0;
    g.Xvel[o] = (int16_t)0xF000;
    if (r16(RAM_OFF_teampads + a2) >= 4) {
        uint16_t y = logic_pad_back(a2), x = g.curobj;
        w16(RAM_OFF_playerpad + x, y);
        w16(RAM_OFF_c1playernum + y, x);
    }
    assexit(g.curobj >> 1);
}

/* Assignment $0D: player o (team a2) skates to the penalty box. The first time: the pads (logic_pen_pads,
 * setpads 0), unavailable and out of collisions, his box spot (PenBoxSpot) at the side boards the
 * target, a timeout of 900. Then he skates there (skateto, a3); close to the door (13 in y, 24 in
 * x) every 8 frames: the puck dropped, he glides in turning toward his stick side and slides at
 * $1000; at the door (8) facing it, or at the timeout, he is put in the box (wall animation, pf2pen
 * cleared) and the assignment becomes assdopen ($0E). */
void asspenalty(int o, uint16_t a2, int a3)
{
    if (g.pflags[o] & pfna) {
        logic_pen_pads(o, a2);
        o = g.curobj >> 1;
        g.pflags[o] = (uint16_t)((g.pflags[o] & 0xFFF9) | 0x1000);
        setpads(o, 0);
        g.temp2[o] = 0;
        g.temp2b[o] = 8;
        g.temp4[o] = (int16_t)PenBoxSpot(o);
        g.temp3[o] = sideline;
        g.temp1[o] = 0;
        g.pflags[o] |= 0x8000;
        g.Wallcos[o] = 0;
        g.Wallsin[o] = 0;
        g.temp5[o] = 0x384;
    }
    g.temp5[o] = (int16_t)(g.temp5[o] - g.timestep);
    if (g.temp5[o] < 0) goto in_box;
    {
        uint16_t dy = (uint16_t)(g.Ypos[o] - g.temp4[o]);
        if (NEG(dy, 0xFFF3) || !NEG(dy, 0xD)) goto skate;
        uint16_t d0 = (uint16_t)(g.Xpos[o] - g.temp3[o]);
        if (NEG(d0, 0xFFE8)) goto skate;
        uint16_t t = (uint16_t)g.temp1[o];
        unsigned c = t >= g.d7;
        t = (uint16_t)(t - g.d7);
        g.temp1[o] = (int16_t)t;
        if (!(t & 0x8000)) return;
        g.temp1[o] = (int16_t)(t + 8 + c);                /* (adc: the carry of the sbc) */
        if (2 * o == g.puckc) {
            g.puckc = -1;
            g.nopuck[o] = 0x3C;
        }
        g.pfnc[o] = (uint16_t)SYM_SPAglide;
        SetSPAFromA(o, (uint16_t)SYM_SPAglide);
        uint16_t d2 = g.handed[o] ? 2 : 6;
        if (g.facedir[o] != d2) g.facedir[o] = (uint16_t)(g.facedir[o] + 1) & 7;
        g.Yvel[o] = 0;
        g.Xvel[o] = 0x1000;
        if (NEG(d0, 0xFFF8)) return;
        g.Xvel[o] = 0;
        if (g.facedir[o] != d2) return;
    }
in_box:
    g.Ypos[o] = g.temp4[o];
    g.Xpos[o] = sideline;
    g.facedir[o] = 2;
    g.pfalock[o] = 2;
    SetSPAFromA(o, (uint16_t)SYM_SPAwallright);
    g.pflags[o] &= 0xBFFF;
    assreplace(o, adopen);
    return;
skate:
    skateto(o, (uint16_t)g.temp3[o], (uint16_t)g.temp4[o], SYM_rtss, a3);
}

/* Assignment $0E: sit player o in the penalty box (PBnum: $10 a home player, 1 a visitor). */
void assdopen(int o)
{
    g.PBnum = (uint16_t)(g.PBnum + (g.pfteam[o] ? 1 : 0x10));
    g.position[o] = -1;
    g.frame[o] = g.sfhormode ? SPFPen + 7 : SPFPen + 8;
}

/* The little offsides referee: with offsides on, while a teammate of player o is past the blue
 * line ($5C) with the puck outside it, sflags bit 15 is set and the ref shown (PushRef 6, when no
 * ref is up); once none is, the flag cleared and the ref erased (unless a ref window is up). Returns
 * d2 as left: blankchar after the erase (eraser's argument), else d2 as given. */
uint16_t checkob(int o, uint16_t d2)
{
    if (!(g.gmode & gmoffs)) return d2;
    uint16_t a0 = 2 * o < 0xC ? 0 : 0xC;
    if (!g.pfgoal[o]) {
        uint16_t t = (uint16_t)(0xFFA4 - g.pucky[0]);
        if (t && !(t & 0x8000)) goto l3;
        for (int n = 5; n >= 0; n--, a0 += 2) {
            if (r16(RAM_OFF_position + a0) & 0x8000) continue;
            t = (uint16_t)(0xFFA4 - r16(RAM_OFF_Ypos + a0));
            if (t && !(t & 0x8000)) goto l6;
        }
    } else {
        if (NEG(0x5C, g.pucky[0])) goto l3;
        for (int n = 5; n >= 0; n--, a0 += 2) {
            if (r16(RAM_OFF_position + a0) & 0x8000) continue;
            if (NEG(0x5C, r16(RAM_OFF_Ypos + a0))) goto l6;
        }
    }
l3:
    if (!(g.sflags & 0x8000)) return d2;
    g.sflags &= 0x7FFF;
    if (g.refwindow) return d2;
    g.printx = 2;
    g.printy = 2;
    eraser(5, 5, g.blankchar);
    return g.blankchar;                                    /* (d0 and d1 kept, d2 left as eraser's) */
l6:
    if (g.sflags & 0x8000) return d2;
    g.sflags |= 0x8000;
    if (g.RefCnt < 0) PushRef(6);
    return d2;
}

/* Player a2 touches the puck: the last toucher (ltx / lty / ltplayer) and his team's last three
 * touches (a new touch after the team's flag 4 raises the home crowd), then offsides; a called icing
 * (by the player iflags names, X = x around it) unless the touching team may touch it; otherwise
 * icing re-armed for him when the puck is in his half and his team is not short-handed. Returns a3
 * as left (x after an icing); *d0 (when given) as it was in, as left out (callers go on using it). */
int a2touchpuck(uint16_t a2, int a3, int x, uint16_t *d0p)
{
    uint16_t y = a2, dummy;
    if (!d0p) d0p = &dummy;
    if (y >= 0x18) return a3;
    g.ltx = r16(RAM_OFF_Xpos + y);
    w16(RAM_OFF_lty, r16(RAM_OFF_Ypos + y));
    g.ltplayer = y >> 1;
    uint16_t a0 = r16(RAM_OFF_pfteam + y) ? 2 : 0;
    if (native_contact_a0) *native_contact_a0 = a0;
    uint16_t d0 = r16(RAM_OFF_pnum + y);
    int t = a0 >> 1;
    if (d0 != g.tmtouch1[t]) {
        if (g.tmflags[t] & 4) {
            g.tmflags[t] &= 0xFFFB;
            if (!a0) {
                uint16_t v = (uint16_t)(g.CwdExciteLvl + 0xA);
                if (!(v & 0x8000)) g.CwdExciteLvl = v;
            }
        } else {
            g.tmtouch3[t] = g.tmtouch2[t];
            g.tmtouch2[t] = g.tmtouch1[t];
        }
        g.tmtouch1[t] = d0;
        if (d0 == g.tmtouch3[t]) g.tmtouch3[t] = 0xFFFF;
    }
    g.sflags &= (uint16_t)~0x1000;
    *d0p = d0 = a2offsides(a2, d0);
    if ((g.iflags & 4) && (g.iflags & 1) && r16(RAM_OFF_position + y)) {
        uint16_t pg = r16(RAM_OFF_pfgoal + y);
        if ((g.iflags & 2) ? !pg : pg != 0) {
            AddPenalty((uint16_t)((g.iflags >> 8 & 0xFF) << 1) >> 1, PenIcing);
            *d0p = PenIcing;
            return x;
        }
    }
    g.iflags = (uint16_t)((y >> 1) << 8);
    d0 = (uint16_t)g.pucky[0];
    if (r16(RAM_OFF_pfgoal + y)) { g.iflags |= 2; d0 = (uint16_t)-d0; }
    *d0p = d0;
    if (d0 & 0x8000) return a3;
    *d0p = d0 = (uint16_t)(g.tmap[0] - g.tmap[1]);
    if (r16(RAM_OFF_pfteam + y)) *d0p = d0 = (uint16_t)-d0;
    if (d0 & 0x8000) return a3;
    g.iflags |= 4;
    return a3;
}

/* Offsides on player a2 (a3 his partner in a2 / a3, swapped around the call as the original does):
 * with offsides on, the puck past the blue line in his attacking zone and his team flagged.
 * Returns d0 as left (the puck's y from his side, or the penalty). */
uint16_t a2offsides(uint16_t a2, uint16_t d0)
{
    if (!(g.gmode & gmoffs)) return d0;
    d0 = (uint16_t)g.pucky[0];
    if (!r16(RAM_OFF_pfgoal + a2)) d0 = (uint16_t)-d0;
    if (NEG(d0, blueline)) return d0;
    if (!(r16(RAM_OFF_tmflags + (r16(RAM_OFF_pfteam + a2) ? 2 : 0)) & tmfoside)) return d0;
    if (g.gmode & gmhl) return d0;
    AddPenalty(a2 >> 1, PenOffsides);
    return PenOffsides;
}

/* IsBreakaway = 1 when the puck carrier, in the half he attacks, has no opposing skater between him
 * and the goal. Returns d0 as left (the carrier's y 4 nearer his goal line, once he is in that half;
 * else d0 as given): ChkOffsides_other reads it. */
uint16_t CheckBreakaway(uint16_t d0)
{
    g.IsBreakaway = 0;
    uint16_t pc = (uint16_t)g.puckc;
    if (pc & 0x8000) return d0;
    int down = (g.gmode & 2) ? !NEG(pc, 0xC) : NEG(pc, 0xC);   /* (.t3: attacking the + end) */
    uint16_t v = YPOS(pc >> 1);
    if (down ? (v & 0x8000) : !(v & 0x8000)) return d0;
    d0 = down ? (uint16_t)(v + 4) : (uint16_t)(v - 4);
    uint16_t y = NEG(pc, 0xC) ? 0xC : 0;
    for (int k = 0; k < 7; k++, y += 2) {
        uint16_t p = r16(RAM_OFF_position + y);
        if ((p & 0x8000) || !p) continue;
        uint16_t t = (uint16_t)(d0 - r16(RAM_OFF_Ypos + y));
        if (down ? (t & 0x8000) != 0 : !(t & 0x8000)) return d0;
    }
    g.IsBreakaway = 1;
    return d0;
}

/* At the blue line: CheckBreakaway; a new breakaway queues sound 5 (loudness $7000, not during a
 * penalty shot), raises the crowd's excitement by 20 (unless that turns it negative) and counts for
 * the carrier's team. Returns d0 as CheckBreakaway leaves it. */
uint16_t StartBreakaway(uint16_t d0)
{
    d0 = CheckBreakaway(d0);
    g.breakaway = g.IsBreakaway;
    if (!g.breakaway) return d0;
    if (!g.penshot) {
        g.SfxVelocity = 0x7000;
        QueueSound(5);
    }
    uint16_t v = (uint16_t)(g.CwdExciteLvl + 0x14);
    if (!(v & 0x8000)) g.CwdExciteLvl = v;
    if (!g.penshot) g.tmBreakaways[NEG(g.puckc, 0xC) ? 0 : 1]++;
    return d0;
}

/* A penalty shot for shooter BA_Sktr_SCnum, unless one is pending: his team (BA_Team, its
 * tmPenShots), one man each on the ice, the shooter's roster number; the faceoff spot saved and
 * cleared. */
void StartPenaltyShot(void)
{
    if (g.penshot) return;
    if (!NEG(g.BA_Sktr_SCnum, 0xC)) { g.BA_Team = 2; g.tmPenShots[1]++; }
    else { g.BA_Team = 0; g.tmPenShots[0]++; }
    w16(RAM_OFF_tmap + (uint16_t)(g.BA_Team ^ 2), 1);
    w16(RAM_OFF_tmap + g.BA_Team, 1);
    g.BA_Skater_Offset = r16(RAM_OFF_pnum + g.BA_Sktr_SCnum);
    g.penshot = 1;
    g.psfoxsave = g.fox;
    g.psfoysave = g.foy;
    g.fox = 0;
    g.foy = 0;
}

/* End the penalty shot or shootout attempt under way: no shooter, ShootoutWonBy 10, the faceoff
 * spot saved at its start back as the last touch. */
void EndPenaltyShotPlay(int o)
{
    if (!g.PenShotActive || !g.penshot) return;
    g.penshot = 0;
    g.BA_Sktr_SCnum = 0xFFFF;
    ShootoutWonBy(o, 0xA);                               /* (o: the X it was called with) */
    g.ltx = g.psfoxsave;
    w16(RAM_OFF_lty, g.psfoysave);
}

/* Goalie o skates in direction d0 (8: none, 9: stop), turning a step at a time toward it near his
 * goal or with the puck, or slows down. */
void goalieacc(int o, uint16_t d0)
{
    d0 &= 0xF;
    if (d0 >= 8) {
        if ((g.playerpad[o] & 0x8000) && d0 != 9) goto ready;
        if (g.Xvel[o] | g.Yvel[o]) { stopna(o); return; }
ready:
        if (g.pf2aip[o]) return;
        SetSPA(o, (uint16_t)SYM_SPAgready);
        return;
    }
    if (2 * o != g.puckc && g.asscur[o] != abench) {
        uint16_t ay = (uint16_t)g.Ypos[o];
        if (ay & 0x8000) ay = (uint16_t)-ay;
        if (ay >= 0x98) {
            if (!(g.playerpad[o] & 0x8000) && g.SPA[o] >= (uint16_t)SYM_SPAgdive && g.SPA[o] < (uint16_t)SYM_SPAinjury1) {
                stopna(o);
                return;
            }
            if (d0 == g.facedir[o]) goto wait;
            SetSPAFromA(o, (uint16_t)SYM_SPAgready);
            playeracc(d0);
            return;
        }
    }
    if (!g.goalieturnwait[o]) {
        uint16_t diff = (uint16_t)(d0 - g.facedir[o]);
        if (diff) {
            g.facedir[o] = (uint16_t)((((uint16_t)-diff & 4) >> 1) - 1 + g.facedir[o]) & 7;
            g.goalieturnwait[o] = 6;
        }
    }
wait:
    if (g.goalieturnwait[o]) {
        uint16_t w = (uint16_t)(g.goalieturnwait[o] - g.timestep);
        g.goalieturnwait[o] = w & 0x8000 ? 0 : w;
    }
    SetSPAFromA(o, (uint16_t)(g.goalieflags[o] & 2 ? SYM_SPAgskate : SYM_SPAgready));
    playeracc(g.facedir[o]);
}

/* With the clock running, each team may pull its goalie (logic_chk_goalie). */
void ChkGoalies(void)
{
    if (g.gmclock) return;
    logic_chk_goalie(0, 2);
    logic_chk_goalie(2, 0);
}

/* A lone rtl (the end of ChkGoalies) */
void rtss(void) {}

/* At a faceoff each team's pulled goalie comes back (for a computer team, unless CPgoalie pulls
 * him again). */
void ReturnGoalies(void)
{
    logic_return_goalie(0, 2);
    logic_return_goalie(2, 0);
}

/* The computer pulls team a2's goalie (a1 the other team) in the third period, behind by one or
 * two with under a minute ($3D) left and the puck (y d1) in its attacking half: tmgoalie's high
 * byte $FF, then setpersonel. */
void CPgoalie(uint16_t a2, uint16_t a1, uint16_t d1)
{
    if (g.gsp != 2) return;
    uint16_t b = (uint16_t)(r16(RAM_OFF_tmscore + a1) - r16(RAM_OFF_tmscore + a2));
    if ((b & 0x8000) || !b || b >= 3) return;
    if (g.gameclock[0] >= 0x3D) return;
    if (!r16(RAM_OFF_pfgoal + r16(RAM_OFF_tmsort + a2))) d1 = (uint16_t)-d1;
    if (d1 & 0x8000) return;
    w16(RAM_OFF_tmgoalie + a2, r16(RAM_OFF_tmgoalie + a2) | 0xFF00);
    setpersonel(a2);
}

/* Assignment $12: the goalie skates out to a loose puck (goalieflags bits 1-2 by where he is), while
 * his team is not near it and it does not come at his net fast; the leg strength doubled meanwhile.
 * Otherwise the assignment is over. */
void assgoalietopuck(int o, int a3)
{
    g.goalieflags[o] |= 6;
    uint16_t x = (uint16_t)g.Xpos[o], ay = (uint16_t)g.Ypos[o];
    if (ay & 0x8000) ay = (uint16_t)-ay;
    if (!NEG(x, 0xFFD8) && NEG(x, 0x29) && !NEG(ay, 0xE4) && NEG(ay, 0x104)) g.goalieflags[o] &= 0xFFFB;
    if (!NEG(x, 0xFFD0) && NEG(x, 0x31) && !NEG(ay, 0xE4)) g.goalieflags[o] &= 0xFFFD;
    if (!(g.playerpad[o] & 0x8000) || g.gmclock) { assexit(o); return; }
    if (check4bench(o)) return;
    if (g.pflags[o] & pfna) {
        g.pflags[o] &= 0xFFFD;
        g.temp1[o] = 0;
        g.GoalieUnused = 0;
    }
    uint16_t t = (uint16_t)(g.temp1[o] - g.d7);
    g.temp1[o] = (int16_t)t;
    if (t & 0x8000) {
        t = (uint16_t)((g.aidef[o] >> 2) + t);
        g.temp1[o] = (int16_t)(t & 0x8000 ? 0 : t);
        if (!(g.puckc & 0x8000)) { assexit(o); return; }
        uint16_t v = (uint16_t)g.puckvy[0];
        if (g.pfgoal[o]) v = (uint16_t)-v;
        if (NEG(v, 0xF800)) { assexit(o); return; }
        if (g.tmnear[g.pfteam[o] ? 0 : 1] < 0x96) { assexit(o); return; }
    }
    uint16_t d0, d1;
    GoaliePuckVector(o, &d0, &d1);
    AdjustFacingDirection(o, vtoa(d0, d1));
    g.legstr[o] <<= 1;
    t = (uint16_t)(g.temp2[o] - g.d7);
    unsigned c = (uint16_t)g.temp2[o] >= g.d7;
    g.temp2[o] = (int16_t)t;
    if (t & 0x8000) {
        g.temp2[o] = (int16_t)(t + 5 + c);
        d0 = (uint16_t)((uint16_t)(int8_t)((uint16_t)g.puckvx[0] >> 8) + g.Xpos[14]);
        d1 = (uint16_t)((uint16_t)(int8_t)((uint16_t)g.puckvy[0] >> 8) + g.pucky[0]);
        avdgoal(o, &d0, &d1);
        int16_t hx, hy;
        GetHot(o, &hx, &hy);
        uint16_t nx = (uint16_t)((uint16_t)(int8_t)(uint8_t)((uint16_t)-hx - ((uint16_t)g.Xvel[o] >> 8)) + d0 - g.Xpos[o]);
        uint16_t ny = (uint16_t)((uint16_t)(int8_t)(uint8_t)((uint16_t)-hy - ((uint16_t)g.Yvel[o] >> 8)) + d1 - g.Ypos[o]);
        g.temp2b[o] = (int16_t)vtoa(nx, ny);
    }
    doplayeracc(o, (uint16_t)g.temp2b[o], a3);
    g.legstr[o] >>= 1;
}

/* Assignment 0: the goalie. In and near his crease (goalieflags bits 1-2 as in assgoalietopuck);
 * a computer goalie out of position skates back to it; a human one with the clock stopped or the
 * puck stays put. Holding the puck too long (temp5) is a penalty. On his timer the computer goalie
 * passes (threat) or covers the puck, pokes or dives at a carrier coming in (a human one on his
 * buttons); otherwise he faces the puck and moves across the crease toward where it is going (by
 * its crossing of the goal line, puckcross), making a save (GoalieSaveList) when it comes at him,
 * or stops dead once against a shooter. A loose puck dumped around the boards far from both teams
 * sends him after it (assignment $F). (r0, r0+2 and r1 are the direct page's as they were where
 * the original reads them before writing them: its divide's carry, the facing tests.) */
void assgoalie(int o, uint16_t a2, int a3)
{
    uint16_t r0 = g.r0[0], r0h = g.r0[1], r1 = g.r1[0];
    uint16_t d0 = 0, d1 = 0, d2 = 0, d3 = 0, d4, a, y, sd0, sd1, a0 = 0;
    uint16_t px = (uint16_t)g.Xpos[o];
    g.goalieflags[o] |= 6;
    if (!NEG(px, 0xFFD8) && NEG(px, 0x29)) {
        r0 = logic_abs16((uint16_t)g.Ypos[o]);
        if (!NEG(r0, 0xE4) && NEG(r0, 0x104)) g.goalieflags[o] &= 0xFFFB;
    }
    if (!NEG(px, 0xFFD0) && NEG(px, 0x31)) {
        r0 = logic_abs16((uint16_t)g.Ypos[o]);
        if (!NEG(r0, 0xE4)) g.goalieflags[o] &= 0xFFFD;
    }
    if (check4bench(o)) return;   /* (it abandons its caller when it acts) */
    if (g.pflags[o] & pfna) {
        g.pflags[o] &= 0xFFFD;
        g.temp1[o] = 0;
        g.temp2[o] = 0;
        g.temp2b[o] = 8;
        g.temp4[o] = -1;
    }
    px = (uint16_t)g.Xpos[o];
    if (!(g.playerpad[o] & 0x8000)) goto t2;
    if (!NEG(px, 0xFFCB) && NEG(px, 0x35)) {
        a = logic_abs16((uint16_t)g.Ypos[o]);
        if (a < 0x10F && a >= 0xD3) goto l13;
    }
    skateto(o, px & 0x8000 ? 0xFFFC : 4, g.pfgoal[o] ? 0xFF0C : 0xF4, SYM_rtss, a3);
    return;
t2:
    if (!g.gmclock && 2 * o != g.puckc) goto l12;
    g.goalieflags[o] |= 1;
    goto l13;
l12:
    if (g.goalieflags[o] & 1) goto l13;
    if (g.goalieflags[o] & 2) {
        g.temp2[o] = 0;
        skateto(o, px & 0x8000 ? 0xFFFC : 4, g.pfgoal[o] ? 0xFF07 : 0xF9, SYM_rtss, a3);
        return;
    }
    if (r16(RAM_OFF_paddir + g.playerpad[o]) == 8) stopna(o);
l13:
    if (!g.pf2aip[o]) SetSPAFromA(o, (uint16_t)SYM_SPAgready);
    if (g.gmclock) return;
    if (!(g.temp5[o] & 0x8000)) {
        if (2 * o != g.puckc) g.temp5[o] = -1;
        else {
            if (NEG(g.Ypos[o], 0xBB) && !NEG(g.Ypos[o], 0xFF45)) g.temp5[o] = 0;
            g.temp5[o] = (int16_t)(g.temp5[o] - g.d7);
            if (g.temp5[o] < 0) AddPenalty2(o, PenGhold);
        }
    }
    if (g.pf2aip[o]) return;
    g.temp1[o] = (int16_t)(g.temp1[o] - g.d7);
    if (g.temp1[o] >= 0) goto l45;
    a = (uint16_t)((g.aidef[o] >> 1) + g.temp1[o]);
    g.temp1[o] = (int16_t)(a & 0x8000 ? 0 : a);
    if (!(g.playerpad[o] & 0x8000)) goto l23;
    d0 = (uint16_t)g.pucky[0];
    d1 = (uint16_t)(g.Ypos[o] ^ d0);
    if (d1 & 0x8000) {
        d0 = 0;
        d2 = g.pfgoal[o] ? 0xFF0C : 0xF4;
        goto l44;
    }
    g.temp4[o]--;
    if (g.temp4[o] < 0) g.temp4[o] = -1;
    if (2 * o != g.puckc) goto l23;
    if (g.temp5[o] < 0) g.temp5[o] = 0x5A;
    g.temp4[o] = -1;
    if (!((uint16_t)(g.temp5[o] - 0x5A) & 0x8000)) goto l24;
    if (RandomWord() < 0xC000) goto l24;
    y = g.pfteam[o] ? 0 : 0xC;
    for (int n = 5; n >= 0; n--, y += 2) {
        if (r16(RAM_OFF_pflags + y) & 0x1000) continue;
        a = r16(RAM_OFF_puckdist + y);
        if (a >= 0x23) continue;
        if (a >= 0x14) goto l24;
        g.pf2aip[o] = 0x5A;
        SetSPAFromA(o, (uint16_t)SYM_SPAgokneehold);
        return;
    }
    g.threat = 1;
    if (chk4pass(o, a3)) return;
    if (g.puckc < 0) return;
    goto l24;
l21:
    a = vtoa(d0, d1);
l22:
    g.facedir[o] = a;
    g.pfalock[o] = a;
    SetSPAFromA(o, (uint16_t)SYM_SPAgoaliepoke);
    g.goaliedivewait[o] = 0xF0;
    return;
l23:
    y = g.playerpad[o];
    if (y & 0x8000 || r16(RAM_OFF_padinputdone + y) != 1) goto t3;
    if (2 * o == g.puckc) goto l24;
    d0 = (uint16_t)(g.Xpos[14] - g.Xpos[o]);
    d1 = (uint16_t)(g.pucky[0] - g.Ypos[o]);
    if (r16(RAM_OFF_JoyPad + y) & 0x4000) {
        if (r16(RAM_OFF_paddir + y) == 8) goto t4;
        a = r16(RAM_OFF_paddir + y) & 7;
        goto dive;
    }
    if (!(r16(RAM_OFF_padnew + y) & 0x40)) goto l24;
    if (r16(RAM_OFF_paddir + y) == 8) goto l21;
    a = r16(RAM_OFF_paddir + y) & 7;
    goto l22;
t3:
    d0 = (uint16_t)(g.Xpos[14] - g.Xpos[o]);
    d1 = (uint16_t)(g.pucky[0] - g.Ypos[o]);
    if (!(g.puckc & 0x8000)) {
        if (r16(RAM_OFF_pfteam + ((uint16_t)g.puckc >> 1)) == g.pfteam[o]) goto l24;   /* (pfteam by the carrier's number, a byte index) */
        if (g.goaliedivewait[o]) goto l24;
        if (RandomWord() >= 0xA00) goto l24;
        if (g.puckdist[o] >= 0x23) goto l24;
        if (NEG(g.pucky[0], 0xFEF7) || !NEG(g.pucky[0], 0x109)) goto l24;
        goto l21;
    }
    if (g.temp4[o]) goto l24;
    if (g.puckdist[o] >= 0x2D) goto l24;
    if (NEG(g.pucky[0], 0xFEF7) || !NEG(g.pucky[0], 0x109)) goto l24;
    if (r16(RAM_OFF_tmnear + (a2 ^ 2)) >= 0x3C) goto l24;
    if (RandomWord() >= 0x800) goto l24;
t4:
    a = vtoa(d0, d1);
dive:
    g.facedir[o] = a;
    SetSPAFromA(o, (uint16_t)SYM_SPAgdive);
    g.goaliedivewait[o] = 0x168;
    a = (uint16_t)(g.CwdExciteLvl + 0xA);
    if (!(a & 0x8000)) g.CwdExciteLvl = a;
    g.pfalock[o] = 0x96;
    g.Crowdlevel = (uint16_t)(g.Crowdlevel + 0x96);
    g.crowdhold = 0x1E;
    return;
l24:
    if (!g.pfgoal[o]) { a0 = RAM_OFF_puckcross; d3 = 0x104; d4 = 0x108; }
    else { a0 = RAM_OFF_puckcross + 4; d3 = 0xFEFC; d4 = 0xFEF8; }
    if (2 * o != g.puckc) {
        GoaliePuckVector(o, &d0, &d1);
        d0 = vtoa(d0, d1);
        AdjustFacingDirection(o, d0);
    } else if (g.playerpad[o] & 0x8000) {
        d0 = (uint16_t)((g.pfgoal[o] ^ 1) << 2);
        AdjustFacingDirection(o, d0);
    }
    if (NEG(g.Ypos[o], 0xFEFB) || !NEG(g.Ypos[o], 0x105)) {
        if (g.playerpad[o] & 0x8000) {
            d2 = 0;
            d0 = 0;
            px = (uint16_t)g.Xpos[o];
            if (!NEG(px, 0xFFD3) && NEG(px, 0x2D)) d0 = px & 0x8000 ? 0xFF78 : sideline;
            goto l44;
        }
    }
    d0 = (uint16_t)g.Xpos[14];
    d1 = (uint16_t)g.pucky[0];
    logic_ag_clamp(o, &d0, &d1, d3);
    if (!NEG(d1, 0xFFD2) && NEG(d1, 0x2E)) { sd0 = d0; sd1 = d1; goto l31; }
    a = (uint16_t)g.puckvy[0] >> 9 & 0x7F;
    if (a & 0x40) a |= 0xFF80;
    d1 = (uint16_t)(logic_ag_lead(a) + g.pucky[0]);
    if (!NEG(d1, 0xE0) || NEG(d1, 0xFF20)) {
        if (!(g.passReceiverPlayerNum & 0x8000) || (g.puckc & 0x8000)) {
            a = (uint16_t)g.puckvx[0] >> 9 & 0x7F;
            if (a & 0x40) a |= 0xFF80;
            d0 = (uint16_t)(a + g.Xpos[14]);
            goto l30;
        }
        if (!(g.seed[0] & 0x180)) goto l29;
    } else if (g.seed[0] & 0x380) goto l29;
    d0 = (uint16_t)(logic_ag_lead((uint16_t)(int8_t)((uint16_t)g.puckvx[0] >> 8)) + g.Xpos[14]);
    goto l30;
l29:
    d0 = (uint16_t)((uint16_t)(int8_t)((uint16_t)g.puckvx[0] >> 8) + g.Xpos[14]);
l30:
    logic_ag_clamp(o, &d0, &d1, d3);
    sd0 = d0; sd1 = d1;
l31:
    d0 = ApproxLength(d0, d1);
    if (d0 < 0x1E) { d0 = sd0; d1 = sd1; }
    else {
        d2 = (uint16_t)(d0 + 1);
        d4 = g.sflags & 8 ? 0x1C : 0x14;
        d0 = sd0; d1 = sd1;
        cf = 1;                                           /* (the cmp before: a zero product keeps it) */
        uint32_t p = Mul16x8XS(d1, d4);
        int c = logic_div32s_carry(p, d2, r0, cf);
        d1 = Div32S(p, d2);
        d4 = (uint16_t)(d4 + 6 + c);                      /* (adc: the divide's carry) */
        d0 = Div32S(Mul16x8XS(d0, d4), d2);
        r0 = d0; r1 = d2;
        o = g.curobj >> 1;
    }
    d1 = (uint16_t)(d1 + d3);
    d2 = d1;
    y = g.playerpad[o];
    if (!(y & 0x8000)) {
        if (2 * o == g.puckc || !(r16(RAM_OFF_JoyPad + y) & 0x80)) goto l43;
        goto t3x;
    }
    if (r16(a0 + 2) >= 0x23) goto l44;
    a = r16(a0);
    if (NEG(a, 0xFFE7) || !NEG(a, 0x19)) goto l48;
    if (r16(a0 + 2) >= 0x13 || NEG(g.pucky[0], 0xFEF7) || !NEG(g.pucky[0], 0x109)) goto l43;
t3x:
    g.Xvel[o] = (int16_t)(g.Xvel[o] >> 1);                /* (cmp #$8000, ror: the sign kept) */
    g.Yvel[o] = (int16_t)(g.Yvel[o] >> 1);
    if (g.goalieflags[o] & 2) {
        d3 = (uint16_t)(g.puckdir[o] - g.facedir[o]) & 7;
        if (!d3) goto l33;
        a = d3;
        goto l41;
    }
    a = (uint16_t)g.puckvx[0] >> 10 & 0x3F;
    if (a & 0x20) a |= 0xFFC0;
    d0 = (uint16_t)(a + g.Xpos[14] - g.Xpos[o]);
    r0h = d0;
    r0 = logic_abs16(d0);
    a = (uint16_t)g.puckvy[0] >> 10 & 0x3F;
    if (a & 0x20) a |= 0xFFC0;
    d1 = (uint16_t)(a + g.pucky[0] - g.Ypos[o]);
    r1 = logic_abs16(d1);
    d0 = vtoa(d0, d1);
    if (d0 == 8) goto l33;
    d3 = (uint16_t)(d0 - g.facedir[o]) & 7;
    if (!d3) goto l33;
    a = d3;
    goto l41;
l32:
    if (!NEG(g.puckvy[0], 0x800) || NEG(g.puckvy[0], 0xF800)) goto l33;
    d0 = 8;
    goto l42;
l33:
    switch (g.facedir[o]) {
    case 0: a = r0h & 0x8000 ? 7 : 1; break;
    case 4: a = r0h & 0x8000 ? 1 : 7; break;
    case 1: case 5: a = NEG(r0, r1) ? 7 : 1; break;
    case 7: case 3: a = NEG(r1, r0) ? 7 : 1; break;
    default: a = g.seed[0] & 1; break;
    }
l41:
    if (a == 4) goto l32;
    d0 = a >> 2;
    if (g.attribute[o] & 0x0800) d0 ^= 1;
    a = d3;
    if (a >= 4) a = (uint16_t)(~a + 9);                   /* (eor, adc with the carry of the cmp) */
    if (a >= 2) { d0 = (uint16_t)(d0 + 6); goto l42; }
    if (!((uint16_t)(g.puckz - 8) & 0x8000)) goto l42;
    if (!((uint16_t)(g.puckvz - 0x800) & 0x8000)) goto l42;
    d0 = (uint16_t)(d0 + 4);
    if (r16(a0 + 2) < 9 || g.facedir[o] == 2 || g.facedir[o] == 6 || (g.puckc & 0x8000)) goto l42;
    d0 = (uint16_t)(d0 - 2);
l42:
    d0 = (uint16_t)(d0 << 1);
    a = m16((SYM_GoalieSaveList + d0) & 0xFFFFFF);
    g.pfalock[o] = a;
    SetSPAFromA(o, a);
    g.Crowdlevel = (uint16_t)(g.Crowdlevel + 0x96);
    g.crowdhold = 0x1E;
l43:
    d0 = r16(a0);
    if (!((uint16_t)(g.pucky[0] - 0xFC) & 0x8000) || ((uint16_t)(g.pucky[0] - 0xFF04) & 0x8000))
        d0 = g.Xpos[14] < 0 ? 0xFFE8 : 0x18;
l44:
    if (!(g.playerpad[o] & 0x8000)) return;
    y = (uint16_t)g.puckc;
    if (!(y & 0x8000) && g.pfteam[o] != r16(RAM_OFF_pfteam + y)) {
        uint16_t s = r16(RAM_OFF_SPA + y);
        if (s >= (uint16_t)SYM_SPAshotf && s < 0xF021
            && (logic_abs16(r16(RAM_OFF_Xvel + y)) >> 1) < logic_abs16(r16(RAM_OFF_Yvel + y))) {
            if (!g.goaliestopped) {
                g.Xvel[o] = 0;
                g.Yvel[o] = 0;
                g.goaliestopped++;
                return;
            }
        } else g.goaliestopped = 0;
    }
    sd0 = d0;
    d1 = (uint16_t)(d2 - (uint16_t)(int8_t)((uint16_t)g.Yvel[o] >> 8) - g.Ypos[o]);
    d0 = (uint16_t)(sd0 - (uint16_t)(int8_t)((uint16_t)g.Xvel[o] >> 8) - g.Xpos[o]);
    {
        uint16_t tmp0 = 2 * o == g.puckc ? 10 : 5;
        if (logic_abs16(d0) < tmp0 && logic_abs16(d1) < tmp0) { d0 = 0; d1 = 0; }
    }
    g.temp2b[o] = (int16_t)vtoa(d0, d1);
l45:
    if (!(g.playerpad[o] & 0x8000)) return;
    d2 = (uint16_t)g.temp2b[o];
    if ((uint16_t)(d2 - 7) == 0 || ((uint16_t)(d2 - 7) & 0x8000)) playeracc(d2);
    else stopna(o);
    return;
l48:
    if (!(g.puckc & 0x8000) || (g.iflags & 4)) goto l44;
    if (NEG(logic_abs16((uint16_t)g.Xpos[14]), 0x68)) goto l44;
    if (NEG(logic_abs16((uint16_t)g.puckvy[0]), 0x3800)) goto l44;
    if (NEG(g.pucky[0], 0xB8) && !NEG(g.pucky[0], 0xFF48)) goto l44;
    a = (uint16_t)g.puckvy[0];
    if (g.pfgoal[o]) a = (uint16_t)-a;
    if (NEG(a, 0xFC00)) goto l44;
    if (g.tmnear[0] < 0x132 || g.tmnear[1] < 0x132) goto l44;
    assinsert(o, agoalietopuck);
}

/* Turn goalie o's facing a step the short way toward want, at most a step per 6 ticks. */
void AdjustFacingDirection(int o, uint16_t want)
{
    uint16_t cur = g.facedir[o];
    if (g.goalieturnwait[o] == 0) {
        uint16_t diff = (uint16_t)(want - cur);
        if (diff) {
            uint16_t step = (uint16_t)((((uint16_t)-diff & 4) >> 1) - 1);   /* +1 or -1 */
            g.facedir[o] = (cur + step) & 7;
            g.goalieturnwait[o] = 6;
            return;
        }
    }
    if (g.goalieturnwait[o] == 0) return;
    uint16_t w = (uint16_t)(g.goalieturnwait[o] - g.timestep);
    g.goalieturnwait[o] = w & 0x8000 ? 0 : w;
}

/* d0 / d1 = the vector from goalie o to the puck; when one of them is behind the goal line ($108)
 * and the other in front, d1 = +-1 so he faces out. */
void GoaliePuckVector(int o, uint16_t *d0, uint16_t *d1)
{
    *d0 = (uint16_t)(g.Xpos[14] - g.Xpos[o]);
    *d1 = (uint16_t)(g.pucky[0] - g.Ypos[o]);
    uint16_t y = (uint16_t)g.Ypos[o], py = (uint16_t)g.pucky[0];
    if (y & 0x8000) {
        if (NEG(y, 0xFEF8)) return;
        if (NEG(py, 0xFEF8)) *d1 = 1;
    } else {
        if (!NEG(y, 0x108)) return;
        if (!NEG(py, 0x108)) *d1 = 0xFFFF;
    }
}

/* Assignment $18 (the puck most of the time): the first time, its timers reset (still puck $78,
 * the penalty shot's count back); then pucknorm_move. */
void pucknorm(int x, int a3, uint16_t d0, uint16_t a0)
{
    if (g.pflags[14] & 2) {
        g.pflags[14] &= 0xFFFD;
        g.temp1[14] = 0;
        g.temp2[14] = 0;
        g.temp2b[14] = 0x78;
        g.pspuckback = 0;
    }
    pucknorm_move(x, a3, d0, a0);
}

/* The puck (x) moves: the goal-line crossing times run down, and every 5 frames they are worked
 * out again (logic_puck_cross); a carried puck is touched and follows his stick (a quarter of the way
 * to his hot spot, his velocity); icing and offsides; with the clock running, during a penalty
 * shot a puck going back toward the shooter's end for $30 frames ends it, and a puck that has not
 * moved for $78 frames is out of play (PenOOP); a puck at rest on the ice stops spinning; then its
 * collisions (checkpuckcoll). d0 and a0 are the direct page's as the caller left them (d0 for
 * ChkOffsides' empty spots, a0 for puckstick: a2touchpuck leaves the carrier's team there). */
void pucknorm_move(int x, int a3, uint16_t d0, uint16_t a0)
{
    g.puckcross[1] = (uint16_t)(g.puckcross[1] - g.d7);
    g.puckcross[3] = (uint16_t)(g.puckcross[3] - g.d7);
    {
        uint16_t t = (uint16_t)g.temp1[14];
        unsigned c = t >= g.d7;
        t = (uint16_t)(t - g.d7);
        g.temp1[14] = (int16_t)t;
        if (t & 0x8000) {
            g.temp1[14] = (int16_t)(t + 5 + c);
            logic_puck_cross(0x108, 0);
            d0 = logic_puck_cross(0xFEF8, 4);
        }
    }
    if (!(g.puckc & 0x8000)) {
        uint16_t a2 = (uint16_t)g.puckc;
        if (a2 < 0x18) a0 = r16(RAM_OFF_pfteam + a2) ? 2 : 0;
        a3 = a2touchpuck(a2, a3, x, &d0);
        int16_t hx, hy;
        GetHot(a2 >> 1, &hx, &hy);
        d0 = (uint16_t)hx;
        uint16_t t = (uint16_t)((uint16_t)(hx + r16(RAM_OFF_Xpos + a2) - g.Xpos[14]) >> 2);
        if (t & 0x2000) t |= 0xC000;
        g.Xpos[14] = (int16_t)(t + g.Xpos[14]);
        t = (uint16_t)((uint16_t)(hy + r16(RAM_OFF_Ypos + a2) - g.pucky[0]) >> 2);
        if (t & 0x2000) t |= 0xC000;
        g.pucky[0] = (int16_t)(t + g.pucky[0]);
        g.puckvx[0] = (int16_t)r16(RAM_OFF_Xvel + a2);
        g.puckvy[0] = (int16_t)r16(RAM_OFF_Yvel + a2);
    }
    puckIChk();
    ChkOffsides(d0);
    if (g.gmclock) goto l13;
    if (!(g.puckc & 0x8000)) { g.pspuckback = 0; goto l12; }
    if (g.PenShotActive) {
        int back;
        if ((g.gmode & 2) ? g.BA_Team != 0 : g.BA_Team == 0) back = !((uint16_t)(g.puckvy[0] - 1) & 0x8000) ? 0 : 1;
        else back = (g.puckvy[0] & 0x8000) ? 0 : 1;
        if (back) {
            g.pspuckback++;
            if (g.pspuckback < 0x30) goto l10;
            EndPenaltyShotPlay(x);
        }
    }
    g.pspuckback = 0;
l10:
    if (g.Xpos[14] == g.OldXpos[14] && g.pucky[0] == g.OldYpos[14]) {
        g.temp2b[14]--;
        if (g.temp2b[14] < 0) AddPenalty2(x, PenOOP);
        goto l13;
    }
l12:
    g.temp2b[14] = 0x78;
l13:
    if (!(((uint16_t)g.puckvz & 0xFF00) | (uint16_t)g.puckz)) puckunflip();
    checkpuckcoll(x, a3, a0);
}

/* Spin the puck: its facing flipped by bit 0 of d0, its flip animation started. */
void puckflip(uint16_t d0)
{
    g.facedir[14] = (uint16_t)((d0 & 1) ^ g.facedir[14]) & 3;
    g.SPAcnt[14] = 0xFFFF;
    SetSPAFromA(14, (uint16_t)SYM_SPApflip);
}

/* The puck slides and its spin restarts: during the spin frames its face turns around. */
void puckunflip(void)
{
    if (g.SPAnum[14] >= 8 && g.SPAnum[14] < 0x18) g.facedir[14] ^= 2;
    g.facedir[14] |= 4;
    g.SPAnum[14] = 0;
    g.SPAcnt[14] = 0xFFFF;
}

/* Where the puck will be soon: its position plus half the high byte of its velocity. */
void skatetopuckinit(uint16_t *d0, uint16_t *d1)
{
    uint16_t a = (uint16_t)(g.puckvx[0] >> 9 & 0x7F);
    if (a & 0x40) a |= 0xFF80;
    *d0 = (uint16_t)(a + g.Xpos[14]);
    a = (uint16_t)((uint16_t)g.puckvy[0] >> 9 & 0x7F);
    if (a & 0x40) a |= 0xFF80;
    *d1 = (uint16_t)(a + g.pucky[0]);
}

/* A computer player with the puck looks for a shot: in the last seconds with the clock running he
 * shoots; with nothing special on, a threat and 1 in 4 he dumps the puck in; otherwise a random
 * roll on his shot odds (better near the goal, worse with the goalie set, an opponent in the way
 * doubling them) decides, when he is in front of the goal line. Returns nonzero when he shoots
 * (CompShoot: his caller is ended too). */
int chk4shot(int o)
{
    if (!g.gmclock && g.gameclock[0] < 5) { CompShoot(o); return 1; }
    if (!g.PenShotActive && chkpk(o) && g.threat && !NEG(g.Ypos[o], 0xFF13) && NEG(g.Ypos[o], 0xED)
        && !(g.seed[0] & 3)) {
        StartDumpIn(o);
        return 0;
    }
    int x = o;
    uint16_t d4 = (uint16_t)((uint16_t)(0x20 - g.spodds[o]) << 4);
    uint16_t d1 = (uint16_t)((g.pfgoal[o] ? 0x108 : 0xFEF8) - g.pucky[0]);
    uint16_t px = (uint16_t)g.Xpos[14];
    if (!NEG(d1, 0x64) || NEG(d1, 0xFF9C) || !NEG(px, 0x64) || NEG(px, 0xFF9C)) goto roll;
    {
        uint16_t d0 = (uint16_t)-px;
        Mul8S(d0, d0);
        Mul8S(d1, d1);                                    /* (the squared distance, compared with $2711 and dropped) */
        x = g.curobj >> 1;
        d4 >>= 4;
        uint16_t d5 = vtoa(d0, d1);
        uint16_t y = g.curobj < 0xC ? 0xC : 0;
        for (int d3 = 5; d3 >= 0; d3--, y += 2) {
            if (!r16(RAM_OFF_position + y)) {
                if (r16(RAM_OFF_pf2aip + y)) { d3 = 0; d4 = 1; }
            } else if (((uint16_t)(r16(RAM_OFF_puckdir + y) - 4) & 7) == d5) d4 = (uint16_t)(d4 << 1);
        }
    }
roll:
    if (randomd0A(d4) >= 9) return 0;
    uint16_t d0 = (uint16_t)g.pucky[0];
    if (!g.pfgoal[x]) d0 = (uint16_t)-d0;
    if ((d0 & 0x8000) || ((uint16_t)(0x108 - d0) & 0x8000)) return 0;
    if (g.PenShotActive && !((uint16_t)((0xB0 >> 2) + 0x58 - d0) & 0x8000)) return 0;
    if (g.sflags & 0x8000) return 0;
    CompShoot(x);
    return 1;
}

/* A computer shot by player o (a3 after the aim) goes to the open side when the goalie, where he
 * will be, covers the middle: passdir 1-4 or 5-8 at random, 0 when he does not, 8 with no goalie. */
void shotdiradj(int o, int a3)
{
    if (!(g.playerpad[o] & 0x8000)) return;
    uint16_t d0 = 8;
    uint16_t y = g.pfteam[o] ? 0 : 0xC;
    int n;
    for (n = 0; n < 6 && r16(RAM_OFF_position + y); n++) y = (uint16_t)(y + 2);
    if (n < 6) {
        int16_t v = (int8_t)(r16(RAM_OFF_Xvel + y) >> 8);
        d0 = (uint16_t)((uint16_t)(v >> 1) + r16(RAM_OFF_Xpos + y) - g.Xpos[14]);
        v = (int8_t)(r16(RAM_OFF_Yvel + y) >> 8);
        uint16_t d1 = (uint16_t)((uint16_t)(v >> 1) + r16(RAM_OFF_Ypos + y) - g.pucky[0]);
        uint16_t d2 = ApproxLength(d1, d0);
        uint16_t gy = g.pfgoal[o] ? 0x108 : 0xFEF8;
        uint16_t d3 = 0x12;
        uint16_t d5 = CalcAngleOffset(d0, d1, d2, &d3, gy);
        d3 = (uint16_t)-0x12;
        uint16_t d4 = (uint16_t)(CalcAngleOffset(d0, d1, d2, &d3, gy) + d5);
        d0 = 0;
        if (!NEG(d4, 0xFFD3) && NEG(d4, 0x2D)) {
            if (g.pfgoal[a3]) d4 = (uint16_t)-d4;
            d0 = (uint16_t)((RandomWord() & 3) + 1);
            if (d4 & 0x8000) d0 = (uint16_t)(d0 + 4);
        }
    }
    g.passdir = d0;
}

/* The cross product of the goalie vector d0 / d1 and (d3 / d4 - the puck), divided by d2 (*d3 is
 * left the point's x from the puck). */
uint16_t CalcAngleOffset(uint16_t d0, uint16_t d1, uint16_t d2, uint16_t *d3, uint16_t d4)
{
    *d3 = (uint16_t)(*d3 - g.Xpos[14]);
    uint32_t p1 = Mul16S((uint16_t)(d4 - g.pucky[0]), d0);
    uint32_t p2 = Mul16S(d1, *d3);
    return Div32S(p1 - p2, d2);
}

/* Computer player o shoots: the swing time temp2b is the distance to the goal line / 8, at most
 * 20, and the assignment becomes assshoot ($13). (The original drops its caller's return address:
 * the caller returns right after.) */
void CompShoot(int o)
{
    uint16_t d0 = (uint16_t)g.pucky[0];
    if (!g.pfgoal[o]) d0 = (uint16_t)-d0;
    uint16_t t = (uint16_t)(0x108 - d0) >> 3;
    if (t >= 0x14) t = 0x14;
    g.temp2[o] = 0;
    g.temp2b[o] = (int16_t)t;
    assreplace(o, ashoot);
}

/* Assignment $13: a computer shot: the first time it starts (SetShotMode); with shot mode over, the
 * assignment is over; meanwhile the swing timer temp2b counts down, releasing the shot button (d2
 * cbut) when it runs out (ShotMode, the pad direction from temp1). */
void assshoot(int o, int a3)
{
    if (g.pflags[o] & pfna) {
        g.pflags[o] &= 0xFFFD;
        SetShotMode(o);
        return;
    }
    if (!(g.sflags & 8)) { assexit(o); return; }
    uint16_t d2 = 0;
    g.temp2b[o] = (int16_t)(g.temp2b[o] - g.d7);
    if (g.temp2b[o] < 0) d2 |= 0x80;
    ShotMode(o, (uint16_t)g.temp1[o], d2, a3);
}

/* Start a shot by player o: no pass direction, shot mode (sflags 8), aimed at the goal, speed 15,
 * the forehand or backhand shot. */
void SetShotMode(int o)
{
    g.passdir = 8;
    g.sflags |= 8;
    uint16_t d0 = (uint16_t)(0 - g.Xpos[o]);
    uint16_t d1 = (uint16_t)((g.pfgoal[o] ? 0x128 : 0xFED8) - g.Ypos[o]);
    d0 = vtoa(d0, d1);
    g.passspeed = 0xF;
    SetSPA(o, (uint16_t)(Findhittype(o, &d0) ? SYM_SPAshotb : SYM_SPAshotf));
}

/* Shot input for player o (d0 the pad direction, d2 the changed buttons): only the carrier in a shot
 * animation; at its last frame ($18) he shoots; the pad aims, the windup builds the speed by the
 * frames elapsed, and letting go of the button jumps the animation on ($1C - the frame, shooting
 * at $18 or past). Otherwise shot mode ends (sflags 8). */
void ShotMode(int o, uint16_t d0, uint16_t d2, int a3)
{
    if (2 * o != g.puckc || g.SPA[o] < (uint16_t)SYM_SPAshotf || g.SPA[o] >= 0xF021) { g.sflags &= (uint16_t)~8; return; }
    if (g.SPAnum[o] >= 0x18) { doshot(o, a3); return; }
    if (!(d0 & 8)) g.passdir = d0 & 7;
    if (g.SPAnum[o] >= 0x10) return;
    g.passspeed = (uint16_t)(g.passspeed + g.d7);
    if (!(d2 & cbut)) return;
    g.SPAnum[o] = (uint16_t)(0x1C - g.SPAnum[o]);
    if (g.SPAnum[o] < 0x18) return;
    g.SPAnum[o] = 0x18;
    doshot(o, a3);
}

/* The stick is at the puck: player o shoots toward the goal (shotdiradj may aim a computer shot at
 * the open side; a3 after). The shot speed from the windup (a backhand loses a quarter) and his shot
 * power and energy; the aim (the shotsets spot for passdir) spread by his accuracy unless the roll
 * says it is on target (or in a highlight); lifted by the height from shotsets. The shot sound (1,
 * 2 for a hard one; 7 when he does not have the puck), the puck kept moving toward the goal line.
 * (The original keeps the sound, the height, and the aim's y and x on the stack, adding the spread
 * into them in place.) */
void doshot(int o, int a3)
{
    shotdiradj(o, a3);
    uint16_t sound = 7;
    g.sflags &= (uint16_t)~8;
    g.pfalock[o] = 8;
    g.shotplayer = (uint16_t)(2 * o);
    if (2 * o == g.puckc) {
        sound = 1;
        g.sflags |= 0x1000;
        if (g.SPA[o] == (uint16_t)SYM_SPAshotb) {
            sound = 1;
            g.passspeed = (uint16_t)(-(g.passspeed >> 2) + g.passspeed);
        }
        g.lastshotspeed[0] = g.passspeed;
        if (g.passspeed >= 0x1E) sound = 2;
        uint16_t m = (uint16_t)(makepde(g.shotspd[o], o) + 0x14);
        uint32_t p = Mul16x8U(m, g.passspeed);
        g.passspeed = (uint16_t)(Mul16U(0x2570, (uint16_t)p) >> 16);
        if (g.breakaway) { CheckBreakaway(0); g.breakaway = g.IsBreakaway; }
        int x = g.curobj >> 1;
        g.puckc = -1;
        g.nopuck[x] = 0x10;
        g.lastplayer[0] = (uint16_t)x;
        uint16_t gy = g.pfgoal[x] ? 0x108 : 0xFEF8;
        uint32_t t = SYM_shotsets + (uint16_t)(g.passdir << 2);
        uint16_t ax = (uint16_t)(m16(t) - g.Xpos[14]);       /* (the stack: height, aim y, aim x) */
        uint16_t height = m16(t + 2);
        uint16_t ay = (uint16_t)(gy - g.pucky[0]);
        uint16_t d3 = ApproxLength(ax, ay);
        if (!d3) d3 = 1;
        if (!(g.gmode & gmhl) && (d3 >= 0xC9 || randoma8((uint16_t)(0x10 + g.shotacc[x])) < 0xF)) {
            uint16_t a = (uint16_t)((g.passspeed >> 3) - g.shotacc[x] + 0x10);
            uint16_t d0 = (uint16_t)((uint16_t)Mul16U(a, d3) >> 6);
            if (d3 < 0xFB) d0 >>= 1;
            if (d0 >= sideline) d0 = sideline;
            uint16_t spread = d0;
            ax = (uint16_t)(randomas(d0) + ax);
            d0 = spread;
            if (d0 >= 0x3D) { d0 = 0x3C; spread = 0x3C; }
            if (ay & 0x8000) d0 >>= 1;
            ay = (uint16_t)(ay + randomd0s(d0));
            height = (uint16_t)(randomd0A(spread >> 1) + height);
        }
        g.puckvx[0] = (int16_t)(Div32S(Mul16S(Mul8XS(0x44, g.passspeed), ax), d3) << 1);
        g.puckvy[0] = (int16_t)(Div32S(Mul16S(Mul8XS(0x44, g.passspeed), ay), d3) << 1);
        if (height) {
            uint32_t q = Mul16x8U(height, g.passspeed);
            q = Mul16x8U((uint16_t)q, 0x44);
            uint16_t d1 = (uint16_t)(Div32U(q, d3) << 1);
            uint16_t r0 = Div32U(Mul16U(0xB33, d3), g.passspeed);
            uint16_t vz = (uint16_t)((r0 >> 1) + d1 + (r0 & 1));   /* (lsr's carry into the adc) */
            g.puckvz = (int16_t)(vz >= 0x1801 ? 0x1800 : vz);
        }
    }
    PuckSfx(sound);
    uint16_t gy = g.pfgoal[a3] ? 0x108 : 0xFEF8;
    if (((uint16_t)(gy - g.pucky[0]) ^ (uint16_t)g.puckvy[0]) & 0x8000) g.puckvy[0] = (int16_t)-g.puckvy[0];
    if (g.PenShotActive) assreplace(a3, anearest);
}

/* Assignment $10: a computer puck carrier on a breakaway skates the path to the net (no avoidance)
 * and, once his facing turns from the path's (at random), shoots a one-timer at the goal's side;
 * with the clock stopped he glides back. Anyone else's assignment is over. */
void assbreakaway(int o, int a3)
{
    if (2 * o != g.puckc || !(g.playerpad[o] & 0x8000)) { assexit(o); return; }
    if (g.gmclock) {
        GlideBack(o);
        g.nopuck[o] = 0x3C;
        donothing(o, a3);
        return;
    }
    uint16_t d0 = (uint16_t)g.Ypos[o];
    if (!g.pfgoal[o]) d0 = (uint16_t)-d0;
    if (g.pflags[o] & 2) {
        g.pflags[o] &= 0xFFFD;
        g.temp1[o] = 0;
        g.temp2[o] = 0;
        g.temp2b[o] = 8;
        g.sopathpoint = 0;
        g.temp3[o] = (int16_t)(g.seed[0] & 3);
        logic_sopath_start(o, &d0);
    }
    if (!(g.sopathnext & 0x8000)) {
        if (!NEG(d0, g.sopathnext)) {
            logic_sopath_next();
            g.sopathface = g.facedir[o];
        }
    } else {
        uint16_t diff = (uint16_t)(g.facedir[o] - g.sopathface);
        if (diff && !(RandomWord() & (((uint16_t)(diff + 1) & 7) >= 3 ? 0x600 : 0xF80))) {
            uint16_t dir = (uint16_t)((RandomWord() & 1) + 2);
            if (g.sopathside & 0x8000) dir = (uint16_t)(dir + 3);
            g.passdir = dir;
            g.passspeed = 0x14;
            uint16_t e0 = (uint16_t)(0 - g.Xpos[o]);
            uint16_t e1 = (uint16_t)((g.pfgoal[o] ? 0x108 : 0xFEF8) - g.Ypos[o]);
            e0 = vtoa(e0, e1);
            SetSPAFromA(o, (uint16_t)(Findhittype(o, &e0) ? SYM_SPAonetimeb : SYM_SPAonetimef));
            updateanim(o);
            g.SPAcnt[o] = 2;
            doshot(o, a3);
            return;
        }
    }
    uint16_t d1 = g.sopathy;
    if (!g.pfgoal[o]) d1 = (uint16_t)-d1;
    g.temp2[o] = (int16_t)(g.temp2[o] - g.impactstep);
    skateto(o, g.sopathx, d1, SYM_assbreakaway_nocallback, a3);
}

/* Player o's swing for direction *d0 (made relative to his facing): 0 forehand, 1 backhand. */
uint16_t Findhittype(int o, uint16_t *d0)
{
    *d0 = (uint16_t)(g.facedir[o] - *d0) & 7;
    return m8(SYM_Findhittype_1 + (g.attribute[o] & 0x0800 ? 0 : 3) + *d0);
}

/* passdir = player o's facing (and sfspdir), unless he is the goalie with the puck just behind the
 * net (x -16..15, y $108-$10F). */
void setpassmode(int o)
{
    if (g.position[o] == 0 && !NEG(g.Xpos[14], 0xFFF0) && NEG(g.Xpos[14], 0x10)) {
        uint16_t y = (uint16_t)g.pucky[0];
        if (!NEG(y, 0x108) || NEG(y, 0xFEF8)) {
            if (y < 0x110) return;
        }
    }
    g.passdir = g.facedir[o] & 7;
    g.sflags |= sfspdir;
}

/* Assignment $15: waiting for a pass. Until the puck is there (passwait) and while it is loose:
 * a one-timer is asked for (the pad's shoot button, or at random for a computer player in the
 * attacking zone with no pads on his team) and the one-timer swing starts toward the goal; when
 * the stick meets the puck he takes it and shoots at once (a2touchpuck, doshot). Otherwise (the
 * wait over, the puck taken, the swing done) the assignment is over. */
void asspassrec(int o, uint16_t a2, int a3)
{
    if (g.pflags[o] & pfna) {
        g.pflags[o] = (uint16_t)((g.pflags[o] & 0xFFFD) | 1);
        g.temp2[o] = 0;
        g.temp2b[o] = 8;
    }
    uint16_t pw = (uint16_t)(g.passwait[o] - g.timestep);
    g.passwait[o] = pw;
    if ((pw & 0x8000) || !(g.puckc & 0x8000)) goto over;
    if (!g.onetimerreq) {
        uint16_t y = g.playerpad[o];
        if (!(y & 0x8000)) {
            uint16_t pn = r16(RAM_OFF_padnew + y);
            if (pn & 0x8000) goto over;
            if (pn & 0x80) { g.onetimerreq++; goto swing; }
        }
        if (!r16(RAM_OFF_teampads + a2)
            && (g.pfgoal[o] ? !NEG(g.Ypos[o], 0x58) : NEG(g.Ypos[o], 0xFFA8)) && !(RandomWord() & 0x80)) {
            g.onetimerreq++;
            goto swing;
        }
        if (g.puckc & 0x8000) return;
        goto over;
    }
swing:
    if (g.SPA[o] != (uint16_t)SYM_SPAonetimef && g.SPA[o] != (uint16_t)SYM_SPAonetimeb) {
        g.tmOneTimerSwings[NEG(2 * o, 0xC) ? 0 : 1]++;
        uint16_t d0 = (uint16_t)(0 - g.passtargetx);
        uint16_t d1 = (uint16_t)((g.pfgoal[o] ? 0x108 : 0xFEF8) - g.passtargety);
        d0 = vtoa(d0, d1);
        SetSPAFromA(o, (uint16_t)(Findhittype(o, &d0) ? SYM_SPAonetimeb : SYM_SPAonetimef));
        return;
    }
    g.nopuck[o] = 0xA;
    if (g.SPAnum[o] >= 0x10) goto over;
    {
        int16_t hx, hy;
        GetHot(o, &hx, &hy);
        uint16_t d0 = (uint16_t)(g.Xpos[o] + hx - g.Xpos[14]);
        uint16_t d1 = (uint16_t)(g.Ypos[o] + hy - g.pucky[0]);
        uint16_t len = ApproxLength(d1, d0);
        if (len >= 8) {
            if ((g.puckc & 0x8000) || 2 * o == g.puckc) return;
            goto over;
        }
        g.SPAcnt[o] = 0;
        g.puckc = (int16_t)(2 * o);
        uint16_t y = g.playerpad[o];
        g.passdir = y & 0x8000 ? 8 : r16(RAM_OFF_paddir + y);
        g.passspeed = 0x24;
        g.pfalock[o] = 0x24;
        if (!g.gmclock) g.tmOneTimers[NEG(2 * o, 0xC) ? 0 : 1]++;
        g.onetimer = 1;
        uint16_t v = (uint16_t)(g.CwdExciteLvl + 0xA);
        if (!(v & 0x8000)) g.CwdExciteLvl = v;
        a3 = a2touchpuck((uint16_t)(2 * o), a3, o, 0);
        doshot(o, a3);
    }
over:
    g.passReceiverPlayerNum = 0xFFFF;
    g.pfalock[o] = 0;
    g.onetimerreq = 0;
    g.pflags[o] &= 0xFFFE;
    assexit(o);
}

/* A computer player o with the puck looks for a pass (1 in 2 or so without a threat): a random
 * teammate, available, ahead of him or not too far back (and on his side of the blue line with
 * offsides on), with no opponent closer to the puck in that direction. After the pass a skater's
 * assignment is over: returns nonzero, his caller ended too. */
int chk4pass(int o, int a3)
{
    if (!g.threat && randoma8((uint16_t)(0x10 + g.spodds[o])) >= 9) return 0;
    uint16_t d0 = randoma8(6);
    if (2 * o >= 0xC) d0 = (uint16_t)(d0 + 6);
    uint16_t px = (uint16_t)g.Xpos[14], py = (uint16_t)g.pucky[0];
    if (g.position[o] && !NEG(px, 0xFFD7) && NEG(px, 0x29) && (NEG(py, 0xFF33) || !NEG(py, 0xCD))) return 0;
    d0 = (uint16_t)(d0 << 1);
    if (2 * o == d0) return 0;
    uint16_t y = d0;
    uint16_t p = r16(RAM_OFF_position + y);
    if (!p || (p & 0x8000)) return 0;
    if ((r16(RAM_OFF_pflags + y) & 0x1000) | r16(RAM_OFF_pfalock + y)) return 0;
    uint16_t e0 = r16(RAM_OFF_Ypos + y), e1 = (uint16_t)g.Ypos[o];
    if (!g.pfgoal[o]) { e0 = (uint16_t)-e0; e1 = (uint16_t)-e1; }
    if ((g.gmode & gmoffs) && (((uint16_t)(e1 - 0x58) ^ (uint16_t)(e0 - 0x58)) & 0x8000)) return 0;
    if (NEG(e0, 0x58) && NEG((uint16_t)(e0 - e1), 0xFFF1)) return 0;
    g.passdir = (uint16_t)(r16(RAM_OFF_puckdir + y) - 4) & 7;
    uint16_t d2 = r16(RAM_OFF_puckdist2 + y);
    uint16_t z = 2 * o >= 0xC ? 0 : 0xC;
    for (int d3 = 5; d3 >= 0; d3--, z += 2)
        if (d2 >= r16(RAM_OFF_puckdist2 + z) && ((uint16_t)(r16(RAM_OFF_puckdir + z) - 4) & 7) == g.passdir) return 0;
    dopass(o, a3);
    if (!r16(RAM_OFF_position + g.curobj)) return 0;
    assexit(g.curobj >> 1);
    return 1;
}

/* Pass mode input for player o: the pass button changing (d2 $8000) passes; a pad direction (d0,
 * bit 3 clear) becomes passdir and passes. */
void passmode(int o, uint16_t d0, uint16_t d2, int a3)
{
    if (!(d2 & 0x8000)) {
        if (d0 & 8) return;
        g.passdir = d0 & 7;
    }
    dopass(o, a3);
}

/* Player o passes in passdir: the puck goes loose, the pass speed by his accuracy (a goalie 7); the
 * teammate (by a3's team... by o's) most nearly in that direction (puckdist2, $1000 more one step
 * off) gets it (dopass_count), else it goes along passdir plus half the passer's velocity. Then the
 * pass swing (as g.curobj). */
void dopass(int o, int a3)
{
    g.onetimerreq = 0;
    g.sflags &= (uint16_t)~4;
    g.puckc = -1;
    g.nopuck[o] = 0x10;
    g.lastplayer[0] = (uint16_t)o;
    uint16_t d0 = g.position[o] ? g.passacc[o] : 7;
    g.passspeed = (uint16_t)((d0 << 2) + 0x90);
    uint16_t d4 = 0xFFFF, a0 = 0;
    uint16_t a1 = 2 * o >= 0xC ? 0xC : 0;
    uint16_t y = 0;                                       /* (the Y the loop leaves: the last teammate looked at) */
    for (int d3 = 5; d3 >= 0; d3--, a1 += 2) {
        if (2 * o == a1) continue;
        y = a1;
        uint16_t p = r16(RAM_OFF_position + a1);
        if ((p & 0x8000) || !p || (r16(RAM_OFF_pflags + a1) & 0x1000)) continue;
        uint16_t a = (uint16_t)(r16(RAM_OFF_puckdir + a1) - g.passdir - 4) & 7;
        uint16_t r0 = 0;
        if (a) {
            if (a != 1 && a != 7) continue;
            r0 = 0x1000;
        }
        uint32_t s = (uint32_t)r0 + r16(RAM_OFF_puckdist2 + a1);
        if (s > 0xFFFF || s >= d4) continue;
        d4 = (uint16_t)s;
        a0 = a1;
    }
    if (!(d4 & 0x8000)) {
        dopass_count(a3, a0, a3, y);
        PuckSfx(0);
    } else {
        uint32_t t = SYM_dirtab + (uint16_t)(g.passdir << 2);
        int x = g.curobj >> 1;
        uint16_t r3 = (uint16_t)(Mul8XS(0x50, (uint16_t)((int16_t)rom16(t + 2) >> 1)) << 1);
        g.puckvy[0] = (int16_t)((g.Yvel[x] >> 1) + r3);
        r3 = (uint16_t)(Mul8XS(0x50, (uint16_t)((int16_t)rom16(t) >> 1)) << 1);
        g.puckvx[0] = (int16_t)((g.Xvel[x] >> 1) + r3);
        g.puckvz = (int16_t)(RandomWord() & 0xFFF);
    }
    dopass_swing(g.curobj >> 1, a3);
}

/* The pass once the puck's velocity is set (dopass, assdumpin): a goalie never passes back toward
 * his net; the pass swing (SPAgswing, or forehand / backhand), locked; a human goalie stops and his
 * pad picks its player again (findpc, a3 as given). */
void dopass_swing(int o, int a3)
{
    if (g.position[o] == 0) {
        int neg = (g.puckvy[0] & 0x8000) != 0;
        if (g.pfgoal[o] ? neg : !neg) g.puckvy[0] = (int16_t)-g.puckvy[0];
    }
    uint16_t d0 = vtoa((uint16_t)g.puckvx[0], (uint16_t)g.puckvy[0]);
    uint16_t anim = (uint16_t)SYM_SPAgswing;
    if (g.position[o]) anim = (uint16_t)(Findhittype(o, &d0) ? SYM_SPApassb : SYM_SPApassf);
    SetSPA(o, anim);
    g.pfalock[o] = 1;
    if (g.position[o] || (g.playerpad[o] & 0x8000)) return;
    g.Xvel[o] = 0;
    g.Yvel[o] = 0;
    findpc(o, g.playerpad[o], a3);
}

/* The pass to receiver a0 (player o's team, a3 the passer): counted (clock running), the other
 * goalie's timer raised, the receiver gets asspassrec ($15) and is aimed at where his stick will be
 * (his one-timer frame's hot spot) after the puck's travel, at a speed by the distance. */
void dopass_count(int o, uint16_t a0, int a3, uint16_t y)
{
    uint16_t a2 = loadTeamStruct(o);
    if (!g.gmclock) {
        y = a2;                                           /* (with the clock stopped Y stays as the caller left it) */
        w16(RAM_OFF_tmpassatt + a2, (uint16_t)(r16(RAM_OFF_tmpassatt + a2) + 1));
    }
    uint16_t gx = r16((uint16_t)(RAM_OFF_topgoalie + y));
    w16((uint16_t)(RAM_OFF_temp1 + gx), (uint16_t)((r16((uint16_t)(RAM_OFF_aidef + gx)) >> 1) + 1 + r16((uint16_t)(RAM_OFF_temp1 + gx))));
    g.passReceiverPlayerNum = a0;
    assinsert(a0 >> 1, apassrec);
    uint16_t save = r16(RAM_OFF_frame + a0);
    uint16_t dir = r16(RAM_OFF_attribute + a0) & 0x0800 ? (uint16_t)(0 - r16(RAM_OFF_facedir + a0)) : r16(RAM_OFF_facedir + a0);
    uint16_t t = rom16(SYM_SPAonetimef + (uint16_t)((dir & 7) << 1));
    w16(RAM_OFF_frame + a0, rom16((SYM_SPAonetimef & 0xFF0000) | t));
    int16_t hx, hy;
    GetHot(a0 >> 1, &hx, &hy);
    w16(RAM_OFF_frame + a0, save);
    uint16_t d1 = (uint16_t)(hy + r16(RAM_OFF_Ypos + a0) - g.pucky[0]);
    uint16_t d0 = (uint16_t)(hx + r16(RAM_OFF_Xpos + a0) - g.Xpos[14]);
    uint16_t vx = r16(RAM_OFF_Xvel + a0), vy = r16(RAM_OFF_Yvel + a0);
    uint16_t d6 = 0x18;
    uint16_t d2 = (uint16_t)((Mul16XS((uint16_t)(d6 << 4), vx) >> 16) + d0);
    uint16_t d3 = (uint16_t)((Mul16XS((uint16_t)(d6 << 4), vy) >> 16) + d1);
    uint16_t d4 = ApproxLength(d3, d2);
    uint16_t a = DivX8U((uint16_t)(d4 << 1), 3);
    if (a < 0x40 || a >= 0x50) {
        if (a < 0x40) { d6 = d4 >> 2; a = 0x40; }
        else { d6 = DivX8U(d4, 5); a = 0x50; }
        d2 = (uint16_t)((Mul16XS((uint16_t)(d6 << 4), vx) >> 16) + d0);
        d3 = (uint16_t)((Mul16XS((uint16_t)(d6 << 4), vy) >> 16) + d1);
        d4 = ApproxLength(d3, d2);
    }
    logic_pass_launch(a0, a2, d2, d3, d4, a, d6, a3);
}

/* assdumpin's target: dumpinplayer = o, dumpintarget and passdir from where he is. */
void DumpInTarget(int o)
{
    g.dumpinplayer = (uint16_t)(2 * o);
    if (!g.position[o]) {
        g.dumpintarget = 0;
        g.passdir = 0;
        if (g.pfgoal[o]) return;
        g.dumpintarget = 0xC;
        g.passdir = 4;
        return;
    }
    if (!g.pfgoal[o]) {
        if (NEG(g.Ypos[o], 0xFFA8)) {
            g.passdir = (uint16_t)(g.puckdir[13] - 4) & 7;
            g.dumpintarget = 8;
            return;
        }
        g.passdir = 4;
        g.dumpintarget = g.Xpos[o] & 0x8000 ? 6 : 0xA;
        return;
    }
    if (!NEG(g.Ypos[o], 0x58)) {
        g.passdir = (uint16_t)(g.puckdir[12] - 4) & 7;
        g.dumpintarget = 0x14;
        return;
    }
    g.passdir = 0;
    g.dumpintarget = g.Xpos[o] & 0x8000 ? 0x12 : 0x16;
}

/* Replace player o's assignment with assdumpin ($14). */
void StartDumpIn(int o) { assreplace(o, adumpin); }

/* Assignment $14: the puck carrier o dumps the puck in: once the target is picked a computer player
 * shoots instead toward $14 / 8 (CompShoot: returns nonzero, his caller ended too); he turns toward
 * passdir (a goalie moves the target by the step he still has to turn) and lobs it. Without the
 * puck: the assignment is over. */
int assdumpin(int o, int a3)
{
    if (2 * o != g.puckc) { assexit(o); return 0; }
    if (g.pflags[o] & 2) {
        DumpInTarget(o);
        g.pflags[o] &= 0xFFFD;
        if (g.playerpad[o] & 0x8000) {
            if (g.dumpintarget == 0x14 || g.dumpintarget == 8) { CompShoot(o); return 1; }
            return 0;
        }
    }
    uint16_t y = 0, a = g.passdir;
    if (a != g.facedir[o]) {
        y = 1; a = (uint16_t)(a - 1) & 7;
        if (a != g.facedir[o]) {
            y = 2; a = (uint16_t)(a + 2) & 7;
            if (a != g.facedir[o]) { AdjustFacingDirection(o, g.passdir); return 0; }
        }
    }
    if (!g.position[o]) {
        g.dumpintarget = (uint16_t)((y << 1) + g.dumpintarget);
        g.passdir = g.facedir[o];
    }
    logic_dumpin_lob(o, a3);
    assexit(g.curobj >> 1);                                  /* (X as the lob left it) */
    return 0;
}

/* The puck shadow (object o) follows the puck, one unit off it, while the puck frame shows. */
void puckshadow(int o)
{
    uint16_t f = g.frame[o];
    if (f == SPFpuck) {
        g.Xpos[o] = g.Xpos[14];
        w16(RAM_OFF_Ypos + 2 * o, (uint16_t)g.pucky[0]);
        g.shadowz = 0;
        if (g.sfhormode) g.Xpos[o]++;
        else w16(RAM_OFF_Ypos + 2 * o, (uint16_t)(r16(RAM_OFF_Ypos + 2 * o) + 1));
        return;
    }
    if (!f) return;
    g.Xpos[o] = 0;
    w16(RAM_OFF_Ypos + 2 * o, 0x12C);
    g.shadowz = 0xE;
    if (!(g.pucky[0] & 0x8000)) return;
    g.attribute[o] = 0x8000;
    w16(RAM_OFF_Ypos + 2 * o, 0xFED4);
    g.shadowz--;
}

/* Icing: once armed and not yet called, the loose puck past the far goal line calls it. */
void puckIChk(void)
{
    if (!(g.iflags & 4) || (g.iflags & 1) || !(g.puckc & 0x8000)) return;
    if (g.iflags & 2) {
        if (!NEG(0x108, g.pucky[0])) return;
    } else if (NEG(0xFEF8, g.pucky[0])) return;
    g.iflags |= 1;
}

/* Offsides, both teams: each team's flag cleared once it is back onside (d0 as given for the
 * first's empty spots); when the puck crosses a blue line ($54 from centre) StartBreakaway, and
 * with offsides on the team attacking that end (by the carrier, or the last player to touch it)
 * is flagged when one of its skaters is past the line ($5E). The bottom half: ChkOffsides_other. */
void ChkOffsides(uint16_t d0)
{
    d0 = ClearOffsidesIfAllPlayers(2, d0);
    ClearOffsidesIfAllPlayers(0, d0);
    uint16_t a1 = 2, a2 = 0;
    uint16_t py = (uint16_t)g.pucky[0], oy = (uint16_t)g.OldYpos[14];
    if (py & 0x8000) { ChkOffsides_other(0x54, a1, a2); return; }
    if (NEG(0x54, py) ? NEG(0x54, oy) != 0 : !NEG(0x54, oy)) return;
    StartBreakaway(0x54);
    if (!(g.gmode & gmoffs)) return;
    if (g.gmode & gmdir) { uint16_t t = a2; a2 = a1; a1 = t; }
    uint16_t h = (uint16_t)g.puckc;
    if (h & 0x8000) h = (uint16_t)(g.lastplayer[0] << 1);
    if (!NEG(h, 0xC) ? !a2 : a2 != 0) return;
    uint16_t a0 = r16(RAM_OFF_tmsort + a2);
    for (int d2 = 5; d2 >= 0; d2--, a0 += 2) {
        if (r16(RAM_OFF_position + a0) & 0x8000) continue;
        if (!((uint16_t)(0x5E - r16(RAM_OFF_Ypos + a0)) & 0x8000)) continue;
        w16(RAM_OFF_tmflags + a2, r16(RAM_OFF_tmflags + a2) | tmfoside);
        return;
    }
}

/* The shared lone rtl of ChkOffsides */


/* ChkOffsides with the puck in the bottom half: the line d0 negated (the skaters' line $0A below d0 as
 * CheckBreakaway leaves it), the teams a1 / a2 swapped the other way. */
void ChkOffsides_other(uint16_t d0, uint16_t a1, uint16_t a2)
{
    d0 = (uint16_t)-d0;
    uint16_t py = (uint16_t)g.pucky[0], oy = (uint16_t)g.OldYpos[14];
    if (NEG(d0, py) ? NEG(d0, oy) != 0 : !NEG(d0, oy)) return;
    d0 = StartBreakaway(d0);                               /* (the line as CheckBreakaway leaves d0) */
    if (!(g.gmode & gmoffs)) return;
    d0 = (uint16_t)(d0 - 0xA);
    if (!(g.gmode & gmdir)) { uint16_t t = a2; a2 = a1; a1 = t; }
    uint16_t h = (uint16_t)g.puckc;
    if (h & 0x8000) h = (uint16_t)(g.lastplayer[0] << 1);
    if (!NEG(h, 0xC) ? !a2 : a2 != 0) return;
    uint16_t a0 = r16(RAM_OFF_tmsort + a2);
    for (int d2 = 5; d2 >= 0; d2--, a0 += 2) {
        if (r16(RAM_OFF_position + a0) & 0x8000) continue;
        if ((uint16_t)(d0 - r16(RAM_OFF_Ypos + a0)) & 0x8000) continue;
        w16(RAM_OFF_tmflags + a2, r16(RAM_OFF_tmflags + a2) | tmfoside);
        return;
    }
}

/* Clear team a2's offsides flag once none of its six skaters is past the blue line (y beyond $58
 * from his own goal). An empty spot, or a player shooting at the top goal (his y not mirrored),
 * is judged by the y in d0 as it was; returns d0 as left. */
uint16_t ClearOffsidesIfAllPlayers(uint16_t a2, uint16_t d0)
{
    if (!(r16(RAM_OFF_tmflags + a2) & tmfoside)) return d0;
    uint16_t a0 = r16(RAM_OFF_tmsort + a2);
    for (int n = 0; n < 6; n++, a0 += 2) {
        if (!(r16(RAM_OFF_position + a0) & 0x8000)) {
            d0 = r16(RAM_OFF_Ypos + a0);
            if (!r16(RAM_OFF_pfgoal + a0)) d0 = (uint16_t)-d0;
        }
        if (!NEG(d0, 0x58)) return d0;
    }
    w16(RAM_OFF_tmflags + a2, r16(RAM_OFF_tmflags + a2) & 0xFFEF);
    return d0;
}

/* Every object's frame: first (from the last object) the animation, the counts, the velocity decay
 * and the move by it (the puck's height with gravity and its bounce sound), the distance and
 * direction to the puck, the nearest player of each team, the icing waved off; the nets kept in
 * their ends; then (from the first) each player's pad input and assignment, goalies kept out of the
 * goal posts, collisions (players crossing the goal line beside the net put back) and the impact
 * decay (an absent object's impact = its position); the puck kept within the boards */
void updateplayers(void)
{
    g.topgoalie = 0xFFFF;
    g.botgoalie = 0xFFFF;
    g.tmnear[0] = g.tmnear[1] = 0xFFFF;
    g.tmnearpl[0] = g.tmnearpl[1] = 0xFFFF;
    g.puckoldz = g.puckz;
    for (uint16_t x = 0x1E; !(x & 0x8000); x = (uint16_t)(x - 2)) {
        int o = x >> 1;
        g.curobj = x;
        g.OldXpos[o] = g.Xpos[o];
        g.OldXfrac[o] = g.Xfrac[o];
        g.OldYpos[o] = (int16_t)r16(RAM_OFF_Ypos + x);
        g.OldYfrac[o] = g.Yfrac[o];
        if (x == netobj1 || x == netobj2) goto decay;
        if (g.position[o] & 0x8000) goto dist;
        if (!g.position[o]) {
            if (r16(RAM_OFF_Ypos + x) & 0x8000) g.botgoalie = x;
            else g.topgoalie = x;
        }
        updateanim(o);
        g.nopuck[o] = logic_count_down(g.nopuck[o], g.timestep);
        g.nopuckb[o] = logic_count_down(g.nopuckb[o], g.timestep);
        if (g.sflags3[0] & 0x0020) {
            uint16_t d0 = g.pnum[o] & 0xFF;
            if (d0 >= 0x80) d0 |= 0xFF00;
            if (!(d0 & 0x8000)) loadTeamStruct(o);
        }
        if (g.goaliedivewait[o]) g.goaliedivewait[o] = logic_count_down(g.goaliedivewait[o], g.timestep);
        if (x == g.passReceiverPlayerNum && g.onetimer) goto move;
        if (g.SPA[o] == (uint16_t)SYM_SPAinjury1 || g.SPA[o] >= (uint16_t)SYM_SPAboardfront) goto dist;
        if (x == puckobj && g.puckz) goto move;
    decay:
        hal_cost_mark(SYM_updateplayers_9);
        uint16_t d2 = rom8(SYM_updateplayers_20 + g.timestep);
        if (g.pflags[o] & 1) d2 = rom8(SYM_updateplayers_22 - 1 + g.timestep);
        w16(RAM_OFF_Xvel + x, Mul16x8HiXS(r16(RAM_OFF_Xvel + x), d2));
        w16(RAM_OFF_Yvel + x, Mul16x8HiXS(r16(RAM_OFF_Yvel + x), d2));
    move:
        hal_cost_mark(SYM_updateplayers_10);
        uint16_t v = r16(RAM_OFF_Xvel + x);
        if (v) {
            uint32_t r2 = Mul16x8XS(v, g.velstep), s = (uint32_t)(uint16_t)r2 + g.Xfrac[o];
            g.Xfrac[o] = (uint16_t)s;
            g.Xpos[o] = (int16_t)(uint16_t)((r2 >> 16) + (uint16_t)g.Xpos[o] + (s >> 16));
        }
        hal_cost_mark(SYM_updateplayers_1xxx);
        v = r16(RAM_OFF_Yvel + x);
        if (v) {
            uint32_t r2 = Mul16x8XS(v, g.velstep), s = (uint32_t)(uint16_t)r2 + g.Yfrac[o];
            g.Yfrac[o] = (uint16_t)s;
            w16(RAM_OFF_Ypos + x, (uint16_t)((r2 >> 16) + r16(RAM_OFF_Ypos + x) + (s >> 16)));
        }
        hal_cost_mark(SYM_updateplayers_2xx);
        if (x == puckobj && !(g.puckz & 0x8000) && (g.puckz || g.puckvz)) {
            hal_cost_mark(SYM_updateplayers_3x);
            g.puckvz = (int16_t)(g.puckvz - g.gravstep);
            uint32_t r2 = Mul16x8XS((uint16_t)g.puckvz, g.velstep), s = (uint32_t)(uint16_t)r2 + g.puckzfrac;
            g.puckzfrac = (uint16_t)s;
            g.puckz = (int16_t)(uint16_t)((r2 >> 16) + (uint16_t)g.puckz + (s >> 16));
            if (g.puckz & 0x8000) {
                g.puckz = 0;
                g.puckzfrac = 0;
                uint16_t vz = (uint16_t)((uint16_t)-g.puckvz >> 1);
                g.puckvz = (int16_t)vz;
                if (!((uint16_t)(vz - 0x200) & 0x8000)) sfx(7, (uint16_t)(vz << 2), 0);
            }
        }
    dist:
        hal_cost_mark(SYM_updateplayers_11);
        uint16_t d0 = (uint16_t)(g.Xpos[14] - g.Xpos[o]), ax = logic_abs16(d0);
        g.puckdist2[o] = Mul8U(ax >> 2, ax >> 2);
        uint16_t d1 = (uint16_t)(g.pucky[0] - r16(RAM_OFF_Ypos + x)), ay = logic_abs16(d1);
        uint16_t sq = (uint16_t)(Mul8U(ay >> 2, ay >> 2) + g.puckdist2[o]);
        g.puckdist2[o] = sq;
        if (x < 0x18 && !(g.position[o] & 0x8000) && g.position[o] && !((g.pflags[o] & 0x1000) | g.pfalock[o])) {
            int t = x >= 0xC;
            if (sq < g.tmnear[t]) {
                g.tmnear[t] = sq;
                g.tmnearpl[t] = x;
            }
        }
        uint16_t len = ApproxLength_abs(ay, ax);
        g.puckdist[o] = len;
        if (x < 0x18 && len < 0x1E && (g.iflags & 4) && !(g.iflags & 1)
            && ((g.iflags & 2) ? !g.pfgoal[o] : g.pfgoal[o])
            && (uint16_t)g.puckz < 0xD && (uint16_t)g.puckvy[0] < 0x2400 && !((uint16_t)(g.puckvy[0] - 0xDC00) & 0x8000))
            g.iflags &= (uint16_t)~5;
        g.puckdir[o] = vtoa(d0, d1);
    }
    uint16_t y = r16(RAM_OFF_Ypos + netobj1);
    if (!((uint16_t)(y - 0x11F) & 0x8000)) y = 0x11F;
    w16(RAM_OFF_Ypos + netobj1, y);
    y = r16(RAM_OFF_Ypos + netobj2);
    if ((uint16_t)(y - 0xFED2) & 0x8000) y = 0xFED2;
    w16(RAM_OFF_Ypos + netobj2, y);
    for (int k = 0xC; k >= 0; k -= 2) w16(RAM_OFF_PadControlObj + k, 0xF);
    for (int k = 0; k < 5; k++) g.padinputdone[k] = 0;
    g.curobjteam = 0;
    g.curobjopp[0] = 2;
    for (uint16_t x = 0; x != 0x20; x += 2) {
        int o = x >> 1;
        g.curobj = x;
        if (x == 0xC) {
            g.curobjteam = 2;
            g.curobjopp[0] = 0;
        }
        g.PlayersUnused[0] = 0xFFFF;
        if (g.position[o] & 0x8000) {
            g.impact[o] = g.position[o];
            continue;
        }
        if (x == (uint16_t)g.puckc && !g.sfhormode) setpads(o, 0);
        if (x < 0x18 && !(g.playerpad[o] & 0x8000)) {
            uint16_t p = g.playerpad[o];
            if (!r16(RAM_OFF_padinputdone + p)) {
                w16(RAM_OFF_padinputdone + p, 1);
                doinput(o, r16(RAM_OFF_paddir + p), r16(RAM_OFF_padnew + p), r16(RAM_OFF_padchange + p), r16(RAM_OFF_JoyPad + p), (uint16_t)(p + 2), o);
            }
        }
        if (!g.pfalock[o]) {
            uint32_t t = SYM_asstab + (uint16_t)(g.asscur[o] << 2);
            w16(RAM_OFF_jmlvector + 1, rom16(t));
            w16(RAM_OFF_jmlvector + 2, rom16(t + 1));
            logic_run_assignment(rom24(t), o, loadTeamStruct(o));
            if(native_period_pending)return;
        }
        if (!((uint16_t)g.position[o] | g.gmclock) && x < 0x18 && x != (uint16_t)g.puckc && !(g.goalieflags[o] & 1)) {
            uint16_t a = (uint16_t)g.Xpos[o];
            if (!((uint16_t)(a - 0xFFD5) & 0x8000)) {
                if (!((uint16_t)(a - 0x2C) & 0x8000) && ((uint16_t)(a - 0x31) & 0x8000)) { a = 0x2B; w16(RAM_OFF_Xvel + x, 0); }
            } else if (!((uint16_t)(a - 0xFFCF) & 0x8000)) { a = 0xFFD5; w16(RAM_OFF_Xvel + x, 0); }
            g.Xpos[o] = (int16_t)a;
            a = r16(RAM_OFF_Ypos + x);
            if (!(a & 0x8000)) {
                if (((uint16_t)(a - 0xE5) & 0x8000) && !((uint16_t)(a - 0xE0) & 0x8000)) { w16(RAM_OFF_Ypos + x, 0xE5); w16(RAM_OFF_Yvel + x, 0); }
            } else if (!((uint16_t)(a - 0xFF1C) & 0x8000) && ((uint16_t)(a - 0xFF21) & 0x8000)) { w16(RAM_OFF_Ypos + x, 0xFF1B); w16(RAM_OFF_Yvel + x, 0); }
        }
        g.Wallcos[o] = 0;
        g.Wallsin[o] = 0;
        uint16_t d3 = r16(RAM_OFF_Ypos + x), d2 = (uint16_t)g.Xpos[o];
        /* The next assignment can read the collision caller's residual d2. */
        g.d2[0] = d2;
        if (d2 != (uint16_t)g.OldXpos[o] || d3 != (uint16_t)g.OldYpos[o]) {
            checkcoll(o, d2, d3, o);
            uint16_t xp = (uint16_t)g.Xpos[o];
            if (x < 0x18 && g.position[o] && !((g.pflags[o] & 0x8000) | g.sfhormode)
                && !((uint16_t)(xp - 0xFFE7) & 0x8000) && ((uint16_t)(xp - 0x19) & 0x8000)) {
                uint16_t ay = logic_abs16(r16(RAM_OFF_Ypos + x)), r0 = (uint16_t)(ay - 0x10D);
                if ((((uint16_t)(logic_abs16((uint16_t)g.OldYpos[o]) - 0x10D) ^ r0) & 0x8000) || (ay >= 0x103 && ay < 0x117)) {
                    g.Xpos[o] = g.OldXpos[o];
                    w16(RAM_OFF_Ypos + x, (uint16_t)g.OldYpos[o]);
                }
            }
        }
        g.impact[o] = (int16_t)logic_count_down((uint16_t)g.impact[o], g.impactstep);
    }
    cf = 1;   /* (the carry of the last compare, which checkwindow adds) */
    if ((uint16_t)g.puckz < 0x18) {
        cf = (uint16_t)g.Xpos[14] >= 0xFF78;
        if ((uint16_t)(g.Xpos[14] - 0xFF78) & 0x8000) {
            g.Xpos[14] = (int16_t)0xFF78;
            cf = (uint16_t)g.frame[14] >= SPFpuck;
            if (g.frame[14] == SPFpuck) g.Xpos[15] = (int16_t)0xFF78;
        }
        cf = (uint16_t)g.Xpos[14] >= sideline;
        if (!((uint16_t)(g.Xpos[14] - sideline) & 0x8000)) {
            g.Xpos[14] = sideline;
            cf = (uint16_t)g.frame[14] >= SPFpuck;
            if (g.frame[14] == SPFpuck) g.Xpos[15] = sideline;
        }
    }
    if (!g.puckz) {
        uint16_t py = (uint16_t)g.pucky[0];
        cf = py >= 0xFEC2;
        if (!((uint16_t)(py - 0xFEC2) & 0x8000)) {
            cf = py >= 0x13E;
            if ((uint16_t)(py - 0x13E) & 0x8000) {
                cf = py >= 0xFEDB;
                if ((uint16_t)(py - 0xFEDB) & 0x8000) {
                    g.pucky[0] = (int16_t)0xFEDB;
                    g.pucky[1] = (int16_t)0xFEDB;
                }
                py = (uint16_t)g.pucky[0];
                cf = py >= 0x12A;
                if (!((uint16_t)(py - 0x12A) & 0x8000)) {
                    g.pucky[0] = 0x12A;
                    g.pucky[1] = 0x12A;
                }
            }
        }
    }
    if (!(g.puckc & 0x8000)) g.carriedy = (uint16_t)g.pucky[0];
}

/* Assignment $17 (the puck at a faceoff), object o, a3 the puck object. The first time: the faceoff
 * sounds and music, the flags of play reset, the puck at the faceoff spot (fox / foy) and the nets
 * in place, the rink scrolled there, both teams' players on the ice (the centres take assignment
 * $17, the others $16) at their spots facing the puck, the penalty shot's pads; the faceoff box
 * drawn (the penalty shot's: shooter versus goalie; with line changes the two lines' names), the
 * drop time and the faceoff frames set. Then the drop time counts down (updatefaceoff) and the
 * puck drops (Endfaceoff; a penalty shot set up after it). */
void puckfaceoff2(int o, int a3)
{
    if (!(g.pflags[o] & pfna)) {
        uint16_t tmp0 = NEG(g.d7, g.temp1[o]) ? g.d7 : 1;
        g.temp1[o] = (int16_t)(g.temp1[o] - tmp0);
        if (g.temp1[o] >= 0) { updatefaceoff(o); return; }
        if (g.penshot) {
            Endfaceoff(a3);
            SetupPenaltyShot();
            return;
        }
        g.PenShotActive = 0;
        g.BA_Sktr_SCnum = 0xFFFF;
        Endfaceoff(a3);
        return;
    }
    g.pflags[o] &= 0xFFFD;
    g.SfxVelocity = 0x7000;
    QueueSound(0x12);
    QueueSound(0x13);
    g.recsfx = 0xFFFF;
    g.recsfx2 = 0xFFFF;
    g.hattrick = 0;
    if (g.Crowdlevel >= 0x258) g.Crowdlevel = 0x258;
    if (g.brightness) {
        forcefade();
        WaitFadeOut();
        g.brightness = 0;
    }
    FadeIn();
    g.fadein = 0xA;
    if (!g.MusicOn) {
        uint16_t r3 = g.PBnum >> 4, lo = g.PBnum & 0xF;
        if (g.PBnum && lo != r3) PlayTeamSong(lo > r3 ? 1 : 4);
        else if (g.percue || (g.OptPlayMode != 4 && !(RandomWord() & 3))) {
            PlayTeamSong(g.percue ? 0 : 2);
            g.percue = 0;
        }
    }
    g.sflags &= 0xFFF2;
    g.sflags3[0] &= 0xFFFE;
    g.iflags = 0;
    g.replaydelay = 0;
    g.RefCnt = -1;
    g.puckcross[1] = 0xFFFF;
    g.puckcross[3] = 0xFFFF;
    g.puckz = -1;
    g.passReceiverPlayerNum = 0xFFFF;
    g.puckc = (int16_t)0xFFFE;
    g.sflags &= 0x7DFF;
    g.refwindow = 0;
    g.penmsgbox = 0;
    g.sflags |= 0x500;
    ClrHor();
    g.Vpos = 0;
    g.Hpos = 0;
    g.Xpos[14] = (int16_t)g.fox;
    g.pucky[0] = (int16_t)g.foy;
    g.puckvx[0] = 0;
    g.puckvy[0] = 0;
    g.puckvz = 0;
    g.Xvel[12] = 0; g.Yvel[12] = 0; g.Xpos[12] = 0; g.Ypos[12] = 0x10C;
    g.Xvel[13] = 0; g.Yvel[13] = 0; g.Xpos[13] = 0; g.Ypos[13] = (int16_t)0xFEF4;
    g.frame[15] = SPFpuck;
    g.SPA[15] = 0;
    g.attribute[15] = 0;
    g.attribute[14] = 0;
    g.sflags &= 0xFFBF;
    for (int d4 = 0x64; d4 >= 0; d4--) checkwindow();
    g.yleader = 0x3C;
    ResetBench();
    setpersonel(0);
    forcepldata(0);
    setpersonel(2);
    forcepldata(2);
    resetplstuff();
    g.tmtouch2[0] = g.tmtouch3[0] = g.tmtouch2[1] = g.tmtouch3[1] = 0xFFFF;
    for (int x = 0; x < 0x18; x += 2) {
        int p = x >> 1;
        g.pfgoal[p] = (uint16_t)(((((g.pfteam[p] >> 1) ^ g.gmode) & 2) >> 1) ^ 1);
        uint16_t idx = (uint16_t)(g.pnum[p] << 1);
        if (x >= 0xC) idx = (uint16_t)(idx + 0x34);
        /* Absolute indexed addressing wraps within the original 16-bit bank. */
        uint16_t st = r16((uint16_t)(RAM_OFF_tmpdst + idx));
        if (!(st & 0x8000) && !(st & 0x1000)) continue;
        g.Xpos[p] = (int16_t)0xFF10;
        g.Ypos[p] = 0;
        g.frame[p] = 1;
        uint16_t d1 = g.position[p];
        if (d1 & 0x8000) continue;
        if (d1) {
            if (g.penshot) g.pnum[g.BA_Team ? 10 : 4] = g.BA_Skater_Offset;
            uint8_t d0 = afaceoff;
            if (d1 == 4) {
                uint16_t a2 = g.pfteam[p] ? 2 : 0;
                w16(RAM_OFF_tmtouch1 + a2, g.pnum[p] & 0xFF);
                w16(RAM_OFF_tmflags + a2, 4);
                d0 = afaceoffpl;
            }
            assinsert(p, d0);
        }
        uint16_t sx, sy;
        logic_fo_spot(p, d1, &sx, &sy);
        g.Xpos[p] = (int16_t)sx;
        g.Ypos[p] = (int16_t)sy;
        g.Xvel[p] = 0;
        g.Yvel[p] = 0;
        g.facedir[p] = vtoa((uint16_t)-(uint16_t)(sx - g.Xpos[14]), (uint16_t)-(uint16_t)(sy - g.pucky[0]));
        g.pflags[p] &= 0xEFFF;
        g.pfalock[p] = 0;
        g.SPA[p] = 0;
        SetSPAFromA(p, g.position[p] ? (uint16_t)SYM_SPAglide : (uint16_t)SYM_SPAgready);
        updateanim(p);
    }
    SprSort();
    if (g.penshot) {
        logic_pads_off(g.BA_Team, g.pspad[0]);
        uint16_t d0 = g.BA_Team ^ 2;
        if (r16(RAM_OFF_teampads + d0)) {
            uint16_t y = r16(RAM_OFF_puckpadnext + d0);
            do {
                y += 2;
                if (y == 0xA) y = 0;
            } while (r16(RAM_OFF_padside + y) != d0);
            w16(RAM_OFF_puckpadnext + d0, y);
            logic_pads_off(d0, y);
        }
    }
    FaceoffPads(a3);
    SeatPenaltyBox();
    {
        uint16_t r = RandomWord();
        unsigned c = ((uint32_t)g.seed[0] + g.seed[1]) >> 16;   /* (RandomWord's last adc) */
        g.temp1[a3] = (int16_t)((r & 0x7F) + 0xB4 + c);
    }
    if (g.penshot) g.temp1[a3] = 0xB4;
    g.fofdata2[0] = 1;
    g.fofdata2[1] = 0x8000;
    g.fofdata[1] = 0x8000;
    g.fofdata2[2] = 4;
    g.fofdata2[3] = 0xA800;
    g.fofdata[0] = 7;
    if (!(g.gmode & gmdir)) {
        g.fofdata2[1] = 0x8800;
        g.fofdata2[3] = 0xA000;
    }
    g.fodir1 = 0xFFFF;
    g.fodir2 = 0xFFFF;
}

/* The puck drop of player o's faceoff (temp1 the timer): while it runs, the drop frame 10 - (timer
 * + 6) / 8 into fofdata in its last steps; when it is over the faceoff box is erased (its print
 * position by fodropx / fodropy; the penalty shot's own box) and the frame counts restart. Returns
 * d0 as left. */
uint16_t updatefaceoff(int o)
{
    uint16_t d0, d1;
    if (g.temp1[o]) {
        d0 = (uint16_t)((uint16_t)(g.temp1[o] + 6) >> 3);
        if (!NEG(d0, 3)) return d0;
        d0 = (uint16_t)(10 - d0);
        g.fofdata[0] = d0;
        return d0;
    }
    if (!g.penshot) {
        print(SYM_updatefaceoffPos);
        uint16_t t = (uint16_t)((uint16_t)(g.fodropx - 0x2E) >> 3);
        if (t & 0x1000) t |= 0xE000;
        g.printx = t;
        t = (uint16_t)((uint16_t)(g.fodropy - 0x44) >> 3);
        if (t & 0x1000) t |= 0xE000;
        g.printy = t;
        d0 = 0xC;
        d1 = 0xD;
    } else {
        g.printy = 1;
        g.printx = 6;
        d0 = 0x14;
        d1 = 8;
    }
    eraser(d0, d1, g.blankchar);
    g.FrameCount = 0;
    g.gameframes[0] = 0;
    return d0;
}

/* Drop the puck (a3, the puck object): the face off sound, the face off over and the clock going;
 * the winner picked at random by the two centres' pulls (fofdata2), the puck sent in his pad
 * direction (fodir1 / fodir2) or at random toward his side (and then 1 in 4 at random anyway); the
 * centre of the team it goes to touches it (a2touchpuck); the puck takes assignment $18. */
void Endfaceoff(int a3)
{
    native_stoppage=0;
    native_pen_count=0;
    sfx(7, 0x2400, 0);
    g.sflags &= (uint16_t)~0x100;
    g.fobox = 0;
    g.sflags &= (uint16_t)~0x400;
    g.replaydelay = 0;
    g.gmclock = 0;
    g.sflags3[0] |= 0x10;
    uint16_t d3 = g.fodir1, d4 = 0x800, a1 = 0, d2 = 0x10;
    d2 = (uint16_t)(-(uint16_t)(int8_t)m8((SYM_Endfaceoff_14 - 1 + g.fofdata2[0]) & 0xFFFFFF) + d2);
    d2 = (uint16_t)((uint16_t)(int8_t)m8((SYM_Endfaceoff_14 - 1 + g.fofdata2[2]) & 0xFFFFFF) + d2);
    if ((uint16_t)((RandomWord() & 0x1F) + 1) < d2) a1 = 4;
    if (r16(RAM_OFF_fofdata2 + 2 + a1) & 0x0800) { d3 = g.fodir2; d4 = 0xF800; }
    uint16_t d0;
    if (d3 & 8 || (d0 = d3 & 7, !(g.seed[0] & 3))) {
        d0 = (uint16_t)(randoma8(5) - 2) & 7;
        if (!(d4 & 0x8000)) d0 ^= 4;
    }
    uint32_t t = SYM_dirtab + (uint16_t)(d0 << 2);
    w16(RAM_OFF_Xvel + 2 * a3, (uint16_t)(rom16(t) << 5));
    w16(RAM_OFF_Yvel + 2 * a3, (uint16_t)((uint16_t)(rom16(t + 2) << 5) + d4));
    uint16_t y = logic_fo_find(4, 0);
    if (!(y & 0x8000)) {
        int up = r16(RAM_OFF_pfgoal + y) != 0;
        if (g.puckvy[0] < 0 ? !up : up) y = logic_fo_find(4, 0xC);
        if (!(y & 0x8000)) a2touchpuck(y, a3, a3, 0);
    }
    g.tmflags[0] &= 0xFFFB;
    g.tmflags[1] &= 0xFFFB;
    g.puckvz = (int16_t)(RandomWord() & 0x7FF);
    g.puckz = 0;
    w16(RAM_OFF_pfnc + 2 * a3, 0);
    assreplace(a3, pnorm);
}

/* Assignment $16: wait (unless locked in an animation) until the face off is over. */
void assfaceoff(int o)
{
    if (g.pfalock[o] || (g.sflags & 0x100)) return;
    assexit(o);
}

/* Assignment $17: a player taking the face off. His pull frame goes in fofdata2 (+4 for the
 * visitors); a computer player starts the face off swing, the reverse one 7 times in 8 once the
 * puck's temp1 passes $10. When the face off is over: no puck collision for 20 frames, and out. */
void assfaceoffpl(int o)
{
    if (g.pfalock[o]) return;
    if (!(g.sflags & 0x100)) {
        g.nopuck[o] = 0x14;
        assexit(o);
        return;
    }
    if (g.pflags[o] & pfna) {
        g.pflags[o] &= 0xFFFD;
        g.temp1[o] = 0;
    }
    uint16_t d0 = (uint16_t)((g.SPAnum[o] >> 2) + 1);
    if (!g.handed[o]) d0 = (uint16_t)(d0 + 3);
    w16(RAM_OFF_fofdata2 + (g.pfteam[o] ? 4 : 0), d0);
    if (!(g.playerpad[o] & 0x8000)) return;
    uint16_t was = g.pf2aip[o];
    g.pf2aip[o] = 1;
    if (was) return;
    uint16_t anim = (uint16_t)SYM_SPAfaceoff;
    if ((uint16_t)g.temp1[14] >= 0x11 && (RandomWord() & 7)) anim = (uint16_t)SYM_SPAfaceoffr;
    g.pf2aip[o] = 1;
    SetSPA(o, anim);
}

/* Pad input for player o taking a face off (assignment $17): the pad direction d0 goes in fodir1
 * (fodir2 shooting at the top goal); unless he is swinging already, B (d1 $8000) starts the swing,
 * otherwise the ready pose. */
void faceoffinput(int o, uint16_t d0, uint16_t d1)
{
    if (g.asscur[o] != afaceoffpl) return;
    if (g.pfgoal[o]) g.fodir2 = d0; else g.fodir1 = d0;
    if (g.pf2aip[o]) return;
    if (d1 & 0x8000) {
        g.pf2aip[o] = 1;
        SetSPAFromA(o, (uint16_t)SYM_SPAfaceoff);
    } else SetSPAFromA(o, (uint16_t)SYM_SPAfaceoffr);
}

/* Assignment $1C (the puck before a faceoff), object o, a3 the puck object (d0 and a0 as the caller
 * left them, for pucknorm_move). In the shootout's whistle the turn is over. The puck moves (loose).
 * The first time: the period or game over (PeriodOver, overtime decided: clockcont_0), a delayed
 * penalty (Stop4Pen); else the goalies back, and with line changes on the boxes reset and the line
 * changes of the faceoff: the pad players open their boxes (automatic: the computer's lines), the
 * computer's line for the visitors with no pad. Then while a box's timer runs it waits; when none
 * runs, the home computer line too, and the assignment becomes $1C. (a0 for Stop4Pen as it is
 * here, not as pucknorm_move's collisions may leave it.) */
void puckfaceoff(int o, int a3, uint16_t d0, uint16_t a0)
{
    g.CrowdLoud = 0;
    if (g.shootoutmode && g.shootoutstop) { g.shootoutturnover++; return; }
    g.puckc = -1;
    pucknorm_move(o, a3, d0, a0);
    if (g.pflags[o] & pfna) {
        g.pflags[o] &= 0xFFFD;
        if (!g.gameclock[0] || (g.gmode & 0x40)) { PeriodOver(); return; }
        if (g.gsp == 3 && g.tmscore[0] != g.tmscore[1]) { clockcont_0(); return; }
        if (g.gmode & 8) { Stop4Pen(a0); return; }
        ReturnGoalies();
        g.temp1[o] = -1;
        g.temp2[o] = -1;
        if (g.OptLine && !(g.penshot | g.penshotlive)) {
            g.lcpad[0] = g.lcpad[1] = 0xFFFF;
            g.tmflags[0] &= 0xFFF7;
            g.tmflags[1] &= 0xFFF7;
            if ((g.cont1team | r16(RAM_OFF_cont1team + 2) | r16(RAM_OFF_cont1team + 4) | r16(RAM_OFF_cont1team + 6)
                 | r16(RAM_OFF_cont1team + 8)) && g.sfhormode) {
                g.sflags |= 0x40;
                ClrHor();
            }
            if (!g.newperiod && g.teampads[0]) logic_fo_pad_line(0, 2, (uint16_t)((logic_fo_pad_player(0) >> 1) << 1), a3);
            if (!g.newperiod && g.teampads[1]) logic_fo_pad_line(2, 0, (uint16_t)((logic_fo_pad_player(2) >> 1) << 1), a3);
            g.newperiod = 0;
            logic_fo_line(2, 0, 2);
        }
    }
    g.penshotlive = 0;
    logic_fo_box_timer(a3, 0);
    logic_fo_box_timer(a3, 0x20);
    if (g.temp1[a3] >= 0 || g.temp2[a3] >= 0) return;
    logic_fo_line(0, 2, 1);
    assreplace(a3, pfaceoff2);
}

/* Lock the view at its current position */
void freezewindow(void)
{
    g.yc1 = g.Vpos;
    g.xc1 = g.Hpos;
    g.sflags |= sfslock;
}

/* Move the view so the screen follows the puck (or the lock position yc1 / xc1): the puck's y
 * plus its lead (yleader, toward the goal it is heading for), a sixteenth of the way a frame once
 * past a dead zone, within the rink's limits */
void checkwindow(void)
{
    uint16_t d2 = (uint16_t)g.yc1, d3 = (uint16_t)g.xc1;
    if (!(g.sflags & sfslock)) {
        uint16_t x = 0x1C;
        if (!(g.puckc & 0x8000)) {
            x = (uint16_t)g.puckc;
            if (r16(RAM_OFF_pfgoal + x)) {
                g.yleader = (uint16_t)(g.yleader + g.impactstep + cf);
                if (!((uint16_t)(g.yleader - 0x32) & 0x8000)) g.yleader = 0x32;
            } else {
                g.yleader = (uint16_t)(g.yleader - g.impactstep);
                if ((uint16_t)(g.yleader - 0xFFCF) & 0x8000) g.yleader = 0xFFCE;
            }
        }
        uint16_t v = r16(RAM_OFF_Yvel + x);
        v = (uint16_t)(v >> 7 | (v & 0x8000 ? 0xFE00 : 0));
        d2 = (uint16_t)(v + r16(RAM_OFF_Ypos + x) + g.yleader);
        g.yc1 = (int16_t)d2;
        d3 = r16(RAM_OFF_Xpos + x);
        g.xc1 = (int16_t)d3;
    }
    uint16_t d0 = (uint16_t)(d2 - g.Vpos), d1;
    int move = 1;
    if ((uint16_t)(d0 - 0xFFF7) & 0x8000) {
        d1 = (uint16_t)(d2 - 0xFFF6);
        if ((uint16_t)(d1 - 0xFF39) & 0x8000) d1 = 0xFF39;
    } else if ((uint16_t)(d0 - 0xB) & 0x8000) move = 0;
    else {
        d1 = (uint16_t)(d2 - 0xA);
        if (!((uint16_t)(d1 - 0x100) & 0x8000)) d1 = 0x100;
    }
    if (move) {
        uint16_t a = (uint16_t)(d1 - g.Vpos);
        if (a) g.Vpos = (int16_t)(logic_view_step(a) + g.Vpos);
    }
    d0 = (uint16_t)(d3 - g.Hpos);
    move = 1;
    if ((uint16_t)(d0 - 0xFFD8) & 0x8000) {
        d1 = (uint16_t)(d3 - 0xFFD8);
        if ((uint16_t)(d1 - 0xFFC4) & 0x8000) d1 = 0xFFC4;
    } else if ((uint16_t)(d0 - 0x29) & 0x8000) move = 0;
    else {
        d1 = (uint16_t)(d3 - 0x28);
        if (!((uint16_t)(d1 - 0x3D) & 0x8000)) d1 = 0x3C;
    }
    if (move) {
        uint16_t a = (uint16_t)(d1 - g.Hpos);
        if (a) g.Hpos = (int16_t)(logic_view_step(a) + g.Hpos);
    }
}

/* Pad d4's input for player o (d0 the direction, bit 3 none, turned on the horizontal screen; d1
 * the new presses, d2 for the pass and shot modes, d3 held): Start pauses; the faceoff; the line
 * change box (when open and his pad's or nobody's); Select opens it; the carrier passes, shoots,
 * dumps in (Y) or skates; others hold (Y), take the goalie (X), change player (B), take a
 * defenseman (L / R), burst (A) or skate. */
void doinput(int o, uint16_t d0, uint16_t d1, uint16_t d2, uint16_t d3, uint16_t d4, int a3)
{
    setpads(o, d4);
    d4 = (uint16_t)(d4 - 2);
    if (d3 & 0x1000) { startpause_pad(d4); return; }
    if (g.sfhormode && !(d0 & 8)) d0 = (uint16_t)(d0 + 2) & 7;
    if (g.sflags & 0x100) { faceoffinput(o, d0, d1); return; }
    if (r16(RAM_OFF_asscur + 2 * o) == 0xBCC7) return;
    uint16_t t = g.pfteam[o] ? 2 : 0, lp = r16(RAM_OFF_lcpad + t);
    if (((lp & 0x8000) || lp == d4) && (r16(RAM_OFF_tmflags + t) & 8)) { lineinput(o, d1, d0, a3); return; }
    if (d1 & 0x2000) {
        if (g.gmclock || !(r16(RAM_OFF_lcpad + t) & 0x8000)) return;
        w16(RAM_OFF_lcpad + t, d4);
        SetLCmode(o);
        return;
    }
    if (2 * o == g.puckc) {
        if (g.pfalock[o]) { logic_locked_input(o, d1, d4, a3); return; }
        d2 = checkob(o, d2);
        if (!g.position[o] && g.pf2aip[o]) return;
        if(native_icon_owner(o)>=0){
            int slot=-1;
            if(d1&0x8000)slot=0;else if(d1&0x80)slot=1;else if(d1&0x4000)slot=2;else if(d1&0x40)slot=3;
            int target=slot<0?-1:native_icon_target(o,slot);
            if(target>=0){
                g.onetimerreq=0;g.sflags&=(uint16_t)~sfspdir;g.puckc=-1;g.nopuck[o]=0x10;g.lastplayer[0]=o;
                g.passspeed=((g.position[o]?g.passacc[o]:7)<<2)+0x90;
                dopass_count(a3,2*target,a3,2*target);PuckSfx(0);dopass_swing(g.curobj>>1,a3);
            }else if(g.position[o])doplayeracc(o,d0,a3);else logic_goalie_input(o,d0,a3);
            return;
        }
        if (g.sflags & sfspdir) { passmode(o, d0, d2, a3); return; }
        if (g.sflags & 8) { ShotMode(o, d0, d2, a3); return; }
        if (g.dumpinplayer == g.curobj) return;
        if (d1 & 0x8000) { setpassmode(o); return; }
        if (d1 & 0x4000) { assinsert(o, adumpin); return; }
        if (!g.position[o]) { logic_goalie_input(o, d0, a3); return; }
        if (d1 & 0x0080) { SetShotMode(o); return; }
        doplayeracc(o, d0, a3);
        return;
    }
    if (d1 & 0x4000) { holdplayer(o, d4); return; }
    if (g.pfalock[o]) { logic_locked_input(o, d1, d4, a3); return; }
    if (d1 & 0x0040) { logic_take_goalie(o, d4); return; }
    if (d1 & 0x8000) { findpc(o, d4, a3); return; }
    if (!g.position[o]) { logic_goalie_input(o, d0, a3); return; }
    if (d1 & 0x0020) { PadTakeLeftDefense(o, d4); return; }
    if (d1 & 0x0010) { PadTakeRightDefense(o, d4); return; }
    if (g.passReceiverPlayerNum == g.curobj) { logic_locked_input(o, d1, d4, a3); return; }
    if (d1 & 0x0080) { burst(o, a3); return; }
    doplayeracc(o, d0, a3);
}

/* At a faceoff: the distances to the puck, the pads moved for a penalty shot back on their sides,
 * pads given back to a team short of them, the pad and goalie tables reset and every pad given a
 * player again (findpc, a3 as given). */
void FaceoffPads(int a3)
{
    CalcPuckDistances();
    if (!g.penshot) {
        for (int y = 8; y >= 0; y -= 2) {
            uint16_t ps = r16(RAM_OFF_padside + y);
            if ((ps & 0xFF00) != 0x8000) continue;
            ps &= 0xFF;
            w16(RAM_OFF_padside + y, ps);
            w16(RAM_OFF_cont1team + y, (uint16_t)((uint16_t)(ps + 2) >> 1));
        }
    }
    logic_fp_side(0, 0, 0, 0xA);
    logic_fp_side(1, 2, 0xC, 0x16);
    g.benchcheer = 0;
    for (int x = 0x16; x >= 0; x -= 2) {
        w16(RAM_OFF_playerpad + x, 0xFFFF);
        w16(RAM_OFF_goalieflags + x, 0);
        w16(RAM_OFF_goalieturnwait + x, 0);
        w16(RAM_OFF_goaliedivewait + x, 0);
        w16(RAM_OFF_FaceoffUnused + x, 0);
    }
    g.dumpinplayer = 0xFFFF;
    for (int x = 8; x >= 0; x -= 2) w16(RAM_OFF_c1playernum + x, 0xFFFF);
    logic_fp_pads(0, 0, a3);
    logic_fp_pads(1, 2, a3);
}

/* When player d0 has the puck and no pad: the next of his team's pads in turn (puckpadnext, from
 * pad 4 down), if it has any, takes him. */
uint16_t PuckCarrierPad(uint16_t d0)
{
    if (!(r16(RAM_OFF_playerpad + d0) & 0x8000)) return d0;
    uint16_t x = d0 < 0xC ? 0 : 2;
    if (!r16(RAM_OFF_teampads + x)) return d0;
    uint16_t y = (uint16_t)(r16(RAM_OFF_puckpadnext + x) - 2);
    if (y & 0x8000) y = 8;
    for (int n = 5; n; n--) {
        if (x == r16(RAM_OFF_padside + y)) {
            w16(RAM_OFF_puckpadnext + x, y);
            return AssignPadPlayer(d0, y);
        }
        y = (uint16_t)(y - 2);
        if (y & 0x8000) y = 8;
    }
    return y;
}

/* AssignPadPlayer, when player d0 has no pad yet. */
uint16_t AssignPadIfFree(uint16_t d0, uint16_t d4)
{
    if (r16(RAM_OFF_playerpad + d0) & 0x8000) return AssignPadPlayer(d0, d4);
    return d0;
}

/* Pad d4 takes control of player d0: its old player is released (pfna set, his pad bit cleared,
 * playerpad -1, a goalie's goalieflags cleared), the new one marked (pflags bit 3, playerpad). */
uint16_t AssignPadPlayer(uint16_t d0, uint16_t d4)
{
    g.dumpinplayer = 0xFFFF;
    uint16_t y = r16(RAM_OFF_c1playernum + d4);
    if (y == d0) return d4;
    if (y < 0x18) {
        w16(RAM_OFF_pflags + y, (uint16_t)((r16(RAM_OFF_pflags + y) & 0xFFF7) | 2));
        w16(RAM_OFF_playerpad + y, 0xFFFF);
        if (!r16(RAM_OFF_position + y)) w16(RAM_OFF_goalieflags + y, 0);
    }
    if (d0 >= 0x18) return d0;
    w16(RAM_OFF_pflags + d0, (uint16_t)(r16(RAM_OFF_pflags + d0) | 8));
    w16(RAM_OFF_playerpad + d0, d4);
    w16(RAM_OFF_c1playernum + d4, d0);
    return d4;
}

/* Choose the player for pad d4 (X = o, a3 the player again after the search): when o is a free
 * skater close to the puck, or the pad's best skater (distance to the puck, plus a penalty for the
 * puck's direction against the one preferred from o's goal, the two XORed) has it already, o
 * starts a sweep check unless locked; else the best one takes the pad. */
void findpc(int o, uint16_t d4, int a3)
{
    uint16_t r0 = 8;
    uint16_t x = (uint16_t)(2 * o);
    uint16_t pc = (uint16_t)g.puckc;
    if (!(pc & 0x8000)) {
        if (g.position[o] && !(g.playerpad[o] & 0x8000) && !g.pfalock[o] && g.puckdist2[o] < 0x64) goto l10;
        uint16_t pp = r16(RAM_OFF_playerpad + pc);
        if (!(pp & 0x8000) && r16(RAM_OFF_padside + pp) == r16(RAM_OFF_padside + x)) goto l9;   /* (padside by the player's index) */
        r0 = g.pfgoal[o] ? 0 : 4;
    }
l9:;
    uint16_t d2 = 0xFFFF, d3 = 0;
    uint16_t cx = r16(RAM_OFF_cont1team + d4) == 1 ? 0 : 0xC;
    for (int d1 = 6; d1; d1--, cx += 2) {
        uint16_t p = r16(RAM_OFF_position + cx);
        if ((p & 0x8000) || !p) continue;
        if (r16(RAM_OFF_pflags + cx) & 0x1000) continue;
        uint16_t s = r16(RAM_OFF_SPA + cx);
        if (!((s >= (uint16_t)SYM_SPAturnl && s < 0xEBE3) || (s >= (uint16_t)SYM_SPAcrosscheck && s < 0xF343))
            && ((r16(RAM_OFF_pflags + cx) & 0x1000) | r16(RAM_OFF_pfalock + cx))) continue;
        uint16_t pp = r16(RAM_OFF_playerpad + cx);
        if (!(pp & 0x8000) && pp != d4) continue;
        uint16_t r3 = 0;
        if (!(g.puckc & 0x8000) && r0 != 8) {
            uint16_t a = r0 ^ r16(RAM_OFF_puckdir + cx);
            if (a >= 4) a = (uint16_t)(~a + 8 + 1);
            if (a) r3 = (uint16_t)((uint16_t)(a - 1) << 5);
        }
        uint32_t c = (uint32_t)r16(RAM_OFF_puckdist + cx) + r3;
        if (c > 0xFFFF || c >= d2) continue;
        d3 = cx;
        d2 = (uint16_t)c;
    }
    x = (uint16_t)(2 * a3);
    if (d2 == 0xFFFF) return;
    if (d3 != r16(RAM_OFF_c1playernum + d4)) { AssignPadPlayer(d3, d4); return; }
l10:
    if (r16(RAM_OFF_pfalock + x)) return;
    Sweepcheck(x >> 1);
}

/* Pad d4 of penalized player o goes to the first teammate on the ice with no pad (the search does
 * not stop before one is found). */
void PassPadToTeammate(int o, uint16_t d4)
{
    uint16_t y = 2 * o < 0xC ? 0 : 0xC;
    while (!(r16(RAM_OFF_playerpad + y) & 0x8000) || (r16(RAM_OFF_position + y) & 0x8000)) y = (uint16_t)(y + 2);
    PadTakePosition(r16(RAM_OFF_position + y), d4);
}

/* Pad d4 takes its team's goalie. */
void PadTakeGoalie(uint16_t d4) { PadTakePosition(0, d4); }

/* The same for the defenceman on the right. */
void PadTakeRightDefense(int o, uint16_t d4)
{
    if (!g.defcontrol[2 * o < 0xC ? 0 : 1]) return;
    PadTakePosition(g.pfgoal[o] ? 2 : 1, d4);
}

/* With defence control on for player o's team: pad d4 takes the defenceman on the left of the
 * screen (LD shooting at the top goal, else RD). */
void PadTakeLeftDefense(int o, uint16_t d4)
{
    if (!g.defcontrol[2 * o < 0xC ? 0 : 1]) return;
    PadTakePosition(g.pfgoal[o] ? 1 : 2, d4);
}

/* Pad d4 takes the player of its team in position d1, if he has no pad and is available
 * (pflags $1000 clear); padinputdone counts it. */
void PadTakePosition(uint16_t d1, uint16_t d4)
{
    uint16_t x = r16(RAM_OFF_cont1team + d4) == 1 ? 0 : 0xC;
    for (int n = 0; n < 6; n++, x += 2) {
        if (r16(RAM_OFF_position + x) != d1) continue;
        if (!(r16(RAM_OFF_playerpad + x) & 0x8000) || (r16(RAM_OFF_pflags + x) & 0x1000)) return;
        w16(RAM_OFF_padinputdone + d4, (uint16_t)(r16(RAM_OFF_padinputdone + d4) + 1));
        AssignPadPlayer(x, d4);
        return;
    }
}

/* Open the line change box of player o's team (line changes on, not automatic; not open yet):
 * tmflags bit 3, the pass and shot directions off, SetLCmode2. */
void SetLCmode(int o)
{
    if (g.OptLine != 1) return;
    uint16_t a2 = loadTeamStruct(o);
    if (r16(RAM_OFF_tmflags + a2) & 8) return;
    w16(RAM_OFF_tmflags + a2, r16(RAM_OFF_tmflags + a2) | 8);
    g.sflags &= 0xFFF3;
    SetLCmode2(a2);
}

/* Draw team a2's line change box: its area erased (but over the faceoff box) and framed (in the
 * upper half a plain box first; in the lower half sf3llcs set), then a row per line choice (all
 * of them while it is open, else the chosen one with the current line): the button letter, the
 * line's name and its energy bar; then the team's name. Returns d0 as left (the last choice's
 * line, its energy after the bar). */
uint16_t SetLCmode2(uint16_t a2)
{
    uint16_t d1, d0 = setlccords(a2, &d1);
    if (!g.fobox) eraser((uint16_t)(d0 + 1), (uint16_t)(d1 + 1), g.blankchar);
    d0 = setlccords(a2, &d1);
    if (!NEG(g.printy, 0xF)) g.sflags3[0] |= 1;
    else {
        box();
        d0 = setlccords(a2, &d1);
    }
    Framer(d0, d1);
    g.printy -= 2;
    g.printx++;
    uint16_t px = g.printx;
    for (int d4 = 2; d4 >= 0; d4--) {
        g.printx = px;
        d0 = getlchoice(a2, (uint16_t)d4);
        if (d0 & 0x8000) continue;
        if (!(r16(RAM_OFF_tmflags + a2) & 8)) {
            if (d4 != r16(RAM_OFF_tmlcchoice + a2)) { g.printy--; continue; }
            d0 = r16(RAM_OFF_tmline + a2);
        }
        w16(RAM_OFF_mesarea, 4);
        w16(RAM_OFF_mesarea + 2, (uint16_t)((m16(SYM_LineChangeButtons + d4) & 0xFF) | 0x2000));
        print(RAM_OFF_mesarea);
        Fprint(d0, SYM_linelist);
        d0 = linebar(a2, d0);
        g.printy--;
    }
    g.printx = (uint16_t)(px + 5);
    uint32_t a1 = (SYM_TeamList & 0xFF0000) | r16(RAM_OFF_tmdata + a2);
    a1 = (a1 & 0xFF0000) | (uint16_t)(a1 + m16(a1 + 4));
    a1 = (a1 & 0xFF0000) | (uint16_t)(a1 + m16(a1));
    print(a1);
    return d0;
}

/* Pad input of player o while his team's line change box is open (d1 the new presses, d0 the
 * direction): a redraw request (tmflags bit 0) closes and reopens it; Y, B, A pick row 0, 1, 2
 * (lcfound, by a3); Select closes it keeping the line; otherwise he skates when done with the box
 * and free (with the d0 a redraw left). */
void lineinput(int o, uint16_t d1, uint16_t d0, int a3)
{
    uint16_t a2 = g.pfteam[o] ? 2 : 0;
    if (r16(RAM_OFF_tmflags + a2) & 1) {
        w16(RAM_OFF_tmflags + a2, r16(RAM_OFF_tmflags + a2) & 0xFFFE);
        w16(RAM_OFF_lcpad + a2, 0xFFFF);
        lcfound_close(a2);
        d0 = SetLCmode2(a2);
    }
    if (d1 & 0x4000) { lcfound(a2, a3, 0); return; }
    if (d1 & 0x8000) { lcfound(a2, a3, 1); return; }
    if (d1 & 0x0080) { lcfound(a2, a3, 2); return; }
    if (d1 & 0x2000) {
        g.pflags[o] |= 8;
        a2 = loadTeamStruct(o);
        w16(RAM_OFF_tmflags + a2, r16(RAM_OFF_tmflags + a2) & 0xFFF7);
        w16(RAM_OFF_lcpad + a2, 0xFFFF);
        lcfound_close(a2);
        return;
    }
    if ((g.pflags[o] & 8) && !g.pfalock[o]) doplayeracc(o, d0, a3);
}

/* The line for choice d0 (0-2) of team a2 by the man advantage, from the table: choice + 3 * the
 * current line, 21 on when the counts on the ice differ and 21 more when the other team has more
 * (or as many); -1 for none. */
uint16_t getlchoice(uint16_t a2, uint16_t d0)
{
    uint16_t diff = (uint16_t)(r16(RAM_OFF_tmap + (uint16_t)(a2 ^ 2)) - r16(RAM_OFF_tmap + a2));
    if (diff) {
        d0 = (uint16_t)(d0 + 0x15);
        if (!(diff & 0x8000)) d0 = (uint16_t)(d0 + 0x15);
    }
    uint16_t l = r16(RAM_OFF_tmline + a2);
    d0 = (uint16_t)(d0 + l + l + l);
    return (uint16_t)(int8_t)m8((SYM_getlchoice_tab + d0) & 0xFFFFFF);
}

/* Assignment $0C: the player skates to the bench door (x -144, y -80 home / +80 visitors) unless
 * check4bench ends it (or he caused a penalty: out); there he glides into the wall and is locked
 * (temp1 = 100); then his slot goes to the bench and the new player comes on (setplayer). The same
 * roster player coming on only changes position. */
void assbench(int o, int a3)
{
    if (g.temp1[o] == 0x64) {
        w16(RAM_OFF_tmpdst + (uint16_t)((g.pfteam[o] ? 0x34 : 0) + (uint16_t)(g.pnum[o] << 1)), TMPDBENCH);
        uint16_t d3 = (uint16_t)g.newpnum[o];
        logic_bench_pos(o);
        setplayer(o, d3);
        return;
    }
    if (check4bench(o)) return;
    if (g.pflags[o] & 0x4000) { assexit(o); return; }
    if (g.pflags[o] & 2) {
        g.pflags[o] &= 0xFFFD;
        g.temp2[o] = 0;
        g.temp2b[o] = 8;
        g.temp4[o] = g.pfteam[o] ? 0x50 : (int16_t)0xFFB0;
        g.temp3[o] = (int16_t)0xFF70;
        g.temp1[o] = 0;
    }
    if (g.newpnum[o] == (int16_t)g.pnum[o]) {
        g.pflags[o] &= 0xEFFF;
        logic_bench_pos(o);
        return;
    }
    if (!g.position[o]) g.goalieflags[o] |= 3;
    uint16_t t = (uint16_t)(g.temp1[o] - g.d7);
    unsigned c = (uint16_t)g.temp1[o] >= g.d7;
    g.temp1[o] = (int16_t)t;
    if (t & 0x8000) {
        g.temp1[o] = (int16_t)(t + 8 + c);
        uint16_t dy = (uint16_t)(g.Ypos[o] - g.temp4[o]);
        if (dy & 0x8000) dy = (uint16_t)-dy;
        uint16_t d0 = (uint16_t)(g.Xpos[o] - g.temp3[o]);
        uint16_t v = (uint16_t)(d0 - 0x20);
        if (dy < 0x29 && (!v || (v & 0x8000))) {
            SetSPAFromA(o, (uint16_t)(g.position[o] ? SYM_SPAglide : SYM_SPAgready));
            g.pfnc[o] = 1;
            if (g.facedir[o] != 4) g.facedir[o] = (uint16_t)(g.facedir[o] + 1) & 7;
            g.Yvel[o] = 0;
            g.Xvel[o] = (int16_t)0xF800;
            v = (uint16_t)(d0 - 0x10);
            if (v && !(v & 0x8000)) return;
            g.Xvel[o] = 0;
            if (g.facedir[o] != 4) return;
            g.Xvel[o] = (int16_t)0xF800;
            g.facedir[o] = 2;
            SetSPAFromA(o, (uint16_t)(g.position[o] ? SYM_SPAwallleft : SYM_SPAgwallleft));
            g.temp1[o] = 0x64;
            g.pfalock[o] = 0x64;
            return;
        }
    }
    if (g.pfnc[o] || (g.pflags[o] & 0x4008)) return;
    skateto(o, (uint16_t)g.temp3[o], (uint16_t)g.temp4[o], SYM_EvadePC, a3);
}

/* Assignment $0A: coming on from the bench: first at the door (x -136, y 14 per slot from his
 * object number), locked in the wall animation; when it is over he faces right and skates out
 * ($1000), the assignment over. */
void asseben(int o)
{
    if (g.pfalock[o]) return;
    if (g.pflags[o] & pfna) {
        g.pflags[o] &= 0xFFFD;
        g.Xvel[o] = 0;
        g.Yvel[o] = 0;
        g.goalieflags[o] = 0;
        uint16_t s = (uint16_t)(o - 6);
        if (!(s & 0x8000)) s++;
        g.Ypos[o] = (int16_t)Mul16x8XS(s, 0xE);
        g.Xpos[o] = (int16_t)0xFF78;
        g.facedir[o] = 2;
        g.pfalock[o] = 2;
        SetSPAUpdate(o, (uint16_t)(g.position[o] ? SYM_SPAwallright : SYM_SPAgwallright));
        return;
    }
    g.facedir[o] = 4;
    g.pflags[o] &= 0x6FFF;
    g.pfnc[o] = 0;
    g.SPA[o] = 0;
    g.Xvel[o] = 0x1000;
    assexit(o);
}

/* The computer picks team a2's line (a1 the other team): with a man more or less, of lines 3 / 4
 * (short) or 5 / 6 (the power play), the one with more energy; at even strength (the home team
 * with a human on pad 1 and automatic changes, or the visitors: the second table) the first line
 * of a list (by the score in the third period) with energy left, the home team's matching the
 * other team's line when it has enough. */
void CompLine(uint16_t a2, uint16_t a1)
{
    uint16_t d0 = 3, d1;
    uint16_t m2 = r16(RAM_OFF_tmap + a2), m1 = r16(RAM_OFF_tmap + a1);
    uint32_t a0;
    if (m2 != m1) {
        if (NEG(m2, m1)) d0 = (uint16_t)(d0 + 2);
        uint16_t e = getlinee(a2, d0);
        if (NEG(e, getlinee(a2, (uint16_t)(d0 + 1)))) d0++;
        w16(RAM_OFF_tmline + a2, d0);
        return;
    }
    uint16_t s2 = r16(RAM_OFF_tmscore + a2), s1 = r16(RAM_OFF_tmscore + a1);
    if (!a2 && !(g.OptLine == 2 && !(g.c1playernum[0] & 0x8000))) {
        a0 = SYM_CompLine_5;
        if (g.gsp == 2 && s2 != s1) a0 = NEG(s2, s1) ? SYM_CompLine_5 + 28 : SYM_CompLine_5 + 14;
        d1 = (uint16_t)(r16(RAM_OFF_tmline + a1) << 1);
        if (getlinee(a2, rom16(a0 + d1)) >= 0xC01) {
            w16(RAM_OFF_tmline + a2, rom16(a0 + d1));
            return;
        }
    }
    a0 = SYM_CompLine_7;
    if (g.gsp == 2 && s2 != s1) a0 = NEG(s2, s1) ? SYM_CompLine_7 + 12 : SYM_CompLine_7 + 6;
    for (int n = 2; n > 0; n--, a0 += 2)                 /* (the third is taken anyway) */
        if (getlinee(a2, rom16(a0)) >= 0xF34) break;
    w16(RAM_OFF_tmline + a2, rom16(a0));
}

/* A computer carrier o (a3 after setpersonel) in his own end ($58 from his goal) changes lines on
 * 1 in 4 (line changes on, not automatic; no change under way, his line tired: under $C01, no
 * penalty shot): CompLine, setpersonel, the scoreboard, then he shoots the puck in (CompShoot:
 * returns nonzero, his caller is ended too). */
int chk4lc(int o, int a3)
{
    if (g.OptLine == 2) return 0;
    uint16_t d0 = (uint16_t)g.pucky[0];
    if (!g.pfgoal[o]) d0 = (uint16_t)-d0;
    if ((d0 & 0x8000) || !((uint16_t)(d0 - 0x58) & 0x8000)) return 0;
    if (g.seed[0] & 3) return 0;
    if (g.tmflags[g.pfteam[o] ? 1 : 0] & 8) return 0;
    uint16_t a2 = g.pfteam[o] ? 2 : 0, a1 = a2 ^ 2;
    if (AvgCline(a2) >= 0xC01 || g.PenShotActive || !g.OptLine) return 0;
    CompLine(a2, a1);
    setpersonel(a2);
    printscores1();
    CompShoot(a3);
    return 1;
}

/* When a line change wants player o off (and he caused no penalty): to the bench (assignment $0C,
 * pf2unav) unless he is going there already or has the puck, or, for the same roster player, a new
 * assignment from his new position. Returns nonzero when it ends its caller's assignment. */
int check4bench(int o)
{
    if (g.pflags[o] & 0x4000) return 0;
    if (g.newpos[o] < 0 && g.newpnum[o] < 0) return 0;
    if (g.newpnum[o] == (int16_t)g.pnum[o]) {
        g.pflags[o] &= 0xEFFF;
        g.pfnc[o] = 0;
        g.newpnum[o] = -1;
        g.newpos[o] = -1;
        Setplass(o);
        return 1;
    }
    if (g.asscur[o] == abench || 2 * o == g.puckc) return 0;
    g.pflags[o] |= 0x1000;
    g.temp1[o] = 0;
    assreplace(o, abench);
    return 1;
}

/* Close team a2's line change box: its area erased (but over the faceoff box; sf3llcs cleared in
 * the lower half), then the scoreboard. */
void lcfound_close(uint16_t a2)
{
    uint16_t d1, d0 = setlccords(a2, &d1);
    if (!NEG(g.printy, 0xF)) g.sflags3[0] &= 0xFFFE;
    if (!g.fobox) eraser(d0, (uint16_t)(d1 + 1), g.blankchar);
    printscores1();
}

/* Team a2 changes to the line of row d2 (remembered; none there: nothing): player a3 is done with
 * the box (pflags bit 3), his team's box closes (tmflags bit 3, no pad), its line set and put on
 * the ice (setpersonel), lcfound_close. */
void lcfound(uint16_t a2, int a3, uint16_t d2)
{
    w16(RAM_OFF_tmlcchoice + a2, d2);
    uint16_t d0 = getlchoice(a2, d2);
    if (d0 & 0x8000) return;
    g.pflags[a3] |= 8;
    a2 = loadTeamStruct(a3);
    w16(RAM_OFF_tmflags + a2, r16(RAM_OFF_tmflags + a2) & 0xFFF7);
    w16(RAM_OFF_tmline + a2, d0);
    w16(RAM_OFF_lcpad + a2, 0xFFFF);
    setpersonel(a2);
    lcfound_close(a2);
}

/* The print position (printx / printy) and size of team a2's line change box: its side's spot
 * (setlccordsPos, the other side with the teams switched, 21 rows apart; the print's carry goes
 * into the add), 12 wide (returned) and 6 high (*d1; 5, a row lower, when choice 2 has no line). */
uint16_t setlccords(uint16_t a2, uint16_t *d1)
{
    uint16_t d0 = a2 ? 0 : 1;
    uint32_t e = print(SYM_setlccordsPos);
    unsigned c = (uint16_t)e < (uint16_t)SYM_setlccordsPos;   /* (print's last adc) */
    if (g.gmode & gmdir) d0 ^= 1;
    g.printy = (uint16_t)(Mul8U(0x15, d0) + g.printy + c);
    *d1 = 6;
    if (getlchoice(a2, 2) & 0x8000) {
        (*d1)--;
        g.printy++;
    }
    return 0xC;
}


/* Adapted unit: main.c */
/* main: the reset, power on and the PAL check (src/routines/main). */
#include "game.h"

/* The reset vector (native mode, the stack at $1FFF, the direct page 0: the machine's) */


/* The reset: the PPU's registers cleared (the mode 7 matrix the identity, colour math $30 / $E0),
 * VRAM cleared, the sound driver uploaded, all of WRAM cleared, the RAM tags, sprite masks and
 * hooks set, the sprites and the sound started, the screen black, then the game (Opening) */


/* The frame time step for a 50 Hz console (STAT78 bit 4; the 16-bit read takes APUIO0 too) */



/* Adapted unit: middle.c */
/* middle: arithmetic, random numbers, the heap and its handles, the pads and the multitap, frame
 * drawing and digits (src/routines/middle).
 *
 * The multiplies and divides use the console's multiplier and divider; here they are the same
 * arithmetic in C, each with the original's operand widths (an "8-bit" operand is the low byte
 * of the register), signs and odd results (Div32U's $7FFF when the quotient would not fit its
 * test, which is stricter than fitting). cf is the 65816's carry where a routine's caller goes on
 * using it (an adc with no clc after the call): the multiplies set it as the original leaves it. */
#include "game.h"

/* a d0 by d1 frame of the map at map (+6 the top row, +12 the middle, +18 the bottom) with tile
 * base tmp0, the changed range of the text map kept (Framer and its kin) */


static uint32_t middle_neg_product(uint32_t p) { cf = p == 0; return (uint32_t)-(int32_t)p; }

/* Handle a's block header (8 bytes before its address) in its heap's chain: *p0 the bank and the
 * header's offset, 0 when not a heap handle or not in the chain */


/* ---- the heap: handles, blocks (a header of words: size, flags, next, previous) ---- */

/* Handles: 64 entries of an address word and a bank word at $2000-$20FF (0, 0 = free) */





/* Read 16 signature bits from each controller port (bit 1 of JOYSER0 / JOYSER1, after the auto
 * read): mp5connect bit 7 (port 1) or 6 (port 2) for a multitap */


/* Read the five pads: pads 1 and 2 from the auto read, pads 3 to 5 through the multitap on port 2
 * when mp5present is set (pads 4 and 5 only every 30 frames while nobody uses them); a port line
 * change runs Multi5ConnectCheck for 16 frames; pads without the standard signature read $000F;
 * with a warning every pad flashes $1000 / 0. b is the high byte of the accumulator the caller
 * leaves (the 16-bit stores of the port bits take it). */


/* Wait until no button is held on pad 1 */


/* JoyDirIndex_Hi. JoyDirIndex of the high byte of A */


/* 2 * JoyDirTable[the d-pad bits of a] (JoyDirIndex_Hi: of a's high byte) */


/* A random word: the sum of two 16-bit shift-register generators (seeded $A5A5 / $B4B4 at 0) */
uint16_t RandomWord(void)
{
    uint16_t s = g.seed[0], t = g.seed[1];
    /* The original zero branch installs the fallback without shifting it. */
    g.seed[0] = s ? (uint16_t)(s << 1 ^ (s & 0x8000 ? 0x1D87 : 0)) : 0xA5A5;
    g.seed[1] = t ? (uint16_t)(t << 1 ^ (t & 0x8000 ? 0x1D87 : 0)) : 0xB4B4;
    return (uint16_t)(g.seed[1] + g.seed[0]);
}

/* Turn the screen black: fade out (when lit), forced blank, PPU registers reset */
void forceblack(void)
{
    if (g.brightness) {
        forcefade();
        WaitFadeOut();
    }
    BlankScreen();
    ResetPPURegs();
}

/* Fill x bytes at [p1] with the word a (from the top down; x = 2 goes round the 64 KB); _t1 adds
 * a to each word */


/* MemFill's second entry: add the word a to each word of x bytes at [p1] (from the top down) */


/* OR the word a into x bytes at [p1]; _t1 ANDs it */


/* MemOr's second entry: AND the word a into x bytes at [p1] */


/* Copy x bytes from [p0] to [p1], from the top down (an odd byte first); x = 2 or 3 goes round the
 * whole 64 KB */


/* 8 x 8 bits into 16 (A): unsigned; X signed; both signed */
uint16_t Mul8U(uint16_t a, uint16_t x) { return (uint16_t)((a & 0xFF) * (x & 0xFF)); }

/* 8 x 8 bits into 16 (A), X signed: A times X's magnitude, negated for a negative X (the carry
 * set, or for a negative X set only when the product is 0) */
uint16_t Mul8XS(uint16_t a, uint16_t x)
{
    cf = 1;                                             /* (cpx #0) */
    if (!(x & 0x8000)) return Mul8U(a, x);
    uint16_t p = (uint16_t)((a & 0xFF) * ((uint16_t)-x & 0xFF));
    cf = p == 0;                                        /* (0 - p) */
    return (uint16_t)-p;
}

/* 8 x 8 bits into 16 (A), both signed: the magnitudes multiplied, negated when the signs differ
 * (two negatives leave the carry as it came) */
uint16_t Mul8S(uint16_t a, uint16_t x)
{
    if (!(a & 0x8000)) return Mul8XS(a, x);
    if (!(x & 0x8000)) {
        uint16_t p = (uint16_t)((x & 0xFF) * ((uint16_t)-a & 0xFF));
        cf = p == 0;
        return (uint16_t)-p;
    }
    return (uint16_t)(((uint16_t)-x & 0xFF) * ((uint16_t)-a & 0xFF));   /* (the carry as it came) */
}

/* X (16 bits) x A (its low byte) into r2 ($08-$0B): unsigned; X signed; both signed. A zero
 * operand (A or X as a whole) leaves the carry as it came; a product clears it, but a negated
 * product sets it when the product is 0. */
uint32_t Mul16x8U(uint16_t x, uint16_t a)
{
    if (!a || !x) return 0;
    cf = 0;
    return (uint32_t)x * (a & 0xFF);
}

/* X x A (low byte) into r2, X signed: X's magnitude times A, negated for a negative X */
uint32_t Mul16x8XS(uint16_t x, uint16_t a)
{
    if (!a || !x) return 0;
    if (!(x & 0x8000)) return Mul16x8U(x, a);
    return middle_neg_product(Mul16x8U((uint16_t)-x, a));
}

/* X x A (low byte) into r2, both signed: the magnitudes multiplied, negated when the signs differ */
uint32_t Mul16x8S(uint16_t x, uint16_t a)
{
    if (!(a & 0x8000)) return Mul16x8XS(x, a);
    if (!x) return 0;
    uint32_t p = Mul16x8U(x & 0x8000 ? (uint16_t)-x : x, (uint16_t)-a);
    return x & 0x8000 ? p : middle_neg_product(p);
}

/* X x A (low byte) / 256 into A (and $09): unsigned; X signed (the magnitude's, negated); both
 * signed (the carry as for Mul16x8U, never set by the negation) */
uint16_t Mul16x8HiU(uint16_t x, uint16_t a) { return (uint16_t)(Mul16x8U(x, a) >> 8); }

/* X x A (low byte) / 256, X signed: the product of X's magnitude / 256, negated for a negative X
 * (so it rounds toward 0) */
uint16_t Mul16x8HiXS(uint16_t x, uint16_t a)
{
    if (!a || !x) return 0;
    if (!(x & 0x8000)) return Mul16x8HiU(x, a);
    return (uint16_t)-Mul16x8HiU((uint16_t)-x, a);
}

/* X x A (low byte) / 256, both signed: the magnitudes' product / 256, negated when signs differ */


/* A x X into r2, both signed: the magnitudes multiplied, negated when the signs differ */
uint32_t Mul16S(uint16_t a, uint16_t x)
{
    if (!(a & 0x8000)) return Mul16XS(a, x);
    if (!x) return 0;
    uint32_t p = Mul16U((uint16_t)-a, x & 0x8000 ? (uint16_t)-x : x);
    return x & 0x8000 ? p : middle_neg_product(p);
}

/* A x X into r2, X signed: A times X's magnitude, negated for a negative X */
uint32_t Mul16XS(uint16_t a, uint16_t x)
{
    if (!a || !x) return 0;
    if (!(x & 0x8000)) return Mul16U(a, x);
    return middle_neg_product(Mul16U(a, (uint16_t)-x));
}

/* A x X into r2 ($08-$0B): unsigned; X signed; both signed (the carry as for Mul16x8U) */
uint32_t Mul16U(uint16_t a, uint16_t x)
{
    if (!a || !x) return 0;
    cf = 0;
    return (uint32_t)a * x;
}

/* c's low byte times its high byte (7 bits) / 128: the mode 7 multiplier, or with bit 6 of
 * Mode7InUse a shift-and-add (each set bit adds the multiplicand and the carry, 1). The 16-bit
 * accumulator as the 65816 leaves it: the result in the low byte. */


/* a * y (y a byte) / 128 into the result and MulProd+1: the mode 7 multiplier, or with bit 6 of
 * Mode7InUse a shift-and-add of 7 steps (the 16-bit MulPlier: its high byte shifts down too) */


/* r2 (16 bits) / r1 into r0, signed: the magnitudes divided, negated when the signs differ ($7FFF
 * for 0, $8001 when negated) */


/* n / d into the result (32 bits), the remainder in *rem, unsigned, by shift and subtract (the
 * divisor is first shifted until its top bit is set: d = 0 never ends) */


/* r2 / r1 into r0, signed: the magnitudes divided, negated when the signs differ ($7FFF -> $8001) */
uint16_t Div32S(uint32_t n, uint16_t d)
{
    int neg = 0;
    if (d & 0x8000) { d = (uint16_t)-d; neg ^= 1; }
    if (n & 0x80000000u) { n = (uint32_t)-(int32_t)n; neg ^= 1; }
    uint16_t q = Div32U(n, d);
    return neg ? (uint16_t)-q : q;
}

/* r2 ($08-$0B) / r1 ($04) into r0, unsigned. $7FFF when the dividend's top byte is not below the
 * divisor's high byte, or, for a byte divisor (0 too), when the dividend's third byte is not below
 * it; otherwise the exact quotient. */
uint16_t Div32U(uint32_t n, uint16_t d)
{
    unsigned b3 = n >> 24, b2 = n >> 16 & 0xFF, dh = d >> 8, dl = d & 0xFF;
    if (b3) {
        if (b3 >= dh) return 0x7FFF;
    } else if (!dh) {
        if (!dl || (b2 && b2 >= dl)) return 0x7FFF;
    }
    return (uint16_t)(n / d);
}

/* r2 (16 bits) / r1 into r0: unsigned ($7FFF for 0); signed */
uint16_t Div16U(uint16_t n, uint16_t d) { return d ? (uint16_t)(n / d) : 0x7FFF; }

/* r2 (16 bits) / r1 (low byte) into r0, $7FFF for 0 */


/* X / A (low byte) into A, the divider's own (x / 0 = $FFFF): unsigned; X signed */
uint16_t DivX8U(uint16_t x, uint16_t a) { return a & 0xFF ? (uint16_t)(x / (a & 0xFF)) : 0xFFFF; }

/* X / A (low byte) into A, X signed: X's magnitude divided by the unsigned byte, negated for a
 * negative X (the collision and hat trick speeds: a distance over a length or a frame count) */
uint16_t DivX8S(uint16_t x, uint16_t a)
{
    if (!(x & 0x8000)) return DivX8U(x, a);
    return (uint16_t)-DivX8U((uint16_t)-x, a);
}

/* Cos. entry point, no direct callers found */


/* sin / cos of a (1024 steps a circle, $0100 = 1), from the quarter-wave SineTable */


/* The heaps: start them at x in bank $7E (at least $E68C) and y in bank $7F, one free block each
 * (a header: size, flags, next, previous), all handles free */


/* HeapInit at the same starts */


/* A handle for a block of x bytes (a's bit 14: locked) in bank y ($7E or $7F; any other: either),
 * compacting the heaps when it does not fit at first; 0 when no handle or no room */


/* The first free block of at least want bytes in the heap chain of bank (bank << 16) from header y,
 * taken with flags | $8000 (split when 16 bytes or more are left: the new free block's header after
 * the data, its next the old next; the old next's previous is not updated); its data address,
 * $FFFF for none */


/* (block y's link words: next at +4, previous at +6) */
#define NEXT(y) ((uint16_t)((y) + 4))
#define PREV(y) ((uint16_t)((y) + 6))

/* Free handle a and its block (8 bytes before its address in the heap of its bank), joined with a
 * free block after it, then with a free block before it */


/* HeapCompactBank for both banks */


/* Join the free blocks of the chain in bank (bank << 16) from header y and move each used unlocked
 * block after a free one down into it (its data by an ascending byte move), the free space moving
 * up; the handle whose address word is the old data address points at the new one (whatever its
 * bank) */


/* Set / clear the locked bit ($4000) of handle a's block (a free block is left alone; clearing
 * keeps only the used bit) */


/* Clear the locked bit of handle a's block, keeping only the used bit ($8000) */


/* A handle for fixed memory at a in bank x; 0 if none is free */


/* Free handle a unless it is a heap block (bank $7E or $7F) */


/* Resize handle a's block to x bytes: in place when it can (shrinking by 9 or more: the rest a free
 * block, joined with a free block after it; growing into a free block after it), else in a new
 * block (NewHandle, either bank, not locked) that the old data (its size + 1 bytes) is moved to,
 * the old one freed and the handle kept */


/* Handle a's address (low word) and bank (high word); 0 for a bad handle */


/* The handle of address a in bank x, 0 if none */


/* The free bytes of both heaps (X high word, A low) */


/* sum plus the sizes of the free blocks (flags 0) of the heap chain in p0's bank from block y
 * (a header: size, flags, next) */


/* Once per frame: each pad's direction (PadDirection of its pad bits), changed buttons and new
 * presses */
void ReadPads(void)
{
    for (int i = 0; i < 5; i++) {
        g.paddir[i] = rom8(SYM_PadDirection + (g.PadRaw1[i] >> 8 & 0xF));
    }
    GetNewPresses();
    g.padchangeany = g.padchange[0] | g.padchange[1] | g.padchange[2] | g.padchange[3] | g.padchange[4];
}

/* The pads' read of each frame, run by the NMI after the frame hook: PadRaw1[0-4], with the
 * multitap's check and warnings */


/* Check for the multitap, then clear the multitap pads and state */


/* Look for a multitap on each port: one when the first 8 signature bits are all 1 and the next 8
 * are not */


/* For each of the 5 pads: the buttons that changed, those newly pressed, then the buttons held */
void GetNewPresses(void)
{
    for (int i = 0; i < 5; i++) {
        g.padchange[i] = g.PadRaw1[i] ^ g.padlast1[i];
        g.padnew1[i] = g.padchange[i] & g.PadRaw1[i];
    }
    for (int i = 0; i < 5; i++) {
        g.padlast1[i] = g.PadRaw1[i];
    }
}

/* Pad n: direction, new presses, changed buttons, buttons held */


/* Pad 1: d0 = direction, d1 = new presses, d2 = changed buttons, d3 = buttons held */


/* d1 = the buttons that changed on any pad */


/* Key repeat: held buttons d3 repeat (into d1) after a delay; a change d2 restarts it. Returns d1. */


/* Send d0 tiles from [a0] to video memory, each pixel's colour remapped through the table [a1];
 * returns a0 advanced past them */


/* Wait until every pad that has a side (cont1team) has no button down */


/* Wait until every standard pad (low nibble 0) has no button down */


/* The scroll arrows beside a summary list (right while rows are below the five shown, left while
 * rows are above), or blanks in their place; then the text map queued */


/* A random number from 0 to limit-1 */
uint16_t randomd0A(uint16_t limit)
{
    if (limit < 0x100) return randoma8_go(limit);
    uint16_t r = RandomWord();
    return (uint16_t)(Mul16U(r, limit) >> 16);
}

/* randoma8. random number below A */
uint16_t randoma8(uint16_t limit) { return randoma8_go(limit); }

/* A random number from 0 to limit-1, for a limit below 256 (randoma8_go: randomd0A's way in) */
uint16_t randoma8_go(uint16_t limit) { return Mul8U(limit, RandomWord() & 0xFF) >> 8; }

/* [dp],y: the pointer plus Y, carried into the bank */
uint32_t ix(uint32_t p, uint16_t y) { return (p + y) & 0xFFFFFF; }

/* adc with the carry in c (and out) */
uint16_t adc(uint16_t a, uint16_t b, unsigned *c) { uint32_t s = (uint32_t)a + b + *c; *c = s >> 16 & 1; return (uint16_t)s; }

/* asl, the bit shifted out in c */


/* A random number from 0 to n-1 (d0) */
uint16_t randomd0(uint16_t n) { return randomd0A(n); }

/* A random number from -n to n-1 */
uint16_t randomas(uint16_t n) { return (uint16_t)(randomd0A((uint16_t)(n << 1)) - n); }

/* randomas with the range in d0: a random number from -d0 to d0-1 (clears the carry) */
uint16_t randomd0s(uint16_t d0)
{
    uint16_t v = (uint16_t)(randomd0A((uint16_t)(d0 << 1)) - d0);
    cf = 0;
    return v;
}

/* The square root of the 32-bit d0 (a binary search, the range narrowed first) */
uint16_t Sroot(uint32_t d0)
{
    uint16_t hi = (uint16_t)(d0 >> 16), p0, p1;
    if (!hi) {
        p0 = 0; p1 = 0xFF;
        for (;;) {
            uint32_t s = (uint32_t)p0 + p1;
            uint16_t mid = (uint16_t)(s >> 1 | (s & 0x10000) >> 1);
            if (mid == p0) return mid;
            if (Mul8U(mid, mid) < (uint16_t)d0) p0 = mid; else p1 = mid;
        }
    }
    if (hi >= 0x48) { p0 = 0x87C; p1 = 0x1000; if (hi >= 0x96) p0 = 0xC3F; else p1 = 0xC40; }
    else { p0 = 0x100; p1 = 0x87D; if (hi >= 0x16) p0 = 0x4B0; else p1 = 0x4B1; }
    for (;;) {
        uint32_t s = (uint32_t)p0 + p1;
        uint16_t mid = (uint16_t)(s >> 1 | (s & 0x10000) >> 1);
        if (mid == p0) return mid;
        if (d0 >= Mul16U(mid, mid)) p0 = mid; else p1 = mid;
    }
}

/* Draw string [a1] (its length + 2 at +0, the characters from +2) with the letter sprites at x, y:
 * letters and digits, a space 6 pixels, other characters nothing */


/* The approximate length of (x, y): the longer side plus a quarter of the shorter, or, when the
 * shorter is more than half the longer, plus 3/8 of it (in 16-bit words, unsigned) */
uint16_t ApproxLength(uint16_t x, uint16_t y)
{
    if (x & 0x8000) x = (uint16_t)-x;
    if (y & 0x8000) y = (uint16_t)-y;
    return ApproxLength_abs(x, y);
}

/* ApproxLength's second half, for x and y already positive (entered directly by the puck distance
 * and the replay, which have the magnitudes) */
uint16_t ApproxLength_abs(uint16_t x, uint16_t y)
{
    uint16_t lo = x, hi = y;                            /* (r3 the shorter, r3+2 the longer) */
    if (y < x) { lo = y; hi = x; }
    if ((hi >> 1) < lo) return (uint16_t)(((uint16_t)((lo >> 1) + lo) >> 2) + hi);
    return (uint16_t)((lo >> 2) + hi);
}

/* One row of a frame into the text map at printx / printy: the corner [p0], d0 - 2 of the middle
 * tile [p0+2], the corner [p0+4], each plus tmp0; printy steps down. Returns p0 past the three;
 * *tmp2 the row's first map offset, *x the offset before its last corner. */


/* Framer with the nine-tile box (FramerNineTileMap) of tile set ninetilechars */


/* Framer with the outline box (FramerOutlineMap) of tile set outlinechars */


/* A random index 0 ... d0-1 into the weight words at nibblebuffer, each as likely as its weight */


/* Lower the low end of the changed text map area to a */
void marktextlo(uint16_t a) { if (a < g.textdirtylo) g.textdirtylo = a; }

/* Raise the high end of the changed text map area to a */
void marktexthi(uint16_t a) { if (a >= g.textdirtyhi) g.textdirtyhi = a; }

/* forcefade. fade out: install BrightnessHook as the frame hook */
void forcefade(void) { g.fadein = 0xFFFF; SetFrameHook(SYM_BrightnessHook); }

/* d0 mod 100 */


/* Wait d0 + 1 frames (drawing each one) or until a pad with a team holds a button (ReadjoyA's d3);
 * returns the pad read last (zero when no pad has a team: the direct page's d0-d3 as they were) */


/* Queue the changed part of the text map (textdirtylo to textdirtyhi) for transfer to video
 * memory */


/* PushNumberWidth, with d0 taken mod 100 when the width d1 is 2 */


/* d0 as d1 digits, right aligned with leading blanks, in PushWidthBuf (more digits run on to the
 * left); returns a1, the string, and in *a the last quotient (0) */



/* Adapted unit: optsetup.c */
/* optsetup: the game setup screen (src/routines/optsetup). */
#include "game.h"

#define NEG(a, b) (((uint16_t)((a) - (b))) & 0x8000)   /* cmp, then bmi */
#define WRAM24(off) (0x7E0000u + (off))
#define SPFpad 389         /* (frames94s.asm) */
#define SPFsmallfont 433

/* (a row's entry in .13, by play mode: 1 shown, $FFFF the playoff name, 0 not shown; asl's carry
 * added as adc does) */


/* Setup: change the option of row d7 by d2 (a team row, or the mode, also restarts the matchup
 * pictures), within .14's choices (team rows: $1A in the playoff modes), wrapping round; a2 left at
 * OptPlayMode */


/* Setup: d3 + d2, below d5 (signed) to d4 - 1, from d4 on to d5 */


/* Setup: the option rows: the teams (setteams) when they changed, then each row the play mode shows,
 * its name and choice (the row at d7 highlighted, the team rows by name) */


/* Setup: team x's matchup player's short name; the home one's (x = 0) copied to $0A5C */


/* Setup: the next matchup (0-5, then 6 the logos): the sides showing a team turn to the matchup
 * player's picture and name */


/* Setup, each pass: the team pictures (a blank box when the mode has no such team row); every $78
 * passes the next matchup, its title, team blocks or player names and pictures */


/* Setup: the cursor row d7 moved by d0 to the next row the play mode shows (kept at the ends) */


/* Copy team a2's lines ($38 bytes at its team data's offset +6) into its RAM lines, then without line
 * changes the 8 bytes at offset +$0C over their start */
void LoadTeamLines(uint16_t a2)
{
    uint32_t bank = SYM_TeamList & 0xFF0000;
    uint16_t a3 = (uint16_t)GetTeamLines(a2), t = r16(RAM_OFF_tmdata + a2);
    uint16_t a1 = (uint16_t)(t + m16((bank | t) + 6));
    for (int k = 0; k < 0x38; k++) w8((uint16_t)(a3 + k), m8(bank | (uint16_t)(a1 + k)));
    if (g.OptLine) return;
    a3 = (uint16_t)GetTeamLines(a2);
    a1 = (uint16_t)(t + m16((bank | t) + 0x0C));
    for (int k = 0; k < 8; k++) w8((uint16_t)(a3 + k), m8(bank | (uint16_t)(a1 + k)));
}

/* Print the Select Left hint on the password screen, d4 columns on */


/* Draw the place name of team d1, or string [a1] (made to end at its length) when d1 is negative, as big
 * letter sprites at x / y */


/* The width of letter c (and its frame, f; -1 for a space) in the big sprite font */


/* The letter loop of PrintTeamSprites: the width of string s (to its 0; a space first has none; '.' is 3
 * wide), letterx moved to centre it (r3h 0 or a2 negative), or to end at $F8 (a2 0), then each letter
 * drawn (palette $3800, on the horizontal blocks $3E00 home / $3C00 visitors) */


/* The player select screen after the game setup: each pad moves its icon under the visitors or home
 * team (cont1team-cont5team), Start goes on. a2 and d2 (the multitap state last seen) as setoptions
 * leaves them. */


/* The game setup screen: up and down pick a row, left and right change it, Start goes on (the
 * password screen in play mode 1, new playoffs in 2 and 3), then the player select screen; left alone
 * long enough it starts the demo with random teams. (a2 and the multitap state d2+2 as the caller left
 * them in the direct page.) */


/* Team d1 on the player select screen at printx: its palette (colours $70 for the home team, unless both
 * teams are the same, else $60), its block map (with redrawblocks) and its city name in the big font */


/* Clear the big text letter tiles (bigtextbuf+1, $300 bytes) and part of its map (screenmap+$28C) */


/* Clear the message rows and redraw the PlayerSelectAlt title and the team pictures */


/* Clear the message rows */


/* The warning that the MultiPlayer 5 must be connected to controller socket 2 */


/* The warning that the MultiPlayer 5 is not designed for use with the Super Scope */


/* The MultiPlayer 5 warnings: the mouse, the Super Scope, the socket */


/* Send the big text map (screenmap from +6: a 32 x 2 part at row printy) and the letter tiles to VRAM */


/* Unpack the six matchup players' photos of team x (0 home, 2 visitors) into the $7F photo buffer (visitors
 * at $2D00, home at $5100, each at its MatchupPhotoOffsets place), unless that team's are already there */


/* The setup screen's tiles: the blank tile $200, the small font after it (unpacked, its VRAM cleared
 * first), the frame tiles after the font and the score tiles 4 further */



/* Adapted unit: penalty.c */
/* penalty: penalties and the penalty boxes (src/routines/penalty). The scoreboard and team stats are scoreboard.c. */
#include "game.h"

/* Remove the box list entry before index a0 by moving the rest down to the end marker (bit 7); returns a0
 * stepped back */
uint16_t RemovePlayerFromList(uint16_t a0)
{
    uint8_t v;
    uint16_t d2 = 0;
    do {
        uint16_t y = (uint16_t)(a0 + d2++);
        v = r8(RAM_OFF_tmboxlist + y);
        w8(RAM_OFF_tmboxlist - 1 + y, v);
    } while (!(v & 0x80));
    return (uint16_t)(a0 - 1);
}

/* Every game loop: the penalty box times, new calls, the referee */
void PenaltyManager(void)
{
    updatepentime();
    checkfornewpen();
    chkprogress();
    UpdatePA();
}

/* Go through PenBuf's new calls (not on the horizontal rink): a penalty that stops play does so (Stop4Pen)
 * unless its team's opponent has the puck (a delayed call: the referee's arm, once); once seen (bit 7 of
 * its player byte) a call sets the fight count down from its record */
void checkfornewpen(void)
{
    if (g.sfhormode) return;
    uint32_t pb = SYM_Penaltylist & 0xFF0000;
    uint16_t a0 = PenBuf;
    for (;;) {
        uint16_t w = r16(a0) & 0xFF;
        a0 += 2;
        if (w == 0x34) continue;
        if (!w) return;
        if (!(g.gmode & gmpen)) {
            uint16_t a1 = (uint16_t)(SYM_Penaltylist + m16(SYM_Penaltylist + w));
            if (m8(pb | a1)) {
                if (g.puckc < 0) goto delayed;
                uint16_t d0 = (uint16_t)(((uint16_t)g.puckc >> 1) - 6);
                uint16_t p = r8(a0 - 1);
                if (p & 0x80) p |= 0xFF00;
                if ((uint16_t)((uint16_t)(p - 6) ^ d0) & 0x8000) goto delayed;
            }
            Stop4Pen(a0);
        }
        {
            uint8_t b = r8(a0 - 1);
            w8(a0 - 1, b | 0x80);
            if (b & 0x80) continue;
            uint16_t d0 = r8(a0 - 2);
            uint16_t a1 = (uint16_t)(SYM_Penaltylist + m16(SYM_Penaltylist + d0));
            uint16_t d1 = (uint16_t)(m8((pb | a1) + 1) << 5);
            uint16_t d = (uint16_t)(d1 - (uint16_t)g.PenCntDwn);
            if (d && !(d & 0x8000)) g.PenCntDwn = (int16_t)d1;
        }
        continue;
    delayed:
        if (g.gmode & 0x0008) continue;
        g.gmode |= 0x0008;
        SetPA(0x30);
    }
}

/* Stop play for the penalty before a0 in PenBuf (unless the clock was already stopped): the faceoff spot
 * (none for a goal; the last touch for offside passes; else the puck, at the end of the icing team's goal
 * for icing) kept inside the faceoff circles; then the replay, the whistle and the referee */
void Stop4Pen(uint16_t a0)
{
    uint16_t c = g.gmclock;
    g.gmclock = 0xFFFF;
    if (!c) {
        uint16_t d0 = 0, d1 = 0;
        /* Original (a0) uses the code data bank and a wrapping 16-bit pointer. */
        uint16_t pen = db8(0x9F, (uint16_t)(a0 - 2));
        native_stoppage=(uint8_t)pen;
        native_pen_count=0;native_pen_mark=g.Vcount[0];native_pen_pending();
        if (pen != PenGoal) {
            d0 = g.ltx;
            d1 = r16(RAM_OFF_lty);
            if (pen != PenOOP) {
                d0 = (uint16_t)g.Xpos[14];
                d1 = (uint16_t)g.pucky[0];
                if (pen == PenIcing) {
                    d1 = 0x0258;
                    if (r16(RAM_OFF_pfgoal + (uint16_t)(db8(0x9F, (uint16_t)(a0 - 1)) << 1))) d1 = 0xFDA8;
                }
            }
        }
        uint16_t tmp0 = d0;
        if (!((uint16_t)(d0 - 0x46) & 0x8000)) d0 = 0x46;
        if ((uint16_t)(d0 - 0xFFBA) & 0x8000) d0 = 0xFFBA;
        if (!((uint16_t)(d1 - 0xA6) & 0x8000)) { d1 = 0xCE; d0 = tmp0 & 0x8000 ? 0xFFBA : 0x46; }
        if ((uint16_t)(d1 - 0xFF5A) & 0x8000) { d1 = 0xFF32; d0 = tmp0 & 0x8000 ? 0xFFBA : 0x46; }
        g.fox = d0;
        g.foy = d1;
        limitfo();
    }
    if (!g.replaydelay) g.replaydelay = 0x1E;
    g.SfxVelocity = 0x7000;
    QueueSound(0x15);
    g.PenCntDwn = 0;
    g.gmode |= gmpen;
    SetPA(0x0A);
}

/* Send the player of the new penalty entry before a0 to the box: the team's penalties and minutes, the
 * player's minutes, the penalty log, his box time ($2000 | minutes * 60, keeping bit $1000), his box list
 * slot and the box assignment; then the referee and the scoreboard */
static void penalty_penalty_to_box(uint16_t a0, uint16_t d0, uint16_t d2)
{
    uint16_t x = (uint16_t)((r16(a0) >> 8 & 0xFF) << 1);
    int o = x >> 1;
    native_pen_note(o,d0,d2);
    uint16_t flag = 0, a2 = 0;
    if (g.pfteam[o]) {
        flag = 0x8000;
        a2 = 2;
        uint16_t c = (uint16_t)(g.CwdExciteLvl + 0x14);
        if (!(c & 0x8000)) g.CwdExciteLvl = c;
    }
    w16(RAM_OFF_tmPenalties + a2, (uint16_t)(r16(RAM_OFF_tmPenalties + a2) + 1));
    w16(RAM_OFF_tmPenmin + a2, (uint16_t)(r16(RAM_OFF_tmPenmin + a2) + d2));
    g.TempPlOffset = (g.pnum[o] & 0xFF) | flag;
    uint32_t pm = RAM_OFF_ppenmin + (uint16_t)((a2 ? 0x1A : 0) + g.pnum[o]);
    w8(pm, (uint8_t)(r8(pm) + d2));
    if (g.PenSumLength < 0x41) {
        uint16_t y = (uint16_t)(g.PenSumLength << 2);
        w16(RAM_OFF_PenSum + y, GetPeriodTimeRemaining());
        uint16_t p = g.TempPlOffset;
        if (!((uint16_t)(p - 0x80) & 0x8000)) p |= 0x80;
        w8(RAM_OFF_PenSum + y + 2, (uint8_t)p);
        w8(RAM_OFF_PenSum + y + 3, r8(a0));
        g.PenSumLength++;
    }
    uint16_t pl = g.TempPlOffset & 0xFF;
    if (pl & 0x80) pl |= 0xFF00;
    pl = (uint16_t)(pl << 1);
    uint16_t t = Mul8U(d2 & 0xFF, 0x3C) | 0x2000;
    uint16_t y = (uint16_t)((a2 ? 0x34 : 0) + pl);
    uint16_t old = r16(RAM_OFF_tmpdst + y);
    if (!(old & 0x8000)) t |= old & 0x1000;
    w16(RAM_OFF_tmpdst + y, t);
    uint16_t b = a2 ? 0x1A : 0, d1 = 0x18;
    do y = b++; while (!(r8(RAM_OFF_tmboxlist + y) & 0x80) && !((d1 = (uint16_t)(d1 - 1)) & 0x8000));
    w16(RAM_OFF_tmboxlist + y, pl | 0xFF00);
    assreplace(o, apenalty);
    SetPA(d0);
    USBoard();
}

/* The referee's work on the last PenBuf entry (a0 just past the first one): a call already seen stays
 * unless its player has left the ice; a new one (bit 15) sends its player to the box, starts a penalty
 * shot or only shows its message (the stars first for the end of the game). Then the coincidental
 * penalties. 1: look again (an entry without minutes on the horizontal rink). */
static int penalty_InProgress(uint16_t a0)
{
    uint16_t w;
    do { w = r16(a0); a0 += 2; } while (w);
    a0 -= 4;
    uint16_t e = r16(a0);
    w16(a0, e & 0x7FFF);
    if (!(e & 0x8000)) {
        if (r16(RAM_OFF_position + (uint16_t)((e >> 8 & 0x7F) << 1)) & 0x8000) w16(a0, 0);
        InProgress_coin();
        return 0;
    }
    uint16_t d0 = e & 0xFF;
    uint16_t a1 = (uint16_t)(SYM_Penaltylist + m16(SYM_Penaltylist + d0));
    if (a1 == 0xD4AD) StartPenaltyShot();
    else {
        if (a1 == 0xD434) ShowThreeStars();
        uint16_t d2 = m8((SYM_Penaltylist & 0xFF0000) | a1);
        if (d2) {
            penalty_penalty_to_box(a0, d0, d2);
            InProgress_coin();
            return 0;
        }
    }
    w16(a0, 0);
    if (g.sfhormode) return 1;
    SetPA(d0);
    InProgress_coin();
    return 0;
}

/* Any penalty left in PenBuf: the referee's work on it (penalty_InProgress), else the end of the penalty mode */
static void penalty_chkprogress_find(void)
{
    for (;;) {
        uint16_t a0 = PenBuf, w;
        do { w = r16(a0) & 0xFF; a0 += 2; } while (w == 0x34);
        if (!w) { InProgress_exit(); return; }
        if (!penalty_InProgress(a0)) return;
    }
}

/* During a penalty: the fight count down; when it runs out a call with a message (minutes, not 1) turns
 * to the horizontal rink with the referee; else, the players in the box seated, once the referee is done
 * the next penalty */
void chkprogress(void)
{
    if (!(g.gmode & gmpen)) return;
    if (g.PenCntDwn < 0) {
        SeatPenaltyBox();
        if (g.RefCnt >= 0 || g.RefStep >= 0) return;
        penalty_chkprogress_find();
        return;
    }
    g.PenCntDwn = (int16_t)(g.PenCntDwn - g.d7);
    if (g.PenCntDwn >= 0) return;
    g.gmode &= (uint16_t)~0x0008;
    uint32_t pb = SYM_Penaltylist & 0xFF0000;
    uint16_t a0 = PenBuf;
    for (;;) {
        uint16_t w = r16(a0) & 0xFF;
        a0 += 2;
        if (w == 0x34) continue;
        if (!w) return;
        uint8_t m = m8(pb | (uint16_t)(SYM_Penaltylist + m16(SYM_Penaltylist + w)));
        if (m && m != 1) break;
    }
    g.sflags |= 0x0400;
    if (g.brightness) {
        forcefade();
        WaitFadeOut();
    }
    SetHor();
    g.puckc = (int16_t)(g.puckc | 0xFF00);
    assinsert(14, pnothing);
    g.temp1[14] = 0x1C20;
    g.RefStep = (int16_t)(g.RefStep | 0xFF00);
    g.RefCnt = 0;
    UpdatePA();
    g.RefCnt = 0x32;
    PushRef(0);
    FadeIn();
    ScreenOn();
}

/* The penalties are over: end the penalty mode, the puck to its faceoff assignment, then InProgress_coin */
void InProgress_exit(void)
{
    g.gmode &= ~gmpen;
    assreplace(14, pfaceoff);
    InProgress_coin();
}

/* The end of the referee's work: unless a penalty shot is on, count both teams' players on the ice */
void InProgress_coin(void)
{
    if (g.penshot) return;
    InProgress_ap(0);
    InProgress_ap(2);
}

/* Count team a2's players kept off the ice by penalties (the penalty flag $2000 cleared on the way) to set
 * how many it has on the ice (at least 4) */
void InProgress_ap(uint16_t a2)
{
    uint16_t d1 = 6;
    for (int d0 = 0x32; d0 >= 0; d0 -= 2) {
        uint32_t y = RAM_OFF_tmpdst + (uint16_t)((a2 ? 0x34 : 0) + d0);
        uint16_t v = r16(y);
        if ((v & 0x8000) || !v) continue;
        v &= 0xDFFF;
        w16(y, v);
        if (v & (TMPDINJ | 0x4000)) continue;
        if (d1 != 4) d1--;
    }
    w16(RAM_OFF_tmap + a2, d1);
}

/* Call penalty d0 on player o, unless the clock is stopped, a penalty shot is on, or penalties are off
 * (icing and the penalty shot always; offsides only with offsides on) */
void AddPenalty(int o, uint16_t d0)
{
    if (g.gmclock || g.PenShotActive) return;
    if (d0 != PenIcing && d0 != PenShot) {
        if (!g.OptPen) return;
        if (!(g.gmode & gmoffs) && d0 == PenOffsides) return;
    }
    AddPenalty2(o, d0);
}

/* Call penalty d0 on player o without the checks: the crowd reacts (home penalties of PenGoal and up), and
 * the first free PenBuf word (low byte 0; $34 entries are passed over) gets (o, d0), taken back if the
 * penalty has minutes and he already has one (pflags $4000) */
void AddPenalty2(int o, uint16_t d0)
{
    if (g.sfhormode) return;
    if (!((uint16_t)(d0 - PenGoal) & 0x8000)) {
        g.Crowdlevel = (uint16_t)(g.Crowdlevel + 0xC8);
        g.crowdhold = 0x2D;
        if (g.pfteam[o]) g.Crowdlevel = g.Crowdlevel >= 0xC8 ? (uint16_t)(g.Crowdlevel - 0xC8) : 0;
    }
    uint16_t a1 = PenBuf, d1 = 0x1F;
    for (;;) {
        uint16_t w = r16(a1) & 0xFF;
        a1 += 2;
        if (w == 0x34) continue;
        if (!w) break;
        if ((d1 = (uint16_t)(d1 - 1)) & 0x8000) return;
    }
    a1 -= 2;
    w16(a1, (uint16_t)(((o & 0xFF) << 8) | d0));
    uint16_t rec = (uint16_t)(SYM_Penaltylist + m16(SYM_Penaltylist + d0));
    if (!m8((SYM_Penaltylist & 0xFF0000) | rec)) return;
    uint16_t p = g.pflags[o];
    g.pflags[o] |= 0x4000;
    if (p & 0x4000) w16(a1, 0);
}

/* A word through the data bank (the game's code bank, $9F: only its low 8 KB is WRAM) */
#define DATA_BANK 0x9F0000u
static uint16_t penalty_db_r16(uint16_t a) { return m16(DATA_BANK | a); }

/* (PenGoalStuff's store through the data bank: only the bytes in its WRAM, below $2000, are written) */
static void penalty_db_w16(uint16_t a, uint16_t v)
{
    if (a < 0x2000) w8(a, (uint8_t)v);
    if ((uint16_t)(a + 1) < 0x2000) w8((uint16_t)(a + 1), (uint8_t)(v >> 8));
}

/* After a goal by team a2 on team a1: PenBuf's entries without minutes or not for the scoring team become
 * $34 (period 3 clears it), then, when the scoring team had more players on the ice, the first scored-on
 * player in the box whose penalty is not coincidental comes out. (The PenBuf walk leaves a1 at the last
 * penalty record it looked up: the release then goes by that address.) */
void PenGoalStuff(uint16_t a1, uint16_t a2)
{
    if (g.gsp == 3) ClearPenaltyBuffer();
    else {
        uint16_t a0 = PenBuf;
        for (;;) {
            uint16_t w = r16(a0) & 0xFF;
            a0 += 2;
            if (w == 0x34) continue;
            if (!w) break;
            a1 = (uint16_t)(SYM_Penaltylist + m16(SYM_Penaltylist + w));
            if (m8((SYM_Penaltylist & 0xFF0000) | a1)) {
                uint16_t d0 = (r16((uint16_t)(a0 - 2)) & 0xFF00) >= 0x0600 ? 2 : 0;
                if (a2 == d0) continue;
            }
            w16((uint16_t)(a0 - 2), 0x34);
        }
    }
    uint16_t d = (uint16_t)(penalty_db_r16((uint16_t)(RAM_OFF_tmap + a2)) - penalty_db_r16((uint16_t)(RAM_OFF_tmap + a1)));
    if (!d || (d & 0x8000)) return;
    uint16_t a0 = a1 ? 0x1A : 0;
    for (;;) {
        uint16_t e = r8(RAM_OFF_tmboxlist + a0++);
        if (e & 0x80) return;
        uint16_t y = (uint16_t)((a1 ? 0x34 : 0) + e);
        if (r16(RAM_OFF_tmpdst + y) & 0x4000) continue;
        w16(RAM_OFF_tmpdst + y, 0);
        RemovePlayerFromList(a0);
        penalty_db_w16((uint16_t)(RAM_OFF_tmap + a1), (uint16_t)(penalty_db_r16((uint16_t)(RAM_OFF_tmap + a1)) + 1));
        w16(RAM_OFF_tmPwrGoals + a2, (uint16_t)(r16(RAM_OFF_tmPwrGoals + a2) + 1));
        g.tmflags[0] |= 1;
        g.tmflags[1] |= 1;
        return;
    }
}

/* The power play time left (d0), from the box times: team a2 on the power play, a3 the shorthanded team */
uint16_t GetLowestPen(uint16_t a2, uint16_t a3)
{
    uint16_t d0 = 0, d3 = 0, a0 = a2 ? 0x1A : 0;
    for (;;) {
        uint16_t e = r8(RAM_OFF_tmboxlist + a0++);
        if (e & 0x80) break;
        uint16_t v = r16(RAM_OFF_tmpdst + (uint16_t)((a2 ? 0x34 : 0) + e));
        if (v & 0x4000) continue;
        d0 = (uint16_t)(d0 + (uint16_t)(v - d3));
        d3 = v;
    }
    if (r16(RAM_OFF_tmap + a3) == 6) return d0;
    d0 = (uint16_t)(d0 - d3);
    a0 = a3 ? 0x1A : 0;
    for (;;) {
        uint16_t e = r8(RAM_OFF_tmboxlist + a0++);
        if (e & 0x80) return d0;
        uint16_t v = r16(RAM_OFF_tmpdst + (uint16_t)((a3 ? 0x34 : 0) + e));
        if (v & 0x4000) continue;
        if ((uint16_t)(d0 - v) & 0x8000) return d0;
        return (uint16_t)(d0 + d3);
    }
}

/* The penalty box y spot of player o (r2): +-11 by team times (his team's players in the box, at most 2,
 * plus 3) */
uint32_t PenBoxSpot(int o)
{
    uint16_t d0 = 0x000B, d1 = g.PBnum;
    if (!g.pfteam[o]) { d1 >>= 4; d0 = 0xFFF5; }
    d1 &= 0xF;
    if (d1 >= 3) d1 = 2;
    return Mul16S(d0, (uint16_t)(d1 + 3));
}

/* Put every player in the penalty box (negative position) at his box spot on the sideline, with his box
 * assignment (not in a penalty shot, its set-up or a shootout) */
void SeatPenaltyBox(void)
{
    if (g.penshot | g.PenShotActive | g.shootoutmode) return;
    g.PBnum = 0;
    for (int o = 0; o < 12; o++) {
        if (!(g.position[o] & 0x8000)) continue;
        g.Ypos[o] = (int16_t)PenBoxSpot(o);
        g.Xpos[o] = sideline;
        assdopen(o);
    }
}

/* Release player d0 of team a2 when his box time has run out (below 6 and zero) */
static void penalty_pentime_release(uint16_t a2, uint16_t d0)
{
    uint16_t v = r16(RAM_OFF_tmpdst + (uint16_t)((a2 ? 0x34 : 0) + d0));
    if (!((uint16_t)(v - 6) & 0x8000)) return;
    if (v) return;
    releasepl(a2, d0);
}

/* One second of team a2's box list: the first two players with a running clock count down (the others
 * wait), a clock at 0 leaves the list; an untimed one (bit $4000) counts down too and, with bit $0800, ends
 * the team's pass ($1000 left when it had no bit $1000, else 0). Then the players whose time is up go out. */
static void penalty_pentime_team(uint16_t a2)
{
    uint16_t a0 = a2 ? 0x1A : 0;
    uint16_t a1 = RAM_OFF_mesarea;
    uint16_t d1 = 2;
    for (;;) {
        uint16_t d0 = r8(RAM_OFF_tmboxlist + a0++);
        if (d0 & 0x80) break;
        uint16_t y = (uint16_t)((a2 ? 0x34 : 0) + d0);
        uint16_t v = r16(RAM_OFF_tmpdst + y);
        if (v & 0x4000) {
            v--;
            w16(RAM_OFF_tmpdst + y, v);
            if (!(v & 0x0800)) continue;
            w16(RAM_OFF_tmpdst + y, v & 0x1000 ? 0 : 0x1000);
            RemovePlayerFromList(a0);
            return;
        }
        d1--;
        if (d1 & 0x8000) continue;
        w16(a1, d0);
        a1 += 2;
        w16(RAM_OFF_tmpdst + y, (uint16_t)(v - 1));
        if (v == 1) a0 = RemovePlayerFromList(a0);
    }
    if (d1 == 1) { penalty_pentime_release(a2, g.mesarea[0]); return; }
    if (d1 == 0) penalty_pentime_release(a2, g.mesarea[0]);
    else if (d1 != 0xFFFF) return;
    penalty_pentime_release(a2, g.mesarea[1]);
}

/* Once a second of running clock (not in a penalty shot): the attack zone and power play times, then both
 * teams' penalty box clocks; sflags3 bit $20 marks the second */
void updatepentime(void)
{
    g.sflags3[0] &= (uint16_t)~0x0020;
    if (g.gmclock || g.PenShotActive) return;
    uint16_t t = g.Penaltytimer;
    uint16_t v = (uint16_t)(t - g.d7);
    g.Penaltytimer = v;
    if (!(v & 0x8000)) return;
    g.Penaltytimer = (uint16_t)(v + 0x18 + (t >= g.d7));   /* (sbc's carry) */
    g.sflags3[0] |= 0x0020;
    chkatop();
    updatePPTeamTime();
    penalty_pentime_team(0);
    penalty_pentime_team(2);
}

/* A = -1 when the player hit (a2) is the puck carrier on a breakaway (outside highlight mode; the breakaway
 * flag checked again): a penalty shot instead of the penalty; else 0 */
uint16_t PenShotChk(uint16_t a2)
{
    if (g.gmode & 0x0010) return 0;
    if (a2 != (uint16_t)g.puckc) return 0;
    if (!g.breakaway) return 0;
    CheckBreakaway(0);
    g.breakaway = g.IsBreakaway;
    return g.breakaway ? 0xFFFF : 0;
}

/* Player d0 / 2 of team a2 is out of the box: the team's first object with no position takes his place on
 * the ice (the next position of priolist, the goalie-pulled list when the goalie is out); returns him */
int releasepl(uint16_t a2, uint16_t d0)
{
    uint16_t x = (uint16_t)(r16(RAM_OFF_tmsort + a2) - 2);
    do x += 2; while (!(r16(RAM_OFF_position + x) & 0x8000));
    int o = x >> 1;
    uint16_t d3 = d0 >> 1;
    uint16_t d1 = r16(RAM_OFF_tmap + a2);
    w16(RAM_OFF_tmap + a2, (uint16_t)(d1 + 1));
    g.tmflags[0] |= 1;
    g.tmflags[1] |= 1;
    uint32_t a0 = SYM_priolist;
    if (r16(RAM_OFF_tmgoalie + a2) & 0x8000) a0++;
    g.position[o] = m8(a0 + d1);
    Setplass(o);
    setplayer(o, d3);
    g.pflags[o] |= 0x1000;
    return o;
}

/* Clear the list of called penalties */
void ClearPenaltyBuffer(void)
{
    for (int i = 0; i < 32; i++) w16(PenBuf + 2 * i, 0);
}

/* Print the message for penalty d0 (negative: only clear it): on the vertical rink in a frame sized to it,
 * on the horizontal one in the message area. On the vertical rink a box still up from the last message is
 * erased first, which leaves d0 at $0E: then penalty $0E's message is printed whatever d0 was. */
void prefmes(uint16_t d0)
{
    uint32_t pb = SYM_Penaltylist & 0xFF0000;
    if (g.sfhormode) {
        ClearPenaltyMessage();
        if (d0 & 0x8000) return;
        print(SYM_prefmesPos3);
        uint16_t a1 = (uint16_t)(SYM_Penaltylist + m16(SYM_Penaltylist + d0) + 2);
        g.printx = (uint16_t)(g.printx - (m16(pb | a1) >> 1));
        print(pb | a1);
        return;
    }
    if (g.penmsgbox) {
        print(SYM_prefmesPos);
        eraser(0x0E, 3, g.blankchar);
        g.penmsgbox = 0;
        d0 = 0x0E;                                      /* (the erase's width is left in d0) */
    }
    if (d0 & 0x8000) return;
    print(SYM_prefmesPos2);
    /* (penmsgbox is 0 here: the skips it would allow for penalties 6, 8, $0C and $12 never happen) */
    uint16_t a1 = (uint16_t)(SYM_Penaltylist + m16(SYM_Penaltylist + d0) + 2);
    uint16_t n = (uint16_t)(m16(pb | a1) - 2);
    if (!n) return;
    n = (uint16_t)(n + 1) >> 1;
    g.printx = (uint16_t)(g.printx - n);
    if (g.printx & 0x8000) g.printx = 0;
    uint16_t w = m16(pb | a1);
    if (!m8((pb | (uint16_t)(a1 - 1)) + w)) w--;
    g.penmsgbox = 1;
    Framer(w, 3);
    g.printy -= 2;
    g.printx++;
    print(pb | a1);
}

/* Clear the penalty message area on the horizontal rink (a 24 x 3 frame) */
void ClearPenaltyMessage(void)
{
    print(SYM_ClearPenaltyMessagePos);
    Framer(0x18, 3);
    print(SYM_ClearPenaltyMessagePos2);
}

/* Print string d0 of the string list a1 (each string starts with its length word); returns a1 past it */
uint32_t Fprint(uint16_t d0, uint32_t a1)
{
    for (; d0; d0--) a1 = (a1 & 0xFF0000) | (uint16_t)(a1 + m16(a1));
    return print(a1);
}

/* The referee animation's next step when its count runs out; when the message time runs out, the message
 * line cleared and the penalized player's name printed there, centred */
void UpdatePA(void)
{
    if (g.RefCnt < 0) return;
    g.RefCnt = (int16_t)(g.RefCnt - g.d7);
    if (g.RefCnt < 0) SetPA2();
    g.penmsgtimer = (uint16_t)(g.penmsgtimer - g.d7);
    if (!(g.penmsgtimer & 0x8000)) return;
    g.penmsgtimer = 0x7FFF;
    ClearPenaltyMessage();
    print(SYM_UpdatePAPos);
    uint32_t a1 = GetPlayerName();
    g.printx = (uint16_t)(g.printx - (m16(a1) >> 1));
    print(a1);
}

/* Start the referee animation of penalty d0 and its message (the goal box for a goal), the message time
 * long ($3C frames on the horizontal rink); its first step */
void SetPA(uint16_t d0)
{
    g.RefPen = d0;
    g.RefStep = 0;
    prefmes(d0);
    if (d0 == PenGoal) ShowGoalBox();
    g.penmsgtimer = g.sfhormode ? 0x3C : 0x7FFF;
    SetPA2();
}

/* Step the referee animation of penalty RefPen: its next (delay, frame) pair from the animation the
 * penalty's record points to (a negative pair is the last: RefStep -1); RefCnt = delay * 8, the frame
 * drawn. Once it is done, a shootout's turn stops. */
void SetPA2(void)
{
    if (g.RefStep & 0x8000) {
        if (g.shootoutmode) g.shootoutstop = 1;
        return;
    }
    uint16_t d0 = (uint16_t)g.RefStep;
    g.RefStep = (int16_t)(g.RefStep + 2);
    uint16_t x = (uint16_t)(m16(SYM_Penaltylist + g.RefPen) + 2);
    uint32_t s = (uint32_t)x + m16(SYM_Penaltylist + x);
    x = (uint16_t)(s + d0 + (s >> 16));   /* (the first add's carry) */
    d0 = m16(SYM_Penaltylist + x);
    if (d0 & 0x8000) { d0 = (uint16_t)-d0; g.RefStep = -1; }
    g.RefCnt = (int16_t)((d0 & 0xFF) << 3);
    PushRef(d0 >> 8);
}

/* Draw referee frame d0 (8 rows of 7 tiles from RefsMap, RefsMapHor on the horizontal rink) in the referee
 * window; frame $40 erases the window and clears the message */
void PushRef(uint16_t d0)
{
    if (d0 == 0x40) {
        g.printx = 2;
        g.printy = 2;
        if (g.sfhormode) { g.printx = 0x0D; g.printy = 0x0F; }
        eraser(7, 8, g.blankchar);
        g.sflags |= 0x0200;
        prefmes(0xFFFF);
        g.refwindow = 0;
        return;
    }
    if (d0 != 6) g.refwindow = 1;
    g.sflags |= 0x0200;
}

/* Move printx left by the width of string a1 in the big font after its first character (one column for a 1,
 * else two) */


/* Team a2's penalty box lines: the players with a running penalty clock first, then the others */


/* Keep the faceoff spot away from the blue line for every called penalty (from PenBuf's first word, zero
 * or not, to the next zero word) */
static void penalty_limitfo_t2(uint16_t w)
{
    if ((w & 0xFF) == 0x34) return;
    uint16_t y = (uint16_t)(((w >> 8) & 0x7F) << 1);
    if (!r16(RAM_OFF_pfgoal + y)) {
        if ((uint16_t)(0xFFA8 - g.foy) & 0x8000) return;
        g.foy = 0xFFBF;
    } else {
        if (!((uint16_t)(0x58 - g.foy) & 0x8000)) return;
        g.foy = 0x41;
    }
    g.fox = g.fox & 0x8000 ? 0xFFBA : 0x46;
}

/* The faceoff spot (fox, foy) after a penalty call, checked against each penalty in PenBuf (penalty_limitfo_t2):
 * one may pull it out of an end zone to the neutral-zone dot on that side */
void limitfo(void)
{
    uint16_t a0 = PenBuf;
    do {
        penalty_limitfo_t2(r16(a0));
        a0 += 2;
    } while (r16(a0));
}


/* Adapted unit: period.c */
/* period: periods (src/routines/period). */
#include "game.h"

/* The game stats screen's braces round the rows shown (when rows are hidden above / below), the page sent;
 * then up / down scroll the rows (a row at a time, the IRQ split moving), Start leaves */


/* The game stats screen: both teams' blocks and the team stats (6 rows of 16, 11 without penalties, at a
 * time) */


/* Erase the braces around the visible game-stat rows / player-stat rows / other-scores rows */


/* Send the stats page rows shown (from listtop, listrows + 1 of them) to VRAM $0180 */


/* Game stats: one team's (a2) number of stat row curitem at printx (centred): a count, a ratio as a
 * percentage, a pair "a/b", or a time, from the TeamStatSources entry (penalty rows only with penalties) */


/* The game stats page: each team stat's name (the list without penalties when they are off) and both
 * teams' numbers */


/* The team rating of team a2: byte 4 of its scouting report. */


/* The team with more players on the ice gets one more tick of power play time */
void updatePPTeamTime(void)
{
    uint16_t d = (uint16_t)(g.tmap[0] - g.tmap[1]);
    if (!d) return;
    g.tmPwrPlayTime[d & 0x8000 ? 1 : 0]++;
}

/* The period stats screen: Y switches goals / shots, Start leaves */


/* One column of the period stats at printx: the period's label (none past lastperiod), the total's, then
 * both teams' goals (curitem 0) or shots in that period, and the title of what is shown */


/* The period stats page: the pictures, the title, both teams' blocks and a column per period and the total */


/* Reset_Fast_ret. emptied in 94 */


/* Goalie control (manual or automatic): A / B / left / right switch it for the pause controller's team */
uint16_t ManualGoalieMenu(uint16_t d1)
{
    if (d1 & 0x8380) {
        uint16_t a2 = seta2();
        w16(RAM_OFF_goaliemode1 + a2, r16(RAM_OFF_goaliemode1 + a2) ^ 1);
    }
    return PauseMenuPoll();
}


/* Adapted unit: print.c */
/* print (src/routines/print). */
#include "game.h"

/* Draw a d0 by d1 frame (FramerMap: corners, edges, the fill) at printx / printy, the changed
 * range of the text map kept */
void Framer(uint16_t d0, uint16_t d1)
{}

/* a control record (the negated byte n): palette and priority into printa, the font set, the map */
static void print_print_control(uint16_t n, int big)
{}

/* the changed range of the text map: entry e (the map word index) */
static void print_print_dirty(uint16_t e)
{}

/* the text map entry of the print position, and the carry the 65816 leaves (print's .1) */
static uint16_t print_print_pos(unsigned *c)
{return 0;}

/* Print string [a1] (a length word, then bytes: bit 7 a control record followed by printx and
 * printy, $40 a blank, others SmallFontMap tiles) into the text map at printx / printy; returns a1
 * advanced past it */
uint32_t print(uint32_t a1)
{
 if(!a1)return 0;
 uint16_t length=m16(a1),y=2;if(length<2||length>512)return a1;
 while(y<length){
  uint16_t b=m16(ix(a1,y));
  if(b&0x80){print_print_control((uint16_t)-b,0);y++;g.printx=m16(ix(a1,y))&0x7f;y++;g.printy=m16(ix(a1,y))&0x7f;}
  else g.printx++;
  y++;
 }
 return (a1&0xff0000)|(uint16_t)(a1+y);
}

/* a big font tile: the map word at BigFontMap + off, its tile bases and printa */


/* Print string [a1] with the big font (2 by 2 tiles a character, narrow ones 1 wide; lower case
 * as upper case, a space a blank block) at printx / printy */
void printbig(uint32_t a1)
{}

/* a byte or word at a 24-bit address (only work RAM takes the store) */




/* Append string [a1] to string [a3] (each a length word, then the bytes; a word is stored per byte) */
void appstring(uint32_t a1, uint32_t a3)
{}

/* The time d0 (seconds) as a minutes:seconds string ending at mesareaEnd; returns a1, the string */
uint32_t PushTime(uint16_t d0)
{return 0;}

/* Fill a d0 by d1 rectangle of the text map at printx / printy with tile d2 (plus the font set) */
void eraser(uint16_t d0, uint16_t d1, uint16_t d2)
{}

/* d0 as a decimal string ending at mesareaEnd, no leading zeros; returns a1, the string */



/* Adapted unit: replay.c */
/* replay: recording and playing back the replay buffer, the view (src/routines/replay). */
#include "game.h"

#define WMDATA 0x2180
#define ReplayBufferEnd_addr (0x7E0000u | RAM_OFF_ReplayBufferEnd)

/* The next replay frame record after a4 (the buffer wraps round to its start; suba4 has its own copy) */


/* ReadjoyA for the controller that owns the pause menu */


/* a byte's sign as a high byte */


/* Save this frame into the replay buffer (through the work RAM port): each object's position,
 * frame and flip bits, the roster numbers and positions, the puck's heights, the sounds, the pads'
 * objects, the crowd, the view. Not in highlights or while the replay delay counts down. */


#define SPFpuck 396

#define CAM (camobj >> 1)

/* (ReplayMode: the camera's step from cur toward target, at most step) */


/* (ReplayMode: the view's limits, x -64 to 64 and y -199 to 256) */


/* (ReplayMode: the camera's y, replayVpos, kept to -199 .. 256) */


/* (ReplayMode: replay recorded sound s (its low byte, $FF none): a streamed one from $16 on, else
 * queued with its volume, and a voice it starts in ADSR gets the recorded pitch) */


/* The instant replay: from the start of the recorded play (half way back to where the replay
 * buffer's frames restart), frame by frame with the control panel. The camera follows the player
 * the pad points at (or a free cursor the pad moves, kept off the boards), else the puck carrier
 * or the puck; buttons step back / forward, play on (with the recorded sounds) or stop; on exit
 * the game's frame, view and rink come back, then the sound and screen fade and the menu music
 * plays again if it was on. (phk / plb: the data bank is the program's from the free cursor on.) */


/* Move the replay one frame back from a4: not past the buffer's start unless it has wrapped, nor
 * onto the record being written; returns the new a4 */


/* Move the replay one frame forward from a4 (frames elapsed d7 = 0): not onto the record being
 * written; returns the new a4 */


/* adda43. called from adda4 */


/* a nibble of the record as a signed byte (8-15 negative) */


/* Put the replay frame record at a4 back into the objects, the puck, the sounds and the view
 * (through the work RAM port; the view stays when sflags bit 5 is set) */



/* Adapted unit: scoreboard.c */
/* scoreboard: the power play graphic, the scoreboard, the rink views, the intermission, the score
 * ticker and the highlights (src/routines/scoreboard). Cut from penalty.c as the asm is. */
#include "game.h"

/* Add to the attack zone time of the team with the puck past a blue line */
void chkatop(void)
{
    uint16_t d1 = 0;
    if ((uint16_t)(g.pucky[0] - 0x58) & 0x8000) {
        d1 = 2;
        if (!((uint16_t)(g.pucky[0] - 0xFFA8) & 0x8000)) return;
    }
    if (g.gmode & gmdir) d1 ^= 2;
    g.tmATOP[d1 >> 1]++;
}

/* The power play box: the time left (the warning sound in its last seconds) and the team on the power play
 * (not in a shootout); the logo back when the teams are even */
void updatepwrplay(void)
{
    if (g.OptPlayMode == 4) return;
    uint16_t a2 = 0, a3 = 2;
    uint16_t d0 = (uint16_t)(g.tmap[0] - g.tmap[1]);
    if (!d0) { updatepwrplay_clr(); return; }
    if (d0 & 0x8000) {
        if (!(g.sflags & sf2pwrtm)) { updatepwrplay_clr(); g.sflags |= sf2pwrtm; }
    } else {
        a2 = 2; a3 = 0;
        if (g.sflags & sf2pwrtm) { updatepwrplay_clr(); g.sflags &= (uint16_t)~sf2pwrtm; }
    }
    uint16_t f = g.sflags;
    g.sflags |= sf2pwrplay;
    if (!(f & sf2pwrplay)) w16(RAM_OFF_tmPwrPlays + a3, (uint16_t)(r16(RAM_OFF_tmPwrPlays + a3) + 1));
    print(SYM_updatepwrplayPos);
    d0 = GetLowestPen(a2, a3);
    if (!g.gmclock && d0 < 5) {
        g.SfxVelocity = 0x7000;
        uint16_t y = QueueSound(5);
        if (d0 == 1 && r8(RAM_OFF_VoiceState + y) == 2) {
            w8(RAM_OFF_VoiceState + y, 3);
            y = (uint16_t)(y << 1);
            w16(RAM_OFF_VoicePitch + y, 0x0659);
            w16(RAM_OFF_recsfxpitch, 0x0659);
        }
    }
    print(PushTime(d0));
    uint32_t bank = SYM_TeamList & 0xFF0000;
    uint16_t a0 = r16(RAM_OFF_tmdata + a3);
    g.mesarea[0] = 2;
    appstring(SYM_updatepwrplayPos2, RAM_OFF_mesarea);
    uint32_t s = (uint32_t)a0 + m16((bank | a0) + 4);
    a0 = (uint16_t)s;
    a0 = (uint16_t)(a0 + m16(bank | a0) + (s >> 16 & 1));   /* (the first add's carry) */
    appstring(bank | a0, RAM_OFF_mesarea);
    print(RAM_OFF_mesarea);
}

/* Power play over: the EASN logo back */
void updatepwrplay_clr(void)
{
    uint16_t f = g.sflags;
    g.sflags &= (uint16_t)~sf2pwrplay;
    if (f & sf2pwrplay) EASNLogo();
}

/* a1 = string n of the string list a1 (each string starts with its length word) */


/* If a shot was taken (sflags $1000, with the clock running), count it: team shots (by the shooter's
 * team), power play / shorthanded shots and shots by period (by his side: objects 6 and up are the
 * visitors), the shooter's shots (but a goalie number) and the other goalie's shots against; then excite
 * the crowd */
void ChkShotStat(void)
{
    uint16_t was = g.sflags & 0x1000;
    g.sflags &= ~0x1000;
    if (!was || g.gmclock) return;
    uint16_t x = g.shotplayer, a3 = x, a2 = 0, a1 = 2;
    if (!((uint16_t)(x - 0xC) & 0x8000)) { a2 = 2; a1 = 0; }
    uint16_t y = (uint16_t)(tmshots + (r16(RAM_OFF_pfteam + x) ? 2 : 0));
    w16(y, (uint16_t)(r16(y) + 1));
    int t = a2 >> 1;
    uint16_t d = (uint16_t)(g.tmap[t] - g.tmap[t ^ 1]);
    if (d) {
        if (d & 0x8000) g.tmSHShots[t]++;
        else g.tmPPShots[t]++;
    }
    x = (uint16_t)((g.gsp << 2) + a2);
    w16(RAM_OFF_tmPerShots + x, (uint16_t)(r16(RAM_OFF_tmPerShots + x) + 1));
    uint16_t idx = (uint16_t)((a2 ? 0x1A : 0) + r16(RAM_OFF_pnum + a3));
    if (idx != r16(RAM_OFF_tmgoalie + a2)) w8(RAM_OFF_tmpshots + idx, (uint8_t)(r8(RAM_OFF_tmpshots + idx) + 1));
    uint16_t gl = r16(RAM_OFF_tmgoalie + a1);
    if (!(gl & 0x8000)) {
        idx = (uint16_t)((a1 ? 0x1A : 0) + gl);
        w8(RAM_OFF_tmpshots + idx, (uint8_t)(r8(RAM_OFF_tmpshots + idx) + 1));
    }
    uint16_t c = (uint16_t)(g.CwdExciteLvl + 0xA);
    if (!(c & 0x8000)) g.CwdExciteLvl = c;
}

/* Update the other playoff games of the round: the ticker starts at the last; every game but the user's
 * loses its highlight flag (2) and, unless over (4), plays a period (SetScore) */


/* The scoreboard: on the vertical rink the period box (the shootout round in a shootout; else the period,
 * the logo and the power play box) and, without the lower line change box, the score boxes; on the
 * horizontal rink the period and both scores in the big font */
void printscores1(void)
{if(!g.sfhormode && g.OptPlayMode!=4)updatepwrplay();}

/* Print the label of the current period (overtime's one column to the left) */


/* Print team a2's (d3's for the name) name, then its score mod 100 as two characters */


/* Does nothing */


/* SetScore's goals for team d0 against team d1: the weights of d0's row (bits 4-6 of its team record's
 * +8 word) plus those of d1's row (bits 0-2) of the SetScore_5 table; one of the 4 picked */


/* Play one period of playoff game a0 / 2 with random goals; after period 3 a game within a goal goes to
 * overtime (period 3 again, flag 2), or in period 4 a tie goes to team 1 */


/* The scoreboard with both teams' penalty boxes */
void USBoard(void)
{printscores1();}

/* One penalty box line (above row $0B): player d0 / 2 of team a2's number and his time left */


/* Between periods: both teams set up, the ticker started, the pause controller the first pad with a team
 * (none: 0), the scoreboard and the pause menu until it is left */


/* The score ticker from the last game of the round when it has none (or it is at game 0 and so is the
 * user's game); then the next game */


/* Intermission_ticker. starts the score ticker */


/* In the intermission (demoflag): the next ticker score every $150 frames, until the ticker is back at its
 * first game: then the highlights. A = 0. */


/* The intermission ticker's nothing to report: A = 0 */


/* NewTicker2_next. steps the ticker to the next game */


/* The next ticker score once the clock is at 8:00 or less */


/* The ticker box for playoff game d3 (not one over or with a highlight pending: 0): a frame with the round,
 * the period and both teams with their scores */


/* The next ticker game (TickerNum, counting down; the user's game skipped) shown, while there is one */


/* The ticker box for game d3, or the next game when it is over or has a highlight pending */


/* Playoffs: the highlight of each game of the round still pending (and not played out) */


/* Back from the horizontal rink to the vertical one: a fade when the screen is lit, the sprites sorted,
 * the text map cleared and the scoreboard redrawn (not in a pause), the palette sent */
void ClrHor(void)
{if(g.brightness){forcefade();WaitFadeOut();FadeIn();g.fadein=0x0a;}g.sfhormode=0;g.Oldrow=0x3e7;SprSort();}

/* The horizontal rink (the scoreboard screen): the puck at half speed, the screen blanked, the scroll and
 * rows reset, the sprites sorted, the stats report drawn */
void SetHor(void)
{g.puckvx[0]>>=1;g.puckvy[0]>>=1;g.brightness=0;g.fadein=0;g.sfhormode=1;g.Hscroll=0;g.Vscroll=-1;g.Oldrow=0x2e;g.vramrow[0]=0;SprSort();}

/* Print team d3's name (0 home), then move down two rows */


/* Paste the EASN logo into the rink's text map and widen the dirty range, unless a power play is on */
void EASNLogo(void)
{}

/* The team of player o (a2: 0 home, 2 visitors); a1, the other team, is a2 ^ 2 */
uint16_t loadTeamStruct(int o) { return g.pfteam[o] ? 2 : 0; }

/* Playoff rounds 0 and 1: the other games of the round not over get period 0 and 1 to 3 SetScore periods */


/* Clear the text screen and draw the horizontal rink's scoreboard background: the screen erased
 * between its two print positions, the two halves of the rink map (rinkmapbuf, columns 0 and $10
 * of row $55, 32 by 28) to the screen maps at $0400 and $0800, then USBoard. */
void SetHor_rink(void)
{}

/* Add amount to the team stat whose home word is at stat (the visitors' is the next word), for player o's team */


/* The average energy of team a2's players on the ice (d0; 0 when none) */
uint16_t AvgCline(uint16_t a2)
{
    uint16_t d0 = 0, d1 = 0, a0 = r16(RAM_OFF_tmsort + a2);
    for (int k = 0; k < 6; k++, a0 += 2) {
        uint16_t p = r16(RAM_OFF_position + a0);
        if (!p || (p & 0x8000)) continue;
        uint16_t y = (uint16_t)((a2 ? 0x34 : 0) + ((r16(RAM_OFF_pnum + a0) & 0xFF) << 1));
        d0 = (uint16_t)(r16(RAM_OFF_tmpde + y) + d0);
        d1++;
    }
    return d1 ? Div16U(d0, d1) : d0;
}

/* Give every player of team a2 full energy (the out-of-the-game check that follows can never pass) */
void reenergizeteam(uint16_t a2)
{
    for (int d0 = 0x32; d0 >= 0; d0 -= 2)
        g.tmpde[((a2 ? 0x34 : 0) + d0) >> 1] = 0x1000;
}

/* The average energy of line d0 of team a2 (d0): the players of the line in priolist's order, as many as
 * the team has on the ice */
uint16_t getlinee(uint16_t a2, uint16_t d0)
{
    uint32_t a1 = (SYM_TeamList & 0xFF0000) | r16(RAM_OFF_tmdata + a2);
    a1 = (a1 & 0xFF0000) | (uint16_t)(a1 + m16(a1 + 6));
    a1 = (a1 & 0xFF0000) | (uint16_t)((uint16_t)(d0 << 3) + (uint16_t)a1 + (d0 >> 13 & 1));   /* (asl's carry) */
    uint16_t r1 = 0, r2 = 0, d4 = r16(RAM_OFF_tmap + a2);
    while (!((d4 = (uint16_t)(d4 - 1)) & 0x8000)) {
        uint16_t s = m8(SYM_priolist + d4);
        if (!s) continue;
        uint16_t d3 = (uint16_t)(m8(a1 + s) << 1);
        r1++;
        r2 = (uint16_t)(r16(RAM_OFF_tmpde - 2 + (uint16_t)((a2 ? 0x34 : 0) + d3)) + r2);
    }
    return Div16U(r2, r1);
}

/* Draw the energy bar of team a2's line d0: five bar characters by its energy (at most $1000); returns that
 * energy (left in d0) */
uint16_t linebar(uint16_t a2, uint16_t d0)
{uint16_t value=getlinee(a2,d0);return value>0x1000?0x1000:value;}

/* Team a2 (a3 the other) for a period: full energy, line 0; with line changes on, a3 on line 3 when it has
 * more players on the ice than a2, line 5 when fewer */
static void scoreboard_setup_team(uint16_t a2, uint16_t a3)
{
    reenergizeteam(a2);
    w16(RAM_OFF_tmline + a3, 0);
    if (!g.OptLine) return;
    uint16_t d0 = (uint16_t)(r16(RAM_OFF_tmap + a3) - r16(RAM_OFF_tmap + a2));
    if (!d0) return;
    w16(RAM_OFF_tmline + a3, d0 & 0x8000 ? 5 : 3);
}

/* Before a period: reset the bench, newperiod, refill both teams' energy and choose their lines */
void SetupTeamForIntermission(void)
{
    ResetBench();
    g.newperiod = 1;
    scoreboard_setup_team(0, 2);
    scoreboard_setup_team(2, 0);
}


/* Adapted unit: scout.c */
/* scout: the scouting report (src/routines/scout). */
#include "game.h"

#define NEG(a, b) (((uint16_t)((a) - (b))) & 0x8000)   /* cmp, then bmi */
#define SCOUT_NEG(a, b) NEG(a, b)
#define SCOUT_INC(p) (((p) & 0xFF0000) | (uint16_t)((p) + 1))

/* (team data a1's strings: city, name, nickname, arena) */


/* (ShowMatchups: team a2's matchup player for the line slot curitem into curplayer, his rating
 * printed; returns it) */


/* (ScoutingReport's .t1xx: player d3's hot value d0 into team y's three hottest and three coldest,
 * the ones below moved down) */


/* (ScoutingReport's .11: team a2's players' hot values, rating minus base rating of the first
 * rating column: their sum, and the hottest and coldest) */


/* (ScoutingReport's .10: the hot and cold players of both teams; the hotter team (none when the
 * sums are within 4) and whether by much (8)) */


/* (ScoutingReport's .12: the commentary's paragraph list (from InitScoutingDisplay's a0): $1D, $1C,
 * the hot team's $1E, $1F, $20 when the teams differ, $21, the end; no delays, the screen's time) */


/* The scouting report screen: both teams' hot and cold players, the matchups (paged by the pads'
 * Y / B, A and on a timer) and the scrolling commentary (X starts it again; down held: no delays),
 * until Start or, in the demo, its time runs out. */


/* The matchups box of the scouting report: both team blocks; for the line slot curitem (0 the teams)
 * the two players' pictures, ratings and names (or the teams' logos and overall ratings), then the
 * slot's name and who has the advantage (arrows up / down for the visitors, or none) */


/* Set up the scouting report screen: fade out (the team logo sprites unpacked meanwhile), the PPU's
 * maps and sprites, the small font, framer, team block, outline, menu back and Ron Barr tiles, the
 * menu back and Ron Barr maps in text map 2, the palettes, a clear text map, the sprites and the
 * picture map */


/* ScoutingHDMA. Scouting screen windows and colour tint; takes nothing, returns nothing */


/* The roster slot (from 0) of team a2's player for matchup k (centre, wings, defence, goalie). */


/* Blank the 6 x 6 picture area at column x, row y of the text map */


/* (DrawMatchupPictures: the box at column x of the logo f (palette by LogoPaletteTable into colour
 * y, the sprite drawn with attribute a at sx), its picture box cleared and the logo box map
 * pasted into textmap2) */


/* (DrawMatchupPictures: player d0's picture for team a2 at column x, its box map pasted) */


/* Draw the two 6 x 6 pictures, visitors at column 1 and home at $18: a team logo (setupvis /
 * setuphome) or, when that is negative, the matchup player's picture (matchupvis / matchuphome;
 * the team a2 as the caller left it, or the other box's when both are pictures); unless the player
 * stats are up, the pictures' tiles to VRAM (when one is a picture) and both text maps sent. */


/* Copy the next plain word of the script a2 (with the spaces after it) into mesarea and type it at
 * column d0; a "," or "." adds 40 frames to the report timer. PlayerScrollCtr = the script position
 * from a1 after it, $FFFF at the end of the paragraph (a carriage return) */


/* Type the word at a1 (d1 characters) at the report's line column: on a new line when the column
 * d0 is past 20, its leading spaces dropped at the start of a line */


/* Script codes %0-%5 / %6-%b: the home / visitors' three hottest and three coldest players */


/* ScoutHomeHot2. Script code %1 entry */


/* ScoutHomeHot3. Script code %2 entry */


/* ScoutHomeCold1. Script code %3 entry */


/* ScoutHomeCold2. Script code %4 entry */


/* ScoutHomeCold3. Script code %5 entry */


/* ScoutVisHot1. Script code %6 entry */


/* ScoutVisHot2. Script code %7 entry */


/* ScoutVisHot3. Script code %8 entry */


/* ScoutVisCold1. Script code %9 entry */


/* ScoutVisCold2. Script code %a entry */


/* ScoutVisCold3. Script code %b entry */


/* Name player a of the home team / the visitors from column d0 */


/* ScoutVisPlayer. A = player number, visitors side */


/* Type the name of player d0 of team a2 (0 home, 2 visitors) from column x */


/* GetTeamNickname_vis. Script code %m entry */


/* GetTeamNickname_home. Script code %n entry */


/* GetTeamNickname. shared by the nickname codes: a1 = team data */


/* Script codes %r (the home arena), %H / %V (the full names), %h / %v (the cities), %n / %m (the
 * nicknames) */


/* Script code %e: "extremely " when the hot / cold totals differ by 8 or more (hotextreme), else the
 * script's next word (a2 past the code) */


/* Script code %t: the full name of the hotter team, then " has" (" have" for the two New York teams) */


/* ScoutVisName. Script code %V entry */


/* ScoutHomeName. Script code %H entry */


/* GetTeamCity_vis. Script code %v entry */


/* GetTeamCity_home. Script code %h entry */


/* The city / the nickname (the first / the third string) of team data a1, from column d0 */


/* Type string a1 (copied to a fresh mesarea) from column d0 */


/* (ScoutTypeText's .3: type the string at a1 as one word, a word more counted in PlayerScrollCtr;
 * returns the column d0 moved on by its length) */


/* Type the string at a1 word by word from column d0, the words wrapping at 20 columns */


/* Where a scouting report name is printed: the record's position, column $14 for the home side */



/* Adapted unit: setup.c */
extern unsigned char native_period_pending;
/* setup: game setup, the scouting report and the sort list (src/routines/setup). */
#include "game.h"

#define WRAM24(off) (0x7E0000u + (off))
/* RenderBigText's state: the string, the letter pixels (hlsavebuf), the pixel offset r3 in the tile, its
 * complement r3+2, the shift masks' indexes r0+2 / r2+2, the letter's pixel rows r1 / r1+2 */
static struct { uint32_t p0, p1; uint16_t r1, r1h, r3, r3h, r0h, r2h; } bt;
/* Intro: the video registers from the table at p0 (BGMODE, M7SEL, TM, TS, BG1-4SC, BG12NBA,
 * BG34NBA) */
#define introbuf24 (0x7E0000u + RAM_OFF_introbuf)

/* (setupice: setup_unpack tile set p0 to unpackbuf; its size in bytes, *tiles its tiles (32 bytes) and
 * *c the carry the last shift leaves, for the adc after it) */


/* (setupice: the unpacked tiles to VRAM, after the last set) */


/* (PlayoffScreen's .t1xxxxx / .7x: one 8 x 8 tile of brackettiles at x (its two plane bytes a row),
 * row 0 from pattern 1 and the others from r0: bits 0-3 give the four bytes, set the values in v,
 * clear in c) */


/* (PlayoffScreen's .9: the team block colour entry x (bytes of colourbuf: its tile and attribute,
 * twice; the attribute's palette from y) and the bracket tiles x * 16 (from bits 1-4 of y) and the
 * next) */


/* (PlayoffScreen: send the columns r7 of the two maps (screenmap 28 rows, screenmap2 32) that the
 * scroll brought on) */


/* The scouting report's text, a word at a time (UpdateScoutingDisplay) */

/* (UpdateScoutingDisplay_skip: script a2 past its next carriage return) */


/* Start over: the menu music (unless it is playing), vertical mode, the option screens, then the game
 * (StartGame) or the shootout, after which it starts over again. Never returns on the cartridge (it resets
 * the stack). */


/* mark team d0 taken in the bit sets (teamtaken nonzero if it was) */


/* the next value of range n out of the password bits, added to the checksum in d7 (.sd) */


/* value d0 of range d1 into the password bits, added to the checksum in d7 (.t1) */


/* the bit of win bit k (BitMaskTable) */


/* the round's winners d3 (a bit a series, set for the second team) into WinBits at the round's
 * first bit d2, and the next round */


/* OR a letter's 8 pixel rows (from r1, shifted right r3) into tile t of bigtextbuf */


/* Store a letter's 8 pixel rows (from r1, shifted left r3+2 + 1) into tile t of bigtextbuf: the last one */


/* The pixel rows of letter r2's half (0 top: its BigLetterMap entry; 1: the one $36 bytes on) */


/* The width of the string in pixels (a space at the start counts nothing) */


/* RAM's jml trampoline: the routine at jmlvector+1 (RenderBigText's letter hooks) */


/* Score lo / hi above the star's (signed words, high first) */


/* A 32-bit score (low word, high word) plus v */


/* Star score of player x (+$1A for the visitors): his team's goal difference (a 32-bit value), then for a
 * goalie with enough shots against (40 / the period length's low byte: the divider's operands swapped)
 * $7D00 below 3 goals per 100 shots and $124F8 more for none; for a skater $B71B0 for the overtime
 * winner, $2AF8 a goal, $2774 an assist and $0A a shot. Scaled for the 15-bit low word. */


/* Choose the three stars: every player's star score, the best three kept in order (the overtime winner
 * read from the word before the score summary, the faceoff spot: a quirk of the original) */


/* A tied highlight game decided at random (a goal to one side), then over (period 5) */


/* (SaveRegsStartHL2: the game state back from hlsavebuf after an other game's highlight, as setup_hl_save
 * left it) */


/* The highlight copy of the game state: OOlist+$10 .. +$780 and ScoreSumbytes into hlsavebuf, no goalies,
 * no pads, no penalties */


/* Team a2 for a highlight: full energy, its players on the ice, no touches */


/* (the password character d5 at the cursor printed in the one-character string PWCharStr) */


/* (states 3 and 5: the logo's map block into the buffer from scale 1, zoomed in (state 0), then state
 * d5) */


/* (states 4 and 6: sprites 0 to n - 1 at ($38, $2F), then state next) */


/* (states 9 and 10: the palette at p0 for colours from tmp0 into the buffer, faded in (state 1), then
 * state d5) */


/* Start the hat trick sprites: clear the ten slots and set hattrick */
void StartHatTrick(void)
{
    for (int i = 0; i < 10; i++) g.hatstep[i] = 0;
    g.hattrick = 1;
}

/* The password bits (128) += d0 (clears the carry) */


/* The home team's centre ice logo tiles: unpacked, made planar after the source, sent to VRAM after the
 * rink tiles (faceoffvrcset the tile after them), then the rink map */


/* Unpack the rink map to rinkmapbuf and paste the home team's centre ice logo map (CenterIceTable+4: its
 * width, height, then the tiles from +6) into its middle, a row higher when 6 or more rows tall */


/* The playoff state into the password bits, with a checksum (the running sum kept in d7) */


/* Print the password (PassWord's characters through PasstoText), unless it is hidden (bit 7) */


/* After a playoff game: work out the winners and the new password and tree; when the user won it
 * all or is out (a one-player first round swaps to the other team instead) the password is hidden
 * and the play mode is 2 (3 unless the rounds are single games) */


/* The password entry screen: the characters in five rows of six, the cursor on the password's first
 * character; returns d2 as PasswordRedraw leaves it */


/* The password entry: the cursor on character d4 of the password (A / B next and back, the d-pad
 * picks its character d5), Start checks it (BadPasswordPrompt). Returns d2 as it is left: $FFFF
 * (ReadPassBits' loop count, through DecodePW). */


/* Move the password cursor to character d5: rows of 6 from the record's position */


/* Bad password: wait for a button, then offer retry or exit. 0: the password is good (the password
 * screen ends; Y, exit, has restarted at the option screens), 1: back to the entry (PasswordRedraw) */


/* Print the password screen keys */


/* The playoff state back out of the password bits (last written first): the series wins, WinBits,
 * pojoy, potreeteam, playoffRoundIdx, bosgames, postarts ($FFFF when the checksum is wrong). The
 * running sum is kept in d7. */


/* Turn the password into the playoff state */


/* Turn the password bits into the password characters (the remainders by PWrange, the last first) */


/* Turn the password characters into the password bits */


/* Clear the 8 words of the password bits */


/* The password bits = the password bits * d1 + d0 */


/* Blank the password */


/* Stars of the Game: a frame with the three stars' teams and names */
void ShowThreeStars(void)
{}

/* Sort the objects by screen position for drawing: Ylist the y (x on the horizontal rink) of the 16
 * objects, then a bubble sort of OOlist (object * 2 bytes), OOlistpos following */
void SprSort(void)
{
    for (int o = 0; o < 16; o++) g.Ylist[o] = r16((g.sfhormode ? RAM_OFF_Xpos : RAM_OFF_Ypos) + 2 * o);
    uint16_t swaps;
    do {
        swaps = 0;
        for (int x = 0; x < 15; x++) {
            uint8_t d0 = g.OOlist[x], d1 = g.OOlist[x + 1];
            uint16_t diff = (uint16_t)(r16(RAM_OFF_Ylist + d0) - r16(RAM_OFF_Ylist + d1));
            if ((diff & 0x8000) || !diff) continue;
            g.OOlist[x] = d1; g.OOlist[x + 1] = d0;
            w16(RAM_OFF_OOlistpos + d1, (uint16_t)x);
            w16(RAM_OFF_OOlistpos + d0, (uint16_t)(x + 1));
            swaps++;
        }
    } while (swaps);
}

/* Clear the objects ($76E bytes from Xpos) and set the 16 sort objects up from their start table
 * (9 words each: x, y, height, frame, attribute, collision width and height, assignment, flags),
 * the sort lists in order; then sort them */
void defaultsprites_0(void)
{
    for (int x = 0; x < 0x76E; x += 2) w16(RAM_OFF_Xpos + x, 0);
    g.puckz = 0;
    for (int o = 0; o < 16; o++) {
        uint32_t t = SYM_defaultsprites_0_3 + (uint32_t)o * 18;
        uint16_t y = (uint16_t)(o * 2);
        w16(RAM_OFF_SCnum + y, (uint16_t)o);
        w16(RAM_OFF_oldframe + y, 0xFFFF);
        w16(RAM_OFF_pnum + y, 0xFFFF);
        w16(RAM_OFF_Xpos + y, rom16(t));
        w16(RAM_OFF_Ypos + y, rom16(t + 2));
        w16(RAM_OFF_frame + y, rom16(t + 6));
        w16(RAM_OFF_attribute + y, rom16(t + 8));
        w16(RAM_OFF_radiusx + y, rom16(t + 10));
        w16(RAM_OFF_radiusy + y, rom16(t + 12));
        w16(RAM_OFF_asslist + o * 8, rom16(t + 14));
        w16(RAM_OFF_asscur + y, rom16(t + 14));
        w16(RAM_OFF_pflags + y, rom16(t + 16));
        w16(RAM_OFF_pfnc + y, y == 0x1E);
        w16(RAM_OFF_pfgoal + y, o * 18 < 0x6C);
        if (o * 18 >= 0x6C && o * 18 < 0xD8) w16(RAM_OFF_pfteam + y, 0x34);
        g.OOlist[o] = (uint8_t)(o * 2);
        w16(RAM_OFF_OOlistpos + y, (uint16_t)o);
    }
    w16(RAM_OFF_position + netobj1, 0xFFFF);
    w16(RAM_OFF_position + netobj2, 0xFFFF);
    SprSort();
}

/* The password bits /= d0, the remainder returned (in d0). A byte divisor goes through the divider
 * a byte at a time from byte 14 (byte 15 only seeds the remainder, and a quotient over a byte
 * spills into the byte below); $200 and the others (as $4000) are shifts, and the latter clears the
 * byte after passbits too. (Clears the carry.) */


/* The password bits *= d0 (shift and add through mulres, $DD-$EC; clears the carry) */


/* The playoff tree screen (in the playoffs only; the playoff song from the second round): the menu
 * background, the bracket tiles and colours for every team, the teams of the round's tree in big
 * letters with their blocks, the bracket lines, the series scores, the Stanley Cup and the
 * password; then it scrolls with the pad (left / right, to the round's stops, within its limits)
 * until start, the team colour pulsing */


/* Build the playoff tree: the 16 seats of tree postarts into potree, the winner of each pair (by
 * WinBits) after them, then this round's series (gst1 / gst2, home first in the 2-3-2 rounds of
 * bosgames 2, 3 and 5) with their scores cleared, and FigureJoy */


/* The games of playoff round playoffRoundIdx less one (*d1) and its first win bit (*d2) */


/* New playoffs with team 1 (25 at most): a random tree (from the next of a random number on) that
 * holds the team, its seat potreeteam and the tree postarts, the first round; bosgames 7 for
 * single games (play mode 2), else 0 and the series wins cleared; then the tree */


/* Which team each controller plays: in the playoffs the series of the user's team gives HomeTeam,
 * VisTeam, Opt2team and gamenum and the pads in use their team (the same table word for each); in
 * the demo, play modes 0 and 4 only the other games */


/* Draw string p0 in the big proportional font: letter tiles into bigtextbuf from tile bigtextchar, centred
 * in $24 pixels from printx, the jmlvector hook placing each letter on the map. A letter outside A-Z (a
 * digit) ends the string after its first tile. */


/* RenderBigText's letter hooks: letter tile bigtextchar (two rows) at printx / printy of screenmap2
 * (PlayoffScreen) or screenmap (DrawSelectTeam) */


/* RenderBigText's letter hook on the team select screen: tile bigtextchar (two rows) in screenmap */


/* The default menu choices at power on: the 8 option words from OptPlayMode on, not a demo */


/* Every frame of the scouting report: when its timer runs out (at once with asv negative), the next
 * word of the paragraph, or the next paragraph of the list TestList; at the list's end the timer
 * stops and the screen stays 480 frames */


/* The scouting report's shared return (nothing to do) */


/* Start paragraph d0 of PregameText a1 on a new line (a blank line before it once text is up) */


/* Skip the rest of script a2's line and d0 more, then print from there */


/* Skip d0 lines of the script a2 (from PregameText a1), then print from there */


/* Print the report's next word or % field from PregameText a1 + d0 at the line column (DispAttribCtr),
 * the next one $0A frames later */


/* The next line of the scouting report (column 0); once 8 lines are on the screen the 8 text rows
 * move up a row */


/* End the string built in mesarea: its length word = a1 - mesarea; a1 = mesarea */
uint32_t FinalizeTextBuffer(uint32_t a1)
{return 0;}

/* The cold start after Reset_Fast: the intro, bank $7F cleared, the password and default options, the
 * title screen, then the option screens (Opening2, which the original falls into) */


/* Back to the option screens from anywhere (the end of a game or the demo, exit game): out of the playoffs,
 * then setup_restart_go on a fresh stack */


/* End of a period: fade out, the menu or playoff music, the teams turned around (players out of the game
 * back on the bench), the next period number (tied after the third: overtime, again in a playoff game),
 * the intermission; then game over (GameOver) or the next period (StartPer). Never returns on the
 * cartridge. */
void PeriodOver(void)
{native_period_pending=1;}

/* After a game: the password and the playoff screen; in a playoff series with a user game the next game
 * (from its scouting report unless sflags3 bit 2 was set), else back to the start (Opening2). Never returns
 * on the cartridge. */


/* The highlight of playoff game a0 / 2 (d1) (the registers kept around it) */


/* The highlight of playoff game a0 / 2 (d1): its ticker box and "Highlight from" for 3 seconds (Start skips
 * it, and the rest), then the game played from a faceoff with the cpu on both sides for a few seconds of
 * clock (a button ends it, a tied game given a goal), the score kept, the menu screen and music back. Over
 * at the end of the period (4) unless still tied (then again); the game state is put back. */


/* Record the played playoff game (gamenum, the score tmscore) and the series wins: single games
 * (bosgames 7) decide the round at once; in best of seven the round ends after the seventh game
 * or, before round 3, once the user's series is decided (the other series played out at random
 * and the password bits of the moment kept in tpassbits). The round's winners go to WinBits. */


/* The injury box: its frame, the injured player (TempPlOffset) and whether he is out for the period
 * or the game (bit 14, cleared here) */
void ShowInjuryBox(void)
{
    unsigned away=(g.TempPlOffset&0x8000)?1:0,out_game=(g.TempPlOffset&0x4000)?1:0;
    native_inj_flags=(uint8_t)(0x80|away|(out_game?2:0));
    native_inj_num=native_jersey_num(away,g.TempPlOffset&0xff);
    g.TempPlOffset &= 0xbfff;
}

/* Erase the goal box: its position string (boxPos) printed, then 19 x 9 blank tiles */
void box(void)
{}

/* The goal box: both line change boxes closed, then the last goal of the goal log (ScoreSum): the
 * frame (taller with each assist), "GOAL" (on a skater's third goal "HAT TRICK", with the hats for
 * the home team and a longer stoppage), the scorer and the assists */
void ShowGoalBox(void)
{g.lcpad[0]=g.lcpad[1]=0xffff;lcfound_close(0);lcfound_close(2);
uint32_t a4=(ScoreSum&0xff0000)|(uint16_t)((uint16_t)ScoreSum-6+g.ScoreSumbytes[0]);
uint16_t v=m16(a4+2);uint16_t away=(v&0x80)?2:0;uint16_t player=m8(a4+3);
uint8_t hat=(r8(RAM_OFF_tmgoals+player+(away?0x1a:0))==3&&player>=GetGoalieCount(away))?1:0;
uint8_t str=(uint8_t)(v&0x7f),ppsh=str>2?1:(str<2?2:0);
uint8_t a1=m8(a4+4),a2=m8(a4+5);
native_goal_flags=(uint8_t)((away?1:0)|(hat?2:0)|(ppsh<<2));
native_goal_scorer=native_jersey_num(away?1:0,player);
native_goal_a1=a1<26?native_jersey_num(away?1:0,a1):255;
native_goal_a2=a2<26?native_jersey_num(away?1:0,a2):255;
if(hat&&!away){StartHatTrick();g.PenCntDwn+=10;}
}

/* Set up the rink screen once the screen has faded out: the video mode, the rink palette (rows 0-7
 * and 8-15), the game sound driver, and every tile set unpacked into VRAM one after the other, each
 * set's first tile kept (the rink, the centre ice logo, faceoff, rink logo, refs, a blank tile, the
 * small font and Framer box remapped, the big font, the team blocks); then setupice_reset */


/* Reset the rink state (black screen, scroll 0, no pause, the sort objects; the players' goals
 * flipped for the other direction of play), set the colours and fade in */


/* Set the team colours and send the whole palette to CGRAM */


/* Copy both teams' uniform palettes (rows 12 and 2 home, 13 and 3 visitors) and the player marker
 * palette (row 10) into palbuffer */


/* nullrtl. empty long routine */


/* Draw team d1's block at printx / printy: its name as letter sprites (8 pixels left on a player
 * card, 4 right and down there and in the pause menu), then, unless the horizontal rink's blocks
 * are only being redrawn, its colours (palette 7 for the home team, 6 for the visitors; both when
 * the teams are the same) and its logo map (2 rows of 9 tiles) in the text map */


/* mesarea = the uniform number and name of roster player d0 of team a2; a1 = mesarea */


/* mesarea = the number and name of player TempPlOffset (bit 15 set for the visitors); a1 = mesarea */
uint32_t GetPlayerName(void)
{return 0;}

/* mesarea = the number, first initial and last name of player TempPlOffset; a1 past it */
uint32_t GetPlayerNumInitial(void)
{return 0;}

/* mesarea = the number, first initial and last name of roster player d0 of team a2 (a word written at a
 * time); a1 = mesarea */
uint32_t FormatPlayerNumInitial(uint16_t a2, uint16_t d0)
{return 0;}

/* mesarea = the first initial and last name of player TempPlOffset (bit 15: a visitor); a1 = mesarea */


/* Erase the scouting report name line of side a2 */


/* The two digit (BCD) number d0 as two characters at [a1], a blank for a leading zero; returns a1
 * past them */


/* Clear the team stats ($1AC bytes from tmPwrGoals, the goalie choices kept) and both penalty box
 * lists, then set up the teams */
void clearTeamStats(void)
{
    uint16_t g0 = g.tmgoalie[0], g1 = g.tmgoalie[1];
    for (int x = 0; x < 0x1AC; x += 2) w16(RAM_OFF_tmPwrGoals + x, 0);
    g.tmgoalie[1] = g1;
    g.tmgoalie[0] = g0;
    w16(RAM_OFF_tmboxlist, 0xFFFF);
    w16(RAM_OFF_tmboxlist + maxros, 0xFFFF);
    setteams();
}

/* Point both team structures at their team: sort start, team number and data pointer */
void setteams(void)
{
    g.tmsort[0] = 0;
    g.tmsort[1] = 0xC;
    uint16_t h = g.HomeTeam, v = r16(RAM_OFF_VisTeam);
    w16(RAM_OFF_tmteam, h);
    g.tmdata[0] = rom16(SYM_TeamList + (uint16_t)(h << 2));
    w16(RAM_OFF_tmteam + 2, v);
    g.tmdata[1] = rom16(SYM_TeamList + (uint16_t)(v << 2));
}

/* The roster record of player d0 of team a2 (a0): past the team header, then d0 records of (length word
 * + 8) bytes */
uint32_t GetPlayerNamePointer(uint16_t a2, uint16_t d0)
{return 0;}

/* Random team pairs for the 8 other games (gst1 / gst2), none of them HomeTeam or VisTeam and no
 * team twice */


/* Reset the scouting report text scroll; a0 = TestList */


/* Reset the six players of each team: no animation in progress, the ready (goalie) or glide
 * animation, no impact, collision block, backwards or lock */
void resetplstuff(void)
{
    for (uint16_t a2 = 0; a2 < 4; a2 += 2) {
        g.tmflags[a2 >> 1] &= 0xFFEF;
        uint16_t x = g.tmsort[a2 >> 1];
        for (int k = 0; k < 6; k++, x = (uint16_t)(x + 2)) {
            int o = x >> 1;
            g.pf2aip[o] = 0;
            g.pflags[o] &= 0x2FFF;
            if (g.position[o] & 0x8000) continue;
            SetSPAFromA(o, (uint16_t)(g.position[o] ? SYM_SPAglide : SYM_SPAgready));
            g.impact[o] = 0;
            g.nopuck[o] = 0;
            g.pflags[o] &= 0xFFF6;
            g.pfnc[o] = 0;
            g.pfrev[o] = 0;
            g.pfalock[o] = 0;
        }
    }
}



/* Intro: x + 1 colours of CGRAM from colour y filled with colour a */


/* Intro: the palettes, the work buffer cleared, the logo's tiles and map unpacked and sent to VRAM in
 * the mode 7 layout, the map block copy that .28 sends, the sprites unpacked */


/* Intro: the mode 7 matrix A and D = $100 (normal size) / 1 (smallest) */




/* Intro: the Mode 7 centre (X $200, Y $200) and the matrix $100 0 0 $100 */


/* Intro: the 18 by 10 block of map bytes in the buffer's copy (row stride 128 words from word $37),
 * copied from the map at p0 (from its byte 6) or, d1 = 0, cleared */






/* Intro: the buffer's map block copy to VRAM word $1C00 ($A00 bytes) */


/* Intro: $20 bytes from [p0] to the buffer (the palette a fade works on) */


/* Intro: the palette at p0 into the buffer, the palette job's source the buffer, 16 colours */


/* Intro: one fade step of the buffer's 16 colours, each component +1 up to 31; 1 when all are white */


/* Intro: the start state: BG1 scroll $180 / $190 (job $10 sends it), next state 3, d6 the timeout
 * (Vcount + $2D0), d7 the earliest end (Vcount + $F0), the Mode 7 registers. (The skip flag d5+2 is
 * cleared here and never set: its branches are dead.) */


/* Intro states (.4's jump table), each 0 to go on, 1 at the end. State 0: zoom in, matrix A and D
 * growing by $C a frame to $100, then state d5 */


/* State 1: the palette toward white, up to 3 steps a frame; once white, reloaded from p0, then state d5 */


/* State 2: wait until Vcount reaches d6+2, then state d5 */


/* State 3: sound 0 and the E logo */


/* State 4: sprite 0, then state 9 */


/* State 5: the A logo */


/* State 6: sprites 0 and 1, then state 10 */


/* State 7: the map block cleared, the sports palette job (16 colours from $20), zoomed (state 0), then
 * state $B */


/* State 8: the text palette job (16 colours from $10), then state $D */


/* State 9: the E palette (colours from $30), then state 5; state 10: the A palette ($40), then 7 */




/* State 11: state 8 */


/* State 12: 30 frames in state 2, then state 8 */


/* State 13: the end once at full brightness and d7 is reached, with a button or at the d6 timeout */


/* Intro: one step of the state machine (d4 = d4+2), unless the frame hook still has jobs; 1 at the end */


/* The power-on sequence before the title (the publisher's logo in mode 7): its own sample set and song, until it
 * ends or a button. Its state machine (.4) runs round a busy loop; each state's work is done by the
 * frame hook's jobs before the next one runs. */


/* The intro's frame hook: the jobs of introHookFlags, $80 the map block to VRAM (.28), else $08 the
 * palette tmp2/3 (colour tmp0, tmp1 of them; with $200 the second one, introPal2Src); $10 the BG1
 * scroll; $40 the mode 7 matrix A and D */


/* Intro: DMA channel 0, a bytes from p0 to VRAM address x */



/* Adapted unit: shootout.c */
/* shootout: the shootout and its shooter lists (src/routines/shootout). */
#include "game.h"

/* A shootout turn of team a2: a period started for it, the pad that plays its shooter, the penalty shot
 * with this round's shooter from its list (rounds past five from the top again), then the game loop until
 * the turn is over */


/* The shootout (line changes off): both shooter lists, then a turn for each team (visitors first) every
 * round, five rounds and then on until the score differs */


/* "<team> Wins!" once the shootout is decided (a 6-row frame centred on the name); then the whistle
 * (PenNoText; $0A while undecided, outside a shootout the caller's d0) on player o */
void ShootoutWonBy(int o, uint16_t d0)
{
    if (g.shootoutmode) {
        d0 = 0x0A;
        if (g.shootoutdecider && g.tmscore[0] != g.tmscore[1]) {
            uint16_t y = (uint16_t)(g.tmscore[0] - g.tmscore[1]) & 0x8000 ? 2 : 0;
            uint16_t team = r16(RAM_OFF_HomeTeam + y);
            uint32_t a1 = GetTeamLongName(team);
            uint16_t w = (uint16_t)(((uint16_t)((m8(a1) - 2) << 1)) + 2);
            uint16_t r0 = (uint16_t)(0x20 - w) >> 1;
            g.printx = r0;
            g.printy = 0x0D;
            Framer(w, 6);
            g.printx = (uint16_t)(r0 + 1);
            g.printy = 0x0E;
            printbig(a1);
            g.printx = 0x0C;
            g.printy = 0x10;
            printbig(team == 0x0E || team == 0x0D ? SYM_WinMark : SYM_WinsMark);
            d0 = PenNoText;
        }
    }
    AddPenalty2(o, d0);
}

/* Does nothing */


/* The shootout lineup of the pausing team (when a pad plays it): up / down the row, A / B pick for it,
 * Start leaves (the goalie set from the list) */


/* Leave the shooter list: team a2's goalie from its list's first byte */


/* Set team (y) goalie from the shooter list's first byte: that byte - 1 */


/* The shooters screen's top: cleared, the frame outline with "Lineup", the title */


/* The shooters screen: the top cleared, the frame outline with "Lineup", the background map into text
 * map 2 */


/* The shooters screen's title: the background redrawn (drawlinesback, then the band IRQ line back), the
 * label, team a2's block and the pictures */


/* Team a2's shootout list: the goalie then the five shooters, a row each with its mark, the cursor row
 * (curitem) highlighted and its player the home matchup picture (for teams from $18 the frame of the
 * direct page's p1 freed); then the title */


/* Shootout: the 8 bytes of team a2's starters list (team data + its word at +$0C) as its shooter list */


/* Shooter row curitem of team a2 picked: the goalie row steps to the next goalie (after the last the
 * first), a shooter row opens the pick list */


/* Pick a player for shooter row curitem of team a2 from the skaters, nine at a time (up / down move the
 * cursor and scroll, left / right the attribute shown); A / B take him (SetShooter), Start cancels */


/* The shooter pick list: the attribute column's title (DispAttribCtr, kept inside the columns), the scroll
 * arrows, the rows */


/* The pick list's rows: nine players from picktop + 1 (eight from line 6), the cursor's highlighted, each
 * with attribute d4 of mask (goalies' from the goalie list) */


/* Put the player at the cursor in shooter row curitem of team a2's list; if he is already in rows 1-6, the
 * player the row had takes his place */



/* Adapted unit: silent.c */
#include "game.h"
void SPCReset(void){}
uint16_t SPCStatus(uint16_t *x){return 0;}
void SPCSendSample(uint32_t p0, uint16_t n, uint16_t y){}
void SPCUnload(void){}
void SPCKeyOff(uint8_t x){}
void SPCKeyOn(uint8_t x, uint16_t y){}
void SPCSetVoice(uint8_t x, uint32_t p0){}
void SPCSetMaster(uint32_t p0){}
void SPCSetEcho(uint32_t p0){}
void SPCSetFIR(uint32_t p0){}
void SPCSetPitch(uint8_t x, uint16_t y){}
void SPCSetGain(uint8_t x, uint8_t y){}
void SPCKeyOffAll(void){}
void SPCSetVolume(uint8_t a, uint8_t x, uint8_t y){}
void SPCStreamStart(uint16_t x, uint16_t y){}
uint16_t SPCStreamNext(void){return 0;}
void SPCDownload(uint32_t p0, uint16_t x, uint16_t y){}
void SPCUploadBlock(uint32_t p0){}
uint16_t PlaySoundEntry(void){return 0;}
void ClearTracks(uint8_t y, uint8_t x){}
void SeqCmd08Init(void){}
void SeqCmd08Init_send(void){}
void SeqCmd0C(uint8_t y){}
uint8_t SeqCmd07(void){return 0;}
void SeqCmd0C0B(uint8_t y){}
void SeqCmd0B(uint8_t y){}
void UpdateVoice(uint8_t y, uint8_t x){}
uint16_t ReadVarLen(void){return 0;}
void ReadTrackEvent(void){}
uint8_t FindFreeVoice(void){return 0;}
uint16_t StartSoundVoice(uint8_t x){return 0;}
uint8_t StepTrack(uint8_t t){return 0;}
void SequencerTick(void){}
void SeqCmd08(void){}
void SPCUpload(uint32_t p0){}
void SPCMenuUpload(void){}
void SPCIntroUpload(void){}
void SPCTitleUpload(void){}
void SPCTitleToMenu(void){}
void SPCGameUpload(void){}
void io_w8(uint16_t a,uint8_t v){}
uint8_t io_r8(uint16_t a){return 0;}
void hal_cost_mark(uint32_t a){}
void hal_wait_interrupt(void){}
void hal_stack_reset(void (*p)(void)){}


/* Adapted unit: silent_slots.c */
/* Silent effect-slot bookkeeping. No sound CPU, samples or music playback.
 * Numeric control follows the supplied ROM and iDNi's MIT transcription.
 * Slot-selection return values affect puckgoalie and power-play logic. */
#include "game.h"
#include "fx_metadata.h"
extern uint32_t model_fault;
static unsigned fx_id(uint16_t inst){
    for(unsigned i=0;i<29;i++)if(native_fx_meta[i].inst==inst)return i;
    model_fault=0xc00000|inst;return 0;
}
void StopVoice(uint8_t y,uint8_t x){
    (void)x;uint16_t inst=g.VoiceInst[y];
    if(inst>=0xe1c0&&inst<0xe2b1)g.streamstate=g.streamsfx=0;
    g.VoiceState[y]=0;g.VoiceTrack[y]=255;
}
void ReleaseVoice(uint8_t y,uint8_t x){
    (void)x;uint8_t st=g.VoiceState[y];if(!st)return;
    if(st==1){StopVoice(y,y*2);return;}
    g.VoiceState[y]=4;
    g.VoiceGain[y]=((native_fx_meta[fx_id(g.VoiceInst[y])].adsr_gain>>1)&0x7000)+0xfff;
}
static void slot_update_length(unsigned y){
    uint16_t len=g.VoiceLength[y];if(len&32768)return;
    if(len){g.VoiceLength[y]=len-1;return;}
    if(g.VoiceState[y]==4||r8(RAM_OFF_TrackSustain+g.VoiceTrack[y]))return;
    ReleaseVoice(y,y*2);
}
void UpdateVoices(void){
    for(unsigned y=0;y<8;y++)if(g.VoiceState[y]&&g.VoiceTrack[y]<16)slot_update_length(y);
}
void UpdateSfxVoices(void){
    for(unsigned y=0;y<8;y++){
        uint8_t st=g.VoiceState[y];if(!st)continue;
        if(g.VoiceTrack[y]>=16)slot_update_length(y);
        g.VoiceAge[y]++;
        if(st==4){
            uint16_t sub=native_fx_meta[fx_id(g.VoiceInst[y])].release_sub,old=g.VoiceGain[y];
            g.VoiceGain[y]=old-sub;if(old<sub)StopVoice(y,y*2);
        }
    }
}
static uint8_t slot_pick(unsigned id){
    const struct NativeFxMeta *f=&native_fx_meta[id];
    uint8_t rotor=(g.VoiceRotor[0]+1)&7;g.VoiceRotor[0]=rotor;
    for(unsigned n=0;n<8;n++){
        unsigned v=(rotor+n)&7;
        if(!g.VoiceState[v]&&(f->mask&(1u<<v)))return v;
    }
    uint8_t best=255,state=0;uint16_t age=0;
    for(unsigned n=0;n<8;n++){
        unsigned v=(rotor+n)&7;uint16_t a=g.VoiceAge[7-n];
        if((f->mask&(1u<<v))&&f->priority>=g.VoicePriority[v]&&
           (g.VoiceState[v]>state||(g.VoiceState[v]==state&&a>=age))){best=v;state=g.VoiceState[v];age=a;}
    }
    return best;
}
uint8_t native_slot_start(unsigned id,uint16_t length,uint8_t track){
    if(id>=29){model_fault=0xc10000|id;return 255;}
    const struct NativeFxMeta *f=&native_fx_meta[id];uint8_t v=slot_pick(id);
    if(v>=8)return v;
    g.VoiceTrack[v]=track;g.VoicePriority[v]=f->priority;
    g.VoiceState[v]=(f->adsr_gain&128)?2:1;
    g.VoiceInst[v]=f->inst;g.VoiceAge[v]=0;
    g.VoiceLength[v]=(f->inst==0xe130?45:length)-1;
    return v;
}
static uint8_t native_sfx_code(uint16_t a){
    if(a<8)return (0x26c54773u>>(a*4))&15;
    if(a<16)return (0x808005a6u>>((a-8)*4))&15;
    if(a<24)return (0xfed00010u>>((a-16)*4))&15;
    return a<28?((0x0b099u>>((a-24)*4))&15):0;
}
uint16_t QueueSound(uint16_t a){
    /* Preserve the original critical region for virtual interrupt scheduling. */
    g.SoundLock[0]--;
    uint16_t result=255;
    if(a>=29){model_fault=0xc20000|a;goto done;}
    uint16_t inst=native_fx_meta[a].inst;
    for(unsigned v=0;v<8;v++)if(g.VoiceInst[v]==inst&&g.VoiceState[v]){result=v;goto done;}
    {uint8_t cue=native_sfx_code(a);if(cue>native_sfx_cue)native_sfx_cue=cue;}
    result=native_slot_start(a,native_fx_meta[a].length,16);
 done:
    g.SoundLock[0]++;
    return result;
}
void PlaySound(uint16_t a){
    if(a<29)native_slot_start(a,native_fx_meta[a].length,16);else model_fault=0xc30000|a;
}
void StopSound(uint8_t a){
    if(a>=29){model_fault=0xc40000|a;return;}
    uint16_t inst=native_fx_meta[a].inst;uint8_t wide=1;
    for(unsigned v=0;v<8;v++){
        if(wide?g.VoiceInst[v]!=inst:(uint8_t)g.VoiceInst[v]!=(uint8_t)inst)continue;
        StopVoice(v,v*2);wide=0;
    }
}
uint16_t sfx(uint16_t a,uint16_t vx,uint16_t vy){
    uint16_t sx=(int8_t)(vx>>8),sy=(int8_t)(vy>>8);
    g.SfxVelocity=Mul8S(sx,sx);
    uint16_t vol=(uint16_t)(Mul8S(sy,sy)+g.SfxVelocity)>>3;
    g.SfxVelocity=vol>=0x70?0x7000:(uint16_t)((vol<<8)|(vol>>8));
    if(a<29&&native_fx_meta[a].tuning_nonzero)cf=0;
    uint16_t y=QueueSound(a);
    if(y<8&&g.VoiceState[y]==2){g.VoiceState[y]=3;y<<=1;}
    return y;
}
uint16_t PuckSfx(uint16_t a){return sfx(a,(uint16_t)(g.puckvx[0]>>1),(uint16_t)(g.puckvy[0]>>1));}
void CollisionSfx(int x,int y){
    (void)ApproxLength(r16(RAM_OFF_Yvel+2*x),r16(RAM_OFF_Xvel+2*x));
    uint16_t vx=r16(RAM_OFF_Xvel+2*y),vy=r16(RAM_OFF_Yvel+2*y);uint16_t len=ApproxLength(vy,vx);
    uint16_t ax=(vx&32768)?(uint16_t)-vx:vx,ay=(vy&32768)?(uint16_t)-vy:vy;
    unsigned o=len>=(ax<ay?ax:ay)?y:x;
    sfx(15,(uint16_t)(r16(RAM_OFF_Xvel+2*o)<<1),(uint16_t)(r16(RAM_OFF_Yvel+2*o)<<1));
}
void SoundVoicesOff(void){for(int y=7;y>=0;y--)StopVoice(y,y*2);}
void native_slots_reset(void){
    SoundVoicesOff();g.VoiceRotor[0]=0;
    memset(g.TrackSustain,0,sizeof(g.TrackSustain));memset(g.VoiceTrack,0,sizeof(g.VoiceTrack));
    memset(g.VoiceInst,0,sizeof(g.VoiceInst));memset(g.VoiceAge,0,sizeof(g.VoiceAge));
    memset(g.VoiceLength,0,sizeof(g.VoiceLength));memset(g.VoiceGain,0,sizeof(g.VoiceGain));
    memset(g.VoicePriority,0,sizeof(g.VoicePriority));
}
void native_slot_sustain(unsigned track,uint8_t value){
    if(track>=17){model_fault=0xc50000|track;return;}
    g.TrackSustain[track]=value;
    if(!value)for(unsigned v=0;v<8;v++)if(g.VoiceState[v]&&g.VoiceTrack[v]==track)ReleaseVoice(v,v*2);
}
void StreamSfx(uint16_t a){
    g.SoundLock[0]--;
    uint16_t old=g.streamsfx;if(old){if(old==a||old<3)goto done;StopSound(rom16(SYM_StreamSfxSounds-2+old*2));}
    g.streamstate=0;g.streamsfx=a;
 done:
    g.SoundLock[0]++;
}


/* Adapted unit: silent_timing.c */
/* Silent, numeric presentation timing. No samples, notes or playback code.
 * Sequencer control semantics follow iDNi Studios' MIT C transcription. */
#include "game.h"
void native_slots_reset(void);
uint8_t native_control_start(uint32_t pointer);
void native_control_tick(void);
extern uint32_t native_music_cursor;
uint16_t native_music_left;
extern uint32_t model_fault;
void MusicStop(void){
 g.MusicOn=0;native_music_left=0;native_music_cursor=0;
 for(unsigned v=0;v<8;v++)if(g.VoiceState[v]&&g.VoiceTrack[v]<16)StopVoice(v,v*2);
}
void SoundInit(void){MusicStop();native_slots_reset();g.SoundLock[0]=0;g.TempoAcc=0;g.TempoTick=0x12;g.SoundVolume=0x5000;g.SoundFadeSpeed=0;}
void SetSoundFade(uint16_t speed){g.SoundFadeSpeed=speed;}
void FadeOutSound(void){SetSoundFade(0x200);}
void MusicStart(uint32_t pointer){
 MusicStop();
 if(native_control_start(pointer)){g.SongPtr=(uint16_t)pointer;g.MusicOn=1;}

}
void PlayTeamSong(uint16_t slot){
 if(g.MusicOn)return;
 native_sfx_organ=1;
 uint16_t x=(uint16_t)((g.HomeTeam*6+slot)*4);
 uint16_t bank=rom16(SYM_TeamSongs+x+2),lo;
 if(bank&0x8000){x=randoma8(8)*4;lo=rom16(SYM_DefaultSongs+x);bank=rom16(SYM_DefaultSongs+x+2);}
 else lo=rom16(SYM_TeamSongs+x);
 MusicStart((uint32_t)bank<<16|lo);g.cursong=slot+1;
}
void SoundUpdate(void){
 if(g.SoundLock[0])return;
 if(g.SoundFadeSpeed){uint16_t old=g.SoundVolume;g.SoundVolume-=g.SoundFadeSpeed;if(old<g.SoundFadeSpeed)SoundInit();}
 UpdateSfxVoices();
 if(!g.MusicOn)return;
 uint8_t acc=(uint8_t)(g.TempoAcc+0x40);
 for(;;){
  g.TempoAcc=acc;if(acc<g.TempoTick)return;
  UpdateVoices();native_control_tick();
  if(!native_music_left||!--native_music_left){MusicStop();return;}
  acc=(uint8_t)(g.TempoAcc-g.TempoTick);
 }
}
/* Byte lengths from the supplied NTSC stream headers, without sample data. */
static const uint16_t native_stream_lengths[6]={2475,4482,8712,8424,3105,4230};
void UpdateStreamSfx(void){
 if(g.SoundLock[0])return;
 if(!g.gmclock&&!g.MusicOn)g.cursong=0;
 uint16_t s=g.streamsfx;if(!s)return;
 if(s>6){model_fault=0xca0000|s;return;}
 if(!g.streamstate){
  if(g.streamloaded==s){g.SfxVelocity=0x7000;QueueSound(rom16(SYM_StreamSfxSounds-2+s*2));g.streamstate=3;}
  else {
   /* Header byte counts from the six supplied stream blocks. The original
    * NTSC driver sends138 bytes first, then115 per subsequent field. */
   native_stream_left=(uint16_t)(native_stream_lengths[s-1]-138);
   g.streamloaded=s;g.streamstate=1;
  }
 }else if(g.streamstate!=3){
  native_stream_left=native_stream_left>115?native_stream_left-115:0;
  if(!native_stream_left){g.streamstate=3;return;}
  if(g.streamstate==1){g.SfxVelocity=0x7000;QueueSound(rom16(SYM_StreamSfxSounds-2+s*2));g.streamstate=2;}
 }
}
void native_fieldticks(uint16_t count){
 while(count--){
  native_sim_fields++;
  native_field_phase^=1;
  g.Vcount[0]++;if(!g.Vcount[0])g.Vcount[1]++;g.FrameCount++;
  uint16_t f=g.fadein;
  if(f){
   /* Original NMI: delays count every field, brightness changes only when
    * the alternating field bit is clear. */
   if(!(f&0x8000)){if(f!=1)g.fadein--;else if(g.brightness>=15){g.brightness=15;g.fadein=0;}else if(!native_field_phase)g.brightness++;}
   else if(f!=0xffff)g.fadein++;
   else if(!native_field_phase){g.brightness--;if(!g.brightness||(g.brightness&0x8000)){g.brightness=0;g.fadein=0;}}
  }
  SoundUpdate();UpdateStreamSfx();
 }
}
void native_wait_fade(void){do native_fieldticks(1);while(g.brightness);}


/* Adapted unit: snes.c */
/* snes: the port's glue to the console, which the asm has no module for: the carry flag, the
 * waits for an interrupt, stores to a 24-bit address, and call_long, the jump through a hook.
 * Every original routine lives in its module's file (src/routines/<module> is <module>.c). */
#include "game.h"

uint8_t cf;
uint8_t nmi_b;

/* (the loops that wait for an interrupt to change WRAM: read it afresh, and between two reads let
 * the interrupt run) */



/* a byte stored at a 24-bit address: WRAM, or the console's registers ($2100-$21FF, $4000-$43FF)
 * in the banks that have them; the cartridge ignores it */
void mset8(uint32_t a, uint8_t v)
{
    uint32_t b = a >> 16 & 0xFF, lo = a & 0xFFFF;
    if (is_wram(a)) { w8(wram_off(a), v); return; }
    if ((b < 0x40 || (b >= 0x80 && b < 0xC0)) && ((lo >= 0x2100 && lo < 0x2200) || (lo >= 0x4000 && lo < 0x4400))) io_w8((uint16_t)lo, v);
}


/* A routine reached by a long jump through a hook (IRQHook, NMIHook, FrameHook): the snes module's by
 * address, any other through call_long_other (an address in banks $00-$3F, as Reset_Fast's InitHooks
 * leaves them, is its mirror in $80-$BF) */
void (*call_long_other)(uint32_t addr);
/* Call the hook routine at addr (bank << 16 | address), as the original's jml through the hook */



/* Adapted unit: stats.c */
#include "game.h"
void native_fieldticks(uint16_t count);
/* stats: the roster and line screens (src/routines/stats). */
#include "game.h"

/* (SetupScreen: a long pointer to WRAM offset off) */
#define WRAM_PTR(off) (0x7E0000u + (off))

/* team a2's data (a team offset: 0 home, 2 visitors) in the cartridge */
static uint32_t stats_team_data(uint16_t a2) { return (SYM_TeamList & 0xFF0000) | r16(RAM_OFF_tmdata + a2); }

/* the byte of team a2's data that counts its forwards and defensemen (team data byte 3 past the
 * offset at +8) */


/* the rating column d1 (AttribMenuSkater, or AttribMenuGoalie for a goalie: curplayer below the
 * goalie count) of player curplayer of team a2 through CalcAttrib */


/* (SetLineSlot's .5: swap the line slots at a3 and a3 + 1) */


/* (SelectLinePlayer's .10: the column title (DispAttribCtr of SkaterAttribColumns, AttribMenuGoalie
 * for the goalies, stepped back past the end), "PLAYER", the arrows when the list scrolls, and the
 * list of team a2) */


/* One penalty summary line pair at printy: the period, the time, the team, the player; below, the minutes
 * and the penalty's name */


/* One scoring summary line set at printy from the goal entry at a3: period, time, team, strength (SH / PP
 * by the two kinds of each), the scorer and below him the assists */


/* One stat, a column's palette, at printx */


/* The penalty / scoring summary list: Start leaves, up / down scroll it a row (six rows drawn while the IRQ
 * split slides, then five), the arrows redrawn (the penalties' pad read with key repeat) */


/* A summary screen: its title in letter sprites, the colours, the heading, the list (with the scroll hint
 * from 6 entries) */


/* The other scores list: its braces (none above the first game shown, or the user's game first), each
 * frame; Start leaves, up / down scroll a game (the user's game, skipped in the list, stepped over) */


/* The crowd meter's lit part: the first crowdmeterlit words of each row of map [p0] (width and height, then
 * the words from +6) plus a, into the map at [p1] (r7 words a row) at column x, row y */


/* The crowd meter for level a dB: (a - 50) / 4 cells lit, past 18 the broken meter */


/* The crowd meter's three values (current, peak, average; curitem's highlighted) and its bar for it */


/* a long pointer's byte or word, indexed as [p],y does (the carry goes into the bank) */
static uint32_t stats_lp(uint32_t bank, uint16_t ptr, uint16_t y) { return ((bank << 16 | ptr) + y) & 0xFFFFFF; }

/* Wait until the pause pad's buttons are up (the pads are read by the interrupt) */


/* The line editor of the pausing team: left / right the line (with line changes on; lines 6 and 7 have
 * four slots), up / down the slot, A / B pick a player for it, Start the menu */


/* The selected line's name (the line change names, or the best line names without line changes), then its
 * players */


/* The line editor's top: cleared, the title, the frame outline */


/* The line editor's title: the background redrawn (drawlinesback, then the band IRQ line back), the label,
 * team a2's block and the pictures */


/* Line editor: erase the menu area (32 x 17) */


/* The line editor's menu (Start): Return to game (A = $FFFF) or Restore default lines (team a2's lines
 * loaded again, A = 0) */


/* The players of the selected line (SelectedPlayerIdx; 0: the goalies) of team a2, a row a slot with its
 * position name, the cursor slot highlighted (its player the home matchup picture); then the title */


/* Put player a in the cursor slot of the selected line (SelectedPlayerIdx) of team a2; if he is
 * already in a nearby slot of the line (searched by how far the cursor is from the line's end), the
 * old occupant of the cursor slot moves there */


/* Swap the line slot bytes at d0+2 and d0+4 (in a3's bank); a3 is left at the second */


/* ReadLineSlot. returns A = the byte at [a3] */


/* Write the low byte of v to the line slot at a3 / read it */


/* Line editor: pick a player of team a2 for the cursor slot (lineslots - linecursor) of line
 * SelectedPlayerIdx from the list of defensemen (the last slots) or forwards, 9 rows at a time,
 * starting at the player in the slot; left / right change the attribute column. Returns the
 * player (roster index), $FFFF when start cancels. (r7: the map width the caller left for PasteMap.) */


/* The line editor's background: the top cleared, the frame outline, the background map into text map 2 */


/* The line editor's pick list: pickrows players from picktop + 1 (the cursor's highlighted), each with
 * attribute d4 of mask (goalies' from the goalie list) */


/* The forwards on team a2 */


/* The defensemen on team a2 */


/* The RAM lines of team a2 (a3, bank 0): homelines for team 0, else awaylines */
uint32_t GetTeamLines(uint16_t a2) { return a2 ? awaylines : homelines; }

/* ScoringSummaryScreen. called from PauseScoringSummary */


/* The scoring summary page in the stats page buffer: a line set per goal of the score summary */


/* The penalty summary and the scoring summary screens */


/* The penalty summary page in the stats page buffer: a line pair for each of the listend logged penalties */


/* Print the scroll hint under a summary list */


/* Print the abbreviation of the home team (d3 = 0) or the visitors on the stats page, then two rows down */


/* The crowd meter screen: the current, peak and average levels, up / down choose the one the meter shows,
 * Start leaves */


/* The other scores screen: the other games of the round (the user's skipped), five at a time */


/* The other scores' rows shown to VRAM $0140, or "no other games" */


/* Other scores: from game r0 on, every game's line but the user's (counted in otherskip), up to listend */


/* Erase the braces around the other scores shown (three rows a game from listtop), before a scroll */


/* Other scores: game curitem's two teams with their scores, and its period label (one on for a
 * decided period 4) */


/* The full name of team a (a1): its TeamList city, or the long New York names for teams $0D / $0E */
uint32_t GetTeamLongName(uint16_t a)
{
    if (a == 0x0D) return SYM_LongNYIslanders;
    if (a == 0x0E) return SYM_LongNYRangers;
    uint32_t bank = SYM_TeamList & 0xFF0000;
    uint32_t a1 = bank | m16(SYM_TeamList + (uint16_t)(a << 2));
    return bank | (uint16_t)(a1 + m16(a1 + 4));
}

/* Other scores: team a's full name at column 7 and its score d0 at column $14 of the stats page */


/* The player stats screen of the pausing team (Y the other team): up / down scroll the rows, left / right
 * the sorted column (column 0: the goalies), Start leaves */


/* The end of the player stats screen: player stats off */


/* The first and last row of the player stats list of team a2: its goalies (statcolumn 0), else
 * its skaters (after the goalies); curitem the first */


/* Erase the braces around the player-stat rows shown (from curitem, listrows of them), before a scroll */


/* Player stats: the header (skaters' or goalies') and its rows to VRAM, then the visible rows of the stats
 * page from row curitem */


/* The player stats page from row listtop to listend, in statsorder: skaters' goals, assists, points, shots
 * and penalty minutes (the sorted column highlighted), or goalies' goals against, shots and save
 * percentage */


/* statsorder[i] = i for the rows of the list (one at least) */


/* Player stats of team a2: the column's name, the rows from listtop sorted by column statcolumn
 * (ComparePlayerStats), the page filled */


/* Compare stat column statcolumn of the players at order slots x and y of team a2: statstemp = 1 when y's
 * is greater (signed bytes; goals + assists as words), else 0 */


/* Text palette $2000 for the sorted stat column, else $2400 */


/* The team roster screen (pause menu) of the pause pad's team: the title, frames, team block and
 * the current line with an attribute column; then the loop (TeamRosterLoop): start leaves
 * (RosterRtl), Y switches team (SwapRosterTeam, then TeamRosterRedraw), left / right step the
 * column (MoveRosterColumn), up / down the line (0-7) */


/* Print the roster line SelectedPlayerIdx of team a2 (0 the goalies) with the attribute column
 * DispAttribCtr (stepped back past the menu's end): the line name and column title, the area below
 * cleared, then each player of the line with GetNameandAttrib under its position name (or goalie
 * mark) */


/* The roster routines' shared return (nothing to do) */


/* d0 = rating column d1 of player curplayer of team a2, with the hot / cold adjustment */


/* d0 = rating column d1 of player curplayer of team a2, without the hot / cold adjustment */


/* Common start of the stats screens: the old screen faded out, the team logo sprites unpacked, the
 * video registers, the small font, Framer, team block, nine tile and outline tiles one after the
 * other (each set's first tile kept), the menu background (its 7 x 7 logo box part and the whole
 * map in textmap2) and its palettes; for setupvis $21 and up (less $21) the setup background over
 * it; colour 0 black, the sprite palettes, the text map cleared, the sprites started and the
 * matchup pictures drawn */


/* Unpack the picture map to picboxmap and add the second font's tile base and palette 3 to each word */


/* MenuScreenHDMA. start the window and COLDATA HDMA */


/* a2: the team of the controller that owns the pause menu (2 the away team, else 0) */


/* Print string a1 at printx / printy into the stats page buffer (32 wide) through SmallFontMap. A zero
 * character blanks as many cells as X held then: the previous character * 2, or for the first, what the
 * multiply left (0, or 32 on row 0). */


/* The number of goalies of team a2: the nibbles of its goalie odds word (byte-swapped) until the
 * rest is zero. */
uint16_t GetGoalieCount(uint16_t a2)
{
    uint32_t bank = SYM_TeamList >> 16;
    uint16_t t = r16(RAM_OFF_tmdata + a2);
    t = (uint16_t)(t + m16(stats_lp(bank, t, 10)));          /* (GoalieOdds) */
    uint16_t a = m16(stats_lp(bank, t, 0));
    a = (uint16_t)(a << 8 | a >> 8);
    uint16_t n = 0;
    do { n++; a = (uint16_t)(a << 4); } while (a);
    return n;
}

/* Print player d0 of team a2's number and name, then at column $19 ($1A out of the pause menu) the
 * attribute d4 through attribjmp (from 3 on the rating of mask d4+2 through CalcAttrib, hot / cold
 * included, r2 its weights) */


/* Roster column: player d0 of team a2's status from tmpdst: a negative word a state (StatusTextTbl
 * 0-3, larger ones 1), bit 12 state 3, otherwise a penalty time and string 4 (5 with bit 14) */


/* Roster column: player d0's energy of team a2 as a percentage (energy / $28, $1000 with automatic
 * line changes, at most 100) */


/* Roster column: the fighting rating (the handedness bit dropped) */


/* Roster column tail: d0 as a number of 4 digits, then the text AttribFightingPos; returns a1
 * past the number */


/* Roster column: left or right handed (string 1 - bit 0 of d0 of HandedTextTbl); returns a1 past it */


/* Roster column: the weight in pounds (8 * rating + $8C), then the text AttribWeightPos */


/* One ticker line at column px (NewTicker3's, on the stack): team d0's name, its score d1 at px + $17 */


/* mesarea = the first initial, a period and the last name of roster player d0 of team a2 (a word written
 * at a time, so a byte past each); a1 = mesarea */
uint32_t PlayerInitialName(uint16_t a2, uint16_t d0)
{
    uint32_t a0 = GetPlayerNamePointer(a2, d0), bank = a0 & 0xFF0000;
    uint16_t p0 = (uint16_t)a0, a1 = RAM_OFF_mesarea;
    w16(a1, 2);
    a1 += 2;
    uint16_t end = (uint16_t)(m16(bank | p0) + p0);
    p0 += 2;
    w16(a1++, m16(bank | p0++));
    w16(a1++, 0x002E);
    while ((m8(bank | p0++)) != 0x20) {}
    do w16(a1++, m16(bank | p0++)); while (p0 != end);
    return FinalizeTextBuffer(a1);
}

/* The players on team a2's roster (records up to the terminator word 2) */
uint16_t GetPlayerCount(uint16_t a2)
{
    uint32_t a0 = stats_team_data(a2), bank = a0 & 0xFF0000;
    a0 = bank | (uint16_t)(m16(a0) + a0);
    uint16_t d0 = 0;
    do {
        d0++;
        uint32_t s = (uint32_t)m16(a0) + (uint16_t)a0;
        a0 = bank | (uint16_t)((s & 0xFFFF) + 8 + (s >> 16));
    } while (m16(a0) != 2);
    return d0;
}

/* (the goalie: right / A / B the next one, after the last none; left the one before, before the first
 * none, from none the last) */
uint16_t Pausemode_go(uint16_t d1)
{
    uint16_t d0 = GetGoalieCount(seta2());
    uint16_t a2 = seta2(), v;
    uint16_t gl = r16(RAM_OFF_tmgoalie + a2);
    if (d1 & 0x8180) {
        if (gl & 0x8000) v = 0;
        else {
            v = (uint16_t)(gl + 1);
            if (v >= d0) v = 0xFFFF;
        }
    } else if (d1 & 0x0200) v = (uint16_t)((gl & 0x8000 ? d0 : gl) - 1);
    else return PauseMenuPoll();
    w16(RAM_OFF_tmgoalie + a2, v);
    setpersonel(a2);
    return PauseMenuPoll();
}

/* Timeout: A / B use one of the team's timeouts (if it has one left), its players rested, "timeout" and
 * the team's name shown a moment */
uint16_t TimeoutMenu(uint16_t d1)
{if(d1&0x8080){uint16_t team=seta2();uint16_t left=r16(RAM_OFF_tmtimeouts+team);if(left){w16(RAM_OFF_tmtimeouts+team,left-1);reenergizeteam(team);native_fieldticks(150);}}return 0;}

/* Back to the rink after a pause screen: the rink map, its tiles, the centre ice logo, the faceoff, logo and
 * referee tiles, the fonts (remapped), the score and team block tiles to VRAM, the screen registers and the
 * palette; then the horizontal rink, the sprites, and the screen faded in */



/* Adapted unit: title.c */
/* title (src/routines/title). */
#include "game.h"

/* Draw string a1 (from its first byte) as big letter sprites centred on x, at y */


/* Title: the next team's logo when the logo path has ended */


/* Title: the logo along its path (frame hook): $C00 a frame, $500 steps, then the other side; the
 * step's scale and offsets from BuildTitlePath's tables */


/* Title: the palettes, the licence and logo tiles, the maps and the sprites */


/* Title: its variables (TitleWH1 to $0C00) cleared */


/* Title: sprite a alone for 4 frames */


/* The title screen with its music: the logo zooms in, the licence screens with the team logos along
 * their path, then the credits, until they end or a button */


/* (the title's next IRQ hook, its bank stored as a word: the byte after IRQHook's, seed's low byte,
 * cleared) */


/* Title frame hook: a press of TitleSkipMask ends the title (titleskip), then the top band's display
 * registers, .irq1 at line $46 and the logo along its path */


/* Title IRQ hooks: the WH3 window edge, then .irq2; the mode 7 band's matrix and scroll, then .irq3;
 * BG1 on the main screen */


/* The title's second IRQ: mode 7 for the logo band (its matrix, centre and scroll), then .irq3 at line $B0 */




/* Draw sprite a of the title set at its position from the _1 / _2 tables */


/* Title: the mode 7 scale down to $100 a step at a time */


/* Title: the mode 7 scale up to $200 while the BG1 scroll moves to ($1E8 / $120, $140) */


/* TitleZoomOutRight. no input; called from TitleScreen */


/* TitleZoomOutLeft. no input; called from TitleScreen */


/* A busy loop of x passes, none once a pad press has ended the title (titleskip) */


/* Title: an empty sprite frame, then a 35-frame wait */


/* The mode 7 scale of title path step a */


/* The x offset of title path step a: sin(a) times a growing amplitude (a * 10 / $50 + 1), then a straight
 * run */


/* The y scroll of title path step a: $1B0 - (a * $50 / 256) / 5 */


/* The two copyright lines */


/* The licence screen: the NHL shield, the NHLPA logo and the NHL line at y $B0 */


/* The licence screen with the NHL line moved up and "Players Association" under it */


/* Reset the credits state */


/* The credits, a step when its wait is over: the title and name scroll up, hold, then the next name (or
 * title, or the end) */


/* The title logo's map header at titlelogobuf from the map at p0 (width, height, $10, then each tile + 1,
 * palette bits $70 when a tile's attribute byte has bits $1C, else $60); *w / *h its size */


/* The title logo's graphics: n bytes at unpackbuf to a byte per pixel (palette bits added) from
 * titlelogobuf+$40, 32 source bytes at a time; the bytes to send */


/* The centre ice logo of team a in the title's mode 7 map: the map buffer sent, then the logo's map centred
 * at ($42, $40), its graphics unpacked, converted and sent */


/* The title logo path, $500 steps: each step's mode 7 scale, x offset and y scroll */


/* TitleScreen_ret. emptied in 94 */


/* Title: count BG1HScroll down, moving the window edges each step, then close them */


/* Wait x frames, unless a pad press has ended the title */


/* Fill titleteams with the 26 team numbers in random order */


/* The next team of the shuffled title list, shuffling again after the 26th */



/* Adapted unit: video.c */
void native_wait_fade(void);
/* video: the DMA queue, VRAM and colours, text maps, the sprite tile cache and the OAM, the IRQ,
 * NMI and frame hooks, fades, and the score, clock, crowd and sort coordinates
 * (src/routines/video). */
#include "game.h"

#define SPFsmallfont 433   /* (frames94s.asm) */
#define SPFcup 217
#define SPFcupover 225
#define SPFPen 361
#define SPFfaceoff 423
#define SPFzamboni 448
#define SPFbenchcheck 896
#define SPFarrow 374

/* Arithmetic shifts of a word right */
static uint16_t video_asr4(uint16_t v) {return 0;}

/* One frame of hat k's flight: it moves; in the air it falls (hatvz, its own: launching clears only the
 * first hat's); on the ice it slides, slowing by a sixteenth, until it stops */
static void video_hat_move(uint16_t x)
{}

/* (showcrowd's .7: crowd slot x shows step crowdanimstep of its sequence p0 (of animation p1) for
 * its time (3 * word 6): the frame's tiles sent to VRAM (word 0 the tiles a row, word 4 the first,
 * word 2 the VRAM row); unless the sequence has ended. The Montreal fans (slot $28) start the
 * $24 / $26 pair) */
static void video_crowd_frame(uint16_t x, uint32_t p1, uint32_t p0)
{
    /* Keep animation duration and linked fan state: they govern later RNG calls. */
    uint16_t v = m16(p1 + 6);
    g.crowdanimtime[x >> 1] = (uint16_t)((uint16_t)(v << 1) + v + (v >> 15));
    if (m16(p0 + g.crowdanimstep[x >> 1]) & 0x8000) return;
    if (x == 0x28 && !g.crowdanim[0x26 >> 1]) {
        g.crowdanim[0x24 >> 1] = g.crowdanim[0x26 >> 1] = 0xA;
        g.crowdanimtime[0x24 >> 1] = g.crowdanimtime[0x26 >> 1] = 0;
    }
}

/* (showcrowd's test of a slot's puck window: the puck above height $1A, its screen height (3 *
 * puckz + pucky) within [lo, lo + 8) and puckx within [xlo, xhi)) */
static int video_puck_in(uint16_t lo, uint16_t xlo, uint16_t xhi)
{
    uint16_t z = (uint16_t)g.puckz;
    if ((uint16_t)(z - 0x1A) & 0x8000) return 0;
    uint16_t t = (uint16_t)((uint16_t)((uint16_t)(z << 1) + z + (z >> 15)) + g.pucky[0]);
    if (!((uint16_t)(t - (lo + 8)) & 0x8000) || ((uint16_t)(t - lo) & 0x8000)) return 0;
    uint16_t px = (uint16_t)g.Xpos[14];
    return ((uint16_t)(px - xhi) & 0x8000) && !((uint16_t)(px - xlo) & 0x8000);
}

/* IRQ hooks: the BG1 scroll splits of the stats screens and the band, each installing the next */


/* The sprite VRAM allocators: sprbigslot (16x16 blocks, from tile 0) and sprslot (8x8 tiles,
 * after SpriteBlockTiles) are byte lists of runs, each run's first byte its length (bit 7 used;
 * a block run of a chain of 8-unit runs has bit 6), with the run before it in sprbigslotprev /
 * sprslotprev ($FF none); a length of 0 ends the list. All of it 8-bit, as the original. */






/* (record the frame in the tile cache: its entry number by frame number, address, bank, number,
 * allocation, first tile; the entry's VRAM address, tile * 16 + SpriteVRAM with the carry of the
 * last shift) */




/* (LoadFrameTiles: DMA queue entry x, type 1 (DMAP), len bytes from bank:src; the caller stores
 * the VRAM address at +6) */


/* (split run x of length len at need: the rest a free run after it, which points back at x, and
 * the run after the rest at the rest; the second add takes the first's carry) */








/* (one OAM entry for the current piece at (px, py), if on screen: the tile word (piece tile + first
 * tile, xor r3) and the high table's size and X bits; mode: 0 plain, 1 mirrored, 2 flipped (x
 * mirrored too when r3 has $4000)) */


/* (DrawSprite_draw's piece loop: an OAM entry for each of the r0 pieces of the frame at [p0], 7
 * bytes each from +$16 (X, Y, tile, size), while sprites are left) */


/* (the screen map in VRAM: the word address of column c, row r) */


/* (MapToVRAM with the screen blanked: channel 1's size n, source src and VMADD vram for a row; the
 * caller starts the DMA) */


/* (a DMA of channel 0 for a queue entry: its source and size from the entry, to VRAM at +6, if the
 * budget left covers cost + its size; 0 when not) */


/* Send the text map (all, or rows 1-12) or the second text map to video memory */


/* Empty hooks and the reset stub */


/* The NMI vector: VBlank, then NMI_FrameHookReturn unless NMISkip was set when it came */


/* The NMI: nothing while NMISkip is set (the 16-bit RDNMI read takes TIMEUP too), else the DMA budget
 * for the frame, the NMI hook (NMIHookNext taken when set), then NMI_HookReturn. The NMI_Tick at its
 * end runs the frame hook; the frame hook's own return, NMI_FrameHookReturn (the pads, SoundUpdate,
 * the sound stream), is the caller's (NMI). */


/* The NMI after its hook: the IRQ timers, INIDISP, the six BG scroll registers, the colour DMA left
 * by DMAToCGRAM, then the DMA queue while the frame's budget lasts (entry types: a DMAP value; $FE /
 * $FF one or two words written through VMDATA; $FD / $FC low / high byte fills; $FB low bytes; the
 * rest high bytes), then NMI_SendOAM (NMI_Tick when the budget ran out) */


/* The NMI: the queue head at x; the sprite table to OAM when it is ready and the budget has $26E
 * left; then NMI_Tick */


/* The NMI's frame work: Vcount (with the 50 Hz fraction's carry), a step of the fade (in after the
 * fadein delay, out with $FFFF; not on the frames STAT77 bit 7 is set), FrameCount (unless held),
 * then the frame hook (FrameHookNext taken when set) */


/* The NMI after the frame hook: the pads (Multi5Bios; b the accumulator's high byte the hook
 * leaves), SoundUpdate, the sound stream, NMISkip cleared */


/* The IRQ and NMI vectors */


/* The IRQ: acknowledge TIMEUP and run the hook at IRQHook */


/* Turn the IRQ off (NMI and pad reading on) and the IRQ hook to IRQHook_Off */


/* Turn on an IRQ at line y with the routine at hook (bank << 16 | address): NMITIMEN $81 while the
 * hook is changed, then a frame later $B1 (NMI, pads and the H/V IRQ) */


/* IRQHook_Off. IRQ hook that does nothing; IRQOff points IRQHook here */


/* Set the frame hook back to the empty routine */


/* Run the routine at hook (bank << 16 | address) as the frame hook of the next NMI */
void SetFrameHook(uint32_t hook)
{}

/* Set the NMI hook back to the empty routine */


/* Wait for the next frame (FrameCount changes: the NMI increments it) */


/* WaitFrames_Inc. wait X frames, Y rounds (adds 1 to Y first) */
void WaitFrames_Inc(uint16_t x, uint16_t y) {}

/* Wait x frames, y counting the rounds of 65536 (WaitFrames_Inc adds 1 to y first) */


/* Wait until the DMA queue is empty (the NMI moves its head up to the tail) */


/* Wait for a frame, set the default hooks, turn the IRQ off, force blank (a frame later HDMA off)
 * and drop the DMA queue */
void BlankScreen(void)
{}

/* Full brightness (fading in unless already there), no forced blank */
void ScreenOn(void)
{
    /* The original also resets fade-in timing when the screen is still dim. */
    if (g.brightness != 15) FadeIn();
}

/* Reset the scroll, window and colour math registers and their copies */
void ResetPPURegs(void)
{}

/* DMA x colours from [p0] to CGRAM at colour y: at once with the screen blanked (none for x = 0;
 * y is a byte there, CGADD), else left for the NMI (CGDMALen etc.; the colour word as y is) */
void DMAToCGRAM(uint32_t p0, uint16_t x, uint16_t y)
{}

/* (unused entry) x colours from colour y of [p0] into [p1]: a = 0 fills them with y * 2 (the
 * index, as the original leaves it in A), $0100 copies them, else scales each component by the
 * byte a / 256 (the multiplier) */


/* Fill x bytes of video memory at y (negative: where it is, r3 as the caller left it) with the
 * word a, the DMA's fixed source at $0016 (r3+2, which holds a): at once with the screen
 * blanked, else queued in $1000-byte pieces (type 9). The VRAM address after it. */


/* Fill x VRAM words at y with the word a, the low bytes (from $0016) then the high bytes ($0017):
 * at once with the screen blanked, else queued in pairs of $1000-byte pieces (types $FD, $FC). The
 * VRAM address after it (y + x). */


/* DMA x bytes from [p0] to video memory at y (negative: where it is, r3 as the caller left it):
 * at once with the screen blanked, else queued for the NMI (QueueVRAMDMA, which moves *p0). The
 * VRAM address after it. */


/* Add a DMA of x bytes from [p0] to video memory at y to the NMI's transfer list, in pieces of
 * $1000 bytes at most; the VRAM address after it is returned and *p0 moves past the source (its
 * low word: the second add takes the first's carry) */


/* DMA x bytes from [p0] to the high bytes of video memory at y. Queued: in $1000-byte pieces of
 * type $FA, the VRAM address stepping by the bytes and the source by $1000 a piece. */


/* The same into VRAM through VMDATA with the screen blanked (it waits for that), adding a and
 * ORing r3 into each entry */


/* Copy map [p0] (width, height, then the entries from +6) into the screen map in VRAM at column x,
 * row y, a row at a time (a row crossing column 32 in two, the rest on the next screen); at once
 * with the screen blanked, else queued */


/* Copy a part of map [p0] (its width at +0): r4 entries by r4+2 rows from column r7, row r7+2, into
 * the screen map at column x (32 or more: the next screen), row y; at once or queued as MapToVRAM */


/* Copy byte map [p0] (width, height, then the bytes from +6) into the mode 7 map at column x, row
 * y (128 bytes a row), a row at a time: at once with the screen blanked (VMAIN 0, the low bytes),
 * else queued (type $FB) */


/* (unused entry) paste r6+2 bytes of [p0] into the map at [p1] (r7 entries a row) at column x,
 * row y as words + a; a 0 byte ends the string, the rest of the count filled with $20 + a */


/* Copy map [*p0] (width, height, then the entries from +6) into the map at [*p1] (r7 entries a
 * row), column x, row y, adding a to each entry; *p0 and *p1 end past the last row (their low
 * words, with the carries of the original's adds) */


/* Copy a part of map [*p0] (its width at +0, entries from +6): r4 entries by r4+2 rows from column
 * r6, row r6+2, into the map at [*p1] (r7 entries a row) at column x, row y, adding a to each
 * entry; *p0 and *p1 end past the last row (their low words, with the original's carries) */


/* Fill y bytes at [p1] with the byte a, from the top down (y = 1 goes round the 64 KB) */


/* Start the sprites: sprite tile 0 at VRAM a, x OAM entries reserved, y tiles (at least $1C0, else
 * $1A0, in 32s) for the 16x16 blocks; the block and tile allocators empty, the frame cache clear,
 * the OAM buffers reset and an empty frame ended */


/* Start filling Satt after the reserved entries (the high table's shift from the byte offset,
 * as the original); age the tile cache's use marks and free the entries not drawn since */


/* Move the unused OAM entries off screen (Y = $E1), swap the OAM buffers and set OAMReady */


/* The first VRAM tile of the frame at [p0] (its entry by frame number with FrameByNumber, else by
 * address), loaded now if needed (x as the original's X there), its use mark refreshed;
 * FrameTilesFail and $FFFF when there is no room */


/* (unused entries) DrawSprite with the frame at [p0]; the tile cache entry of the frame at [p0] or
 * of frame a of the sprite set at [p1], loading it when needed */


/* Draw frame `frame` of the sprite set at [p1] (p1 the direct page's 4 bytes) at (x, y), a xored into
 * the tile and attribute word */
void DrawSprite(uint16_t a, uint16_t x, uint16_t y, uint16_t frame, uint32_t p1)
{}

/* Draw the frame at [p0] at (r5, r5h), r3 xored into each tile word (bit 15: flipped, the pieces'
 * positions mirrored, DrawSpritePieces; bit 14: mirrored); x is the original's X at the tile cache
 * lookup */


/* The tile cache entry (* 2) of the frame at [p0], searching y entries from x; else LoadFrameTiles */


/* Allocate sprite VRAM for the frame at [p0] (p0 the direct page's 4 bytes: the cache keeps the word
 * at p0+2), queue the DMA of its tiles (one or two rows: sprox / sproy bytes) and add a tile cache
 * entry: its entry * 2, $FFFF when there is no room or all 128 entries are in use, x when the
 * frame has no pieces. A negative piece count is a frame of 16x16 blocks (in units of 4 tiles,
 * more than 8 taking a chain of 8-unit runs), else of 8x8 tiles. */


/* Free the VRAM tiles of the frame at [p0] (by its number with FrameByNumber); not cached: nothing.
 * Found by its address the frame keeps its sprframetime slot. */


/* (unused entries) FreeFrameTiles for frame a of the sprite set at [p1]; the sum of the free
 * block run lengths, walking from index SpriteBlockTiles */


/* (unused entry) The sum of the free block run lengths, walking sprbigslot from SpriteBlockTiles
 * (after a free run the step is the sum so far, as the original) */


/* FreeCacheEntryA. entry number to entry offset */


/* Free entry x of frame number y (its sprframetime slot cleared); _A: the entry in a's high byte */


/* Free tile cache entry x: the last entry moves into its slot (its frame pointed at it), and its
 * VRAM run is given back, joined with a free run after it (blocks: in the same row of 8) and with
 * a free run before it */


/* Convert linear 4bpp tiles at p0 (r0 bytes: r0 / 4 + 1 rows of 8 pixels, one row more than the
 * bytes) to SNES planar into p1 (a 16-bit address in p0's bank): each row's two words, a nibble
 * per pixel (a zero word skips its 4 pixels), into the row's plane words at +0 / +$10 of its tile */


/* A two-part BG1 split: BG1VOFS = BG3VScroll, then IRQ_BG1Scroll_t1 at line $30 */


/* IRQ_BG1Scroll's second part (at line $30): BG1VOFS back to $FFFF, then IRQ_BG1Scroll again */


/* Animate the crowd sprites (slots $22 down to 0, from $28 in Montreal when its fans or song are
 * on): a running sequence steps on when its time runs out (at its end: a cheer goes back to the
 * fans' animation, the others to $0C, then now and then $0E, then off); an idle slot starts by
 * chance when the crowd is loud enough for it, the goal-end slots $22 / $20 when the puck flies
 * into their window; the hat trick hats first. Not while a replay holds its frame */
void showcrowd(void)
{
    if ((g.sflags & 0x0800) && !g.replaynewframe) return;
    UpdateHatTrick();
    uint16_t x = 0x22;
    if (g.HomeTeam == 0x13 && (g.crowdanim[0x28 >> 1] || g.cursong == 2)) x = 0x28;
    for (; !(x & 0x8000); x = (uint16_t)(x - 2)) {
        int k = x >> 1;
        if ((x == 0 || x == 0xA) && g.crowdanim[0x28 >> 1]) continue;
        uint32_t bank = SYM_CrowdAnimTable & 0xFF0000;
        uint32_t p1 = bank | rom16(SYM_CrowdAnimTable + x), p0;
        if (g.crowdanim[k]) {
            g.crowdanimtime[k] = (uint16_t)(g.crowdanimtime[k] - g.timestep);
            if (!(g.crowdanimtime[k] & 0x8000)) continue;
            p0 = bank | m16(p1 + g.crowdanim[k]);
            uint16_t y = g.crowdanimstep[k];
            if (!(m16(p0 + y) & 0x8000)) {
                y = (uint16_t)(y + 2);
                if (!(m16(p0 + y) & 0x8000)) {
                    g.crowdanimstep[k] = y;
                    video_crowd_frame(x, p1, p0);
                    continue;
                }
            }
            if (g.crowdanim[k] == 0xE) {
                g.crowdanim[k] = 0;
                continue;
            }
            if (x == 0x24 || x == 0x26) g.crowdanim[k] = g.crowdanim[0x28 >> 1];
            else if (g.crowdanim[k] != 0xC) g.crowdanim[k] = 0xC;
            else if (!(RandomWord() & 0xC0)) g.crowdanim[k] = 0xE;
            p0 = bank | m16(p1 + g.crowdanim[k]);
            g.crowdanimstep[k] = 0;
            video_crowd_frame(x, p1, p0);
            continue;
        }
        if (x == 0x26 || x == 0x24) continue;
        if (x == 0x22) { if (!video_puck_in(0xFEB0, 0xFFEC, 0xFFF4)) continue; }
        else if (x == 0x20) { if (!video_puck_in(0xFE90, 0xFFF4, 0xFFFD)) continue; }
        else if (x != 0x28) {
            uint16_t a = (uint16_t)(m16(p1 + 8) << 6);
            if (a != g.Crowdlevel && a >= g.Crowdlevel) continue;
            if (RandomWord() & 0x03F0) continue;
        }
        g.crowdanim[k] = 0xA;
        g.crowdanimstep[k] = 0;
        p0 = bank | m16(p1 + 0xA);
        video_crowd_frame(x, p1, p0);
    }
}

/* While the hat trick is on (not on the horizontal rink or in a replay): the ten hats, each launched at
 * random (a chance in 32 a frame) on an arc onto the ice, animated, moved timestep frames and drawn with
 * its shadow */
void UpdateHatTrick(void)
{
    if (g.sfhormode || (g.sflags & 0x0800) || !g.hattrick) return;
    for (uint16_t x = 0x12; !(x & 0x8000); x -= 2) {
        if (!r16(RAM_OFF_hatstep + x)) {
            if (RandomWord() & 0x07C0) continue;
            uint16_t r = RandomWord() & 0x3F;
            uint16_t d0 = (uint16_t)((uint16_t)((r >> 1) + r + (r & 1) + 0x50) << 4);   /* (lsr's carry) */
            uint16_t d1 = (uint16_t)((uint16_t)((RandomWord() & 0x3F) + 0x60) << 4);
            w16(RAM_OFF_haty + x, (uint16_t)((RandomWord() & 0xFF) << 4));
            uint16_t d2 = (uint16_t)((RandomWord() & 0x3F) + 0x78);
            w16(RAM_OFF_hatvy + x, DivX8S((uint16_t)(d1 - r16(RAM_OFF_haty + x)), d2));
            uint16_t hx = d0 & 0x0100 ? 0x1100 : 0xFF00;
            w16(RAM_OFF_hatx + x, hx);
            w16(RAM_OFF_hatvx + x, DivX8S((uint16_t)(d0 - hx), d2));
            uint16_t p = Mul8U((uint16_t)(d2 >> 2), (uint16_t)(d2 >> 2));
            w16(RAM_OFF_hatz + x, (uint16_t)((uint16_t)(p << 1) + p + (p >> 15)));
            uint16_t kind = (uint16_t)(RandomWord() >> 2 & 3);
            if (kind) kind--;
            w16(RAM_OFF_hatkind + x, (uint16_t)(kind * 3));
            g.hatvz[0] = 0;
            w16(RAM_OFF_hatstep + x, 1);
            w16(RAM_OFF_hattimer + x, rom16(SYM_UpdateHatTrick_9 + x));
        } else {
            uint16_t t = (uint16_t)(r16(RAM_OFF_hattimer + x) - g.timestep);
            if (t & 0x8000) {
                w16(RAM_OFF_hattimer + x, (uint16_t)(t + rom16(SYM_UpdateHatTrick_9 + x)));
                uint16_t s = (uint16_t)(r16(RAM_OFF_hatstep + x) + 1);
                w16(RAM_OFF_hatstep + x, s == 4 ? 1 : s);
            } else w16(RAM_OFF_hattimer + x, t);
            for (uint16_t y = g.timestep; y; y--) video_hat_move(x);
        }
        uint16_t f = (uint16_t)(r16(RAM_OFF_hatkind + x) + r16(RAM_OFF_hatstep + x) + 967 - 2);
        uint16_t hy = r16(RAM_OFF_haty + x), hx = r16(RAM_OFF_hatx + x);
        DrawSprite(0x2000, video_asr4(hx), video_asr4((uint16_t)(hy - (r16(RAM_OFF_hatz + x) >> 4))), f, SYM_SpriteFrames);
        DrawSprite(0x2000, video_asr4(r16(RAM_OFF_hatx + x)), video_asr4(r16(RAM_OFF_haty + x)), 976 - 1, SYM_SpriteFrames);
    }
}

/* Draw sprite frame sprframe (at most $3D0) at sprx / spry, flipped by sprhflip / sprvflip */


/* Project rink position d0 / d1 (height d2) to the screen: d0 = x, d1 = y ($4E20 off the screen) */


/* The split scroll of a stats screen: the IRQ lines a, x, y, the three scrolls $FFFF */


/* Stats screen split 1 (at irqline1): BG1VOFS = irqvscroll1, then IRQ_StatsScroll2 at irqline2;
 * scrollirqdone set for the frame */


/* Stats screen split 2 (at irqline2): BG1VOFS = irqvscroll2, then IRQ_StatsScroll3 at irqline3 */


/* Stats screen split 3 (at irqline3): BG1VOFS = irqvscroll3, then IRQ_StatsScroll1 again (the NMI
 * sets VTIME back to irqline1) */


/* The crowd noise voice's gain and pitch from Crowdlevel (at most $380) */
void updatesound(void)
{}

/* NMI hook: the fade brightness to INIDISP unless the screen is blanked */


/* Draw the bench cheer, then the sorted objects (OOlist) in display order, hiding ones off the
 * screen: penalized players over the boards, flips from the attributes (none for the bench and
 * boards frames), palette $2200 for attribute bit 0, the cup over the cup frames */


/* Store at y:x the colour of this moment (Vcount) of a 60-frame pulse: white to $7E10 and back,
 * each component interpolated over 30 frames (the divides' remainders as the divider leaves them) */


/* ClearTextMapBottom. called from ClearMessageArea, PlayerSelect, RedrawPlayerSelect, setop... */


/* The band IRQ pair (lines a and x) that shifts the BG1 scroll */


/* Top of the band (at irqline1): BG1 scrolled to ($FFFC, $FFFB), then IRQ_BandEnd at irqline2 */


/* Bottom of the band (at irqline2): BG1 scrolled back to (0, $FFFF), then IRQ_BandStart at irqline1 */


/* SendTextMap. called from AskExitGame, DrawHorTeams, DrawPlayerCard, LineEditorExit... */
void SendTextMap(void) {}

/* SendTextMapRows. called from DrawMatchupPictures, SelectLinePlayer, ShooterSelectList */


/* SendTextMap2. called from DrawPlayerCard, LoadPlayerCardScreen, LoadScoutingScreen... */


/* SendTextMap2Rows. called from DrawMatchupPictures, SelectLinePlayer, ShooterSelectList */


/* Fill the text map with the blank tile (textmap2 with charofs2; from row 12 down) */
void ClearTextMap(void) {}

/* ClearTextMap2. called from LoadPlayerCardScreen */


/* Copy x colours from [p0] into the colour buffer from colour y */


/* Send the 256 colours of the colour buffer */


/* Referee graphics: only clears the referee flag here */


/* Fade the screen in after a 5-frame delay, or out: BrightnessHook as the frame hook */
void FadeIn(void) {g.fadein=5;}

/* Wait until the fade has reached black */
void WaitFadeOut(void)
{native_wait_fade();}

/* Horizontal rink: both team blocks (home at column $14, visitors at 3, row 2) and their palette rows */


/* Print the game clock (m:ss, at 3, 24; on the horizontal rink at 13, 11, but not in period 4)
 * unless a replay is playing. The carry it leaves (showzam's): kept in a replay, set in period 4
 * on the horizontal rink, else clear (print's end) */


/* Draw the zamboni moving across the horizontal rink during the intermission (x from the frames
 * since vcountmark, less the borrow c leaves: the caller's carry) */


/* Draw the big faceoff sprites (both centres and the ref) while a faceoff is set up on the
 * vertical rink */


/* setvideo's .t1: the arrow r0 (3 frames: up / down, the side, a corner) of the player pad y
 * controls when he is off the screen, at the screen's edge toward him */


/* setvideo's .t3: the off-screen arrows of the five pads (not in the pregame pause or with sflags
 * bit 11) */


/* Once per game frame: build the sprite table for the next vblank (the rink, faceoff sprites, the
 * off-screen arrows, the sorted objects, pad markers, clock, zamboni, crowd, referee, the rink
 * rows, on the horizontal rink the team blocks) and queue the changed text */


/* (unused entry) The tile cache entry * 2 of the frame at [p0], found by its number with
 * FrameByNumber, else by its address; LoadFrameTiles when it is not cached */


/* (unused entry) DrawSpritePieces_cacheat for frame a of the sprite set at [p1] (DrawFrameNum = a) */


/* Set the rink scroll from the camera position (horizontal mode has its own) */


/* Draw the markers of the pad-controlled players (PadControlObj's slots 6 to 0): the slot's star,
 * and below it the player's number in the small font and, but in the shootout, his pad's button
 * label */


/* Queue the rink map rows that the vertical scroll brought on screen (at most $1D: the whole
 * screen) into the BG2 ring of rows, and set BG2's scroll */



/* Adapted unit: vm_hooks.c */
#include "game.h"
uint32_t model_fault;
/* A contact pass carries its touch/pickup context explicitly; unmapped reads
 * remain faults instead of supplying zeros for a stale contact pointer. */
uint8_t missing_read(uint32_t off){
    model_fault=off|0x100000;return 0;
}
void missing_write(uint32_t off,uint8_t value){
    if(off>=RAM_OFF_textmap&&off<RAM_OFF_textmap+2048)return;
    if(off>=RAM_OFF_palbuffer&&off<RAM_OFF_palbuffer+512)return;
    if(off>=RAM_OFF_Xpos&&off<RAM_OFF_Xpos+0x76e)return;
    if(off>=RAM_OFF_tmPwrGoals&&off<RAM_OFF_tmPwrGoals+0x1ac)return;
    model_fault=off|0x200000;
}
uint32_t rom_size=1048576;
uint32_t model_ro_base=0x40000,model_hot_offset;
uint16_t model_pages[256];uint8_t model_ro_ready;
uint8_t rom_cache[256];uint32_t rom_cached_page=0xffffffff;
void native_ro_prepare(void){
 uint8_t header[16];
 if(__flash_read(model_ro_base,header,16)||memcmp(header,"NH94RO01",8)||__flash_read(model_ro_base+16,model_pages,512)){model_fault=0x800000;return;}
 model_hot_offset=(uint32_t)header[12]|((uint32_t)header[13]<<8)|((uint32_t)header[14]<<16)|((uint32_t)header[15]<<24);
 model_ro_ready=1;
}
static uint8_t flash_byte(uint32_t off){
 uint32_t page=off&0xffffff00;
 if(page!=rom_cached_page){
  if(__flash_read(page,rom_cache,256)){model_fault=off|0x400000;return 0;}
  rom_cached_page=page;
 }
 return rom_cache[off&255];
}
uint8_t rom8(uint32_t a){
 uint32_t off=rom_offset(a);
 if(off<0xd8000&&!((off>=0x1347&&off<0x1549)||(off>=0x5324&&off<0x5d16))){model_fault=off|0x600000;return 0;}
 uint16_t page=model_pages[off>>12];
 if(page==65535){model_fault=off|0x400000;return 0;}
 return flash_byte(model_ro_base+1024+((uint32_t)page<<12)+(off&4095));
}
uint8_t native_hot8(unsigned frame,unsigned byte){
 if(frame>976||byte>3){model_fault=0x900000|frame;return 0;}
 return flash_byte(model_ro_base+model_hot_offset+frame*4+byte);
}
