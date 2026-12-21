#include <assert.h>
#include <stdio.h>
#include "joust_frontend.h"
#include "joust7800_game.h"
#include "joust7800_ram.h"
#include "joust_uzebox_input.h"
#include "joust7800_view.h"
u8 joust_buttons[2],joust_pressed[2];
static void press(u8 buttons){joust_pressed[0]=buttons;FrontendFrameGate();}
static u8 score_tiles[6];
static void score_tile(void *p,u8 x,u8 y,u8 tile){(void)p;if(y==10 && x>=7 && x<13)score_tiles[x-7]=tile;}
int main(void){
 ColdInit();assert(joust_frontend_mode==JTITLE && joust_title_option==0);
 press(JOUST_UZEBOX_BTN_DOWN);assert(joust_title_option==1);
 press(JOUST_UZEBOX_BTN_A);assert(FrontendIsGameMode() && R8(PlayerCount)==1 && R8(P1Lives)==4);
 DisplayGameOptions();press(JOUST_UZEBOX_BTN_UP);press(JOUST_UZEBOX_BTN_START);
 assert(R8(PlayerCount)==0 && R8(P1Lives)==255);
 W8(Level,7);W8(P0Score,0x12);W8(P0Lives,2);
 joust_pressed[1]=JOUST_UZEBOX_BTN_START;FrontendFrameGate();
 assert(R8(PlayerCount)==1 && R8(P1Lives)==4 && RP(GameObjectAlive)[1]);
 assert(R8(Level)==7 && R8(P0Score)==0x12 && R8(P0Lives)==2);
 W8(P1Lives,255);assert(!JoustFrontend_JoinPlayer2());assert(R8(P1Lives)==255);
 W8(P1Score,0x99);W8(P1DeathState,3);W8(P1ExtraLifeScore,0x12);
 joust_pressed[1]=JOUST_UZEBOX_BTN_A;FrontendFrameGate();
 assert(R8(P1Lives)==4 && !R8(P1Score) && !R8(P1DeathState));
 assert(R8(P1ExtraLifeScore)==0x80 && R8(Level)==7 && R8(P0Score)==0x12 && R8(P0Lives)==2);
 W8(P0Lives,255);W8(P0Score,0x42);press(JOUST_UZEBOX_BTN_A);
 assert(R8(P0Lives)==4 && !R8(P0Score) && R8(P1Lives)==4 && R8(Level)==7);
 W8(P0Lives,255);W8(P1Lives,255);joust_pressed[1]=JOUST_UZEBOX_BTN_A;press(JOUST_UZEBOX_BTN_A);
 assert(R8(P0Lives)==255 && R8(P1Lives)==255);
 DisplayGameOptions();joust_title_option=0;press(JOUST_UZEBOX_BTN_A);
 W8(GameActiveFlag,1);assert(!JoustFrontend_JoinPlayer2());W8(GameActiveFlag,0);
 press(JOUST_UZEBOX_BTN_START);assert(joust_frontend_mode==JPAUSE);
 press(JOUST_UZEBOX_BTN_A);assert(joust_frontend_mode==JGAME);
 press(JOUST_UZEBOX_BTN_START);press(JOUST_UZEBOX_BTN_DOWN);
 assert(joust_title_option&128u);press(JOUST_UZEBOX_BTN_B);assert(joust_frontend_mode==JGAME);
 press(JOUST_UZEBOX_BTN_START);assert(!(joust_title_option&128u));
 press(JOUST_UZEBOX_BTN_DOWN);press(JOUST_UZEBOX_BTN_A);assert(joust_frontend_mode==JTITLE && joust_title_option<3);
 DisplayGameOptions();joust_title_option=2;press(JOUST_UZEBOX_BTN_A);assert(joust_frontend_mode==JERROR);
 press(JOUST_UZEBOX_BTN_B);assert(joust_frontend_mode==JTITLE);
 /* Idle title enters the real AI-driven demo without starting networking.
  * Demo input returns to the menu; normal play must clear demo mode again. */
 joust_title_option=2;W8(TimerHi,R8(MenuResetTimer));FrontendFrameGate();
 assert(joust_frontend_mode==JHIGH);W8(TimerHi,R8(MenuResetTimer));FrontendFrameGate();
 assert(joust_frontend_mode==JDEMO && R8(DemoMode)==1 && R8(PlayerCount)==0);
 assert(FrontendIsGameMode() && !JoustFrontend_JoinPlayer2());
 u8 pacing=R8(GamePacingTimer);W8(TimerLo,pacing+2);assert(FrontendFrameGate());
 press(JOUST_UZEBOX_BTN_A);assert(joust_frontend_mode==JTITLE && !R8(DemoMode));
 W8(TimerHi,R8(MenuResetTimer));FrontendFrameGate();assert(joust_frontend_mode==JHIGH);
 W8(TimerHi,R8(MenuResetTimer));FrontendFrameGate();assert(joust_frontend_mode==JDEMO);
 W8(TimerHi,R8(DemoTimer));FrontendFrameGate();assert(joust_frontend_mode==JTITLE);
 joust_title_option=0;press(JOUST_UZEBOX_BTN_A);assert(joust_frontend_mode==JGAME && !R8(DemoMode));
 W8(P0Score,0x12);W8(P0Score+1,0x34);W8(P0Score+2,0x56);DisplayGameOptions();
 press(JOUST_UZEBOX_BTN_SELECT);assert(joust_frontend_mode==JHIGH);JoustFrontend_Draw(score_tile);
 for(u8 i=0;i<6;i++)assert(score_tiles[i]==JOUST_VIEW_TILE_GLYPH_BASE+2+i);
 press(JOUST_UZEBOX_BTN_A);assert(joust_frontend_mode==JTITLE);
 joust_frontend_mode=JGAME;W8(PlayerCount,1);W8(P1Score,0x65);W8(P1Score+1,0x43);W8(P1Score+2,0x21);
 DisplayGameOptions();press(JOUST_UZEBOX_BTN_SELECT);JoustFrontend_Draw(score_tile);
 for(u8 i=0;i<6;i++)assert(score_tiles[i]==JOUST_VIEW_TILE_GLYPH_BASE+7-i);
 puts("Joust title, late join, both-seat re-entry, terminal elimination, pause and cancel passed");
}
