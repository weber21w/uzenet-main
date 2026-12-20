#include <assert.h>
#include <stdio.h>
#include <string.h>
#define main Uze8Ball_GameMain
#include "../billiards_game.c"
#undef main
#include "preview_pocket_entries.c"
u16 host_joypad;

static void input(u16 pad){UpdateAimAngle(pad);gPrevJoy=pad;}
static void edit(u16 pad){UpdatePracticeEdit(pad);gPrevJoy=pad;}
static void tick(u16 pad){host_joypad=pad;GameTick();if(bitmap_pending)callback();}
static void hud(u8 y,const char* text){
 for(u8 i=0;text[i];i++)assert(vram[PoolVramIndex(i+3,y)]==POOL_TILE_BASE+POOL_FONT_TILE_BASE+font_index(text[i]));
}

int main(void){
 GameInit();
 gM.angle_deg=0;gFineQuarter=0;gAimRepeat=0;gPrevJoy=0;
 for(u8 i=0;i<4;i++){input(BTN_A|BTN_RIGHT);input(0);assert(gM.angle_deg*4+gFineQuarter==i+1);}
 assert(gM.angle_deg==1 && !gFineQuarter);
 gM.angle_deg=0;input(BTN_A|BTN_LEFT);assert(gM.angle_deg==359 && gFineQuarter==3);
 Ball a,b,c;
 Billiards_InitBall(&a,40,40,0,0,0,0,0);b=a;c=a;
 gFineQuarter=0;ApplyShot(&a,0,100,0,0,0);
 gFineQuarter=1;ApplyShot(&b,0,100,0,0,0);
 gFineQuarter=2;ApplyShot(&c,0,100,0,0,0);
 assert(a.vy==0 && b.vy<0 && c.vy<b.vy && b.vx>0);
 for(u16 i=0;i<360;i++)assert(Pool_CosQuarter(i,0)==(s16)pgm_read_word(pool_cos360_q15+i));

 StartPractice();assert(gState==GS_PRACTICE_EDIT && (gPractice&PRACTICE_ACTIVE));
 gPrevJoy=0;edit(BTN_SELECT);assert(count_remaining(BALL_SOLID)==0 && count_remaining(BALL_STRIPE)==0);
 edit(0);edit(BTN_SR);assert(gPracticeBall==1);
 gPlaceX=100;gPlaceY=40;edit(0);edit(BTN_Y);
 assert(!gBall[1].pocketed && gBall[1].x==FX_FROM_INT(100));
 gPlaceX=44;gPlaceY=40;edit(0);edit(BTN_Y);
 assert(gBall[1].x==FX_FROM_INT(100)); /* rejects an overlap with the cue */
 edit(0);edit(BTN_X);assert(gState==GS_AIM);
 gM.angle_deg=12;gFineQuarter=3;gM.power=130;gM.ex=-20;
 Ball original[MAX_BALLS];Match setup=gM;memcpy(original,gBall,sizeof original);
 u32 before=0;for(u16 i=0;i<0x8000;i++)before+=memory[i];
 PracticeSnapshot(0);
 u32 after=0;for(u16 i=0;i<0x8000;i++)after+=memory[i];assert(before==after);
 gBall[1].pocketed=1;gBall[0].x=FX_FROM_INT(30);gM.power=2;gFineQuarter=0;
 PracticeSnapshot(1);assert(!memcmp(original,gBall,sizeof original) && !memcmp(&setup,&gM,sizeof setup) && gFineQuarter==3);
 gState=GS_TURN_END;tick(0);assert(gState==GS_PRACTICE_REVIEW && !gRackWins[0] && !gRackWins[1]);
 tick(BTN_Y);assert(gState==GS_AIM && !memcmp(original,gBall,sizeof original));
 tick(0);tick(BTN_START);assert(gState==GS_PAUSED);tick(0);tick(BTN_Y);assert(gState==GS_AIM);

 StartNewMatch();assert(!gPractice);gRaceIndex=0;FinishRack(1,FOUL_NONE);
 tick(0);assert(gMatchFlags&MATCH_FLAG_OVER);
 assert(vram[PoolVramIndex(4,7)]==POOL_TILE_BASE+POOL_TILE_HUD);
 tick(BTN_Y);assert(gState==GS_PLACE_CUE && !gRackWins[0] && !gRackWins[1] && !gMatchFlags);
 gState=GS_AIM;gLastFoul=FOUL_SCRATCH;Pool_DrawTable();DrawHudStatus();hud(3,"PWR");
 gState=GS_ENGLISH;Pool_DrawTable();DrawHudStatus();
 assert(vram[PoolVramIndex(3,3)]==POOL_TILE_BASE+POOL_TILE_HUD);
 EnterInstructions();tick(0);assert(gPlaceX==0 && !UseStaticRackVisual());
 tick(BTN_RIGHT);tick(0);assert(gPlaceX==1);
 tick(BTN_Y);tick(0);assert(gPlaceX==2);
 gPrevJoy=0;u16 mouse=ApplyMouse(POOL_MOUSE_LEFT);assert(mouse&BTN_Y);
 tick(BTN_Y);tick(0);assert(gPlaceX==3);tick(BTN_RIGHT);tick(0);assert(gPlaceX==4);
 tick(BTN_RIGHT);tick(0);assert(gPlaceX==5);tick(BTN_RIGHT);tick(0);assert(gPlaceX==0);
 tick(BTN_LEFT);tick(0);assert(gPlaceX==5);tick(BTN_B);tick(0);
 assert(gState==GS_MENU && gPlaceX==TITLE_INSTRUCTIONS);
 EnterTitleMenu();tick(0);assert(gPlaceX==0 && gState==GS_MENU);
 for(u8 i=0;i<16;i++)assert(bitmap_balls[i].x==OFF_SCREEN);
 assert(overlay_count==1 && !UseStaticRackVisual());
 tick(BTN_UP);assert(gPlaceX==TITLE_INSTRUCTIONS);tick(0);
 tick(BTN_Y);assert(gState==GS_HELP);tick(0);tick(BTN_B);
 assert(gState==GS_MENU && gPlaceX==TITLE_INSTRUCTIONS);tick(0);
 tick(BTN_UP);assert(gPlaceX==TITLE_RACE);tick(0);
 gRaceIndex=1;tick(BTN_LEFT);assert(RaceToValue()==1);tick(0);
 tick(BTN_LEFT);assert(RaceToValue()==5);tick(0);
 tick(BTN_Y);assert(RaceToValue()==1 && gState==GS_MENU);tick(0);
 tick(BTN_UP);assert(gPlaceX==TITLE_PRACTICE);tick(0);tick(BTN_START);
 assert(gState==GS_PRACTICE_EDIT);
 assert(vram[PoolVramIndex(5,5)]==POOL_TILE_BASE+POOL_TILE_FELT);
 puts("Quarter-degree shot direction, practice editor/overlap rejection, SPI snapshot/retry/pause, result panel and one-button rematch: PASS");
 puts("Title options: cursor wrap, no rack/balls, controls return, race selection/wrap and practice launch: PASS");
 /* Mouse packets keep SuperMouse NES buttons and discard sensitivity bits. */
 assert(Pool_InputDelta(0x80)==0 && Pool_InputDelta(0xff)==-127 && Pool_InputDelta(127)==127);
 u32 raw=Pool_InputPacket(0x8f00|BTN_UP,0xfe7f);
 assert((raw&0xffff)==(POOL_MOUSE_PRESENT|POOL_MOUSE_BUTTONS|BTN_UP));
 u32 merged=Pool_InputMerge(raw,Pool_InputPacket(BTN_LEFT,0));
 assert((merged&BTN_LEFT) && (s8)(merged>>16)==127 && (s8)(merged>>24)==-2);
 assert((s8)(Pool_InputMerge(100UL<<16,100UL<<16)>>16)==127);
 EnterTitleMenu();gPrevJoy=0;
 gPlaceX=0;gPlaceY=40;ApplyMouse((u32)32<<24);assert(gPlaceX==2);
 StartNewMatch();gState=GS_AIM;gM.angle_deg=359;gFineQuarter=3;gM.power=120;
 ApplyMouse((u32)2<<16 | (u32)(u8)-5<<24);
 assert(gM.angle_deg==0 && gFineQuarter==1 && gM.power==125);
 gPrevJoy=0;u16 click=ApplyMouse(POOL_MOUSE_LEFT|POOL_MOUSE_PRESENT);
 assert(click&BTN_Y);gPrevJoy=POOL_MOUSE_LEFT|POOL_MOUSE_PRESENT;
 assert(!(ApplyMouse(POOL_MOUSE_LEFT|POOL_MOUSE_PRESENT)&BTN_Y));
 gPrevJoy=0;assert(ApplyMouse(POOL_MOUSE_BUTTONS)&BTN_START);
 gState=GS_ENGLISH;gM.ex=0;gM.ey=0;ApplyMouse(8UL<<16|3UL<<24);
 assert(gM.ex==8 && gM.ey==-3);
 gState=GS_ELEVATION;ApplyMouse((u32)(u8)-127<<24);assert(gM.elevation_deg==60);
 gState=GS_CALL_POCKET;gPrevJoy=0;assert(ApplyMouse(POOL_MOUSE_RIGHT)&BTN_RIGHT);
 gState=GS_PAUSED;assert(ApplyMouse(POOL_MOUSE_RIGHT)&BTN_SELECT);
 puts("Mouse merge, sign/magnitude, sensitivity filtering, quarter aim, power/spin/elevation, click edges and context controls: PASS");

}
