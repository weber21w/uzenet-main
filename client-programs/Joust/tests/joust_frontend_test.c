#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "joust_frontend.h"
#include "joust7800_game.h"
#include "joust7800_ram.h"
#include "joust_uzebox_input.h"
#include "joust7800_view.h"
u8 joust_buttons[2],joust_pressed[2];
static void press(u8 buttons){joust_pressed[0]=buttons;FrontendFrameGate();}
static void finish_score_entry(void){for(u8 i=0;i<5 && joust_frontend_mode==JENTRY;i++)press(JOUST_UZEBOX_BTN_START);if(joust_frontend_mode==JHIGH)press(JOUST_UZEBOX_BTN_A);}
static u8 score_tiles[6];
static void score_tile(void *p,u8 x,u8 y,u8 tile){(void)p;if(y==6 && x>=10 && x<16)score_tiles[x-10]=tile;}
static u8 screen[23][20];
static void menu_tile(void *p,u8 x,u8 y,u8 tile){(void)p;assert(x<20 && y<23);screen[y][x]=tile;}
static u8 text_glyph(char c){
 return c==' '?JoustViewTile_Empty:JOUST_VIEW_TILE_GLYPH_BASE+
  (c=='<'?0x32:c=='>'?0x33:c-'A'+0x17);
}
static void check_menu_text(void){
 const char *names[]={"< BEGINNER >","< INTERMEDIATE >","< ADVANCED >","< EXPERT >"};
 const u8 starts[]={4,2,4,5};
 for(u8 level=0;level<4;level++){
  W8(Difficulty,level);memset(screen,0,sizeof screen);JoustFrontend_Draw(menu_tile);
  for(u8 x=0;x<20;x++)assert(!screen[17][x] && !screen[20][x]);
  const char *name=names[level];u8 x=starts[level];
  while(*name)assert(screen[18][x++]==text_glyph(*name++));
  press(JOUST_UZEBOX_BTN_RIGHT);assert(R8(Difficulty)==((level+1)&3));
  press(JOUST_UZEBOX_BTN_LEFT);assert(R8(Difficulty)==level);
 }
 W8(Difficulty,1);
 for(u8 seat=0;seat<2;seat++)for(u8 bit=0;bit<8;bit++){
  press(JOUST_UZEBOX_BTN_SELECT);assert(joust_frontend_mode==JHIGH);
  memset(screen,0,sizeof screen);JoustFrontend_Draw(menu_tile);
  for(u8 y=0;y<23;y++)if(y!=3 && y!=4 && y!=6 && y!=8 && y!=10 && y!=12 && y!=14)
   for(u8 x=0;x<20;x++)assert(!screen[y][x]);
  joust_pressed[seat]=1u<<bit;FrontendFrameGate();
  assert(joust_frontend_mode==JTITLE);
 }
}
int main(void){
 ColdInit();assert(joust_frontend_mode==JTITLE && joust_title_option==0);
 check_menu_text();
 press(JOUST_UZEBOX_BTN_DOWN);assert(joust_title_option==1);
 press(JOUST_UZEBOX_BTN_A);assert(FrontendIsGameMode() && R8(PlayerCount)==1 && R8(P1Lives)==4);
 DisplayGameOptions();finish_score_entry();press(JOUST_UZEBOX_BTN_UP);press(JOUST_UZEBOX_BTN_START);
 assert(R8(PlayerCount)==0 && R8(P1Lives)==255);
 W8(Level,7);W8(P0Score,0x12);W8(P0Lives,2);
 joust_pressed[1]=JOUST_UZEBOX_BTN_START;FrontendFrameGate();
 assert(R8(PlayerCount)==1 && R8(P1Lives)==4 && RP(GameObjectAlive)[1]);
 assert(R8(Level)==7 && R8(P0Score)==0x12 && R8(P0Lives)==2);
 W8(P1Lives,255);assert(!JoustFrontend_JoinPlayer2());assert(R8(P1Lives)==255);
 W8(P1Score,0x11);W8(P1DeathState,3);W8(P1ExtraLifeScore,0x12);
 joust_pressed[1]=JOUST_UZEBOX_BTN_A;FrontendFrameGate();
 assert(R8(P1Lives)==4 && !R8(P1Score) && !R8(P1DeathState));
 assert(R8(P1ExtraLifeScore)==0x80 && R8(Level)==7 && R8(P0Score)==0x12 && R8(P0Lives)==2);
 W8(P0Lives,255);W8(P0Score,0x01);press(JOUST_UZEBOX_BTN_A);
 assert(R8(P0Lives)==4 && !R8(P0Score) && R8(P1Lives)==4 && R8(Level)==7);
 W8(P0Lives,255);W8(P1Lives,255);joust_pressed[1]=JOUST_UZEBOX_BTN_A;press(JOUST_UZEBOX_BTN_A);
 assert(R8(P0Lives)==255 && R8(P1Lives)==255);
 DisplayGameOptions();finish_score_entry();joust_title_option=0;press(JOUST_UZEBOX_BTN_A);
 W8(GameActiveFlag,1);assert(!JoustFrontend_JoinPlayer2());W8(GameActiveFlag,0);
 press(JOUST_UZEBOX_BTN_START);assert(joust_frontend_mode==JPAUSE);
 press(JOUST_UZEBOX_BTN_A);assert(joust_frontend_mode==JGAME);
 press(JOUST_UZEBOX_BTN_START);press(JOUST_UZEBOX_BTN_DOWN);
 assert(joust_title_option&128u);press(JOUST_UZEBOX_BTN_B);assert(joust_frontend_mode==JGAME);
 press(JOUST_UZEBOX_BTN_START);assert(!(joust_title_option&128u));
 press(JOUST_UZEBOX_BTN_DOWN);press(JOUST_UZEBOX_BTN_A);assert(joust_frontend_mode==JTITLE && joust_title_option<3);
 DisplayGameOptions();finish_score_entry();joust_title_option=2;press(JOUST_UZEBOX_BTN_A);assert(joust_frontend_mode==JERROR);
 press(JOUST_UZEBOX_BTN_B);assert(joust_frontend_mode==JTITLE);
 /* Idle title enters the real AI-driven demo without starting networking.
  * Demo input returns to the menu; normal play must clear demo mode again. */
 joust_title_option=2;W8(TimerHi,R8(MenuResetTimer));FrontendFrameGate();
 assert(joust_frontend_mode==JHIGH);W8(TimerHi,R8(MenuResetTimer));FrontendFrameGate();
 assert(joust_frontend_mode==JDEMO && R8(DemoMode)==1 && R8(PlayerCount)==1);
 assert(R8(Level)==19 && R8(LevelBCD)==0x20 && R8(P0Lives)==4 && R8(P1Lives)==4);
 assert(R8(EnemyBirdCount)>=6 && R8(MaxActiveEnemyIndex)+1==R8(EnemyBirdCount));
 assert(FrontendIsGameMode() && !JoustFrontend_JoinPlayer2());
 u8 pacing=R8(GamePacingTimer);W8(TimerLo,pacing+2);assert(FrontendFrameGate());
 press(JOUST_UZEBOX_BTN_A);assert(joust_frontend_mode==JTITLE && !R8(DemoMode));
 W8(TimerHi,R8(MenuResetTimer));FrontendFrameGate();assert(joust_frontend_mode==JHIGH);
 W8(TimerHi,R8(MenuResetTimer));FrontendFrameGate();assert(joust_frontend_mode==JDEMO);
 W8(TimerHi,R8(DemoTimer));FrontendFrameGate();assert(joust_frontend_mode==JTITLE);
 joust_title_option=0;press(JOUST_UZEBOX_BTN_A);assert(joust_frontend_mode==JGAME && !R8(DemoMode));
 W8(P0Score,0x12);W8(P0Score+1,0x34);W8(P0Score+2,0x56);DisplayGameOptions();finish_score_entry();
 press(JOUST_UZEBOX_BTN_SELECT);assert(joust_frontend_mode==JHIGH);JoustFrontend_Draw(score_tile);
 for(u8 i=0;i<6;i++)assert(score_tiles[i]==JOUST_VIEW_TILE_GLYPH_BASE+2+i);
 press(JOUST_UZEBOX_BTN_A);assert(joust_frontend_mode==JTITLE);
 joust_frontend_mode=JGAME;W8(PlayerCount,1);W8(P1Score,0x65);W8(P1Score+1,0x43);W8(P1Score+2,0x21);
 DisplayGameOptions();finish_score_entry();press(JOUST_UZEBOX_BTN_SELECT);JoustFrontend_Draw(score_tile);
 for(u8 i=0;i<6;i++)assert(score_tiles[i]==JOUST_VIEW_TILE_GLYPH_BASE+7-i);
 /* A fresh seat must not erase the best completed run before persistence. */
 press(JOUST_UZEBOX_BTN_A);joust_title_option=1;press(JOUST_UZEBOX_BTN_A);
 W8(P0Score,0x98);W8(P0Score+1,0x76);W8(P0Score+2,0x54);W8(P0Lives,255);
 press(JOUST_UZEBOX_BTN_A);assert(!R8(P0Score) && R8(P0Lives)==4);
 DisplayGameOptions();finish_score_entry();press(JOUST_UZEBOX_BTN_SELECT);JoustFrontend_Draw(score_tile);
 const u8 saved[6]={9,8,7,6,5,4};
 for(u8 i=0;i<6;i++)assert(score_tiles[i]==JOUST_VIEW_TILE_GLYPH_BASE+1+saved[i]);
 const u8 demo_enemies[4]={8,6,6,8};
 for(u8 skill=0;skill<4;skill++){
  W8(Difficulty,skill);JoustFrontend_StartDemo();
  assert(joust_frontend_mode==JDEMO && R8(DemoMode)==1 && R8(PlayerCount)==1);
  assert(R8(Level)==19 && R8(LevelBCD)==0x20 && R8(Difficulty)==skill);
  assert(R8(P0Lives)==4 && R8(P1Lives)==4 && R8(EnemyBirdCount)==demo_enemies[skill]);
  assert(!R8(ESRoutineIndex+9) && !R8(ESRoutineIndex+17));
  DisplayGameOptions();assert(!R8(DemoMode) && R8(Difficulty)==skill);
 }
 puts("Joust title, late join, both-seat re-entry, pause, and two-player wave-20 attract at all four skills passed");
}

