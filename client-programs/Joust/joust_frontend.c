/* Uzebox front end; original 7800 front end remains in src/frontend.c. */
#include "joust_frontend.h"
#include "joust_net.h"
#include "joust_local_scores.h"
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
#if !defined(__AVR__)
u8 joust_frontend_mode,joust_title_option;
#endif
/* Native menus do not use the 7800 debounce timers. Borrow those bytes while
 * paused instead of reserving another two SRAM bytes for the timer snapshot. */
#define paused_lo R8(MenuResetTimer)
#define paused_hi R8(MenuSelectDebounceTimer)

/* The table borrows the otherwise idle native command pool. */
#ifndef JOUST_ASM_LOCAL_SCORE_WORKSPACE
u8 *JoustLocalScores_Workspace(void){
#ifdef __AVR__
 extern u8 *JoustBorrowWorkspace(void);
 return JoustBorrowWorkspace();
#else
 static u8 buffer[33] __attribute__((aligned(2)));return buffer;
#endif
}
#endif
#if !defined(__AVR__) || !JOUST_NATIVE_VIDEO || defined(JOUST_C_FRONTEND_GATE_REFERENCE)
static void show_scores(void){
 JoustLocalScores_Load();joust_frontend_mode=JHIGH;W8(MenuResetTimer,R8(TimerHi)+3);
}
#endif
#if !defined(__AVR__) || !JOUST_NATIVE_VIDEO || defined(JOUST_C_FRONTEND_LIFECYCLE_REFERENCE)
static u8 record_score(u8 seats){
 if(R8(DemoMode) || (joust_frontend_mode!=JGAME && joust_frontend_mode!=JPAUSE))return 0;
 JoustScores_Observe();return JoustLocalScores_Record(seats);
}

