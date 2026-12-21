/* Uzebox front end; original 7800 front end remains in src/frontend.c. */
#include "joust_frontend.h"
#include "joust_net.h"
#include "joust7800_game.h"
#include "joust7800_ram.h"
#include "joust7800_consts.h"
#include "joust7800_flash.h"
#include "joust7800_view.h"
#include "joust_uzebox_input.h"
#include <string.h>
#if defined(__AVR__)
#include "uzebox.h"
#define JOUST_PSTR(s) PSTR(s)
#else
#define JOUST_PSTR(s) (s)
#endif
u8 joust_frontend_mode,joust_title_option;
/* Native menus do not use the 7800 debounce timers. Borrow those bytes while
 * paused instead of reserving another two SRAM bytes for the timer snapshot. */
#define paused_lo R8(MenuResetTimer)
#define paused_hi R8(MenuSelectDebounceTimer)

/* The EEPROM block borrows the otherwise idle native command pool. */
#ifdef __AVR__
#define SCORE_BLOCK_ID 0x4a78u
static u8 *best_score(void){
 u8 *buffer=(void *)sprites,slot=0;u16 address;
 if(EepromBlockExists(SCORE_BLOCK_ID,&address,&slot)){
  address=(u16)slot*32u;memset(buffer+2,0,3);
 }else for(u8 i=0;i<3;i++)buffer[2+i]=ReadEeprom(address+2+i);
 buffer[0]=(u8)address;buffer[1]=address>>8;return buffer+2;
}
#else
static u8 best[3];
static u8 *best_score(void){return best;}
#endif
static void record_score(void){
 if(R8(DemoMode) || (joust_frontend_mode!=JGAME && joust_frontend_mode!=JPAUSE))return;
 u8 *best=best_score(),changed=0;
 for(u8 seat=0;seat<=(R8(PlayerCount)&1u);seat++)if(memcmp(RP(P0Score)+seat*(P1Score-P0Score),best,3)>0){memcpy(best,RP(P0Score)+seat*(P1Score-P0Score),3);changed=1;}
#ifdef __AVR__
 u16 address=(u16)best[-2]|((u16)best[-1]<<8);
 if(changed && address){
  for(u8 i=0;i<3;i++)WriteEeprom(address+2+i,best[i]);
  WriteEeprom(address,(u8)SCORE_BLOCK_ID);WriteEeprom(address+1,SCORE_BLOCK_ID>>8);
 }
#else
 (void)changed;
#endif
}

