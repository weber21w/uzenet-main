#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include "../swos.h"
#include "../render.h"
#include "../framebuffer.h"
#include "../pitch_assets.h"
#include "../player_sprites.h"
#include "../goalkeeper_sprites.h"
#include "../tactics_assets.h"
#include "../team_assets.h"
#include "../teamdb.h"
#include "../hud.h"

static const uint8_t pal[16]={0x00,0x60,0xA0,0xA4,0x48,0x58,0xD0,0x88,0xD8,0xB6,0x08,0xFF,0x07,0xC0,0xF8,0xEB};
static void rgb332(uint8_t v,uint8_t *r,uint8_t *g,uint8_t *b){*r=((v>>6)&3)*85;*g=((v>>3)&7)*255/7;*b=(v&7)*255/7;}
static void write_ppm(const char *p){
    FILE *f=fopen(p,"wb");assert(f);fprintf(f,"P6\n%d %d\n255\n",FB_WIDTH,FB_HEIGHT);
    for(int y=0;y<FB_HEIGHT;y++){for(int x=0;x<FB_WIDTH;x++){uint8_t c=FB_GetPixel(x,y),r,g,b;rgb332(pal[c],&r,&g,&b);fputc(r,f);fputc(g,f);fputc(b,f);}}
    fclose(f);
}

static void take_human_kickoff(void){
    assert(swosMatch.restartType==SWOS_RESTART_KICKOFF&&swosMatch.restartTeam==0u);
    for(unsigned t=0;t<14;t++)SWOS_Tick30(0,0);
    assert(swosMatch.restartType==SWOS_RESTART_KICKOFF);
    SWOS_Tick30(0,SWIN_B);
    assert(swosMatch.restartType==SWOS_RESTART_NONE);
}

static void isolate_pair(uint8_t human,uint8_t cpu){
    for(unsigned i=0;i<SWOS_PLAYER_COUNT;i++){
        swosMatch.players[i].x=(i<SWOS_TEAM_SIZE)?48:287;
        swosMatch.players[i].y=(s16)(86+(i%SWOS_TEAM_SIZE)*24);
        if(swosMatch.players[i].y>378)swosMatch.players[i].y=378;
        swosMatch.players[i].vx=swosMatch.players[i].vy=0;swosMatch.players[i].state=SWOS_PSTATE_NORMAL;swosMatch.players[i].timer=0;
    }
    swosMatch.players[human].x=168;swosMatch.players[human].y=224;swosMatch.players[human].dir=SWOS_DIR_UP;
    swosMatch.players[cpu].x=168;swosMatch.players[cpu].y=218;swosMatch.players[cpu].dir=SWOS_DIR_DOWN;
    swosMatch.controlled=human;swosMatch.controlLock=20;
}

static void loose_ball(s16 x,s16 y,s8 vx,s8 vy,u8 last){
    swosMatch.restartType=SWOS_RESTART_NONE;swosMatch.restartPlayer=SWOS_NO_OWNER;
    swosMatch.ball.owner=SWOS_NO_OWNER;swosMatch.ball.target=SWOS_NO_OWNER;swosMatch.ball.x=x;swosMatch.ball.y=y;swosMatch.ball.vx=vx;swosMatch.ball.vy=vy;
    swosMatch.ball.z=swosMatch.ball.vz=0;swosMatch.ball.phase=0;swosMatch.ball.ownerTicks=0;swosMatch.ball.lastTouch=last;
}

static void finish_card(void){
    for(unsigned t=0;t<240u && swosMatch.cardType!=SWOS_CARD_NONE;t++)SWOS_Tick30(0,0);
    assert(swosMatch.cardType==SWOS_CARD_NONE);assert(swosMatch.refereeState==SWOS_REF_OFF);
}

static void finish_human_shot(u16 startHeld,u16 commitHeld){
    SWOS_Tick30(startHeld,SWIN_A);
    assert(swosMatch.kickPlayer!=SWOS_NO_OWNER);assert(swosMatch.ball.owner!=SWOS_NO_OWNER);
    SWOS_Tick30(startHeld,0);SWOS_Tick30(startHeld,0);
    assert(swosMatch.ball.owner!=SWOS_NO_OWNER);
    SWOS_Tick30(commitHeld,0);
    assert(swosMatch.kickPlayer==SWOS_NO_OWNER);assert(swosMatch.ball.owner==SWOS_NO_OWNER);
}

