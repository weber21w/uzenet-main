/* Focused source frame-0 Walker assignment regression; no broad game sweep. */
#include <stdio.h>
#include <stdlib.h>
#include "../world.h"
#include "../game.h"
#include "../levels.h"
#include "../input.h"
#include "../hud.h"
#include "../audio.h"

static void require(int ok,const char *message){
    if(!ok){ fprintf(stderr,"FAIL: %s\n",message); exit(1); }
}

int main(void){
    static u8 scratch[UL_MAX_LEMS*4u];
    static const u8 floorRow[]={255u};
    LevelMeta m;
    unsigned runner,landing,repeat,cases=0; s8 dir;
    require(Levels_Init() && Levels_GetMeta(0,&m),"metadata");
    Audio_Init(); Input_reset(); HUD_Init(); Game_Init();
    for(runner=0;runner<2;runner++) for(landing=0;landing<2;landing++)
      for(dir=-1;dir<=1;dir+=2) for(repeat=0;repeat<2;repeat++){
        s16 x=0,y=0; unsigned xx,yy,dx,dy,t; int found=0;
        Game_HostRequestLevel(0);
        require(World_LoadLevelBuffered(0,m.width,m.height,0,scratch,sizeof(scratch)),"world load");
        Game_AcknowledgeWorldLoad();
        for(yy=16;yy+12<m.height && !found;yy+=8) for(xx=16;xx+24<m.width;xx+=8){
            int clear=1;
            for(dy=0;dy<12;dy++) for(dx=0;dx<24;dx++)
                if(World_HostSolid(xx+dx,yy+dy) || World_HostHazard(xx+dx,yy+dy)) clear=0;
            if(clear){ x=(s16)(xx+12); y=(s16)(yy+8); found=1; break; }
        }
        require(found,"supported test area");
        require(World_AddMask((s16)(x-12),(s16)(y+1),floorRow,8,1,0,15),"left floor");
        require(World_AddMask((s16)(x-4),(s16)(y+1),floorRow,8,1,0,15),"middle floor");
        require(World_AddMask((s16)(x+4),(s16)(y+1),floorRow,8,1,0,15),"right floor");
        Game_HostSetLem(0,x,y,dir,landing?LEM_FALLER:LEM_WALKER);
        Game_HostSetLemDynamics(0,0,0,0,0,runner?0x80u:0);
        require(Game_HostAssignSkill(0,SKILL_WALKER),"Walker assignment");
        if(repeat) require(Game_HostAssignSkill(0,SKILL_WALKER),"repeated assignment");
        require(Game_Lem(0)->dir==(repeat?dir:-dir),"assignment turn");
        for(t=0;t<5;t++){
            unsigned moved=landing?(t>2?t-2:0):t;
            s16 expected=(s16)(x+(repeat?dir:-dir)*(s16)(runner?2:1)*(s16)moved);
            Game_HostPhysicsTick();
            if(Game_Lem(0)->x!=expected || Game_Lem(0)->y!=y)
                fprintf(stderr,"runner=%u landing=%u dir=%d repeat=%u tick=%u want=%d,%d got=%d,%d state=%u hold=%u work=%u\n",runner,landing,dir,repeat,t,expected,y,Game_Lem(0)->x,Game_Lem(0)->y,Game_Lem(0)->state,Game_Lem(0)->flags,Game_Lem(0)->work);
            require(Game_Lem(0)->x==expected && Game_Lem(0)->y==y,"source pause then normal speed");
            require(Game_Lem(0)->state==(landing && t<2?LEM_FALLER:LEM_WALKER),"retained Lander then Walker");
        }
        cases++;
    }
    printf("PASS: %u Walker/Runner/Lander assignment, mirrored and repeated cases\n",cases);
    return 0;
}
