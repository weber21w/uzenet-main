/* Front-end policy with the real gameplay core and a controlled transport. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "joust_frontend.h"
#include "joust_net.h"
#include "joust7800_game.h"
#include "joust7800_ram.h"
#include "joust_uzebox_input.h"

u8 joust_buttons[2],joust_pressed[2];
/* START borrows the command storage; this test only records that hand-off. */
struct SpriteStruct sprites[7];
static u8 phase,starts,stops,begins,ends,players=1;
static u16 seed=0x527a;
void JoustNet_Start(u8 setup[25]){assert(setup==(u8 *)sprites);starts++;phase=JNET_CONNECT;}
void JoustNet_Stop(void){stops++;phase=JNET_OFF;}
u8 JoustNet_Phase(void){return phase;}
u16 JoustNet_Seed(void){return seed;}
u8 JoustNet_Players(void){return players;}
u8 JoustNet_Status(void){return 3;}
u8 JoustNet_Reason(void){return 0;}
const char *JoustNet_StatusText(void){return 0;}
bool JoustNet_Stalled(void){return false;}
const u8 *JoustNet_Name(u8 seat){return (const u8 *)(seat?"PLAYER 2":"PLAYER 1");}
bool JoustNet_Playing(void){return (phase>=JNET_BARRIER && phase<=JNET_END) || phase>=JNET_HASH;}
void JoustNet_Begin(void){assert(phase==JNET_ROOM);begins++;phase=JNET_BARRIER;}
void JoustNet_End(void){assert(JoustNet_Playing());ends++;phase=JNET_FINISH;}
static void press(u8 buttons){joust_pressed[0]=buttons;FrontendFrameGate();}
static void lobby(void){
 DisplayGameOptions();joust_title_option=2;press(JOUST_UZEBOX_BTN_A);
 assert(joust_frontend_mode==JLOBBY && phase==JNET_CONNECT);
}
int main(void){
 static u8 initial[JOUST7800_RAM_SIZE];u8 initial_carry;
 ColdInit();lobby();assert(starts==1);
 press(JOUST_UZEBOX_BTN_B);assert(joust_frontend_mode==JTITLE && stops==1);
 /* Match initialization must discard every byte of divergent lobby history,
  * including carry, while preserving the selected difficulty. */
 for(u8 pass=0;pass<2;pass++){
  memset(ram,pass?0xa5:0x5a,sizeof ram);Cpu_SetCarry(pass);
  W8(Difficulty,2);lobby();phase=JNET_ROOM;FrontendFrameGate();
  assert(joust_frontend_mode==JGAME && phase==JNET_BARRIER);
  assert(R8(Difficulty)==2 && R8(PlayerCount)==1 && R8(P1Lives)==4);
  if(!pass){memcpy(initial,ram,sizeof ram);initial_carry=Cpu_GetCarry();}
  else{assert(!memcmp(initial,ram,sizeof ram));assert(initial_carry==Cpu_GetCarry());}
 }
 assert(begins==2);
 players=0;lobby();phase=JNET_ROOM;FrontendFrameGate();
 assert(joust_frontend_mode==JGAME && !R8(PlayerCount) && R8(P1Lives)==255);
 phase=JNET_RUN;assert(!JoustFrontend_JoinPlayer2());
 W8(Level,7);W8(P0Score,0x12);W8(P0Lives,2);phase=JNET_UPLOAD;
 assert(JoustFrontend_JoinPlayer2() && R8(PlayerCount)==1 && R8(P1Lives)==4);
 assert(R8(Level)==7 && R8(P0Score)==0x12 && R8(P0Lives)==2);phase=JNET_RUN;
 /* Confirmed menu presses pause both seats without adding lives. */
 W8(P1Lives,255);assert(!JoustFrontend_JoinPlayer2());
 /* Each confirmed seat edge affects only that seat. Survivor/world survive. */
 W8(P0Lives,255);W8(P1Lives,2);W8(P1Score,0x23);
 joust_pressed[1]=JOUST_UZEBOX_BTN_A;FrontendFrameGate();
 assert(R8(P0Lives)==255 && R8(P1Lives)==2);
 press(JOUST_UZEBOX_BTN_A);
 assert(R8(P0Lives)==4 && R8(P1Lives)==2 && R8(P1Score)==0x23 && R8(Level)==7);
 W8(P1Lives,255);W8(P1Score,0x55);
 joust_pressed[1]=JOUST_UZEBOX_BTN_A;FrontendFrameGate();
 assert(R8(P1Lives)==4 && !R8(P1Score) && R8(P0Lives)==4 && R8(Level)==7);
 press(JOUST_UZEBOX_BTN_START);assert(joust_frontend_mode==JPAUSE);
 joust_pressed[1]=JOUST_UZEBOX_BTN_DOWN;FrontendFrameGate();assert(joust_title_option&128u);
 joust_pressed[1]=JOUST_UZEBOX_BTN_B;FrontendFrameGate();assert(joust_frontend_mode==JGAME);
 press(JOUST_UZEBOX_BTN_START);assert(!(joust_title_option&128u));
 press(JOUST_UZEBOX_BTN_A);assert(joust_frontend_mode==JGAME);
 press(JOUST_UZEBOX_BTN_SELECT);assert(joust_frontend_mode==JGAME && !ends);
 /* Either confirmed seat can quit, once both buttons are present together. */
 for(u8 seat=0;seat<2;seat++){
  phase=JNET_RUN;joust_frontend_mode=JGAME;
  joust_buttons[seat]=JOUST_UZEBOX_BTN_START|JOUST_UZEBOX_BTN_SELECT;
  FrontendFrameGate();joust_buttons[seat]=0;
  assert(joust_frontend_mode==JTITLE && phase==JNET_FINISH && ends==seat+1);
 }
 phase=JNET_RUN;joust_frontend_mode=JGAME;
 joust_pressed[1]=JOUST_UZEBOX_BTN_START;FrontendFrameGate();assert(joust_frontend_mode==JPAUSE);
 joust_pressed[1]=JOUST_UZEBOX_BTN_DOWN;FrontendFrameGate();
 joust_pressed[1]=JOUST_UZEBOX_BTN_A;FrontendFrameGate();assert(joust_frontend_mode==JTITLE && ends==3);
 /* Uploading a late join resumes a paused host before the snapshot. */
 players=0;lobby();phase=JNET_ROOM;FrontendFrameGate();phase=JNET_RUN;
 press(JOUST_UZEBOX_BTN_START);assert(joust_frontend_mode==JPAUSE);
 phase=JNET_UPLOAD;assert(JoustFrontend_JoinPlayer2() && joust_frontend_mode==JGAME);
 phase=JNET_RUN;joust_frontend_mode=JGAME;StartGameInDemoMode();
 assert(joust_frontend_mode==JTITLE && ends==4);
 phase=JNET_ERROR;joust_frontend_mode=JGAME;FrontendFrameGate();
 assert(joust_frontend_mode==JERROR);
 press(JOUST_UZEBOX_BTN_A);assert(joust_frontend_mode==JTITLE && phase==JNET_OFF);
 lobby();phase=JNET_ERROR;FrontendFrameGate();assert(joust_frontend_mode==JERROR);
 press(JOUST_UZEBOX_BTN_B);assert(joust_frontend_mode==JTITLE && phase==JNET_OFF);
 puts("Joust online front end: deterministic start, BACK/QUIT, paused drop-in, both-seat quit and error recovery passed");
}