int main(void){
    HUD_Init();
    /* Pass 12 database: index is browsable separately, selected raw TEAM
     * records preserve their original tactics/packed skills, then the match
     * can continue after the SD-side file has been closed. */
    {char n[18];
     assert(TeamDb_InitPreMatch());assert(TeamDb_Count()==2u);
     assert(TeamDb_ReadName(0u,n,sizeof(n))&&strcmp(n,"BLUE UNITED")==0);
     assert(TeamDb_ReadName(1u,n,sizeof(n))&&strcmp(n,"RED CITY")==0);
     assert(TeamDb_LoadSelected(1u,0u));TeamDb_EndPreMatch();
     assert(TeamDb_MatchReady());assert(TeamDb_Tactic(0u)==SWOS_TACTIC_352);assert(TeamDb_Tactic(1u)==SWOS_TACTIC_442);
     assert(TeamDb_GoalieSkill(0u)==5u);assert(TeamDb_GoalieSkill(1u)==6u);
     SWOS_Init();assert(swosMatch.teamTactic[0]==SWOS_TACTIC_352&&swosMatch.teamTactic[1]==SWOS_TACTIC_442);
     TeamDb_HostReset();}
    SWOS_Init();
    assert(SWOS_PITCH_TILE_COUNT==215u);assert(SWOS_PITCH_TILE_BYTES==18u);assert(SWOS_METATILE_SIZE==6u);
    assert(SWOS_RENDER_WORLD_W==252u&&SWOS_RENDER_WORLD_H==330u);
    assert(SWOS_PLAYER_FRAME_COUNT==92u);assert(SWOS_GOALKEEPER_FRAME_COUNT==58u);assert(swosPlayerRunningFrame[SWOS_DIR_UP][0]==2u);assert(swosPlayerStandingFrame[SWOS_DIR_RIGHT]==6u);assert(swosPlayerTackleFrame[SWOS_DIR_UP]==24u);
    assert(swosPlayerTackledFrame[SWOS_DIR_UP]==56u);assert(swosPlayerTackledFrame[SWOS_DIR_UP_RIGHT]==63u);
    assert(swosPlayerInjuredFrame[0]==64u&&swosPlayerInjuredFrame[3]==67u);assert(swosPlayerHeaderFrame[SWOS_DIR_UP][0]==68u&&swosPlayerHeaderFrame[SWOS_DIR_UP][2]==84u);
    /* Pass 11 compiles all twelve original built-in SWOS tactics. They remain
     * ten field roles x 35 ball quadrants and are selected per team. */
    assert(SWOS_TACTIC_FIELD_PLAYERS==10u&&SWOS_TACTIC_BALL_QUADRANTS==35u&&SWOS_TACTIC_COUNT==12u);
    assert(swosTacticData[0]==0x10u&&swosTacticData[34]==0x18u&&swosTacticData[349]==0xaeu);
    assert(swosTacticData[SWOS_TACTIC_DEFEND*SWOS_TACTIC_BYTES]==0x30u);
    assert(swosMatch.teamTactic[0]==SWOS_TACTIC_442&&swosMatch.teamTactic[1]==SWOS_TACTIC_352);
    /* Demo roster cache now mirrors real TeamFile player skill bytes 28..31. */
    assert(SWOS_TEAMFILE_BYTES==684u&&SWOS_PLAYERFILE_BYTES==38u&&SWOS_TEAMFILE_TACTIC_OFS==24u);
    assert(swosDemoPlayerSkills[9][0]==0x05u&&swosDemoPlayerSkills[9][1]==0x77u);
    for(unsigned i=0;i<SWOS_PLAYER_COUNT;i++){unsigned b=swosMatch.rosterIdentityPacked[i>>1];unsigned id=(i&1u)?(b>>4):(b&15u);assert(id==(i%SWOS_TEAM_SIZE));}
    /* Team assignment is not cosmetic: reset placement itself comes from each
     * tactic's centre-ball positions rather than snapping every team to 4-4-2. */
    {s16 x352=swosMatch.players[13].x,y352=swosMatch.players[13].y;
     swosMatch.teamTactic[1]=SWOS_TACTIC_442;SWOS_ResetKickoff(0);
     assert(swosMatch.players[13].x!=x352||swosMatch.players[13].y!=y352);
     swosMatch.teamTactic[1]=SWOS_TACTIC_352;SWOS_ResetKickoff(0);}

    /* Kickoff is now a real dead-ball state: camera is already centered and no
     * player can run away with the ball before the kick. */
    assert(swosMatch.restartType==SWOS_RESTART_KICKOFF);assert(swosMatch.restartPlayer==9u);assert(swosMatch.ball.owner==9u);
    {s16 x=swosMatch.players[9].x,y=swosMatch.players[9].y,cx=swosMatch.cameraX,cy=swosMatch.cameraY;
     for(unsigned t=0;t<10;t++)SWOS_Tick30(SWIN_UP,0);
     assert(swosMatch.players[9].x==x&&swosMatch.players[9].y==y);assert(swosMatch.cameraX==cx&&swosMatch.cameraY==cy);}
    for(unsigned t=10;t<14;t++){SWOS_Tick30(0,0);}
    SWOS_Tick30(0,SWIN_B);
    assert(swosMatch.restartType==SWOS_RESTART_NONE&&swosMatch.ball.owner==SWOS_NO_OWNER&&swosMatch.ball.target==10u);

    /* SWOS carrier penalty remains 12.5%. */
    swosMatch.tick=0;swosMatch.controlled=9;swosMatch.controlLock=20;swosMatch.players[9].x=168;swosMatch.players[9].y=260;swosMatch.players[9].dir=SWOS_DIR_UP;swosMatch.ball.owner=9;swosMatch.ball.target=SWOS_NO_OWNER;swosMatch.ball.ownerTicks=0;
    {s16 y0=swosMatch.players[9].y;for(unsigned t=0;t<8;t++)SWOS_Tick30(SWIN_UP,0);assert(swosMatch.players[9].y==y0-7);}

    swosMatch.controlled=9;swosMatch.controlLock=20;swosMatch.ball.owner=9;swosMatch.players[9].dir=SWOS_DIR_UP;swosMatch.ball.x=swosMatch.players[9].x;swosMatch.ball.y=swosMatch.players[9].y;
    finish_human_shot(SWIN_UP,SWIN_UP);assert(swosMatch.ball.vy<0&&swosMatch.ball.target==SWOS_NO_OWNER);assert(swosMatch.goalAttempts[0]==1u&&swosMatch.onTarget[0]==1u);

    /* Pass 16: A is the committed/strong challenge. It knocks the ball farther
     * than a weak poke and does not magnetically award possession to the tackler. */
    SWOS_Init();take_human_kickoff();isolate_pair(2,20);swosMatch.tick=0;swosMatch.ball.owner=20;swosMatch.ball.ownerTicks=0;swosMatch.ball.x=168;swosMatch.ball.y=218;
    SWOS_Tick30(SWIN_UP,SWIN_A);assert(swosMatch.ball.owner==SWOS_NO_OWNER);assert(swosMatch.ball.target==2u);assert(swosMatch.ball.z>0);assert(swosMatch.ball.vy<=-4);assert(swosMatch.players[2].state!=SWOS_PSTATE_NORMAL);assert(swosMatch.players[20].phase&SWOS_PHASE_DOWN);
    SWOS_Draw();write_ppm("swos_pass16_strong_tackle.ppm");

    /* B remains switch-player in space, but becomes the weak/standing challenge
     * when already close to the opposing carrier. It takes two ticks to poke
     * this isolated carrier and sends the ball away more softly. */
    SWOS_Init();take_human_kickoff();isolate_pair(2,20);swosMatch.tick=2;swosMatch.ball.owner=20;swosMatch.ball.ownerTicks=0;swosMatch.ball.x=168;swosMatch.ball.y=218;
    SWOS_Tick30(SWIN_UP,SWIN_B);assert(swosMatch.players[2].state==SWOS_PSTATE_TACKLE);SWOS_Tick30(SWIN_UP,0);
    assert(swosMatch.ball.owner==SWOS_NO_OWNER);assert(swosMatch.ball.target==2u);assert(swosMatch.ball.z==0);assert(swosMatch.ball.vy<0&&swosMatch.ball.vy>=-3);

    /* First touch is ability/pace dependent. A hard ball can bounce away from a
     * modest-control player, while the high-control forward cushions the same
     * delivery into possession. */
    SWOS_Init();take_human_kickoff();for(unsigned i=0;i<SWOS_PLAYER_COUNT;i++){swosMatch.players[i].x=(i<11)?48:287;swosMatch.players[i].y=100;}
    swosMatch.players[2].x=168;swosMatch.players[2].y=224;swosMatch.players[2].dir=SWOS_DIR_UP;loose_ball(168,224,9,0,20);swosMatch.ball.phase=2;swosMatch.tick=3;SWOS_Tick30(0,0);
    assert(swosMatch.ball.owner==SWOS_NO_OWNER);assert(swosMatch.ball.lastTouch==2u);assert(swosMatch.ball.target==2u);assert(abs(swosMatch.ball.vx)<=3);
    SWOS_Init();take_human_kickoff();for(unsigned i=0;i<SWOS_PLAYER_COUNT;i++){swosMatch.players[i].x=(i<11)?48:287;swosMatch.players[i].y=100;}
    swosMatch.players[9].x=168;swosMatch.players[9].y=224;swosMatch.players[9].dir=SWOS_DIR_UP;loose_ball(168,224,9,0,20);swosMatch.ball.phase=2;swosMatch.tick=3;SWOS_Tick30(0,0);
    assert(swosMatch.ball.owner==9u);

    /* Touch line: stopped throw-in, preparation delay, then a real arcing throw
     * to a teammate instead of the old instant sideline kick. */
    SWOS_Init();loose_ball(41,224,-3,0,9);SWOS_Tick30(0,0);
    assert(swosMatch.restartType==SWOS_RESTART_THROW);assert(swosMatch.restartTeam==1u);assert(swosMatch.ball.owner==swosMatch.restartPlayer);assert(swosMatch.ball.z==0);
    for(unsigned t=0;t<23;t++)SWOS_Tick30(0,0);
    assert(swosMatch.restartType==SWOS_RESTART_THROW&&swosMatch.ball.z==5);
    SWOS_Tick30(0,0);assert(swosMatch.restartType==SWOS_RESTART_NONE);assert(swosMatch.ball.owner==SWOS_NO_OWNER);assert(swosMatch.ball.z==5);assert(swosMatch.ball.target>=SWOS_TEAM_SIZE);

    /* Human throw-ins preserve the quick/pass versus normal-fire distinction:
     * B is flatter; A is the longer overhead throw. */
    SWOS_Init();loose_ball(41,224,-3,0,20);SWOS_Tick30(0,0);assert(swosMatch.restartTeam==0u);
    for(unsigned t=0;t<10;t++){SWOS_Tick30(0,0);} SWOS_Tick30(SWIN_RIGHT,SWIN_B);assert(swosMatch.ball.z==5);assert(swosMatch.ball.vz==2);
    SWOS_Init();loose_ball(41,224,-3,0,20);SWOS_Tick30(0,0);for(unsigned t=0;t<10;t++){SWOS_Tick30(0,0);}
    SWOS_Tick30(SWIN_RIGHT,SWIN_A);assert(swosMatch.ball.z==6);assert(swosMatch.ball.vz==3);

    /* Defender last touch over its own top goal line -> attacking corner. */
    SWOS_Init();loose_ball(52,65,0,-3,11);SWOS_Tick30(0,0);
    assert(swosMatch.restartType==SWOS_RESTART_CORNER);assert(swosMatch.restartTeam==0u);assert(swosMatch.ball.y>=66&&swosMatch.ball.y<=68);assert(swosMatch.cornersWon[0]==1u);
    for(unsigned t=0;t<10;t++){SWOS_Tick30(0,0);}
    assert(swosMatch.restartType==SWOS_RESTART_CORNER);
    SWOS_Tick30((SWIN_DOWN|SWIN_RIGHT),SWIN_B);assert(swosMatch.restartType==SWOS_RESTART_NONE);assert(swosMatch.ball.owner==SWOS_NO_OWNER);assert(swosMatch.ball.target<SWOS_TEAM_SIZE);assert(swosMatch.ball.z==0);

    /* B takes a short corner; A crosses into the arranged aerial runners. */
    SWOS_Init();loose_ball(52,65,0,-3,11);SWOS_Tick30(0,0);
    for(unsigned t=0;t<10;t++){SWOS_Tick30(0,0);}
    SWOS_Draw();write_ppm("swos_pass19_corner.ppm");
    SWOS_Tick30(SWIN_RIGHT,SWIN_A);assert(swosMatch.restartType==SWOS_RESTART_NONE);assert(swosMatch.ball.z>=3);assert(swosMatch.ball.vz>=3);

    /* Attacker last touch over top goal line -> defending goal kick. The keeper
     * must select a teammate, never fire the ball blindly toward an opponent. */
    SWOS_Init();loose_ball(205,65,0,-3,9);SWOS_Tick30(0,0);
    assert(swosMatch.restartType==SWOS_RESTART_GOALKICK);assert(swosMatch.restartTeam==1u);assert(swosMatch.restartPlayer==11u);
    for(unsigned t=0;t<23;t++){SWOS_Tick30(0,0);}
    assert(swosMatch.restartType==SWOS_RESTART_GOALKICK);
    SWOS_Tick30(0,0);assert(swosMatch.restartType==SWOS_RESTART_NONE);assert(swosMatch.ball.owner==SWOS_NO_OWNER);assert(swosMatch.ball.target>=11u&&swosMatch.ball.target<22u);

    /* Human goal kicks expose short/long choices: B finds the spread back line,
     * while A drives the longer elevated distribution. */
    SWOS_Init();loose_ball(205,383,0,3,20);SWOS_Tick30(0,0);assert(swosMatch.restartType==SWOS_RESTART_GOALKICK&&swosMatch.restartTeam==0u);
    for(unsigned t=0;t<10;t++){SWOS_Tick30(0,0);} SWOS_Tick30(0,SWIN_B);assert(swosMatch.restartType==SWOS_RESTART_NONE);assert(swosMatch.ball.z==0);
    SWOS_Init();loose_ball(205,383,0,3,20);SWOS_Tick30(0,0);for(unsigned t=0;t<10;t++){SWOS_Tick30(0,0);}
    SWOS_Tick30(0,SWIN_A);assert(swosMatch.restartType==SWOS_RESTART_NONE);assert(swosMatch.ball.z>=2);

    /* Keeper catches now have a visible settle/hold phase before distribution. */
    SWOS_Init();take_human_kickoff();swosMatch.ball.owner=0;swosMatch.ball.target=SWOS_NO_OWNER;swosMatch.ball.ownerTicks=0;swosMatch.ball.x=swosMatch.players[0].x;swosMatch.ball.y=swosMatch.players[0].y;
    SWOS_Tick30(0,SWIN_A);assert(swosMatch.ball.owner==0u);
    swosMatch.ball.ownerTicks=8u;SWOS_Tick30(0,SWIN_B);assert(swosMatch.ball.owner==SWOS_NO_OWNER);assert(swosMatch.ball.target<SWOS_TEAM_SIZE);
    SWOS_Init();take_human_kickoff();swosMatch.ball.owner=11u;swosMatch.ball.target=SWOS_NO_OWNER;swosMatch.ball.ownerTicks=36u;swosMatch.ball.x=swosMatch.players[11].x;swosMatch.ball.y=swosMatch.players[11].y;
    SWOS_Tick30(0,0);assert(swosMatch.ball.owner==SWOS_NO_OWNER);assert(swosMatch.ball.target>=SWOS_TEAM_SIZE);

    /* A goal stays on screen before kickoff: net reaction, scorer peel-away, then
     * the conceding side is placed at a stopped kickoff. */
    SWOS_Init();{uint8_t old=swosMatch.score[0];loose_ball(168,65,0,-3,9);SWOS_Tick30(0,0);
        assert(swosMatch.score[0]==(uint8_t)(old+1));assert(swosMatch.restartType==SWOS_RESTART_NONE);assert(swosMatch.goalNetEnd&SWOS_GOAL_SEQUENCE_FLAG);assert(swosMatch.ball.owner==SWOS_NO_OWNER);
        for(unsigned t=0;t<59u;t++){SWOS_Tick30(0,0);assert(swosMatch.restartType==SWOS_RESTART_NONE);assert(swosMatch.goalNetEnd&SWOS_GOAL_SEQUENCE_FLAG);}
        SWOS_Tick30(0,0);assert(!(swosMatch.goalNetEnd&SWOS_GOAL_SEQUENCE_FLAG));assert(swosMatch.restartType==SWOS_RESTART_KICKOFF);assert(swosMatch.restartTeam==1u);assert(swosMatch.ball.owner==20u);
        for(unsigned t=0;t<29u;t++)SWOS_Tick30(0,0);
        SWOS_Tick30(0,0);assert(swosMatch.restartType==SWOS_RESTART_NONE);assert(swosMatch.ball.owner==SWOS_NO_OWNER);assert(swosMatch.ball.target==21u);
    }


    /* Backward input on the shot tick maps SWOS's delayed high-kick gesture to
     * our 30 Hz tick: direction stays forward and the ball receives a lob arc. */
    SWOS_Init();take_human_kickoff();swosMatch.controlled=9;swosMatch.controlLock=20;
    swosMatch.players[9].x=168;swosMatch.players[9].y=240;swosMatch.players[9].dir=SWOS_DIR_UP;
    swosMatch.ball.owner=9;swosMatch.ball.ownerTicks=4;swosMatch.ball.lastTouch=9;
    finish_human_shot(SWIN_UP,SWIN_DOWN);
    assert(swosMatch.ball.vy<0);assert(swosMatch.ball.z>=2);assert(swosMatch.ball.vz>=3);

    /* SWOS aftertouch bends both normal and high kicks. A straight upward human
     * shot must acquire leftward velocity while LEFT is held during the window. */
    SWOS_Init();take_human_kickoff();swosMatch.controlled=9;swosMatch.controlLock=20;
    swosMatch.players[9].x=168;swosMatch.players[9].y=250;swosMatch.players[9].dir=SWOS_DIR_UP;
    swosMatch.ball.owner=9;swosMatch.ball.ownerTicks=4;finish_human_shot(SWIN_UP,SWIN_UP);
    {s8 vx0=swosMatch.ball.vx;for(unsigned t=0;t<4;t++)SWOS_Tick30(SWIN_LEFT,0);assert(swosMatch.ball.vx<vx0);assert(swosMatch.ball.spin<0);}

    /* Pass 17 stages aerial contacts instead of changing ball velocity on the
     * fire tick. Static headers can still be aimed during wind-up. */
    SWOS_Init();take_human_kickoff();
    for(unsigned i=0;i<SWOS_PLAYER_COUNT;i++){swosMatch.players[i].x=(i<11)?50:286;swosMatch.players[i].y=(s16)(90+(i%11)*20);}
    swosMatch.controlled=9;swosMatch.controlLock=20;swosMatch.players[9].x=168;swosMatch.players[9].y=224;swosMatch.players[9].dir=SWOS_DIR_UP;
    loose_ball(168,222,0,0,20);swosMatch.ball.z=5;swosMatch.ball.vz=0;SWOS_Tick30(SWIN_UP,SWIN_A);
    assert(swosMatch.ball.lastTouch==20u);assert(swosMatch.players[9].phase&SWOS_PHASE_HEADER);
    assert((swosMatch.players[9].phase&SWOS_AIR_TYPE_MASK)==SWOS_AIR_STATIC);
    SWOS_Tick30(SWIN_RIGHT,0);assert(swosMatch.ball.lastTouch==20u);
    SWOS_Tick30(SWIN_RIGHT,0);assert(swosMatch.ball.lastTouch==9u);assert(swosMatch.ball.vx>0);

    /* High close balls become jump headers; medium balls several pixels ahead
     * become committed flying headers that actually move into the contact. */
    SWOS_Init();take_human_kickoff();for(unsigned i=0;i<SWOS_PLAYER_COUNT;i++){swosMatch.players[i].x=(i<11)?50:286;swosMatch.players[i].y=100;}
    swosMatch.controlled=9;swosMatch.controlLock=20;swosMatch.players[9].x=168;swosMatch.players[9].y=224;swosMatch.players[9].dir=SWOS_DIR_UP;
    loose_ball(168,222,0,0,20);swosMatch.ball.z=8;SWOS_Tick30(SWIN_UP,SWIN_A);assert((swosMatch.players[9].phase&SWOS_AIR_TYPE_MASK)==SWOS_AIR_JUMP);
    for(unsigned t=0;t<3;t++){SWOS_Tick30(SWIN_UP,0);}assert(swosMatch.ball.lastTouch==9u);

    SWOS_Init();take_human_kickoff();for(unsigned i=0;i<SWOS_PLAYER_COUNT;i++){swosMatch.players[i].x=(i<11)?50:286;swosMatch.players[i].y=100;}
    swosMatch.controlled=9;swosMatch.controlLock=20;swosMatch.players[9].x=160;swosMatch.players[9].y=224;swosMatch.players[9].dir=SWOS_DIR_RIGHT;
    loose_ball(168,224,0,0,20);swosMatch.ball.z=5;SWOS_Tick30(SWIN_RIGHT,SWIN_A);assert((swosMatch.players[9].phase&SWOS_AIR_TYPE_MASK)==SWOS_AIR_FLYING);assert(swosMatch.players[9].vx>0);
    for(unsigned t=0;t<3;t++){SWOS_Tick30(SWIN_RIGHT,0);}assert(swosMatch.ball.lastTouch==9u);

    /* Low aerial balls use the faster volley sequence and shooting/finishing
     * quality rather than heading ability. */
    SWOS_Init();take_human_kickoff();for(unsigned i=0;i<SWOS_PLAYER_COUNT;i++){swosMatch.players[i].x=(i<11)?50:286;swosMatch.players[i].y=100;}
    swosMatch.controlled=9;swosMatch.controlLock=20;swosMatch.players[9].x=168;swosMatch.players[9].y=224;swosMatch.players[9].dir=SWOS_DIR_RIGHT;
    loose_ball(170,224,0,0,20);swosMatch.ball.z=2;SWOS_Tick30(SWIN_RIGHT,SWIN_A);assert((swosMatch.players[9].phase&SWOS_AIR_TYPE_MASK)==SWOS_AIR_VOLLEY);
    SWOS_Tick30(SWIN_RIGHT,0);assert(swosMatch.ball.lastTouch==9u);assert(swosMatch.ball.vx>0);assert(swosMatch.ball.vz>0);

    /* Slow low shots in reach are caught; high/fast shots are parried back into
     * play. This exercises the projected keeper interception path. */
    SWOS_Init();take_human_kickoff();
    for(unsigned i=0;i<SWOS_PLAYER_COUNT;i++){swosMatch.players[i].x=(i<11)?48:287;swosMatch.players[i].y=224;}
    swosMatch.players[11].x=168;swosMatch.players[11].y=78;loose_ball(168,85,0,-4,9);SWOS_Tick30(0,0);
    assert(swosMatch.ball.owner==11u);assert(swosMatch.keeperAction[1]!=0u);
    loose_ball(168,85,1,-7,9);swosMatch.ball.z=6;swosMatch.ball.vz=0;swosMatch.players[11].x=168;swosMatch.players[11].y=78;swosMatch.keeperAction[1]=0;swosMatch.keeperTimer[1]=0;SWOS_Tick30(0,0);
    assert(swosMatch.ball.owner==SWOS_NO_OWNER);assert(swosMatch.ball.lastTouch==11u);assert(swosMatch.ball.vy>0);

    /* Pass 20: a central one-on-one makes the goalkeeper leave his line, but a
     * nearby covering defender suppresses the rush. */
    SWOS_Init();take_human_kickoff();
    for(unsigned i=0;i<SWOS_PLAYER_COUNT;i++){swosMatch.players[i].x=(i<11)?50:286;swosMatch.players[i].y=224;swosMatch.players[i].vx=swosMatch.players[i].vy=0;}
    swosMatch.players[11].x=168;swosMatch.players[11].y=73;swosMatch.players[9].x=168;swosMatch.players[9].y=101;
    swosMatch.ball.owner=9u;swosMatch.ball.ownerTicks=3u;swosMatch.ball.x=168;swosMatch.ball.y=101;swosMatch.controlled=9u;swosMatch.controlLock=20u;
    {s16 ky=swosMatch.players[11].y;SWOS_Tick30(0,0);assert(swosMatch.keeperAction[1]==4u);assert(swosMatch.players[11].y>ky);}
    swosMatch.cameraX=78;swosMatch.cameraY=36;SWOS_Draw();write_ppm("swos_pass20_keeper_rush.ppm");
    swosMatch.players[11].x=168;swosMatch.players[11].y=73;swosMatch.players[12].x=168;swosMatch.players[12].y=105;swosMatch.keeperAction[1]=0;swosMatch.keeperTimer[1]=0;
    SWOS_Tick30(0,0);assert(swosMatch.keeperAction[1]!=4u);

    /* The keeper now walks to an attainable projected crossing point and only
     * dives when normal movement cannot get there in the remaining ball time. */
    SWOS_Init();take_human_kickoff();
    for(unsigned i=0;i<SWOS_PLAYER_COUNT;i++){swosMatch.players[i].x=(i<11)?50:286;swosMatch.players[i].y=224;}
    swosMatch.players[11].x=168;swosMatch.players[11].y=73;loose_ball(174,99,0,-5,9);SWOS_Tick30(0,0);
    assert(swosMatch.keeperAction[1]==0u);assert(swosMatch.players[11].x>168);
    swosMatch.players[11].x=168;swosMatch.players[11].y=73;swosMatch.keeperAction[1]=0;swosMatch.keeperTimer[1]=0;loose_ball(180,99,0,-5,9);SWOS_Tick30(0,0);
    assert(swosMatch.keeperAction[1]==1u);assert(swosMatch.players[11].vx>0);
    swosMatch.players[11].x=168;swosMatch.players[11].y=73;swosMatch.keeperAction[1]=0;swosMatch.keeperTimer[1]=0;loose_ball(180,99,0,-5,9);swosMatch.ball.z=10;swosMatch.ball.vz=1;SWOS_Tick30(0,0);
    assert(swosMatch.keeperAction[1]==2u);

    /* Slow loose balls inside the box are attacked and smothered; the exact same
     * proximity outside the box is not converted into goalkeeper-hand possession. */
    SWOS_Init();take_human_kickoff();
    for(unsigned i=0;i<SWOS_PLAYER_COUNT;i++){swosMatch.players[i].x=(i<11)?50:286;swosMatch.players[i].y=224;}
    swosMatch.players[11].x=168;swosMatch.players[11].y=78;loose_ball(168,95,0,0,9);
    for(unsigned t=0;t<10u&&swosMatch.ball.owner==SWOS_NO_OWNER;t++)SWOS_Tick30(0,0);
    assert(swosMatch.ball.owner==11u);assert(swosMatch.keeperAction[1]==5u);
    swosMatch.cameraX=78;swosMatch.cameraY=36;SWOS_Draw();write_ppm("swos_pass20_keeper_smother.ppm");
    SWOS_Init();take_human_kickoff();
    for(unsigned i=0;i<SWOS_PLAYER_COUNT;i++){swosMatch.players[i].x=(i<11)?50:286;swosMatch.players[i].y=224;}
    swosMatch.players[11].x=168;swosMatch.players[11].y=120;loose_ball(168,120,0,0,9);SWOS_Tick30(0,0);
    assert(swosMatch.ball.owner==SWOS_NO_OWNER);

    /* Catch recovery is a real input lock. A distribution press during the catch
     * animation cannot make the ball disappear from the keeper's hands. */
    SWOS_Init();take_human_kickoff();swosMatch.ball.owner=0u;swosMatch.ball.ownerTicks=8u;swosMatch.ball.x=swosMatch.players[0].x;swosMatch.ball.y=swosMatch.players[0].y;
    swosMatch.keeperAction[0]=3u;swosMatch.keeperTimer[0]=4u;SWOS_Tick30(SWIN_RIGHT,SWIN_B);
    assert(swosMatch.ball.owner==0u);assert(swosMatch.players[0].vx==0&&swosMatch.players[0].vy==0);

    /* CPU distribution is contextual: pressure forces a longer elevated release,
     * while an unpressured keeper prefers the safer short outlet. */
    SWOS_Init();take_human_kickoff();for(unsigned i=1;i<SWOS_TEAM_SIZE;i++){swosMatch.players[i].x=50;swosMatch.players[i].y=250;}
    swosMatch.ball.owner=11u;swosMatch.ball.ownerTicks=36u;swosMatch.ball.x=swosMatch.players[11].x;swosMatch.ball.y=swosMatch.players[11].y;SWOS_Tick30(0,0);
    assert(swosMatch.ball.owner==SWOS_NO_OWNER);assert(swosMatch.ball.z==0);
    SWOS_Init();take_human_kickoff();for(unsigned i=1;i<SWOS_TEAM_SIZE;i++){swosMatch.players[i].x=50;swosMatch.players[i].y=250;}
    swosMatch.players[9].x=(s16)(swosMatch.players[11].x+8);swosMatch.players[9].y=swosMatch.players[11].y;
    swosMatch.ball.owner=11u;swosMatch.ball.ownerTicks=36u;swosMatch.ball.x=swosMatch.players[11].x;swosMatch.ball.y=swosMatch.players[11].y;SWOS_Tick30(0,0);
    assert(swosMatch.ball.owner==SWOS_NO_OWNER);assert(swosMatch.ball.z>=2);

    /* A named CPU pass receiver reacts immediately to the projected ball lane. */
    SWOS_Init();take_human_kickoff();loose_ball(168,224,3,0,12);swosMatch.ball.target=13u;
    swosMatch.players[13].x=150;swosMatch.players[13].y=224;{s16 x=swosMatch.players[13].x;SWOS_Tick30(0,0);assert(swosMatch.players[13].x>x);}

    /* A failed close tackle becomes a stopped free kick. The same foul inside
     * the defender's penalty area becomes a penalty, matching SWOS's location
     * test rather than silently ignoring the bad tackle. */
    SWOS_Init();take_human_kickoff();
    for(unsigned i=0;i<SWOS_PLAYER_COUNT;i++){swosMatch.players[i].x=(i<11)?48:287;swosMatch.players[i].y=180;swosMatch.players[i].state=SWOS_PSTATE_NORMAL;swosMatch.players[i].timer=0;}
    swosMatch.controlled=9;swosMatch.controlLock=20;swosMatch.players[9].x=168;swosMatch.players[9].y=223;swosMatch.players[9].dir=SWOS_DIR_UP;
    swosMatch.players[20].x=168;swosMatch.players[20].y=220;swosMatch.players[20].dir=SWOS_DIR_DOWN;swosMatch.ball.owner=20;swosMatch.ball.ownerTicks=3;swosMatch.tick=2;
    SWOS_Tick30(SWIN_UP,SWIN_A);assert(swosMatch.restartType==SWOS_RESTART_FREEKICK);assert(swosMatch.restartTeam==1u);assert(swosMatch.fouls[0]==1u);

    /* Dangerous free kicks now put active defenders between the ball and goal. */
    {unsigned wall=0;for(unsigned i=1;i<SWOS_TEAM_SIZE;i++)if(swosMatch.players[i].y==swosMatch.restartY+24&&swosMatch.players[i].x>=150&&swosMatch.players[i].x<=186)wall++;assert(wall>=2);}
    assert(swosMatch.cardType==SWOS_CARD_YELLOW);assert(swosMatch.cardPlayer==9u);assert(swosMatch.players[9].flags&SWOS_PLAYER_YELLOW);

    /* Pass 21 card gate: not every foul produces a card. At a late gate phase
     * the same committed foul still yields the restart but no ceremony. */
    SWOS_Init();take_human_kickoff();
    for(unsigned i=0;i<SWOS_PLAYER_COUNT;i++){swosMatch.players[i].x=(i<11)?48:287;swosMatch.players[i].y=180;swosMatch.players[i].state=SWOS_PSTATE_NORMAL;swosMatch.players[i].timer=0;}
    swosMatch.controlled=9;swosMatch.controlLock=20;swosMatch.players[9].x=168;swosMatch.players[9].y=223;swosMatch.players[9].dir=SWOS_DIR_UP;
    swosMatch.players[20].x=168;swosMatch.players[20].y=220;swosMatch.players[20].dir=SWOS_DIR_DOWN;swosMatch.ball.owner=20;swosMatch.ball.ownerTicks=3;swosMatch.tick=20;
    SWOS_Tick30(SWIN_UP,SWIN_A);assert(swosMatch.restartType==SWOS_RESTART_FREEKICK);assert(swosMatch.fouls[0]==1u);assert(swosMatch.cardType==SWOS_CARD_NONE);

    SWOS_Init();take_human_kickoff();
    for(unsigned i=0;i<SWOS_PLAYER_COUNT;i++){swosMatch.players[i].x=(i<11)?48:287;swosMatch.players[i].y=180;swosMatch.players[i].state=SWOS_PSTATE_NORMAL;swosMatch.players[i].timer=0;}
    swosMatch.controlled=9;swosMatch.controlLock=20;swosMatch.players[9].x=168;swosMatch.players[9].y=353;swosMatch.players[9].dir=SWOS_DIR_UP;
    swosMatch.players[20].x=168;swosMatch.players[20].y=350;swosMatch.players[20].dir=SWOS_DIR_DOWN;swosMatch.ball.owner=20;swosMatch.ball.ownerTicks=3;swosMatch.tick=2;
    SWOS_Tick30(SWIN_UP,SWIN_A);assert(swosMatch.restartType==SWOS_RESTART_PENALTY);assert(swosMatch.restartTeam==1u);assert(swosMatch.restartPlayer==20u);
    assert(swosMatch.restartX==168&&swosMatch.restartY==360);SWOS_Tick30(0,0);assert(swosMatch.ball.x==168&&swosMatch.ball.y==360);
    /* Everyone except taker/keeper is held outside the area. Against a CPU
     * penalty, the human keeper can shade left/right before the kick. */
    for(unsigned i=0;i<SWOS_PLAYER_COUNT;i++)if(i!=swosMatch.restartPlayer&&i!=0u&&!(swosMatch.players[i].flags&SWOS_PLAYER_SENTOFF)){assert(swosMatch.players[i].y<341);}
    swosMatch.cardType=SWOS_CARD_NONE;swosMatch.refereeState=SWOS_REF_OFF;swosMatch.pendingSubPlayer=SWOS_NO_OWNER;
    {s16 kx=swosMatch.players[0].x;SWOS_Tick30(SWIN_LEFT,0);assert(swosMatch.players[0].x<kx);}

    /* SWOS bookkeeping parity: a second yellow becomes a sending-off and the
     * player is removed only after the card ceremony. The status survives goals. */
    SWOS_Init();take_human_kickoff();
    for(unsigned i=0;i<SWOS_PLAYER_COUNT;i++){swosMatch.players[i].x=(i<11)?48:287;swosMatch.players[i].y=180;swosMatch.players[i].state=SWOS_PSTATE_NORMAL;swosMatch.players[i].timer=0;}
    swosMatch.controlled=9;swosMatch.controlLock=20;swosMatch.players[9].x=168;swosMatch.players[9].y=223;swosMatch.players[9].dir=SWOS_DIR_UP;
    swosMatch.players[20].x=168;swosMatch.players[20].y=220;swosMatch.players[20].dir=SWOS_DIR_DOWN;swosMatch.ball.owner=20;swosMatch.ball.ownerTicks=3;swosMatch.tick=2;
    SWOS_Tick30(SWIN_UP,SWIN_A);assert(swosMatch.cardType==SWOS_CARD_YELLOW);assert(swosMatch.bookings[0]==1u);
    assert(swosMatch.refereeState==SWOS_REF_INCOMING);
    {u8 sawWaiting=0u,sawAbout=0u;for(unsigned t=0;t<120u&&swosMatch.refereeState!=SWOS_REF_BOOKING;t++){SWOS_Tick30(0,0);if(swosMatch.refereeState==SWOS_REF_WAITING_PLAYER)sawWaiting=1u;if(swosMatch.refereeState==SWOS_REF_ABOUT_TO_BOOK)sawAbout=1u;}assert(sawWaiting);assert(sawAbout);}
    assert(swosMatch.refereeState==SWOS_REF_BOOKING);SWOS_Draw();write_ppm("swos_pass13_referee.ppm");finish_card();
    assert(!(swosMatch.players[9].flags&SWOS_PLAYER_SENTOFF));
    swosMatch.restartType=SWOS_RESTART_NONE;swosMatch.players[9].x=168;swosMatch.players[9].y=223;swosMatch.players[9].dir=SWOS_DIR_UP;swosMatch.players[9].state=SWOS_PSTATE_NORMAL;swosMatch.players[9].timer=0;
    swosMatch.players[20].x=168;swosMatch.players[20].y=220;swosMatch.players[20].dir=SWOS_DIR_DOWN;swosMatch.players[20].state=SWOS_PSTATE_NORMAL;swosMatch.ball.owner=20;swosMatch.ball.ownerTicks=3;swosMatch.tick=2;swosMatch.controlled=9;swosMatch.controlLock=20;
    SWOS_Tick30(SWIN_UP,SWIN_A);assert(swosMatch.cardType==SWOS_CARD_SECOND_YELLOW);assert(swosMatch.bookings[0]==0u);assert(swosMatch.sendingsOff[0]==1u);
    finish_card();
    assert(swosMatch.players[9].flags&SWOS_PLAYER_SENTOFF);assert(swosMatch.players[9].x==-20);
    SWOS_ResetKickoff(0);assert(swosMatch.restartPlayer!=9u);assert(!(swosMatch.players[swosMatch.restartPlayer].flags&SWOS_PLAYER_SENTOFF));assert(swosMatch.players[9].flags&SWOS_PLAYER_SENTOFF);

    /* A direct red is rarer than a yellow but uses the same delayed removal path. */
    SWOS_Init();take_human_kickoff();
    for(unsigned i=0;i<SWOS_PLAYER_COUNT;i++){swosMatch.players[i].x=(i<11)?48:287;swosMatch.players[i].y=180;swosMatch.players[i].state=SWOS_PSTATE_NORMAL;swosMatch.players[i].timer=0;}
    swosMatch.controlled=9;swosMatch.controlLock=20;swosMatch.players[9].x=168;swosMatch.players[9].y=223;swosMatch.players[9].dir=SWOS_DIR_UP;swosMatch.players[20].x=168;swosMatch.players[20].y=220;swosMatch.players[20].dir=SWOS_DIR_DOWN;swosMatch.ball.owner=20;swosMatch.ball.ownerTicks=3;swosMatch.tick=14;
    SWOS_Tick30(SWIN_UP,SWIN_A);assert(swosMatch.cardType==SWOS_CARD_RED);assert(swosMatch.sendingsOff[0]==1u);

    /* Player attributes are gameplay inputs, not display-only metadata. A top
     * striker produces a faster shot than a low-shooting defender from the same
     * position and direction. */
    {s16 slow,fast;
     SWOS_Init();take_human_kickoff();swosMatch.controlled=1;swosMatch.controlLock=20;swosMatch.players[1].x=168;swosMatch.players[1].y=240;swosMatch.players[1].dir=SWOS_DIR_UP;swosMatch.ball.owner=1;swosMatch.ball.ownerTicks=4;finish_human_shot(SWIN_UP,SWIN_UP);slow=-swosMatch.ball.vy;
     SWOS_Init();take_human_kickoff();swosMatch.controlled=9;swosMatch.controlLock=20;swosMatch.players[9].x=168;swosMatch.players[9].y=240;swosMatch.players[9].dir=SWOS_DIR_UP;swosMatch.ball.owner=9;swosMatch.ball.ownerTicks=4;finish_human_shot(SWIN_UP,SWIN_UP);fast=-swosMatch.ball.vy;assert(fast>slow);}

    /* Legal tackles run the injury test too. A high-tackling defender wins this
     * challenge cleanly, but the opponent can still be hurt without a foul. */
    SWOS_Init();take_human_kickoff();isolate_pair(2,20);swosMatch.tick=13;swosMatch.ball.owner=20;swosMatch.ball.ownerTicks=2;swosMatch.ball.x=168;swosMatch.ball.y=218;
    SWOS_Tick30(SWIN_UP,SWIN_A);assert(swosMatch.restartType==SWOS_RESTART_NONE);assert(swosMatch.ball.owner==SWOS_NO_OWNER);assert(swosMatch.players[20].flags&SWOS_PLAYER_INJURED);assert(swosMatch.players[20].phase&SWOS_PHASE_DOWN);

    /* Pass 21: tackle injury follows the original probability/severity model.
     * Injury is a long down/rolling reaction, not an automatic substitution.
     * The player returns to play but remains marked as previously injured, which
     * makes a later tackle injury more likely just like original SWOS. */
    SWOS_Init();take_human_kickoff();isolate_pair(9,20);swosMatch.tick=8;swosMatch.ball.owner=20;swosMatch.ball.ownerTicks=2;swosMatch.ball.x=168;swosMatch.ball.y=218;
    SWOS_Tick30(SWIN_UP,SWIN_A);assert(swosMatch.restartType==SWOS_RESTART_FREEKICK);assert(swosMatch.players[20].flags&SWOS_PLAYER_INJURED);assert(swosMatch.pendingSubPlayer==SWOS_NO_OWNER);
    assert(swosMatch.players[20].state==SWOS_PSTATE_RECOVER);assert(swosMatch.players[20].phase&SWOS_PHASE_DOWN);
    {unsigned rem=((unsigned)swosMatch.players[20].timer<<6)|(swosMatch.players[20].phase&SWOS_INJURY_COUNT_MASK);assert(rem>=65u&&rem<=108u);}
    assert(swosMatch.substitutions[1]==0u);assert((swosMatch.rosterIdentityPacked[10]&0x0fu)==9u);
    SWOS_Draw();write_ppm("swos_pass21_injury.ppm");
    finish_card();
    for(unsigned t=0;t<160u&&(swosMatch.players[20].phase&SWOS_PHASE_DOWN);t++)SWOS_Tick30(0,0);
    assert(!(swosMatch.players[20].phase&SWOS_PHASE_DOWN));assert(swosMatch.players[20].state==SWOS_PSTATE_NORMAL);
    assert(swosMatch.players[20].flags&SWOS_PLAYER_INJURED);assert(swosMatch.substitutions[1]==0u);


    /* Pass 18: a moving receiver is led into space instead of receiving every
     * pass at his current coordinate. With the target moving right, a nominally
     * vertical pass acquires a positive X component. */
    SWOS_Init();take_human_kickoff();
    for(unsigned i=0;i<SWOS_PLAYER_COUNT;i++){swosMatch.players[i].x=(i<11)?52:286;swosMatch.players[i].y=(s16)(90+(i%11)*18);swosMatch.players[i].vx=swosMatch.players[i].vy=0;}
    swosMatch.controlled=9;swosMatch.controlLock=20;swosMatch.players[9].x=168;swosMatch.players[9].y=270;swosMatch.players[9].dir=SWOS_DIR_UP;
    swosMatch.players[10].x=168;swosMatch.players[10].y=210;swosMatch.players[10].vx=1;swosMatch.players[10].vy=0;
    swosMatch.ball.owner=9;swosMatch.ball.ownerTicks=8;swosMatch.ball.lastTouch=9;SWOS_Tick30(SWIN_UP,SWIN_B);
    assert(swosMatch.ball.owner==SWOS_NO_OWNER);assert(swosMatch.ball.target==10u);assert(swosMatch.ball.vx>0);assert(swosMatch.ball.vy<0);
    for(unsigned t=0;t<3u;t++){SWOS_Tick30(0,0);}
    SWOS_Draw();write_ppm("swos_pass18_lead_pass.ppm");

    /* Goal-directed diagonal shots use the actual post/goal geometry instead of
     * an old 45-degree vector. From the middle of the pitch the forward component
     * must dominate the sideways component. */
    SWOS_Init();take_human_kickoff();swosMatch.controlled=9;swosMatch.controlLock=20;
    swosMatch.players[9].x=168;swosMatch.players[9].y=260;swosMatch.players[9].dir=SWOS_DIR_UP;swosMatch.ball.owner=9;swosMatch.ball.ownerTicks=5;
    finish_human_shot((SWIN_UP|SWIN_RIGHT),(SWIN_UP|SWIN_RIGHT));
    assert(swosMatch.ball.vx>0&&swosMatch.ball.vy<0);assert(abs(swosMatch.ball.vy)>abs(swosMatch.ball.vx));

    /* The delayed backward gesture is now a true chip: higher vertical launch
     * and lower horizontal pace than the same player's ordinary strike. */
    {s8 normalVy,lobVy,lobVz;
     SWOS_Init();take_human_kickoff();swosMatch.controlled=9;swosMatch.controlLock=20;swosMatch.players[9].x=168;swosMatch.players[9].y=250;swosMatch.players[9].dir=SWOS_DIR_UP;swosMatch.ball.owner=9;swosMatch.ball.ownerTicks=5;finish_human_shot(SWIN_UP,SWIN_UP);normalVy=swosMatch.ball.vy;
     SWOS_Init();take_human_kickoff();swosMatch.controlled=9;swosMatch.controlLock=20;swosMatch.players[9].x=168;swosMatch.players[9].y=250;swosMatch.players[9].dir=SWOS_DIR_UP;swosMatch.ball.owner=9;swosMatch.ball.ownerTicks=5;finish_human_shot(SWIN_UP,SWIN_DOWN);lobVy=swosMatch.ball.vy;lobVz=swosMatch.ball.vz;
     assert(abs(lobVy)<abs(normalVy));assert(lobVz>=4);}

    /* Friction preserves the kick's angle approximately. The Pass-17 component-
     * by-component decay changed a 2:7 lane into 1:6 at the first slowdown. */
    SWOS_Init();for(unsigned i=0;i<SWOS_PLAYER_COUNT;i++){swosMatch.players[i].x=(i<11)?45:290;swosMatch.players[i].y=100;}
    loose_ball(168,300,2,-7,20);swosMatch.ball.spinTicks=0;for(unsigned t=0;t<10u;t++)SWOS_Tick30(0,0);
    assert(swosMatch.ball.vx==2);assert(swosMatch.ball.vy==-6);

    /* Original CPU pass error table: a low-rated passer can botch a lane while
     * elite passers never use the rookie-error branch. Tick 0 selects a failing
     * roll for the skill-4 threshold. */
    SWOS_Init();take_human_kickoff();swosMatch.restartType=SWOS_RESTART_NONE;
    swosMatch.players[16].x=168;swosMatch.players[16].y=220;swosMatch.players[16].dir=SWOS_DIR_DOWN;swosMatch.ball.owner=16;swosMatch.ball.ownerTicks=6;swosMatch.tick=1;
    {u8 intended=20;swosMatch.players[intended].x=168;swosMatch.players[intended].y=280;
     /* Force the ordinary target chooser to have a clear forward teammate and
      * put a blue defender close enough to make the CPU release the ball. */
     for(unsigned i=12;i<22;i++)if(i!=16&&i!=intended){swosMatch.players[i].x=280;swosMatch.players[i].y=120;}
     swosMatch.players[9].x=170;swosMatch.players[9].y=220;
     /* Owner 16 has pass=6, so the original botch table is zero. */
     SWOS_Tick30(0,0);assert(swosMatch.ball.owner==SWOS_NO_OWNER);assert(swosMatch.ball.target!=SWOS_NO_OWNER);}
    SWOS_Init();take_human_kickoff();swosMatch.restartType=SWOS_RESTART_NONE;
    swosMatch.players[13].x=168;swosMatch.players[13].y=220;swosMatch.players[13].dir=SWOS_DIR_DOWN;swosMatch.ball.owner=13;swosMatch.ball.ownerTicks=8;swosMatch.tick=0;
    {u8 intended=20;swosMatch.players[intended].x=168;swosMatch.players[intended].y=280;
     for(unsigned i=12;i<22;i++)if(i!=13&&i!=intended){swosMatch.players[i].x=280;swosMatch.players[i].y=120;}
     swosMatch.players[9].x=170;swosMatch.players[9].y=220;
     /* Owner 13 has pass=4. The failed-pass window now misses laterally rather
      * than deleting the receiver lock; the intended teammate can still react. */
     SWOS_Tick30(0,0);assert(swosMatch.ball.owner==SWOS_NO_OWNER);assert(swosMatch.ball.target==intended);assert(swosMatch.ball.vx!=0);}

    /* Goal frame collision: a ball clipping a post rebounds into play instead of
     * being awarded as a goal. A clean central ball still scores. */
    SWOS_Init();{u8 old=swosMatch.score[0];loose_ball(152,66,0,-4,9);SWOS_Tick30(0,0);assert(swosMatch.score[0]==old);assert(swosMatch.restartType==SWOS_RESTART_NONE);assert(swosMatch.ball.vy>0);}
    SWOS_Init();{u8 old=swosMatch.score[0];loose_ball(168,66,0,-4,9);SWOS_Tick30(0,0);assert(swosMatch.score[0]==(u8)(old+1u));}
    SWOS_Init();{u8 old=swosMatch.score[0];loose_ball(168,66,0,-4,9);swosMatch.ball.z=8;SWOS_Tick30(0,0);assert(swosMatch.score[0]==old);assert(swosMatch.ball.vy>0);}

    /* SWOS does not end a period the instant the display reaches 45/90. It holds
     * the boundary while the ball is in a penalty area / active attacking phase,
     * then ends once the situation is neutral. */
    SWOS_Init();take_human_kickoff();loose_ball(168,100,0,0,9);swosMatch.seconds=(u16)(SWOS_HALF_SECONDS-1u);swosMatch.subTick=29u;SWOS_Tick30(0,0);
    assert(swosMatch.seconds==SWOS_HALF_SECONDS);assert(swosMatch.matchPhase==SWOS_MATCH_PLAY);assert(swosMatch.periodOverTicks>0u);
    loose_ball(168,224,0,0,9);SWOS_Tick30(0,0);
    assert(swosMatch.matchPhase==SWOS_MATCH_HALFTIME);assert(swosMatch.ball.owner==SWOS_NO_OWNER);assert(swosMatch.half==0u);
    SWOS_Tick30(0,SWIN_A);assert(swosMatch.matchPhase==SWOS_MATCH_PLAY);assert(swosMatch.period==1u);assert(swosMatch.half==1u);assert(swosMatch.restartType==SWOS_RESTART_KICKOFF);assert(swosMatch.restartTeam==1u);
    assert(swosMatch.players[0].y<100&&swosMatch.players[11].y>340);
    swosMatch.restartType=SWOS_RESTART_NONE;{u8 old=swosMatch.score[1];loose_ball(168,65,0,-3,20);SWOS_Tick30(0,0);assert(swosMatch.score[1]==(uint8_t)(old+1u));}
    loose_ball(168,224,0,0,20);swosMatch.seconds=(u16)(SWOS_HALF_SECONDS*2u-1u);swosMatch.subTick=29u;SWOS_Tick30(0,0);assert(swosMatch.matchPhase==SWOS_MATCH_FULLTIME);
    {s16 x=swosMatch.players[1].x,y=swosMatch.players[1].y;for(unsigned t=0;t<20;t++)SWOS_Tick30(SWIN_DOWN,SWIN_A);assert(swosMatch.players[1].x==x&&swosMatch.players[1].y==y);}

    /* A tied knockout match continues through two 15-minute extra-time periods,
     * swaps ends at 105, then enters alternating penalties at 120. */
    SWOS_Init();take_human_kickoff();swosMatch.period=1u;swosMatch.half=1u;swosMatch.score[0]=swosMatch.score[1]=0u;
    loose_ball(168,224,0,0,20);swosMatch.seconds=(u16)(SWOS_HALF_SECONDS*2u-1u);swosMatch.subTick=29u;SWOS_Tick30(0,0);
    assert(swosMatch.matchPhase==SWOS_MATCH_EXTRA_TIME);SWOS_Tick30(0,SWIN_A);
    assert(swosMatch.matchPhase==SWOS_MATCH_PLAY&&swosMatch.period==2u&&swosMatch.half==0u&&swosMatch.restartType==SWOS_RESTART_KICKOFF);
    loose_ball(168,224,0,0,9);swosMatch.seconds=(u16)(SWOS_HALF_SECONDS*2u+SWOS_EXTRA_HALF_SECONDS-1u);swosMatch.subTick=29u;SWOS_Tick30(0,0);
    assert(swosMatch.matchPhase==SWOS_MATCH_EXTRA_HALFTIME);SWOS_Tick30(0,SWIN_A);
    assert(swosMatch.matchPhase==SWOS_MATCH_PLAY&&swosMatch.period==3u&&swosMatch.half==1u);
    loose_ball(168,224,0,0,20);swosMatch.seconds=(u16)(SWOS_HALF_SECONDS*2u+SWOS_EXTRA_HALF_SECONDS*2u-1u);swosMatch.subTick=29u;SWOS_Tick30(0,0);
    assert(swosMatch.matchPhase==SWOS_MATCH_PENALTIES);assert(swosMatch.restartType==SWOS_RESTART_PENALTY);assert(swosMatch.penaltyTeam==0u);assert(swosMatch.penaltyAttempts[0]==0u);
    for(unsigned t=0;t<17u;t++){SWOS_Tick30(0,0);}SWOS_Tick30(SWIN_UP,SWIN_A);assert(swosMatch.penaltyLive&&swosMatch.restartType==SWOS_RESTART_NONE);
    swosMatch.ball.x=168;swosMatch.ball.y=65;swosMatch.ball.vx=0;swosMatch.ball.vy=-3;swosMatch.ball.z=swosMatch.ball.vz=0;SWOS_Tick30(0,0);
    assert(swosMatch.penaltyGoals[0]==1u&&swosMatch.penaltyAttempts[0]==1u);assert(swosMatch.penaltyTeam==1u&&swosMatch.restartType==SWOS_RESTART_PENALTY);assert(swosMatch.restartY==88); /* same physical goal */
    /* Force a fifth-kick miss in a state where it mathematically ends the contest. */
    swosMatch.penaltyAttempts[0]=5u;swosMatch.penaltyGoals[0]=4u;swosMatch.penaltyAttempts[1]=4u;swosMatch.penaltyGoals[1]=2u;swosMatch.penaltyTeam=1u;
    swosMatch.restartType=SWOS_RESTART_NONE;swosMatch.penaltyLive=1u;loose_ball(41,224,-3,0,20);swosMatch.penaltyLive=1u;SWOS_Tick30(0,0);
    assert(swosMatch.matchPhase==SWOS_MATCH_FULLTIME);assert(swosMatch.penaltyAttempts[1]==5u&&swosMatch.penaltyGoals[1]==2u);

    /* Render a compact Pass-10 animation regression showing the newly imported
     * original tackled / injured-down / three-stage header frame banks. */
    SWOS_Init();take_human_kickoff();swosMatch.restartType=SWOS_RESTART_NONE;swosMatch.ball.owner=SWOS_NO_OWNER;swosMatch.ball.x=168;swosMatch.ball.y=218;swosMatch.ball.z=5;
    swosMatch.players[7].x=148;swosMatch.players[7].y=222;swosMatch.players[7].dir=SWOS_DIR_RIGHT;swosMatch.players[7].state=SWOS_PSTATE_RECOVER;swosMatch.players[7].timer=3;swosMatch.players[7].phase=(u8)((swosMatch.players[7].phase&SWOS_PHASE_COUNT)|SWOS_PHASE_DOWN);
    swosMatch.players[8].x=160;swosMatch.players[8].y=222;swosMatch.players[8].dir=SWOS_DIR_LEFT;swosMatch.players[8].flags|=SWOS_PLAYER_INJURED;swosMatch.players[8].state=SWOS_PSTATE_RECOVER;swosMatch.players[8].timer=2;swosMatch.players[8].phase=(u8)((swosMatch.players[8].phase&SWOS_PHASE_COUNT)|SWOS_PHASE_DOWN);
    swosMatch.players[9].x=176;swosMatch.players[9].y=222;swosMatch.players[9].dir=SWOS_DIR_UP;swosMatch.players[9].state=SWOS_PSTATE_RECOVER;swosMatch.players[9].timer=2;swosMatch.players[9].phase=(u8)((swosMatch.players[9].phase&SWOS_PHASE_COUNT)|SWOS_PHASE_HEADER);
    swosMatch.cameraX=(s16)((168*3)/4-SWOS_VIEW_W/2);swosMatch.cameraY=(s16)((224*3)/4-SWOS_VIEW_H/2);SWOS_Draw();write_ppm("swos_pass11_animation.ppm");

    /* Match statistics are live state. Possession counts on controlled ticks and
     * Select cycles the two compact stat pages without pausing the match. */
    SWOS_Init();take_human_kickoff();swosMatch.controlled=9;swosMatch.controlLock=20;swosMatch.ball.owner=9;swosMatch.ball.ownerTicks=4;
    {u16 p0=swosMatch.possessionTicks[0];SWOS_Tick30(0,0);assert(swosMatch.possessionTicks[0]==(u16)(p0+1u));}
    assert(swosMatch.showStats==0u);SWOS_Tick30(0,SWIN_SELECT);assert(swosMatch.showStats==1u);SWOS_Tick30(0,SWIN_SELECT);assert(swosMatch.showStats==2u);SWOS_Tick30(0,SWIN_SELECT);assert(swosMatch.showStats==3u);SWOS_Tick30(0,SWIN_SELECT);assert(swosMatch.showStats==0u);

    /* Compact integer ball physics now preserves momentum much longer on grass
     * and uses the normal-pitch SWOS bounce ratios instead of Pass-9's generic
     * six-tick decay. Keep all players far away so acquisition cannot mask it. */
    SWOS_Init();take_human_kickoff();for(unsigned i=0;i<SWOS_PLAYER_COUNT;i++){swosMatch.players[i].x=(i<11)?48:287;swosMatch.players[i].y=(i&1)?90:360;}
    loose_ball(168,224,8,0,9);for(unsigned t=0;t<9u;t++)SWOS_Tick30(0,0);assert(swosMatch.ball.vx==8);SWOS_Tick30(0,0);assert(swosMatch.ball.vx==7);
    loose_ball(168,224,8,0,9);swosMatch.ball.z=1;swosMatch.ball.vz=-4;SWOS_Tick30(0,0);assert(swosMatch.ball.vx==6);assert(swosMatch.ball.vz==3);

    /* Pass 23: all seven original pitch types use their SWOS Amiga-mode ground
     * influence and loss/256 bounce factors. Frozen is livelier/slower to stop;
     * wet/muddy pitches decelerate and kill rebounds sooner. */
    assert(SWOS_GetPitchType()==SWOS_PITCH_NORMAL);
    SWOS_SetPitchType(SWOS_PITCH_FROZEN);assert(SWOS_GetPitchType()==SWOS_PITCH_FROZEN);
    loose_ball(168,224,8,0,9);swosMatch.ball.z=1;swosMatch.ball.vz=-4;SWOS_Tick30(0,0);assert(swosMatch.ball.vx==7);assert(swosMatch.ball.vz==3);
    SWOS_SetPitchType(SWOS_PITCH_MUDDY);loose_ball(168,224,8,0,9);swosMatch.ball.z=1;swosMatch.ball.vz=-4;SWOS_Tick30(0,0);assert(swosMatch.ball.vx==6);assert(swosMatch.ball.vz==2);
    SWOS_SetPitchType(SWOS_PITCH_WET);loose_ball(168,224,8,0,9);for(unsigned t=0;t<8u;t++)SWOS_Tick30(0,0);assert(swosMatch.ball.vx==7);
    SWOS_SetPitchType(SWOS_PITCH_FROZEN);loose_ball(168,224,8,0,9);for(unsigned t=0;t<8u;t++)SWOS_Tick30(0,0);assert(swosMatch.ball.vx==8);

    /* CPU possession now selects an open progressive receiver under pressure,
     * instead of only passing along its current facing direction. */
    SWOS_Init();take_human_kickoff();
    for(unsigned i=0;i<SWOS_PLAYER_COUNT;i++){swosMatch.players[i].x=(i<11)?48:286;swosMatch.players[i].y=90;}
    for(unsigned i=12;i<22;i++)if(i!=17u&&i!=20u)swosMatch.players[i].flags|=SWOS_PLAYER_SENTOFF;
    swosMatch.players[17].x=168;swosMatch.players[17].y=220;swosMatch.players[17].dir=SWOS_DIR_DOWN;
    swosMatch.players[20].x=166;swosMatch.players[20].y=282;swosMatch.players[20].vx=0;swosMatch.players[20].vy=1;
    swosMatch.players[2].x=170;swosMatch.players[2].y=221;swosMatch.controlled=2;swosMatch.controlLock=20;
    swosMatch.ball.owner=17;swosMatch.ball.ownerTicks=8;swosMatch.ball.x=168;swosMatch.ball.y=220;swosMatch.ball.target=SWOS_NO_OWNER;
    SWOS_Tick30(0,0);assert(swosMatch.ball.owner==SWOS_NO_OWNER);assert(swosMatch.ball.target==20u);assert(swosMatch.ball.vy>0);

    /* Normal camera remains smooth once play is live, but Pass 15 permits
     * bounded 2/3-pixel catch-up when the ball gets well ahead. */
    SWOS_Init();take_human_kickoff();
    for(unsigned t=0;t<300;t++){
        s16 ox=swosMatch.cameraX,oy=swosMatch.cameraY;u8 liveBefore=(u8)(swosMatch.restartType==SWOS_RESTART_NONE&&swosMatch.cardType==SWOS_CARD_NONE&&swosMatch.pendingSubPlayer==SWOS_NO_OWNER);uint16_t h=(t<90)?SWIN_UP:((t<160)?SWIN_LEFT:0);SWOS_Tick30(h,0);
        s16 dx=(s16)(swosMatch.cameraX-ox),dy=(s16)(swosMatch.cameraY-oy);u8 liveAfter=(u8)(swosMatch.restartType==SWOS_RESTART_NONE&&swosMatch.cardType==SWOS_CARD_NONE&&swosMatch.pendingSubPlayer==SWOS_NO_OWNER);if(dx<0)dx=-dx;if(dy<0)dy=-dy;if(liveBefore&&liveAfter)assert(dx<=3&&dy<=3);else assert(dx<=3&&dy<=3);
        assert(swosMatch.cameraX>=0&&swosMatch.cameraX<=(s16)(SWOS_RENDER_WORLD_W-SWOS_VIEW_W));assert(swosMatch.cameraY>=0&&swosMatch.cameraY<=(s16)(SWOS_RENDER_WORLD_H-SWOS_VIEW_H));
        for(unsigned i=0;i<SWOS_PLAYER_COUNT;i++){if(swosMatch.players[i].flags&SWOS_PLAYER_SENTOFF)continue;assert(swosMatch.players[i].x>=42&&swosMatch.players[i].x<=293);assert(swosMatch.players[i].y>=66&&swosMatch.players[i].y<=382);}
    }

    /* Adaptive camera: a nearby target remains 1 px/tick, while a large
     * horizontal/vertical error is allowed to catch up at 3 px/tick. */
    SWOS_Init();take_human_kickoff();
    swosMatch.ball.owner=9;swosMatch.players[9].vx=swosMatch.players[9].vy=0;
    {s16 cx=swosMatch.cameraX;swosMatch.ball.x=(s16)(((cx+SWOS_VIEW_W/2+4)*4)/3);SWOS_Tick30(0,0);assert(abs(swosMatch.cameraX-cx)<=1);}
    SWOS_Init();take_human_kickoff();swosMatch.ball.owner=SWOS_NO_OWNER;
    swosMatch.ball.x=280;swosMatch.ball.y=350;swosMatch.ball.vx=8;swosMatch.ball.vy=8;
    swosMatch.cameraX=20;swosMatch.cameraY=20;
    {s16 cx=swosMatch.cameraX,cy=swosMatch.cameraY;SWOS_Tick30(0,0);assert(swosMatch.cameraX-cx==3);assert(swosMatch.cameraY-cy==3);}

    /* Pass 14 goal-sequence preview: keep the scored scene alive long enough
     * to show the scorer peeling away before the kickoff reset. */
    SWOS_Init();swosMatch.cameraX=(s16)((168*3)/4-SWOS_VIEW_W/2);swosMatch.cameraY=10;loose_ball(168,65,0,-3,9);SWOS_Tick30(0,0);
    for(unsigned t=0;t<8u;t++)SWOS_Tick30(0,0);
    assert(swosMatch.goalNetEnd&SWOS_GOAL_SEQUENCE_FLAG);SWOS_Draw();write_ppm("swos_pass14_goal_reaction.ppm");
    for(unsigned t=0;t<20u;t++)SWOS_Tick30(0,0);
    SWOS_Draw();write_ppm("swos_pass14_goal_sequence.ppm");

    /* Pass 22: management is only available while the ball is dead. The tactic
     * page changes the human team's original SWOS table and immediately rebuilds
     * the current restart shape. */
    SWOS_Init();
    assert(swosMatch.restartType==SWOS_RESTART_KICKOFF&&swosMatch.teamTactic[0]==SWOS_TACTIC_442);
    SWOS_Tick30(0,SWIN_X);assert((swosMatch.showStats&0x80u)!=0u);
    SWOS_Tick30(0,SWIN_RIGHT);SWOS_Draw();write_ppm("swos_pass22_tactic_menu.ppm");SWOS_Tick30(0,SWIN_A);
    assert(swosMatch.showStats==0u&&swosMatch.teamTactic[0]==SWOS_TACTIC_541);
    assert(swosMatch.restartType==SWOS_RESTART_KICKOFF&&swosMatch.restartTimer==0u);

    /* Voluntary substitutions choose both sides of the swap. They skip injury
     * assessment, visibly walk the outgoing player off, then bring the selected
     * bench identity into the same tactical slot. */
    SWOS_Init();
    {u8 oldPacked=swosMatch.rosterIdentityPacked[9u>>1],oldLocal=(u8)((9u&1u)?(oldPacked>>4):(oldPacked&15u));
     u8 benchLocal=TeamDb_RosterOrder(0u,11u);assert(oldLocal!=benchLocal);
     SWOS_Tick30(0,SWIN_X);SWOS_Tick30(0,SWIN_Y);
     assert((swosMatch.showStats&0xf0u)==0x90u);assert((swosMatch.showStats&0x0fu)==9u);
     SWOS_Draw();write_ppm("swos_pass22_sub_menu.ppm");
     SWOS_Tick30(0,SWIN_A);assert(swosMatch.pendingSubPlayer==9u);assert(swosMatch.substitutionTimer>=45u);
     for(unsigned t=0;t<180u&&swosMatch.pendingSubPlayer!=SWOS_NO_OWNER;t++)SWOS_Tick30(0,0);
     assert(swosMatch.pendingSubPlayer==SWOS_NO_OWNER);assert(swosMatch.substitutions[0]==1u);
     {u8 packed=swosMatch.rosterIdentityPacked[9u>>1],local=(u8)((9u&1u)?(packed>>4):(packed&15u));assert(local==benchLocal);}
     assert(swosMatch.restartType==SWOS_RESTART_KICKOFF);}

    /* Live play never interprets X as a management request. */
    SWOS_Init();take_human_kickoff();assert(swosMatch.restartType==SWOS_RESTART_NONE);
    SWOS_Tick30(0,SWIN_X);assert((swosMatch.showStats&0x80u)==0u);

    /* Goal-layer preview: position the camera around the top goal with players
     * on both sides so background netting and foreground posts are exercised. */
    SWOS_Init();take_human_kickoff();swosMatch.restartType=SWOS_RESTART_NONE;swosMatch.ball.owner=SWOS_NO_OWNER;swosMatch.ball.x=168;swosMatch.ball.y=78;swosMatch.ball.z=2;
    swosMatch.players[0].x=168;swosMatch.players[0].y=73;swosMatch.players[9].x=160;swosMatch.players[9].y=90;swosMatch.players[20].x=178;swosMatch.players[20].y=88;
    swosMatch.cameraX=(s16)((168*3)/4-SWOS_VIEW_W/2);swosMatch.cameraY=18;SWOS_Draw();write_ppm("swos_pass11_goal.ppm");

    SWOS_Init();for(unsigned t=0;t<15;t++)SWOS_Tick30(0,0);SWOS_Tick30(0,SWIN_B);for(unsigned t=0;t<12;t++)SWOS_Tick30((t<7)?SWIN_UP:SWIN_RIGHT,0);SWOS_Draw();
    {unsigned nonzero=0,skin=0;for(unsigned i=0;i<FB_BYTES;i++)if(displayBuffer[i])nonzero++;for(int y=0;y<FB_HEIGHT;y++)for(int x=0;x<FB_WIDTH;x++)if(FB_GetPixel(x,y)==15u)skin++;assert(nonzero>FB_BYTES/2);assert(skin>0);}
    write_ppm("swos_pass11.ppm");
    /* Render four staged air-action silhouettes for the Pass-17 artifact. */
    SWOS_Init();take_human_kickoff();swosMatch.restartType=SWOS_RESTART_NONE;swosMatch.ball.owner=SWOS_NO_OWNER;swosMatch.ball.x=168;swosMatch.ball.y=220;swosMatch.ball.z=5;
    for(unsigned i=0;i<SWOS_PLAYER_COUNT;i++){swosMatch.players[i].x=(i<11)?48:288;swosMatch.players[i].y=100;}
    {
        SwosPlayer *a=&swosMatch.players[6],*b=&swosMatch.players[7],*c=&swosMatch.players[8],*d=&swosMatch.players[9];
        a->x=145;a->y=224;a->dir=SWOS_DIR_UP;a->state=SWOS_PSTATE_RECOVER;a->timer=3;a->phase=(u8)(SWOS_PHASE_HEADER|SWOS_AIR_STATIC);
        b->x=160;b->y=224;b->dir=SWOS_DIR_UP;b->state=SWOS_PSTATE_RECOVER;b->timer=4;b->phase=(u8)(SWOS_PHASE_HEADER|SWOS_AIR_JUMP);
        c->x=177;c->y=224;c->dir=SWOS_DIR_RIGHT;c->state=SWOS_PSTATE_RECOVER;c->timer=4;c->phase=(u8)(SWOS_PHASE_HEADER|SWOS_AIR_FLYING);
        d->x=192;d->y=224;d->dir=SWOS_DIR_LEFT;d->state=SWOS_PSTATE_RECOVER;d->timer=3;d->phase=(u8)(SWOS_PHASE_HEADER|SWOS_AIR_VOLLEY);
    }
    swosMatch.cameraX=(s16)((168*3)/4-SWOS_VIEW_W/2);swosMatch.cameraY=(s16)((224*3)/4-SWOS_VIEW_H/2);SWOS_Draw();write_ppm("swos_pass17_air_actions.ppm");

    printf("PASS: SWOS Pass 23 pitch physics and deeper tactical AI\n");
    printf("state bytes (host ABI): %zu, framebuffer: %u, pitch payload: %u, player sprites: 1356, keeper sprites: 906\n",sizeof(swosMatch),(unsigned)FB_BYTES,(unsigned)(42*55+215*18));
    return 0;
}
