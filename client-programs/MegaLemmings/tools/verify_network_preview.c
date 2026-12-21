/* Host regression for the real private display path. Compile with the normal
 * host dependencies, omitting game.c (included here to inspect draw copies). */
#include <assert.h>
#include <stdio.h>
#include "../game.c"

static u8 spiBefore[2][65536];
static unsigned checks;
static void check_view(LemState source,u8 age,u8 moves){
    LemState expected=source,view=source,canonical[UL_MAX_LEMS];
    GameWork renders=gameWork;
    LevelMeta meta=levelMeta;
    u8 skills[SKILL_COUNT],scores[2],counts[3]={spawned,saved,dead};
    u16 tick=Link_Tick(),replay=replayTick,sfx[AUDIO_SFX_COUNT];u8 i;
    memcpy(canonical,hostLemStore,sizeof(canonical));
    memcpy(skills,linkSkillsP2,sizeof(skills));memcpy(scores,linkSaved,2);
    for(i=0;i<2;i++)memcpy(spiBefore[i],World_HostMemory(i),65536);
    for(i=0;i<AUDIO_SFX_COUNT;i++)sfx[i]=Audio_HostSfxCount(i);
    if(moves){expected.x=(s16)(expected.x+expected.dir);expected.frame++;}
    previewAge=age;previewWalker(&view);
    assert(!memcmp(&view,&expected,sizeof(view)));
    assert(!memcmp(canonical,hostLemStore,sizeof(canonical)));
    assert(!memcmp(&renders,&gameWork,sizeof(renders)) && !memcmp(&meta,&levelMeta,sizeof(meta)));
    assert(!memcmp(skills,linkSkillsP2,sizeof(skills)) && !memcmp(scores,linkSaved,2));
    assert(spawned==counts[0] && saved==counts[1] && dead==counts[2]);
    assert(Link_Tick()==tick && replayTick==replay);
    for(i=0;i<2;i++)assert(!memcmp(spiBefore[i],World_HostMemory(i),65536));
    for(i=0;i<AUDIO_SFX_COUNT;i++)assert(sfx[i]==Audio_HostSfxCount(i));
    checks++;
}
int main(void){
    LevelMeta m;static u8 scratch[240],image[FB_BYTES];
    static const u8 ground[1]={255},pixel[1]={128};
    u16 x=0,y=0,xx,yy;u8 found=0,age,state,dir,flag,i;LemState source;
    assert(Levels_Init());Audio_Init();Game_Init();
    Link_StartCable(0);Game_HostRequestLevel(Levels_LinkIndex());
    assert(Levels_GetMeta(Levels_LinkIndex(),&m));
    assert(World_LoadLevelBuffered(Levels_LinkIndex(),m.width,m.height,0,scratch,sizeof(scratch)));
    Game_AcknowledgeWorldLoad();
    Link_HostInjectRemote(0,1,LINK_ACTION_NONE,0,0);assert(Link_Field());Link_Advance();
    for(yy=8;yy+10<m.height && !found;yy++)for(xx=8;xx+8<m.width && !found;xx++){
        u8 clean=1,a,b;
        for(b=0;b<9 && clean;b++)for(a=0;a<8;a++)
            if(World_HostSolid(xx+a,yy+b) || World_HostSteel(xx+a,yy+b) || World_HostHazard(xx+a,yy+b)){clean=0;break;}
        if(clean){x=xx;y=yy;found=1;}
    }
    assert(found);assert(World_AddMask(x,y+7,ground,8,1,0,C_LIGHTGREEN));
    Game_HostSetLem(0,x+3,y+6,1,LEM_WALKER);source=hostLemStore[0];
    for(age=0;age<16;age++)for(dir=0;dir<2;dir++){
        LemState view=source;view.dir=dir?1:-1;
        check_view(view,age,age>=2 && age<8);
    }
    for(state=0;state<16;state++)for(flag=0;flag<16;flag++){
        LemState view=source;view.state=state;view.flags=flag;
        check_view(view,3,state==LEM_WALKER && !(flag&(LEM_FLAG_BOMBER|LEM_FLAG_SHRUGGER2)));
    }
    {LemState view=source;view.timer=LEM_TIMER_RUNNER;check_view(view,3,0);}
    for(i=0;i<5;i++){
        assert(World_AddMask(source.x+1,source.y-i,pixel,1,1,0,C_LIGHTGREEN));
        check_view(source,3,0);assert(World_EraseMask(source.x+1,source.y-i,pixel,1,1,0));
    }
    assert(World_EraseMask(source.x+1,source.y+1,pixel,1,1,0));check_view(source,3,0);
    assert(World_AddMask(source.x+1,source.y+1,pixel,1,1,0,C_LIGHTGREEN));
    assert(World_EraseMask(source.x,source.y+1,pixel,1,1,0));check_view(source,3,0);
    assert(World_AddMask(source.x,source.y+1,pixel,1,1,0,C_LIGHTGREEN));
    for(i=0;i<8;i++){
        LemState view=source;
        if(i==0){view.x=0;view.dir=-1;}
        if(i==1){view.x=m.width-1;view.dir=1;}
        if(i==2)view.y=3;
        if(i==3)view.y=m.height-1;
        if(i>=4){gameMode=(u8)(i-4);if(gameMode==GAME_PLAY)gameMode=GAME_MENU;}
        check_view(view,3,0);gameMode=GAME_PLAY;
    }
    paused=1;check_view(source,3,0);paused=0;
    Game_HostSetCamera(x>20?x-20:0,y>10?y-10:0);
    previewAge=0;Game_Draw();memcpy(image,displayBuffer,FB_BYTES);
    previewAge=3;Game_Draw();assert(memcmp(image,displayBuffer,FB_BYTES));
    memcpy(image,displayBuffer,FB_BYTES);Game_Draw();assert(!memcmp(image,displayBuffer,FB_BYTES));
    assert(!memcmp(&source,&hostLemStore[0],sizeof(source)));
    Game_HostSetLemDynamics(0,0,0,2,LEM_FLAG_SHRUGGER2,0);
    assert(renderLems[0].coord&LEM_RENDER_WALK_HOLD);
    previewAge=0;Game_Draw();memcpy(image,displayBuffer,FB_BYTES);
    previewAge=3;Game_Draw();assert(!memcmp(image,displayBuffer,FB_BYTES));
    for(age=0;age<=8;age++)for(i=0;i<17;i++){
        previewAge=age;Game_DisplayFieldsElapsed(i);
        assert(previewAge==((u8)(age+i)>=8u?8u:(u8)(age+i)));
        checks++;
    }
    previewAge=0;Game_DisplayFieldsElapsed(65535u);assert(previewAge==8);
    for(i=0;i<255;i++)Game_DisplayFieldsElapsed(1);
    assert(previewAge==8);
    previewAge=7;for(i=0;i<16;i++){Game_DisplayFieldsElapsed(1);Game_AfterPublish();}
    assert(previewAge==8 && Link_Tick()==1);
    Link_HostInjectRemote(1,1,LINK_ACTION_NONE,0,0);
    for(i=0;i<8 && Link_Tick()==1;i++)Game_AfterPublish();
    assert(Link_Tick()==2 && previewAge==0);
    Link_Stop();check_view(source,3,0);
    printf("PASS: %u preview guards and geometry cases; immutable 128 KiB SPI state, actors, render records, scores, skills, audio and ticks; repeated draw/rebase and stall/confirm lifecycle\n",checks);
    return 0;
}