void ClearScores(void){memset(RP(P0Score),0,3);memset(RP(P1Score),0,3);}
void DisplayGameOptions(void){
 record_score();
 joust_title_option&=3u;
 joust_frontend_mode=JTITLE;W8(DemoMode,0);W8(MenuResetTimer,R8(TimerHi)+3);
 joust_pressed[0]=joust_pressed[1]=0;
 W8(TitleColorIndex,28);W8(TitleColorChangeCountdown,4);
 W8(MenuJoyDebounceTimer,0);
}
void AttractModeMain(void){DisplayGameOptions();}
void StartGameInDemoMode(void){
 if(JoustNet_Playing())JoustNet_End();
 DisplayGameOptions();
}
void StartNewGameFromMenu(void){
 W8(DemoMode,0);ClearScores();InitializeNewGame();
 W8(GamePacingTimer,R8(TimerLo));joust_frontend_mode=JGAME;
}
bool FrontendIsGameMode(void){return joust_frontend_mode==JGAME || joust_frontend_mode==JPAUSE || joust_frontend_mode==JDEMO;}
bool JoustFrontend_Title(void){return !FrontendIsGameMode();}
static void enter_player(u8 seat){
 W8(PlayerCount,1);RP(P0Lives)[seat]=4;RP(P0DeathState)[seat]=0;
 memset(RP(P0Score)+seat*(P1Score-P0Score),0,3);
 u8 *bonus=RP(P0ExtraLifeScore)+seat*(P1ExtraLifeScore-P0ExtraLifeScore);bonus[0]=0x80;bonus[1]=0;
 RP(ObjectBirdLevelAndType)[seat]=3;SpawnNewBird(seat);
 RP(P0FireDebounce)[seat]=0;UpdateScoreDisplay();UpdatePlayerLivesDisplayed();
}
bool JoustFrontend_JoinPlayer2(void){
 /* A drop-in resumes the shared menu before taking its gameplay snapshot. */
 if(joust_frontend_mode==JPAUSE && JoustNet_Phase()==JNET_UPLOAD){W8(TimerLo,paused_lo);W8(TimerHi,paused_hi);joust_frontend_mode=JGAME;}
 if(joust_frontend_mode!=JGAME || (JoustNet_Playing() && JoustNet_Phase()!=JNET_UPLOAD) || R8(PlayerCount) || R8(GameActiveFlag) || joust_s8(R8(P0Lives))<0)return false;
 enter_player(1);return true;
}
void HandleConsoleSwitches(void){}
bool FrontendFrameGate(void){
 u8 pressed=joust_pressed[0],p1=joust_pressed[1];
 joust_pressed[0]=joust_pressed[1]=0;
 if(JoustNet_Phase()==JNET_ERROR)joust_frontend_mode=JERROR;
 if(joust_frontend_mode==JDEMO){
  if(pressed || p1 || R8(TimerHi)==R8(DemoTimer)){DisplayGameOptions();return false;}
 }else if(joust_frontend_mode==JTITLE){
  W8(MenuJoyDebounceTimer,R8(MenuJoyDebounceTimer)+1);
  if(joust_s8((u8)(R8(TitleColorChangeCountdown)-1))<0){
   W8(TitleColorIndex,R8(TitleColorIndex)?R8(TitleColorIndex)-1:28);
   W8(TitleColorChangeCountdown,4);
  }else W8(TitleColorChangeCountdown,R8(TitleColorChangeCountdown)-1);
  if(pressed&JOUST_UZEBOX_BTN_SELECT){joust_frontend_mode=JHIGH;W8(MenuResetTimer,R8(TimerHi)+1);return false;}
  if(pressed)W8(MenuResetTimer,R8(TimerHi)+3);
  else if(R8(TimerHi)==R8(MenuResetTimer)){
   joust_frontend_mode=JHIGH;W8(MenuResetTimer,R8(TimerHi)+1);return false;
  }
  if(pressed&JOUST_UZEBOX_BTN_DOWN)joust_title_option=(joust_title_option+1)%3;
  if(pressed&JOUST_UZEBOX_BTN_UP)joust_title_option=joust_title_option?joust_title_option-1:2;
  if(pressed&JOUST_UZEBOX_BTN_LEFT)W8(Difficulty,(R8(Difficulty)+3)&3);
  if(pressed&JOUST_UZEBOX_BTN_RIGHT)W8(Difficulty,(R8(Difficulty)+1)&3);
  if(pressed&(JOUST_UZEBOX_BTN_A|JOUST_UZEBOX_BTN_START)){
   if(joust_title_option==2){
#if WITH_UZENET
    extern struct SpriteStruct sprites[];
    JoustNet_Start((u8 *)sprites);joust_frontend_mode=JLOBBY;
#else
    joust_frontend_mode=JERROR;
#endif
   }else{W8(PlayerCount,joust_title_option);StartNewGameFromMenu();}
  }
  return false;
 }else if(joust_frontend_mode==JHIGH){
  if(pressed || p1){DisplayGameOptions();return false;}
  if(R8(TimerHi)==R8(MenuResetTimer)){
   W8(PlayerCount,0);W8(DemoMode,1);ClearScores();InitializeNewGame();
   W8(DemoTimer,R8(TimerHi)+6);W8(GamePacingTimer,R8(TimerLo));joust_frontend_mode=JDEMO;
   return false;
  }
  return false;
 }
 if(joust_frontend_mode==JLOBBY || joust_frontend_mode==JERROR){
  if(pressed&JOUST_UZEBOX_BTN_B){JoustNet_Stop();DisplayGameOptions();return false;}
  if(JoustNet_Phase()==JNET_ERROR)joust_frontend_mode=JERROR;
  if(joust_frontend_mode==JERROR && (pressed&JOUST_UZEBOX_BTN_A)){
   JoustNet_Stop();DisplayGameOptions();return false;
  }
#if WITH_UZENET
  if(JoustNet_Phase()==JNET_ROOM){
   /* Clear every gameplay byte: lobby duration must never affect RNG/timers. */
   extern u16 JoustNet_Seed(void);
   u16 seed=JoustNet_Seed();u8 difficulty=R8(Difficulty);ColdInit();
   W8(Difficulty,difficulty);W8(IncrementingRandSeed,(u8)(seed^(seed>>8)));W8(PlayerCount,JoustNet_Players());
   StartNewGameFromMenu();JoustNet_Begin();
  }
#endif
  return false;
 }
 if(JoustNet_Phase()==JNET_ERROR){joust_frontend_mode=JERROR;return false;}
 /* Use each seat's own edge before combining menu controls. */
 if(joust_frontend_mode==JGAME && !R8(GameActiveFlag))for(u8 seat=0;seat<2;seat++){
  u8 edge=seat?p1:pressed;
  if((edge&JOUST_UZEBOX_BTN_A) && joust_s8(RP(P0Lives)[seat])<0 &&
     joust_s8(RP(P0Lives)[seat^1u])>=0){enter_player(seat);}
 }
 if(JoustNet_Playing()){
  pressed|=p1;
  u8 quit=JOUST_UZEBOX_BTN_START|JOUST_UZEBOX_BTN_SELECT;
  if((joust_buttons[0]&quit)==quit || (joust_buttons[1]&quit)==quit){
   JoustNet_End();DisplayGameOptions();return false;
  }
 }
 if(joust_frontend_mode!=JDEMO){
  if(joust_frontend_mode==JPAUSE){
   if(pressed&(JOUST_UZEBOX_BTN_UP|JOUST_UZEBOX_BTN_DOWN))joust_title_option^=128u;
   if(pressed&JOUST_UZEBOX_BTN_A && (joust_title_option&128u)){
    if(JoustNet_Playing())JoustNet_End();
    DisplayGameOptions();return false;
   }
   if(pressed&(JOUST_UZEBOX_BTN_A|JOUST_UZEBOX_BTN_B|JOUST_UZEBOX_BTN_START)){
    W8(TimerLo,paused_lo);W8(TimerHi,paused_hi);joust_title_option&=3u;joust_frontend_mode=JGAME;
   }
   return false;
  }
  if(!JoustNet_Playing()){
   if(p1&(JOUST_UZEBOX_BTN_A|JOUST_UZEBOX_BTN_B|JOUST_UZEBOX_BTN_START))JoustFrontend_JoinPlayer2();
   if(pressed&JOUST_UZEBOX_BTN_SELECT){DisplayGameOptions();return false;}
  }
  if(pressed&JOUST_UZEBOX_BTN_START){W8(MenuResetTimer,R8(TimerLo));W8(MenuSelectDebounceTimer,R8(TimerHi));joust_title_option&=3u;joust_frontend_mode=JPAUSE;return false;}
 }
 if((u8)(R8(TimerLo)-R8(GamePacingTimer))<2)return false;
 W8(GamePacingTimer,R8(TimerLo));return true;
}
static void text(void (*tile)(void *,u8,u8,u8),u8 x,u8 y,const char *s){
 char c;while((c=JOUST_READ_BYTE(s,0))){
  u8 glyph=c>='A'&&c<='Z'?c-'A'+0x17:c>='0'&&c<='9'?c-'0'+1:0;
  tile(NULL,x++,y,glyph?JOUST_VIEW_TILE_GLYPH_BASE+glyph:JoustViewTile_Empty);s++;
 }
}
void JoustFrontend_Draw(void (*tile)(void *,u8,u8,u8)){
 if(joust_frontend_mode==JHIGH){
  text(tile,5,6,JOUST_PSTR("HIGH SCORE"));
  const u8 *score=best_score();
  for(u8 i=0;i<6;i++){u8 v=score[i>>1];v=(i&1)?v&15:v>>4;tile(NULL,7+i,10,JOUST_VIEW_TILE_GLYPH_BASE+1+v);}
  tile(NULL,13,10,JOUST_VIEW_TILE_GLYPH_BASE+1);
  text(tile,3,17,JOUST_PSTR("PRESS A BUTTON"));return;
 }
 if(joust_frontend_mode==JGAME){
  if(JoustNet_Stalled())text(tile,3,11,JoustNet_Status()==8?JOUST_PSTR("RECONNECTING"):JOUST_PSTR("WAITING INPUT"));
  else for(u8 seat=0;seat<2;seat++)if(joust_s8(RP(P0Lives)[seat])<0){
   text(tile,2,15+seat*2,seat?JOUST_PSTR("P2 A TO JOIN"):JOUST_PSTR("P1 A TO JOIN"));
  }
  return;
 }
 if(joust_frontend_mode==JDEMO){text(tile,8,2,JOUST_PSTR("DEMO"));return;}
 if(joust_frontend_mode==JPAUSE){
  text(tile,7,9,JOUST_PSTR("PAUSED"));text(tile,8,11,JOUST_PSTR("BACK"));text(tile,8,13,JOUST_PSTR("QUIT"));
  tile(NULL,6,(joust_title_option&128u)?13:11,JoustViewTile_Platform);
#if WITH_UZENET
  if(JoustNet_Playing())for(u8 seat=0;seat<2;seat++){
   u8 y=16+seat*2;text(tile,2,y,seat?JOUST_PSTR("P2"):JOUST_PSTR("P1"));
   const u8 *name=JoustNet_Name(seat);
   for(u8 i=0;i<8;i++){
    u8 c=name[i],glyph=c>='A'&&c<='Z'?c-'A'+0x17:c>='0'&&c<='9'?c-'0'+1:0;
    tile(NULL,5+i,y,glyph?JOUST_VIEW_TILE_GLYPH_BASE+glyph:JoustViewTile_Empty);
   }
  }
#endif
  return;
 }
 text(tile,7,4,JOUST_PSTR("JOUST"));
 if(joust_frontend_mode==JTITLE){
  text(tile,5,9,JOUST_PSTR("1 PLAYER"));text(tile,5,11,JOUST_PSTR("2 PLAYERS"));
  text(tile,5,13,JOUST_PSTR("UZENET"));tile(NULL,3,9+joust_title_option*2,JoustViewTile_Platform);
  text(tile,2,17,JOUST_PSTR("LEFT RIGHT LEVEL"));
  const char *level;
  switch(R8(Difficulty)&3){case 0:level=JOUST_PSTR("BEGINNER");break;case 1:level=JOUST_PSTR("INTERMEDIATE");break;case 2:level=JOUST_PSTR("ADVANCED");break;default:level=JOUST_PSTR("EXPERT");}
  text(tile,4,18,level);text(tile,3,20,JOUST_PSTR("A START  P2 JOIN"));
 }else{
  text(tile,6,8,JOUST_PSTR("UZENET"));
  const char *message;
  u8 phase=JoustNet_Phase(),reason=JoustNet_Reason();
  if(joust_frontend_mode==JERROR){
   if(reason==255)message=JOUST_PSTR("UPDATE ESP FIRMWARE");
   else if(reason==254)message=JOUST_PSTR("CONNECTION TIMEOUT");
   else if((reason>>4)==3 || reason==0x26)message=JOUST_PSTR("GAME DESYNC");
   else if(reason==0x27)message=JOUST_PSTR("DELAY MISMATCH");
   else if(reason==0x2a)message=JOUST_PSTR("SYNC FAILED");
   else message=JOUST_PSTR("CONNECTION ERROR");
  }else if(phase>=JNET_UPLOAD && phase<=JNET_JOIN_COMMIT)message=JOUST_PSTR("SYNCING GAME");
  else switch(JoustNet_Status()){
   case 2:message=JOUST_PSTR("JOINING ROOM");break;
   case 3:message=JOUST_PSTR("WAITING PLAYER");break;
   case 4:message=JOUST_PSTR("WAITING READY");break;
   case 5:message=JOUST_PSTR("SYNCING GAME");break;
   case 7:message=JOUST_PSTR("WAITING INPUT");break;
   case 8:message=JOUST_PSTR("RECONNECTING");break;
   default:message=JOUST_PSTR("CONNECTING");break;
  }
  text(tile,1,12,message);
  if(!(phase>=JNET_UPLOAD && phase<=JNET_JOIN_COMMIT))text(tile,5,18,JOUST_PSTR("B CANCEL"));
 }
}
