#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <inttypes.h>
#include "../world.h"
#include "../game.h"
#include "../input.h"
#include "../levels.h"
#include "../hud.h"
#include "../audio.h"

#define MAX_EVENTS 512

/* Host-only observability: no trace buffers or hashing enter the AVR build. */
static void traceTick(FILE *f,int tick,const GameHostReplayEvent *events,unsigned n){
    const u8 *solid=World_HostMemory(UL_WORLD_SOLID_BANK)+UL_WORLD_SOLID_ADDR;
    uint64_t hash=UINT64_C(14695981039346656037);
    unsigned i; int comma=0;
    for(i=0;i<UL_SOLID_BYTES;i++){ hash^=solid[i]; hash*=UINT64_C(1099511628211); }
    fprintf(f,"{\"tick\":%d,\"mode\":%u,\"spawned\":%u,\"saved\":%u,\"dead\":%u,\"replay_failed\":%u,\"terrain\":\"%016" PRIx64 "\",\"actions\":[",
        tick,Game_Mode(),Game_Spawned(),Game_Saved(),Game_Dead(),Game_HostReplayFailed(),hash);
    for(i=0;i<n;i++) if((int)events[i].tick==tick){
        fprintf(f,"%s[%u,%u]",comma?",":"",events[i].op,events[i].arg); comma=1;
    }
    fputs("],\"actors\":[",f); comma=0;
    for(i=0;i<UL_MAX_LEMS;i++){
        const LemState *l=Game_Lem((u8)i);
        if(!l || l->state==LEM_UNUSED) continue;
        fprintf(f,"%s{\"id\":%u,\"x\":%d,\"y\":%d,\"dir\":%d,\"state\":%u,\"frame\":%u,\"fall\":%u,\"fallen\":%u,\"timer\":%u,\"work\":%u,\"flags\":%u}",
            comma?",":"",i,l->x,l->y,l->dir,l->state,l->frame,l->fallSpeed,l->fallen,l->timer,l->work,l->flags); comma=1;
    }
    fputs("]}\n",f);
}

static u8 loadWorld(u16 level){
    static u8 loadScratch[UL_MAX_LEMS*4u];
    LevelMeta m;
    if(!Levels_GetMeta(level,&m)) return 0;
    return World_LoadLevelBuffered(level,m.width,m.height,
        (u8)((Level_TorusX(&m)?WORLD_WRAP_X:0u)|(Level_TorusY(&m)?WORLD_WRAP_Y:0u)),
        loadScratch,(u8)sizeof(loadScratch));
}

static int skillId(const char *name){
    static const char *const names[]={
        "CLIMBER","FLOATER","BOMBER","BLOCKER","BUILDER","BASHER","MINER","DIGGER",
        "WALKER","JUMPER","RUNNER","PLATFORMER","BATTER","CUBER"
    };
    unsigned i;
    if(!strcmp(name,"EXPLODER") || !strcmp(name,"EXPLODER2")) return SKILL_BOMBER;
    for(i=0;i<sizeof(names)/sizeof(names[0]);i++) if(!strcmp(name,names[i])) return (int)i;
    return -1;
}

static int parseReplay(const char *path,int offset,GameHostReplayEvent *ev,unsigned *count){
    FILE *f=fopen(path,"r");
    char line[512]; unsigned n=0;
    if(!f){ perror(path); return 0; }
    while(fgets(line,sizeof(line),f)){
        long src,arg=0,tick; int player=0, sid; char action[96],skill[64]; u8 op;
        char *eq;
        if(line[0]!='!') continue;
        if(sscanf(line,"! %ld %d %95s %ld",&src,&player,action,&arg)<3) continue;
        (void)player;
        tick=src+offset;
        if(tick<0 || tick>65534){ fprintf(stderr,"translated tick out of range: %ld\n",tick); fclose(f); return 0; }
        if(!strcmp(action,"SPAWNINT")) op=0x30u;
        else if(!strcmp(action,"NUKE")) op=0x31u;
        else{
            eq=strchr(action,'=');
            if(!eq) continue;
            strncpy(skill,eq+1,sizeof(skill)-1); skill[sizeof(skill)-1]=0;
            sid=skillId(skill); if(sid<0){ fprintf(stderr,"unsupported skill %s\n",skill); fclose(f); return 0; }
            if(!strncmp(action,"ASSIGN_LEFT=",12)) op=(u8)(0x10u+sid);
            else if(!strncmp(action,"ASSIGN_RIGHT=",13)) op=(u8)(0x20u+sid);
            else if(!strncmp(action,"ASSIGN=",7)) op=(u8)sid;
            else continue;
        }
        if(n>=MAX_EVENTS){ fprintf(stderr,"too many events\n"); fclose(f); return 0; }
        ev[n].tick=(u16)tick; ev[n].op=op; ev[n].arg=(u8)arg; n++;
    }
    fclose(f);
    *count=n; return 1;
}

