#include <string.h>
#include <uzebox.h>
#include "WarLords.h"
#include "Assets.h"
#include "Controls.h"
#include "Authority.h"
#include "Uzenet.h"
#include <spiram.h>
#include <mmc.h>
extern uint8_t ram_tiles[];
#include "data/patches.inc"
static uint8_t seats[4]={WL_PORT1,WL_CPU,WL_CPU,WL_CPU};
static volatile uint8_t in_match;
static uint8_t cursor;
volatile uint16_t wl_missed_fields,wl_first_missed_tick;
volatile uint8_t wl_first_missed_phase;
static const uint8_t bases[4] PROGMEM={8,16,32,24};
static const uint8_t ball_tiles[4] PROGMEM={2,3,5,4};
static void hide_sprites(void){for(uint8_t i=0;i<MAX_SPRITES;i++)sprites[i].flags=SPRITE_OFF;}
static uint16_t fields(void){uint16_t a,b;do{a=GetVsyncCounter();b=GetVsyncCounter();}while(a!=b);return b;}
static void seat_name(uint8_t x,uint8_t y,uint8_t p){
 if(!seats[p])Print(x,y,PSTR("OFF"));
 else if(seats[p]==WL_CPU)Print(x,y,PSTR("CPU"));
 else{PrintChar(x,y,'P');PrintChar(x+1,y,'0'+seats[p]);}
}
/* Update only changed scenery in the video callback. Rebuilding all 676
 * tiles in every interrupt starves foreground physics on an ATmega644. */
