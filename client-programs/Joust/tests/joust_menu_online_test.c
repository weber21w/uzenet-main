/* High-score dismissal must match local policy when UzeNet is compiled in. */
#include <assert.h>
#include <stdio.h>
#include "joust_frontend.h"
#include "joust_net.h"
#include "joust7800_game.h"
#include "joust7800_ram.h"
#include "joust7800_view.h"
#include "joust_uzebox_input.h"
u8 joust_buttons[2],joust_pressed[2];
static u8 requests,cache[112];
void JoustNet_Start(void){requests++;}
void JoustNet_Stop(void){}
u8 JoustNet_Phase(void){return JNET_OFF;}
u16 JoustNet_Seed(void){return 1;}
u8 JoustNet_Players(void){return 0;}
u8 JoustNet_Status(void){return 0;}
u8 JoustNet_Reason(void){return 0;}
bool JoustNet_Stalled(void){return false;}
const u8 *JoustNet_Name(u8 seat){(void)seat;return (const u8 *)"PLAYER 1";}
bool JoustNet_Playing(void){return false;}
void JoustNet_Begin(void){requests++;}
void JoustNet_End(void){requests++;}
void JoustScores_Close(void){requests++;}
void JoustScores_LocalBegin(void){requests++;}
void JoustScores_Observe(void){requests++;}
void JoustScores_Board(u8 board){(void)board;requests++;}
u8 *JoustScores_Data(void){return cache;}
static void score_tile(void *context,u8 x,u8 y,u8 tile){
 (void)context;assert(x<20 && (y==3 || y==4 || y==6 || y==8 || y==10 || y==12 || y==14));
 assert(tile>=JOUST_VIEW_TILE_GLYPH_BASE || tile==JoustViewTile_Empty);
}
int main(void){
 ColdInit();
 for(u8 seat=0;seat<2;seat++)for(u8 bit=0;bit<8;bit++){
  joust_pressed[0]=JOUST_UZEBOX_BTN_SELECT;FrontendFrameGate();
  assert(joust_frontend_mode==JHIGH);JoustFrontend_Draw(score_tile);
  joust_pressed[seat]=1u<<bit;FrontendFrameGate();
  assert(joust_frontend_mode==JTITLE && !requests);
 }
 puts("Network-capable high score: all eight buttons on both pads exit without network requests");
}
