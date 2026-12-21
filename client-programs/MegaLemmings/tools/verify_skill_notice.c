/* Host behavioral check for the private seven-scanline skill description. */
#include <assert.h>
#include <stdio.h>
#include "../game.c"
static u8 spi[2][65536];
int main(void){
    unsigned cases=0;u8 skill,side,phase,bank;u16 x,y;
    Input_reset();Game_Init();gameMode=GAME_PLAY;
    for(bank=0;bank<2;bank++)memcpy(spi[bank],World_HostMemory(bank),65536);
    for(skill=0;skill<SKILL_COUNT;skill++)for(side=0;side<2;side++)for(phase=0;phase<2;phase++){
        GameWork records=gameWork;LevelMeta meta=levelMeta;
        LemState actors[UL_MAX_LEMS];u16 tick=Link_Tick();u8 color=phase?C_YELLOW:C_WHITE;
        unsigned lit=0;
        memcpy(actors,hostLemStore,sizeof(actors));
        currentSkill=skill;skillNoticeFields=phase?112:120;
        input.mouseX=side?90:6;input.mouseY=50;
        FB_Clear(C_GRAY);drawSkillNotice();
        assert(Font_WidthP(skillNoticeLabels[skill])<=FB_WIDTH-4u);
        for(y=0;y<FB_HEIGHT;y++)for(x=0;x<FB_WIDTH;x++){
            u8 v=FB_GetPixel((s16)x,(s16)y);
            if(y>=7u) assert(v==C_GRAY);
            else if(y==0u || y==6u || x<2u || x>=94u) assert(v==C_BLACK);
            else {assert(v==C_BLACK || v==color);if(v==color)lit++;}
        }
        assert(lit>0); /* Every description is visible and entirely on-screen. */
        assert(!memcmp(&records,&gameWork,sizeof(records)) && !memcmp(&meta,&levelMeta,sizeof(meta)));
        assert(!memcmp(actors,hostLemStore,sizeof(actors)) && Link_Tick()==tick);
        for(bank=0;bank<2;bank++)assert(!memcmp(spi[bank],World_HostMemory(bank),65536));
        cases++;
    }
    FB_Clear(C_GRAY);skillNoticeFields=0;drawSkillNotice();
    for(y=0;y<FB_BYTES;y++)assert(displayBuffer[y]==0x66);
    skillNoticeFields=120;gameMode=GAME_MENU;drawSkillNotice();
    for(y=0;y<FB_BYTES;y++)assert(displayBuffer[y]==0x66);
    gameMode=GAME_PLAY;currentSkill=0;memset(levelMeta.skills,1,sizeof(levelMeta.skills));
    selectNextAvailableSkill();assert(currentSkill==1 && skillNoticeFields==120);
    FB_Clear(C_GRAY);drawSkillNotice();
    {u8 previous[FB_BYTES];memcpy(previous,displayBuffer,FB_BYTES);
     selectNextAvailableSkill();assert(currentSkill==2 && skillNoticeFields==120);
     FB_Clear(C_GRAY);drawSkillNotice();assert(memcmp(previous,displayBuffer,7u*FB_STRIDE));}
    Game_DisplayFieldsElapsed(119);assert(skillNoticeFields==1);
    Game_DisplayFieldsElapsed(1);assert(skillNoticeFields==0);
    Game_DisplayFieldsElapsed(65535);assert(skillNoticeFields==0);
    memset(levelMeta.skills,0,sizeof(levelMeta.skills));levelMeta.skills[2]=1;
    selectNextAvailableSkill();assert(currentSkill==2 && skillNoticeFields==120);
    {u8 strip[7u*FB_STRIDE],status;
     FB_Clear(C_GRAY);drawSkillNotice();memcpy(strip,displayBuffer,sizeof(strip));
     for(status=0;status<3;status++){
        unsigned lit=0;rateNoticeFields=status==0?60u:0u;speedMode=status==1;
        if(status==2){Link_StartCable(0);assert(Link_Active() && !Link_Connected());}
        drawGameplayScene(1);assert(!memcmp(strip,displayBuffer,sizeof(strip)));
        for(y=8;y<15;y++)for(x=0;x<96;x++)if(FB_GetPixel((s16)x,(s16)y))lit++;
        assert(lit>0);Link_Stop();
     }
     rateNoticeFields=0;speedMode=0;Game_DisplayFieldsElapsed(120);drawGameplayScene(1);
     for(y=0;y<7u*FB_STRIDE;y++)assert(displayBuffer[y]==0);
    }
    printf("PASS: %u seven-line skill descriptions; all commands, cursor positions and flash phases; bounds, immutable world, immediate replacement, expiry/restoration, rate/4X/link-wait coexistence\n",cases);
    return 0;
}