void ClearScores(void){memset(RP(P0Score),0,3);memset(RP(P1Score),0,3);}
void DisplayGameOptions(void){
 u8 pending=record_score(3);
 joust_title_option&=3u;
 joust_frontend_mode=JTITLE;W8(DemoMode,0);W8(MenuResetTimer,R8(TimerHi)+3);
 joust_pressed[0]=joust_pressed[1]=0;
 W8(TitleColorIndex,28);W8(TitleColorChangeCountdown,4);
 W8(MenuJoyDebounceTimer,0);
 if(pending && !JoustNet_Playing()){W8(PrevPausedState,pending);JoustScoreNextInitials();}
}
void AttractModeMain(void){DisplayGameOptions();}
void StartGameInDemoMode(void){
 if(JoustNet_Playing()){
  /* After the normal game-over delay, a solo room starts a fresh run.
   * Keep the existing endpoint/frame sequence so late join remains open. */
  if(!R8(PlayerCount)){record_score(1);StartNewGameFromMenu();return;}
  JoustNet_End();
 }
 DisplayGameOptions();
}
void StartNewGameFromMenu(void){
 W8(DemoMode,0);ClearScores();InitializeNewGame();
 W8(GamePacingTimer,R8(TimerLo));joust_frontend_mode=JGAME;JoustScores_LocalBegin();
}
#endif
#if defined(__AVR__) && JOUST_NATIVE_VIDEO && !defined(JOUST_C_FRONTEND_MODE_REFERENCE)
typedef char JoustFrontendEntryABI[(P1Score-P0Score==5 && P1ExtraLifeScore-P0ExtraLifeScore==5 && P0ExtraLifeScore-P0Score==3 && P1ExtraLifeScore-P1Score==3 && JNET_UPLOAD==15)?1:-1];
typedef char JoustFrontendGateABI[(JTITLE==0 && JLOBBY==1 && JGAME==2 && JPAUSE==3 && JERROR==4 && JDEMO==5 && JHIGH==6 && JWAIT==7 && JONLINE==8 && JENTRY==9 && JNET_ERROR==11 && JNET_ROOM==3 && JOUST_LOBBY_TIMER==MenuJoyDebounceTimer)?1:-1];
typedef char JoustFrontendModeABI[(JGAME==2 && JPAUSE==3 && JDEMO==5)?1:-1];
extern bool FrontendIsGameMode(void);
#else
__attribute__((noinline)) bool FrontendIsGameMode(void){return joust_frontend_mode==JGAME || joust_frontend_mode==JPAUSE || joust_frontend_mode==JDEMO;}
#endif
bool JoustFrontend_Title(void){return !FrontendIsGameMode();}
#if !defined(__AVR__) || !JOUST_NATIVE_VIDEO || defined(JOUST_C_FRONTEND_LIFECYCLE_REFERENCE)
__attribute__((noinline,used,externally_visible)) void JoustFrontendEnterPlayer(u8 seat){
 record_score(1u<<seat);
 W8(PlayerCount,1);RP(P0Lives)[seat]=4;RP(P0DeathState)[seat]=0;
 memset(RP(P0Score)+seat*(P1Score-P0Score),0,3);
 u8 *bonus=RP(P0ExtraLifeScore)+seat*(P1ExtraLifeScore-P0ExtraLifeScore);bonus[0]=0x80;bonus[1]=0;
 RP(ObjectBirdLevelAndType)[seat]=3;SpawnNewBird(seat);
 RP(P0FireDebounce)[seat]=0;UpdateScoreDisplay();UpdatePlayerLivesDisplayed();
}
bool JoustFrontend_JoinPlayer2(void){
 /* A drop-in resumes the shared menu before taking its gameplay snapshot. */
 if(joust_frontend_mode==JPAUSE && JoustNet_Phase()==JNET_UPLOAD){W8(TimerLo,paused_lo);W8(TimerHi,paused_hi);joust_frontend_mode=JGAME;}
 if((joust_frontend_mode!=JGAME && joust_frontend_mode!=JWAIT) || (JoustNet_Playing() && JoustNet_Phase()!=JNET_UPLOAD) || R8(PlayerCount) || R8(GameActiveFlag) || joust_s8(R8(P0Lives))<0)return false;
 JoustFrontendEnterPlayer(1);return true;
}
#endif
void HandleConsoleSwitches(void){}
#if !defined(__AVR__) || !JOUST_NATIVE_VIDEO || defined(JOUST_C_FRONTEND_GATE_REFERENCE)
bool FrontendFrameGate(void){
 u8 pressed=joust_pressed[0],p1=joust_pressed[1];
 joust_pressed[0]=joust_pressed[1]=0;
 if(JoustNet_Phase()==JNET_ERROR)joust_frontend_mode=JERROR;
 if(joust_frontend_mode==JENTRY){JoustScoreEntryInput(pressed|p1);return false;}
 if(joust_frontend_mode==JDEMO){
  if(pressed || p1 || R8(TimerHi)==R8(DemoTimer)){DisplayGameOptions();return false;}
 }else if(joust_frontend_mode==JTITLE){
  W8(MenuJoyDebounceTimer,R8(MenuJoyDebounceTimer)+1);
  u8 countdown=R8(TitleColorChangeCountdown)-1;
  if(joust_s8(countdown)<0){
   W8(TitleColorIndex,R8(TitleColorIndex)?R8(TitleColorIndex)-1:28);
   countdown=4;
  }
  W8(TitleColorChangeCountdown,countdown);
  if(pressed&JOUST_UZEBOX_BTN_SELECT){show_scores();return false;}
  if(pressed)W8(MenuResetTimer,R8(TimerHi)+3);
  else if(R8(TimerHi)==R8(MenuResetTimer)){
   show_scores();return false;
  }
  if(pressed&JOUST_UZEBOX_BTN_DOWN)joust_title_option=joust_title_option==2?0:joust_title_option+1;
  if(pressed&JOUST_UZEBOX_BTN_UP)joust_title_option=joust_title_option?joust_title_option-1:2;
  if(pressed&JOUST_UZEBOX_BTN_LEFT)W8(Difficulty,(R8(Difficulty)+3)&3);
  if(pressed&JOUST_UZEBOX_BTN_RIGHT)W8(Difficulty,(R8(Difficulty)+1)&3);
  if(pressed&(JOUST_UZEBOX_BTN_A|JOUST_UZEBOX_BTN_START)){
   if(joust_title_option==2){
#if WITH_UZENET
    JoustNet_Start();joust_frontend_mode=JLOBBY;
#else
    joust_frontend_mode=JERROR;
#endif
   }else{W8(PlayerCount,joust_title_option);StartNewGameFromMenu();}
  }
  return false;
 }else if(joust_frontend_mode==JHIGH){
  if(pressed || p1){DisplayGameOptions();return false;}
  if(R8(TimerHi)==R8(MenuResetTimer)){
   JoustFrontend_StartDemo();
   return false;
  }
  return false;
 }
#if JOUST_ONLINE_LEADERBOARD_UI
 if(joust_frontend_mode==JONLINE){
  if(pressed&(JOUST_UZEBOX_BTN_B|JOUST_UZEBOX_BTN_SELECT)){JoustScores_Close();DisplayGameOptions();return false;}
  u8 board=R8(MenuSelectDebounceTimer);
  if(pressed&JOUST_UZEBOX_BTN_LEFT)board=(board+7u)&7u;
  if(pressed&JOUST_UZEBOX_BTN_RIGHT)board=(board+1u)&7u;
  if(board!=R8(MenuSelectDebounceTimer)){
   W8(MenuSelectDebounceTimer,board);JoustScores_Board(16u+board);
  }
  return false;
 }
#endif
 if(joust_frontend_mode==JLOBBY || joust_frontend_mode==JERROR){
  if((pressed&JOUST_UZEBOX_BTN_B) || (joust_frontend_mode==JERROR && (pressed&JOUST_UZEBOX_BTN_A))){
   JoustNet_Stop();DisplayGameOptions();return false;
  }
#if WITH_UZENET
  if(JoustNet_Phase()==JNET_ROOM){
   /* Clear every gameplay byte: lobby duration must never affect RNG/timers. */
   extern u16 JoustNet_Seed(void);
   u16 seed=JoustNet_Seed();u8 difficulty=R8(Difficulty);ColdInit();
   W8(Difficulty,difficulty);W8(IncrementingRandSeed,(u8)(seed^(seed>>8)));W8(PlayerCount,JoustNet_Players());
   StartNewGameFromMenu();W8(JOUST_LOBBY_TIMER,255);
   joust_frontend_mode=JWAIT;JoustNet_Begin();
  }
#endif
  return false;
 }
 if(joust_frontend_mode==JWAIT){
  pressed|=p1;
  if(pressed&JOUST_UZEBOX_BTN_B){JoustNet_End();DisplayGameOptions();return false;}
  u8 timer=R8(JOUST_LOBBY_TIMER);
  if(R8(PlayerCount)){if(timer==255)timer=61;timer--;}
  else if(pressed&JOUST_UZEBOX_BTN_START)timer=0;
  W8(JOUST_LOBBY_TIMER,timer);
  if(!timer){joust_frontend_mode=JGAME;joust_title_option&=3u;W8(GamePacingTimer,R8(TimerLo));}
  return false;
 }
 /* Use each seat's own edge before combining menu controls. */
 if(joust_frontend_mode==JGAME && !R8(GameActiveFlag))for(u8 seat=0;seat<2;seat++){
  u8 edge=seat?p1:pressed;
  if((edge&JOUST_UZEBOX_BTN_A) && joust_s8(RP(P0Lives)[seat])<0 &&
     joust_s8(RP(P0Lives)[seat^1u])>=0){JoustFrontendEnterPlayer(seat);}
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
#endif
#if !defined(__AVR__) || !JOUST_NATIVE_VIDEO || defined(JOUST_C_ATTRACT_REFERENCE)
void JoustFrontend_StartDemo(void){
 W8(PlayerCount,1);W8(DemoMode,1);ClearScores();InitializeNewGame();
 W8(Level,19);W8(LevelBCD,0x20);DisplayLevelStartMsg();
 /* Skip wave-one lava setup and the entry delay; spawn the actual wave now. */
 W8(ESRoutineIndex+9,0);W8(ESRoutineIndex+17,0);InitializeWave();
 W8(DemoTimer,R8(TimerHi)+6);W8(GamePacingTimer,R8(TimerLo));joust_frontend_mode=JDEMO;
}
#endif
#if defined(__AVR__) && JOUST_NATIVE_VIDEO && WITH_UZENET && !defined(JOUST_C_CHAT_REFERENCE)
extern u8 JoustFrontendGlyph(u8 c) __attribute__((const));
#else
__attribute__((noinline)) u8 JoustFrontendGlyph(u8 c){
 return (u8)(c-'A')<26?c-'A'+0x17:(u8)(c-'0')<10?c-'0'+1:c=='-'?0x31:c=='<'?0x32:c=='>'?0x33:c=='?'?52:c==','?53:c=='.'?54:0;
}
#endif
#define glyph JoustFrontendGlyph
#if defined(__AVR__) && JOUST_NATIVE_VIDEO && !defined(JOUST_C_MENU_DRAW_REFERENCE)
#if WITH_UZENET && JOUST_ONLINE_LEADERBOARD_UI
static void text(void (*tile)(void *,u8,u8,u8),u8 x,u8 y,const char *s){
 char c;while((c=JOUST_READ_BYTE(s,0))){
  u8 g=glyph(c);
  tile(NULL,x++,y,g?JOUST_VIEW_TILE_GLYPH_BASE+g:JoustViewTile_Empty);s++;
 }
}
void JoustFrontend_DrawOnline(void (*tile)(void *,u8,u8,u8)){
 if(joust_frontend_mode==JONLINE){
  const u8 *data=JoustScores_Data();u8 board=R8(MenuSelectDebounceTimer);
  text(tile,3,2,JOUST_PSTR("ONLINE SCORES"));
  text(tile,1,4,board&4?JOUST_PSTR("TWO PLAYERS"):JOUST_PSTR("SOLO"));
  text(tile,14,4,JOUST_PSTR("LEVEL"));tile(NULL,19,4,JOUST_VIEW_TILE_GLYPH_BASE+1+(board&3));
  u8 count=data[109]; /* Show only rows that have actually been fetched. */
  if(count>8)count=8;
  for(u8 i=0;i<count;i++){
   const u8 *row=data+13u*i;u8 y=6+i;
   tile(NULL,1,y,JOUST_VIEW_TILE_GLYPH_BASE+1+row[0]);
   for(u8 j=0;j<8;j++){u8 g=glyph(row[1+j]);tile(NULL,3+j,y,g?JOUST_VIEW_TILE_GLYPH_BASE+g:JoustViewTile_Empty);}
   u32 value=(u32)row[9]|((u32)row[10]<<8)|((u32)row[11]<<16)|((u32)row[12]<<24);
   for(u8 j=0;j<7;j++){tile(NULL,18-j,y,JOUST_VIEW_TILE_GLYPH_BASE+1+value%10);value/=10;}
  }
  if(!count)text(tile,3,9,data[110]==6?JOUST_PSTR("PLEASE WAIT"):data[110]==7?JOUST_PSTR("NO SCORES YET"):JOUST_PSTR("UNAVAILABLE"));
  text(tile,2,16,JOUST_PSTR("LEFT RIGHT BOARD"));text(tile,7,18,JOUST_PSTR("B BACK"));return;
 }
}
#endif
#else
static void text(void (*tile)(void *,u8,u8,u8),u8 x,u8 y,const char *s){
 char c;while((c=JOUST_READ_BYTE(s,0))){
  u8 g=glyph(c);
  tile(NULL,x++,y,g?JOUST_VIEW_TILE_GLYPH_BASE+g:JoustViewTile_Empty);s++;
 }
}
static void text_ram(void (*tile)(void *,u8,u8,u8),u8 x,u8 y,const char *s){
 u8 col=x;char c;
 while((c=*s++)){
  if(c=='\n'){y++;col=x;continue;}
  u8 g=glyph(c);
  tile(NULL,col++,y,g?JOUST_VIEW_TILE_GLYPH_BASE+g:JoustViewTile_Empty);
 }
}
static void draw_skill(void (*tile)(void *,u8,u8,u8),u8 y){
  const char *level;u8 x=4;
  switch(R8(Difficulty)&3){case 0:level=JOUST_PSTR("< BEGINNER >");break;case 1:level=JOUST_PSTR("< INTERMEDIATE >");x=2;break;case 2:level=JOUST_PSTR("< ADVANCED >");break;default:level=JOUST_PSTR("< EXPERT >");x=5;}
  text(tile,x,y,level);
}
void JoustFrontend_BootError(void (*tile)(void *,u8,u8,u8)){
 text(tile,4,9,JOUST_PSTR("SYNTH SOUND"));
 text(tile,2,11,JOUST_PSTR("NO SAMPLE AUDIO"));
}
void JoustFrontend_Draw(void (*tile)(void *,u8,u8,u8)){
 if(joust_frontend_mode==JHIGH || joust_frontend_mode==JENTRY){
  text(tile,3,3,JOUST_PSTR("HIGH SCORES"));
  draw_skill(tile,4);
  const u8 *table=JoustLocalScores_Workspace()+2;
  for(u8 row=0;row<5;row++){
   const u8 *score=table+row*6;u8 y=6+row*2;
   u8 editing=joust_frontend_mode==JENTRY && row==R8(PrevResetState);
   if(editing)tile(NULL,1,y,JOUST_VIEW_TILE_GLYPH_BASE+38);
   tile(NULL,2,y,JOUST_VIEW_TILE_GLYPH_BASE+(editing?score[4]:2+row));
   for(u8 i=0;i<3;i++){
    u8 c=editing?RP(MenuJoyDebounceTimer)[i]:score[3+i];
    tile(NULL,5+i,y,c?JOUST_VIEW_TILE_GLYPH_BASE+c:JoustViewTile_Empty);
   }
   for(u8 i=0;i<6;i++){u8 v=score[i>>1];v=(i&1)?v&15:v>>4;tile(NULL,10+i,y,JOUST_VIEW_TILE_GLYPH_BASE+1+v);}
   tile(NULL,16,y,JOUST_VIEW_TILE_GLYPH_BASE+1);
  }
  if(joust_frontend_mode==JENTRY){
   tile(NULL,5+R8(PrevSelectState),7+R8(PrevResetState)*2,JOUST_VIEW_TILE_GLYPH_BASE+0x31);
   text(tile,3,18,JOUST_PSTR("UP DOWN LETTER"));text(tile,2,20,JOUST_PSTR("A NEXT START SAVE"));
  }
  if(!JoustLocalScores_Workspace()[0])text(tile,3,21,JOUST_PSTR("SD UNAVAILABLE"));
  return;
 }
 #if WITH_UZENET && JOUST_ONLINE_LEADERBOARD_UI
 if(joust_frontend_mode==JONLINE){
  const u8 *data=JoustScores_Data();u8 board=R8(MenuSelectDebounceTimer);
  text(tile,3,2,JOUST_PSTR("ONLINE SCORES"));
  text(tile,1,4,board&4?JOUST_PSTR("TWO PLAYERS"):JOUST_PSTR("SOLO"));
  text(tile,14,4,JOUST_PSTR("LEVEL"));tile(NULL,19,4,JOUST_VIEW_TILE_GLYPH_BASE+1+(board&3));
  u8 count=data[109]; /* Show only rows that have actually been fetched. */
  if(count>8)count=8;
  for(u8 i=0;i<count;i++){
   const u8 *row=data+13u*i;u8 y=6+i;
   tile(NULL,1,y,JOUST_VIEW_TILE_GLYPH_BASE+1+row[0]);
   for(u8 j=0;j<8;j++){u8 g=glyph(row[1+j]);tile(NULL,3+j,y,g?JOUST_VIEW_TILE_GLYPH_BASE+g:JoustViewTile_Empty);}
   u32 value=(u32)row[9]|((u32)row[10]<<8)|((u32)row[11]<<16)|((u32)row[12]<<24);
   for(u8 j=0;j<7;j++){tile(NULL,18-j,y,JOUST_VIEW_TILE_GLYPH_BASE+1+value%10);value/=10;}
  }
  if(!count)text(tile,3,9,data[110]==6?JOUST_PSTR("PLEASE WAIT"):data[110]==7?JOUST_PSTR("NO SCORES YET"):JOUST_PSTR("UNAVAILABLE"));
  text(tile,2,16,JOUST_PSTR("LEFT RIGHT BOARD"));text(tile,7,18,JOUST_PSTR("B BACK"));return;
 }
#endif
 if(joust_frontend_mode==JGAME){
  if(JoustNet_Stalled())text(tile,3,11,JoustNet_Status()==8?JOUST_PSTR("RECONNECTING"):JOUST_PSTR("WAITING INPUT"));
  return;
 }
 if(joust_frontend_mode==JDEMO){text(tile,8,2,JOUST_PSTR("DEMO"));return;}
 if((joust_frontend_mode&3u)==3u){
  if(joust_frontend_mode==JWAIT){
   text(tile,7,3,JOUST_PSTR("UZENET"));
   text(tile,2,6,R8(PlayerCount)?JOUST_PSTR("WAITING READY"):JOUST_PSTR("WAITING PLAYER"));
   text(tile,3,12,JOUST_PSTR("START - OTHERS"));text(tile,5,13,JOUST_PSTR("LATE JOIN"));
   text(tile,6,18,JOUST_PSTR("B CANCEL"));
  }else{
  text(tile,7,9,JOUST_PSTR("PAUSED"));text(tile,8,11,JOUST_PSTR("BACK"));text(tile,8,13,JOUST_PSTR("QUIT"));
  tile(NULL,6,(joust_title_option&128u)?13:11,JoustViewTile_Platform);
  }
#if WITH_UZENET
  if(JoustNet_Playing())for(u8 seat=0;seat<2;seat++){
   if(joust_frontend_mode==JWAIT && seat>R8(PlayerCount))break;
   u8 y=(joust_frontend_mode==JWAIT?8:16)+seat*2;text(tile,2,y,seat?JOUST_PSTR("P2"):JOUST_PSTR("P1"));
   const u8 *name=JoustNet_Name(seat);
   for(u8 i=0;i<8;i++){
    u8 g=glyph(name[i]);
    tile(NULL,5+i,y,g?JOUST_VIEW_TILE_GLYPH_BASE+g:JoustViewTile_Empty);
   }
  }
#endif
  return;
 }
 if(joust_frontend_mode==JTITLE){
  text(tile,5,9,JOUST_PSTR("1 PLAYER"));text(tile,5,11,JOUST_PSTR("2 PLAYERS"));
  text(tile,5,13,JOUST_PSTR("UZENET"));tile(NULL,3,9+joust_title_option*2,JoustViewTile_Platform);
  draw_skill(tile,18);
 }else{
  text(tile,6,8,JOUST_PSTR("UZENET"));
  const char *message;
  u8 phase=JoustNet_Phase(),reason=JoustNet_Reason();
  u8 syncing=joust_frontend_mode!=JERROR && phase>=JNET_UPLOAD && phase<=JNET_JOIN_COMMIT;
  const char *live=(!syncing && !(joust_frontend_mode==JERROR && reason==255))?JoustNet_StatusText():NULL;
  if(live){
   text_ram(tile,1,12,live);
  }else{
   if(joust_frontend_mode==JERROR){
    if(reason==255)message=JOUST_PSTR("UPDATE ESP FIRMWARE");
    else if(reason==254)message=JOUST_PSTR("CONNECTION TIMEOUT");
    else if((reason>>4)==3 || reason==0x26)message=JOUST_PSTR("GAME DESYNC");
    else if(reason==0x27)message=JOUST_PSTR("DELAY MISMATCH");
    else if(reason==0x2a)message=JOUST_PSTR("SYNC FAILED");
    else message=JOUST_PSTR("CONNECTION ERROR");
   }else if(syncing)message=JOUST_PSTR("SYNCING GAME");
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
  }
  if(!syncing)text(tile,5,18,JOUST_PSTR("B CANCEL"));
 }
}

#endif