static uint16_t rendered_bursts[4];
static uint8_t rendered_damage[WL_DAMAGE_BYTES];
static uint8_t rendered_phase,rendered_alive;
static void draw_background(void){
 in_match=0;hide_sprites();WaitVsync(1);
 for(uint8_t y=0;y<26;y++)for(uint8_t x=0;x<26;x++)SetTile(x+2,y,WL_VisualTile(x,y));
 for(uint8_t i=0;i<4;i++)rendered_bursts[i]=65535;
 memcpy(rendered_damage,wl.damage,sizeof rendered_damage);
 rendered_phase=rendered_alive=255;in_match=1;
}
static void prepare_field(void){
 if(!in_match)return;
 /* Never lose a removed brick when more hits occur than animation slots. */
 for(uint8_t byte=0;byte<sizeof rendered_damage;byte++){
  uint8_t changed=rendered_damage[byte]^wl.damage[byte];
  if(changed)for(uint8_t bit=0;bit<8;bit++)if(changed&(1u<<bit)){
   uint16_t at=WL_DamageTile(byte*8+bit);if(at<676)SetTile(at%26+2,at/26,WL_VisualTile(at%26,at/26));
  }
  rendered_damage[byte]=wl.damage[byte];
 }
 uint8_t hud_dirty=rendered_phase!=wl.phase;
 for(uint8_t i=0;i<4;i++){
  uint16_t at=rendered_bursts[i];
  if(at<676)SetTile(at%26+2,at/26,WL_VisualTile(at%26,at/26));
  at=wl.bursts[i].tile;
  if(wl.bursts[i].life){SetTile(at%26+2,at/26,WL_VisualTile(at%26,at/26));rendered_bursts[i]=at;}
  else rendered_bursts[i]=65535;
 }
 if(rendered_alive!=wl.alive){
  for(uint8_t p=0;p<4;p++)if((rendered_alive^wl.alive)&(1u<<p))for(uint8_t y=0;y<2;y++)for(uint8_t x=0;x<2;x++){
   uint8_t tx,ty;WL_LordAt(p,&tx,&ty);tx+=x;ty+=y;SetTile(tx+2,ty,WL_VisualTile(tx,ty));
  }
  rendered_alive=wl.alive;
 }
 if(hud_dirty){
 if(wl_arena==WL_CLASSIC){
  Print(4,0,PSTR("RED"));PrintByte(9,0,wl.wins[0],false);Print(19,0,PSTR("GREEN"));PrintByte(26,0,wl.wins[1],false);
  Print(4,25,PSTR("PURPLE"));PrintByte(12,25,wl.wins[2],false);Print(20,25,PSTR("BLUE"));PrintByte(26,25,wl.wins[3],false);
 }else{
 Print(11,0,PSTR("RED"));PrintByte(18,0,wl.wins[0],false);
 Print(11,25,PSTR("BLUE"));PrintByte(18,25,wl.wins[3],false);
 static const char left[] PROGMEM="GREEN",right[] PROGMEM="PURPLE";
 for(uint8_t n=0;n<5;n++)PrintChar(2,10+n,pgm_read_byte(left+n));
 for(uint8_t n=0;n<6;n++)PrintChar(27,10+n,pgm_read_byte(right+n));
 PrintByte(2,16,wl.wins[1],false);PrintByte(29,17,wl.wins[2],false);
 }
 }
 if(wl.phase==rendered_phase)return;
 if(rendered_phase==WL_READY)for(uint8_t x=11;x<=19;x++)SetTile(x,12,WL_VisualTile(x-2,12));
 if(wl.phase==WL_READY)Print(11,12,PSTR("GET READY"));
 if(wl.phase==WL_OVER){
  if(wl.winner==0)Print(11,10,PSTR("RED WINS"));
  else if(wl.winner==1)Print(10,10,PSTR("GREEN WINS"));
  else if(wl.winner==2)Print(10,10,PSTR("PURPLE WINS"));
  else if(wl.winner==3)Print(10,10,PSTR("BLUE WINS"));
  if(wn_online)Print(9,12,PSTR("ROUND COMPLETE"));
  else{Print(7,12,PSTR("START / NEXT ROUND"));Print(9,14,PSTR("B / CHANGE SEATS"));}
 }
 rendered_phase=wl.phase;
}
static void draw_sprites(void){
 hide_sprites();uint8_t n=0;
 for(uint8_t p=0;p<4;p++)if(wl.players[p].type){
  int16_t x,y;uint8_t angle;WL_ShieldAt(p,wl.players[p].position,&x,&y,&angle);
  sprites[n].x=x+16-4;sprites[n].y=y-4;
  sprites[n].tileIndex=pgm_read_byte(bases+p)+angle;sprites[n++].flags=0;
 }
 for(uint8_t b=0;b<4;b++){
  WLBall *ball=&wl.balls[b];
  if(ball->timer!=1 && !(ball->timer>=2 && ball->timer<=61 && (wl.tick&8)))continue;
  sprites[n].x=(ball->x>>8)+16-4;sprites[n].y=(ball->y>>8)-4;
  sprites[n].tileIndex=ball->last<4?pgm_read_byte(ball_tiles+ball->last):1;sprites[n++].flags=0;
 }
}
static void sound_events(void){
 if(wl.events&WL_WIN)TriggerFx(6,220,true);
 else if(wl.events&WL_DEFEAT)TriggerFx(5,210,true);
 else if(wl.events&WL_SHIELD)TriggerFx(0,145,true);
 else if(wl.events&WL_BRICK)TriggerFx(1,135,true);
 else if(wl.events&WL_SERVE)TriggerFx(2,110,true);
}
static uint8_t edge(uint16_t now,uint16_t old,uint16_t mask){return (now&mask) && !(old&mask);}
static void arena_backdrop(void){
 ClearVram();SetTileTable((const char*)field_tiles);
 for(uint8_t y=0;y<26;y++)for(uint8_t x=0;x<26;x++)SetTile(x+2,y,WL_MapTile(y*26+x));
}
static void arena_menu(void){
 in_match=0;hide_sprites();uint8_t dirty=1;uint16_t old=Controls_Menu();
 for(;;){
  if(dirty){arena_backdrop();
   for(uint8_t y=9;y<=16;y++)for(uint8_t x=5;x<=25;x++)SetTile(x,y,0);
   Print(8,10,PSTR("CHOOSE ARENA"));Print(8,13,PSTR("NEO"));Print(8,16,PSTR("CLASSIC"));
   PrintChar(6,13,wl_arena==WL_NEO?'>':' ');PrintChar(6,16,wl_arena==WL_CLASSIC?'>':' ');dirty=0;
  }
  WaitVsync(1);uint16_t buttons=Controls_Menu();
  if(edge(buttons,old,BTN_UP|BTN_DOWN|BTN_LEFT|BTN_RIGHT|BTN_SELECT)){WL_SelectArena(wl_arena^1);dirty=1;}
  if(edge(buttons,old,BTN_START))return;old=buttons;
 }
}
static uint8_t title(void){
 in_match=0;hide_sprites();arena_backdrop();
 for(uint8_t y=9;y<17;y++)for(uint8_t x=5;x<26;x++)SetTile(x,y,0);
 Print(6,2,wl_arena==WL_CLASSIC?PSTR("WARLORDS - CLASSIC"):PSTR("WARLORDS - NEO"));Print(8,10,PSTR("LOCAL BATTLE"));Print(7,13,PSTR("UZENET - 1 LOCAL"));Print(7,16,PSTR("UZENET - 2 LOCAL"));
 uint8_t choice=0;uint16_t old=Controls_Menu();
 for(;;){WaitVsync(1);uint16_t buttons=Controls_Menu();
  if(edge(buttons,old,BTN_UP))choice=choice?choice-1:2;
  if(edge(buttons,old,BTN_DOWN|BTN_SELECT))choice=(choice+1)%3;
  for(uint8_t i=0;i<3;i++)PrintChar(5,10+i*3,i==choice?'>':' ');
  if(edge(buttons,old,BTN_B))return 255;
  if(edge(buttons,old,BTN_START))return choice;old=buttons;
 }
}
static void draw_menu(void){
 ClearVram();Print(6,2,PSTR("ENHANCED WARLORDS"));
 Print(5,4,wl_arena==WL_CLASSIC?PSTR("CLASSIC CORNER FORTS"):PSTR("NEO SIDE FORTS"));
 for(uint8_t p=0;p<4;p++){
  uint8_t y=7+p*3;
  PrintChar(4,y,cursor==p?'>':' ');
  if(wl_arena==WL_CLASSIC){
   if(p==0)Print(6,y,PSTR("RED    TOP LEFT"));if(p==1)Print(6,y,PSTR("GREEN  TOP RIGHT"));
   if(p==2)Print(6,y,PSTR("PURPLE BTM LEFT"));if(p==3)Print(6,y,PSTR("BLUE   BTM RIGHT"));
  }else{
  if(p==0)Print(6,y,PSTR("RED    TOP"));
  if(p==1)Print(6,y,PSTR("GREEN  LEFT"));
  if(p==2)Print(6,y,PSTR("PURPLE RIGHT"));
  if(p==3)Print(6,y,PSTR("BLUE   BOTTOM"));
  }
  seat_name(21,y,p);
 }
 PrintChar(4,20,cursor==4?'>':' ');Print(6,20,PSTR("START BATTLE"));
 Print(4,23,PSTR("PAD OR MOUSE / 2 PORTS"));Print(5,25,PSTR("LEFT/RIGHT CHANGES SEAT"));
}
static void change_seat(int8_t direction){
 uint8_t value=seats[cursor];
 for(uint8_t attempt=0;attempt<4;attempt++){
  value=(value+4+direction)%4;uint8_t used=0;
  if(value==WL_PORT1 || value==WL_PORT2)for(uint8_t p=0;p<4;p++)if(p!=cursor && seats[p]==value)used=1;
  if(!used){seats[cursor]=value;return;}
 }
}
static uint8_t menu(void){
 in_match=0;hide_sprites();SetTileTable((const char*)field_tiles);SetFontTilesIndex(0);cursor=4;draw_menu();
 uint16_t old=Controls_Menu();
 for(;;){
  WaitVsync(1);uint16_t buttons=Controls_Menu();uint8_t dirty=0;
  if(edge(buttons,old,BTN_UP)){cursor=cursor?cursor-1:4;dirty=1;}
  if(edge(buttons,old,BTN_DOWN|BTN_SELECT)){cursor=(cursor+1)%5;dirty=1;}
  if(cursor<4 && edge(buttons,old,BTN_LEFT|BTN_RIGHT)){change_seat(buttons&BTN_LEFT?-1:1);dirty=1;}
  if(edge(buttons,old,BTN_START)){
   if(cursor==4){uint8_t count=0;for(uint8_t p=0;p<4;p++)count+=seats[p]!=WL_OFF;
    if(count>=2)return 1;Print(6,21,PSTR("ENABLE AT LEAST TWO"));
   }else{change_seat(1);dirty=1;}
  }
  if(edge(buttons,old,BTN_B))return 0;
  if(dirty)draw_menu();old=buttons;
 }
}
static void play(void){
 WL_Begin(seats,(uint32_t)fields()+0x574c0001UL,0);wl_missed_fields=0;wl_first_missed_tick=65535;wl_first_missed_phase=255;
 SetTileTable((const char*)field_tiles);SetSpritesTileTable((const char*)sprite_tiles);draw_background();
 draw_sprites();uint16_t previous=fields(),old=Controls_Buttons(0);uint8_t won_delay=0;
 for(;;){
  WaitVsync(1);uint16_t current=fields();if(current==previous)continue;
  if((uint16_t)(current-previous)>1){if(!wl_missed_fields){wl_first_missed_tick=wl.tick;wl_first_missed_phase=wl.phase;}wl_missed_fields+=(uint16_t)(current-previous)-1;}previous=current;
  uint16_t buttons=Controls_Buttons(0);
  if((buttons&(BTN_START|BTN_SELECT))==(BTN_START|BTN_SELECT))return;
  if(wl.phase==WL_OVER){
   if(won_delay<30)won_delay++;
   else if(edge(buttons,old,BTN_B))return;
   else if(edge(buttons,old,BTN_START) || (Controls_Mouse(0) && edge(buttons,old,BTN_Y))){
    WL_Begin(seats,(uint32_t)fields()+0x574c0001UL,1);draw_background();previous=fields();won_delay=0;
   }
  }else{
   int8_t movement[4]={0,0,0,0};
   for(uint8_t p=0;p<4;p++)if(seats[p]==WL_PORT1 || seats[p]==WL_PORT2){
    movement[p]=Controls_Move(seats[p]-1,WL_Horizontal(p));
    if(WL_Reverse(p))movement[p]=-movement[p];
   }
   WL_Step(movement);sound_events();
  }
  old=buttons;draw_sprites();
 }
}
static void message(PGM_P text){
 in_match=0;hide_sprites();ClearVram();SetTileTable((const char*)field_tiles);Print(3,9,text);Print(4,13,PSTR("START / CLICK TO RETURN"));
 while(Controls_Menu()&BTN_START)WaitVsync(1);
 while(!(Controls_Menu()&BTN_START))WaitVsync(1);
}
static void online_game(uint8_t count){
 in_match=0;hide_sprites();ClearVram();SetTileTable((const char*)field_tiles);
 Print(4,5,PSTR("UZENET WARLORDS"));Print(5,7,wl_arena==WL_CLASSIC?PSTR("CLASSIC CORNER FORTS"):PSTR("NEO SIDE FORTS"));Print(3,9,PSTR("WAITING FOR FOUR PLAYERS"));Print(3,13,PSTR("START+SELECT TO CANCEL"));
 if(mmc_init(ram_tiles) || !SpiRamInit()){message(PSTR("SD / SPI RAM REQUIRED"));return;}
 Uzenet_Begin(count,wl_arena);
 while(Uzenet_Phase()!=QN_ROOM && Uzenet_Phase()!=QN_FAILED){
  Uzenet_Poll();if((Controls_Buttons(0)&12)==12)break;
 }
 if(Uzenet_Phase()!=QN_ROOM){uint8_t error=Uzenet_Error();Uzenet_Close();if(error)message(PSTR("NETWORK CONNECT FAILED"));return;}
 uint8_t types[4]={WL_REMOTE,WL_REMOTE,WL_REMOTE,WL_REMOTE};WL_Begin(types,Uzenet_Seed(),0);WN_Reset();
 SetSpritesTileTable((const char*)sprite_tiles);draw_background();draw_sprites();Uzenet_Play();
 wl_missed_fields=0;wl_first_missed_tick=65535;wl_first_missed_phase=255;uint16_t previous=fields();uint8_t stopped=0;
 for(;;){
  uint16_t current=fields();
  if(current!=previous){
   if((uint16_t)(current-previous)>1){if(!wl_missed_fields){wl_first_missed_tick=wl.tick;wl_first_missed_phase=wl.phase;}wl_missed_fields+=(uint16_t)(current-previous)-1;}
   previous=current;WN_Tick();sound_events();draw_sprites();if(WN_CanFinish())Uzenet_Finish();
  }
  Uzenet_Poll();
  if(Uzenet_Phase()==QN_FAILED || WN_Error()){stopped=1;break;}
  if(Uzenet_Phase()==QN_FINISHED)break;
  if((Controls_Buttons(0)&12)==12){stopped=1;break;}
 }
 in_match=0;Uzenet_Close();wn_online=0;
 if(stopped)message(PSTR("NETWORK MATCH ENDED"));
 else{prepare_field();if(wl.winner==0)message(PSTR("RED WINS"));else if(wl.winner==1)message(PSTR("GREEN WINS"));else if(wl.winner==2)message(PSTR("PURPLE WINS"));else if(wl.winner==3)message(PSTR("BLUE WINS"));else message(PSTR("DRAW"));}
}
int main(void){
 InitMusicPlayer(patches);Uzenet_Init();Controls_Init();SetUserPostVsyncCallback(Controls_Vsync);SetUserPreVsyncCallback(prepare_field);
 SetSpritesTileTable((const char*)sprite_tiles);SetFontTilesIndex(0);hide_sprites();
 for(;;){arena_menu();uint8_t choice=title();if(choice==255)continue;if(choice)online_game(choice);else while(menu())play();}
}