int main(int argc,char **argv){
    GameHostReplayEvent events[MAX_EVENTS]; unsigned n=0,ticks=0,maxTicks=20000; int offset;
    unsigned long li; char *end; LevelMeta m; char title[40],author[20];
    FILE *trace=0; int dump=0, ai, watch;
    if(argc<4){ fprintf(stderr,"usage: %s LEVEL_INDEX OFFSET REPLAY_OR_--watch [MAX_TICKS] [dump] [--trace FILE]\n",argv[0]); return 64; }
    li=strtoul(argv[1],&end,0); if(*end || li>=65535ul){ fprintf(stderr,"bad level\n"); return 64; }
    offset=(int)strtol(argv[2],&end,0); if(*end){ fprintf(stderr,"bad offset\n"); return 64; }
    ai=4;
    if(ai<argc && isdigit((unsigned char)argv[ai][0])) maxTicks=(unsigned)strtoul(argv[ai++],0,0);
    for(;ai<argc;ai++){
        if(!strcmp(argv[ai],"dump")) dump=1;
        else if(!strcmp(argv[ai],"--trace") && ai+1<argc){
            if(trace){ fclose(trace); return 64; }
            trace=fopen(argv[++ai],"w"); if(!trace){ perror(argv[ai]); return 66; }
        }else{ fprintf(stderr,"unknown option: %s\n",argv[ai]); return 64; }
    }
    watch=!strcmp(argv[3],"--watch");
    if(!watch && !parseReplay(argv[3],offset,events,&n)) return 65;
    if(!Levels_Init() || !Levels_Ready() || !Levels_GetMeta((u16)li,&m)){ fprintf(stderr,"level init failed\n"); return 66; }
    (void)Levels_GetText((u16)li,title,author);
    Audio_Init(); Input_reset(); HUD_Init(); Game_Init();
    if(watch) Game_HostRequestSolution((u16)li);
    else Game_HostRequestLevel((u16)li);
    if(!loadWorld((u16)li)){ fprintf(stderr,"world load failed\n"); return 66; }
    if(watch && !Levels_LoadSolution((u16)li)){ fprintf(stderr,"solution load failed\n"); return 66; }
    Game_AcknowledgeWorldLoad();
    if(!watch) Game_HostReplaySet(events,(u16)n);
    if(trace){
        fprintf(trace,"{\"format\":\"megalemmings-trace-v1\",\"level\":%lu,\"offset\":%d,\"width\":%u,\"height\":%u,\"source_scale\":2,\"terrain_layout\":\"solid tiles, fixed world stride, FNV1a64\"}\n",li,offset,m.width,m.height);
        traceTick(trace,-1,events,n);
    }
    while(Game_Mode()==GAME_PLAY && ticks<maxTicks && !Game_HostReplayFailed()){
        Game_HostPhysicsTick();
        if(trace) traceTick(trace,(int)ticks,events,n);
        ticks++;
    }
    if(trace && fclose(trace)){ perror("trace write"); return 66; }
    printf("level=%lu title=%s offset=%d events=%u ticks=%u mode=%u spawned=%u saved=%u dead=%u replay_failed=%u replay_tick=%u\n",
        li,title,offset,n,ticks,Game_Mode(),Game_Spawned(),Game_Saved(),Game_Dead(),
        Game_HostReplayFailed(),Game_HostReplayTick());
    if(watch) printf("watch_requested=%u\n",Game_SolutionRequested());
    if(dump){
        unsigned j;
        for(j=0;j<UL_MAX_LEMS;j++){
            const LemState *l=Game_Lem((u8)j);
            if(l && l->state!=LEM_UNUSED)
                printf("lem=%u x=%d y=%d dir=%d state=%u frame=%u fall=%u fallen=%u timer=%u work=%u flags=%u\n",
                    j,l->x,l->y,l->dir,l->state,l->frame,l->fallSpeed,l->fallen,l->timer,l->work,l->flags);
        }
    }
    return Game_Mode()==GAME_WON && (!watch || Game_SolutionRequested())?0:2;
}
