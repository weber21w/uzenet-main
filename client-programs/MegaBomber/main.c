#include <avr/pgmspace.h>
#include <avr/interrupt.h>
#include <avr/wdt.h>
#include <string.h>
#include "emulator_hints.h"

#ifndef MAP
#define MAP 4
#endif

#if MAP == 20
#include "data/graphics/map20/defines.inc"
#endif

#include "arena_layout.h"
#ifdef MB_RESIDENT_PROTOTYPE
#define pallet mb_map_palette
#endif
#include "data/graphics/pallet.inc"
#ifdef MB_RESIDENT_PROTOTYPE
#undef pallet
#endif
#include "data/strings.inc"
#include "data/graphics/mapincludes.inc"
#include "data/graphics/spriteoffsets.inc"
#include "data/graphics/gui/guitiles.inc"
#include "data/graphics/sprites.inc"
#include "data/graphics/frames.inc"
#include <uzebox.h>
#include <stdint.h>

#ifndef MEGABOMBER_ADPCM
#include "data/patches.inc"
#include "musicstream.h"
#endif
#include "data/music.inc"
#ifdef MEGABOMBER_ADPCM
#include "adpcm_audio.h"
#endif

#if MB_NET_PROFILE
volatile u8 mb_net_stage;
#define MB_NET_STAGE(v) (mb_net_stage=(v))
#else
#define MB_NET_STAGE(v) ((void)0)
#endif
#include "engine.h"

#if MB_NET_TEST
static void MbNetHashBytes(u32 *hash,const void *data,u16 count){
   const u8 *p=data;
   while(count--) *hash=(*hash ^ *p++)*16777619UL;
}
static u32 MbNetStateHash(void){
#if MB_NET_PIPELINE
   u32 h;
   memcpy(&h,mb_net.rx.data+22,4);
#else
   u32 h=2166136261UL;
#endif
   /* Called after RestoreBackground: only logical arena tiles, not transient
    * sprite RAM-tile indices, audio state or wall-clock VSync counters. */
#if MB_NET_PIPELINE
   /* Fold one arena row and one entity/control slice per logical frame. This keeps checkpoint work inside the ordinary frame budget. */
   u8 y=mb_net_frame&31;
   if(y>ARENA_END_Y-ARENA_START_Y) y-=ARENA_END_Y-ARENA_START_Y+1;
   y+=ARENA_START_Y;
#else
   for(u8 y=ARENA_START_Y;y<=ARENA_END_Y;y++)
#endif
      for(u8 x=ARENA_START_X;x<=ARENA_END_X;x++){
         u8 t=GetMapTile(x,y); MbNetHashBytes(&h,&t,1);
      }
#if MB_NET_PIPELINE
   u8 part=mb_net_frame&31;
   if(part<4) MbNetHashBytes(&h,&mb_pl[part],sizeof mb_pl[0]);
   else if(part<20) MbNetHashBytes(&h,&mb_bm[part-4],sizeof mb_bm[0]);
   else if(part==20){
      MbNetHashBytes(&h,&prng,sizeof prng);
      MbNetHashBytes(&h,&roundtime,sizeof roundtime);
      MbNetHashBytes(&h,&gamestate,1); MbNetHashBytes(&h,&score,1);
   }else if(part==21) MbNetHashBytes(&h,padstate,sizeof padstate);
   else if(part==22) MbNetHashBytes(&h,oldpadstate,sizeof oldpadstate);
   else if(part==23){
      const u8 hazards[]={block_minx,block_miny,block_maxx,block_maxy,
         block_dir,block_x,block_y,block_z,block_off,block_time,blip};
      MbNetHashBytes(&h,hazards,sizeof hazards);
   }
#else
   MbNetHashBytes(&h,mb_pl,sizeof mb_pl);
   MbNetHashBytes(&h,mb_bm,sizeof mb_bm);
   MbNetHashBytes(&h,&prng,sizeof prng);
   MbNetHashBytes(&h,&roundtime,sizeof roundtime);
   MbNetHashBytes(&h,&gamestate,1);
   MbNetHashBytes(&h,&score,1);
   MbNetHashBytes(&h,padstate,sizeof padstate);
   MbNetHashBytes(&h,oldpadstate,sizeof oldpadstate);
   const u8 hazards[]={block_minx,block_miny,block_maxx,block_maxy,
      block_dir,block_x,block_y,block_z,block_off,block_time,blip};
   MbNetHashBytes(&h,hazards,sizeof hazards);
#endif
   return h;
}
static void MbNetScreen(void){
   HideSprites(0,MAX_SPRITES);
   SetTileTable(GuiTiles); FillScreen(BLANKT); RamifyFont(0,RAM_TILES_COUNT);
}
#if MB_NET_HAS_STATUS_UI
static void __attribute__((noinline)) MbNetPrintStatus(u8 row,char *s){
   for(u8 r=0;r<MB_NET_STATUS_ROWS;r++){
      CompPrint(2,row+r,PSTR("                          "));
      if(!*s) continue;
      u8 len=0;
      while(s[len] && s[len]!='\n') len++;
      char end=s[len];
      s[len]=0;
      CompPrintRam(len<30u?(u8)((30u-len)>>1):0u,row+r,s);
      s+=len+(end=='\n');
   }
}
static void MbNetStatusScreen(char *status){
   MbNetPrintStatus(15,status);
}
#endif
static void MbNetConnectScreen(void){
   MbNetScreen();
   CompPrint(9,3,PSTR("UZENET LOBBY"));
   CompPrint(10,15,PSTR("CONNECTING"));
   CompPrint(5,18,PSTR("START TO READY"));
   CompPrint(5,20,PSTR("EMPTY SLOTS USE CPU"));
   FadeIn(1,false);
}
static void MbNetLobbyScreen(u8 ready){
   for(u8 slot=0;slot<4;slot++){
      u8 y=7+slot*2,bit=1u<<slot;char name[14];
      char label[3]={'P',(char)('1'+slot),0};
      CompPrint(3,y,PSTR("                          "));
      CompPrintRam(3,y,label);
      if(!(uzenet_network_mask&bit))CompPrint(7,y,PSTR("CPU"));
      else{
         if(UzeNetGetPlayerName(slot,name,13))CompPrintRam(7,y,name);
         else CompPrint(7,y,PSTR("PLAYER"));
         CompPrint(23,y,(ready&bit)?PSTR("READY"):PSTR("WAIT"));
      }
   }
}
static void MbNetRosterScreen(void){
   FadeOut(1,true);
   MbNetScreen();
   CompPrint(8,4,PSTR("ROUND PLAYERS"));
   for(u8 slot=0;slot<4;slot++){
      u8 y=7+slot*2;
      char name[14];
      char label[3]={'P',(char)('1'+slot),0};
      CompPrintRam(4,y,label);
      if(!(uzenet_network_mask & (1u<<slot))) CompPrint(9,y,PSTR("CPU"));
      else if(UzeNetGetPlayerName(slot,name,13)) CompPrintRam(9,y,name);
      else CompPrint(9,y,PSTR("PLAYER"));
      if(mb_net_error){ MbNetFaultScreen(); return; }
   }
   FadeIn(1,true);
   WaitVsync(120);
   FadeOut(1,true);
   /* LoadLevel follows immediately and reconstructs every gameplay tile. */
   SetTileSet();
}
static void MbNetFaultScreen(void){
#if MB_NET_HAS_STATUS_UI
   char status[MB_NET_STATUS_MAX+1];
   bool has_status=MbNetFetchStatus(status,MB_NET_STATUS_MAX,
      (u8)(UM_TXT_WAIT_PLAYER|UM_TXT_PREFER_NAME|UM_TXT_SHOW_CODE));
#endif
   MbNetScreen();
#if MB_NET_HAS_STATUS_UI
   if(has_status) MbNetPrintStatus(8,status);
   else
#endif
   CompPrint(7,8,PSTR("NETWORK STOPPED"));
   CompPrint(5,11,PSTR("RESET ALL CONSOLES"));
   vram[16+13*30]=mb_net_error/100;
   vram[17+13*30]=(mb_net_error/10)%10;
   vram[18+13*30]=mb_net_error%10;
   FadeIn(1,false);
   for(;;){ MbReadControllers(); WaitVsync(1); }
}
#endif

/* MegaBomber deliberately compiles the kernel with NO_SOFT_RESET: resetting
 * the AVR would simply restart whichever arena ROM is currently flashed.
 * Instead, the normal B+Y+SELECT+START chord writes a warm-cache frontend
 * handoff and asks Bootloader5 to flash bundle record zero.  In ADPCM that is
 * the dedicated Mode-1 BASE ROM; in MIDI it remains MAP0.  If the chainload
 * cannot be started, fall back to the stock watchdog reset/bootloader path. */
void MbSoftResetToBase(void){
   u8 cache=MB_RESUME_CACHE_ASSETS;
#ifdef MEGABOMBER_ADPCM
   cache|=MbAdpcmCacheMask();
#endif
   if(uzenet_active) UzeNetLeave();
   BootFsResumeWrite((u8)(MB_RESUME_TARGET_FRONTEND|MAP),gameoptions,playerslots,
                     playerteams,cpu_difficulty,cache,0U,0U,1U);
   if(BootFsBootBase()) return; /* success never returns */
   BootFsResumeClear();
   cli();
   wdt_enable(WDTO_15MS);
   for(;;){}
}

/* Manual sprite preparation must never consume a VSync that happened while
 * ProcessSprites() was still running.  Discard any stale boundary and require
 * a genuinely new one, so an occasional overrun drops one frame and immediately
 * regains phase instead of starting the next frame already late. */
static void WaitFreshVsync(void){
#if STACK_DIAG
   if(GetVsyncFlag()) VideoModeDiagNoteMissedFrame();
#endif
   ClearVsyncFlag();
   while(!GetVsyncFlag()){}
   ClearVsyncFlag();
#ifdef MEGABOMBER_COPROC
   MbAdpcmService();
#endif
}

#ifdef MEGABOMBER_COPROC
static void __attribute__((noinline)) MbNetBotTakeover(void){
   u8 rp=0;
   for(u8 slot=0;slot<MAX_PLAYERS;slot++){
      u8 type=(playerslots>>(slot<<1))&3;
      if(type==2) continue;
      if(!(uzenet_local_mask & (1u<<slot))) bot_mask|=(u8)(1u<<rp);
      rp++;
   }
   mb_net.pending=0; mb_net.length=0; mb_net_error=0;
   UzeNetLeave();
   MbChatShowBanner(PSTR("PEER LEFT: BOTS IN"));
}
#endif

int main(){
   EmulatorHint(EMU_HINT_SPEED,0);
   /* The bundled kernel leaves DDRC black until the first explicit FadeIn(). */
   InitStackWatermark();
   EngineInit();
#ifdef MB_RESIDENT_FRONTEND
   for(;;){
      if(!guistate){
         StopSong(); FadeOut(1,true);
         if(uzenet_active) UzeNetHandoff();
         SpiRamWriteU8(1,0xd024,0x47);SpiRamWriteU8(1,0xd026,score);
         BootFsResumeWrite(selected_map,gameoptions,playerslots,playerteams,cpu_difficulty,
            (u8)(MB_RESUME_CACHE_ASSETS|MbMidiCacheMask()),uzenet_active,uzenet_local_mask,uzenet_seed);
         if(!BootFsBootBundle(selected_map)) FatalLoadBaseRom();
      }else Gui();
   }
#endif

  
 
GAME_TOP:
      MB_NET_STAGE(1);
#ifdef MEGABOMBER_COPROC
      /* Keep manual sprite ownership through active gameplay frames so a VSync
       * landing during VBlank audio/net service never runs a duplicate 76k-cycle
       * automatic ProcessSprites() inside VideoModeVsync(). Also run pipelined
       * UzeNet RX + Coproc audio service at sync_pulse==20 BEFORE RestoreBackground()
       * so UART RX gets +6 extra lines of bottom VBlank and sprites stay visible
       * while waiting for peers. */
      if(uzenet_active && !guistate && gamestate && !(gamestate&STARTMATCH)){
         if(!mb_net.pending) RestoreBackground();
         manual_sprite_processing=1;
         MB_NET_STAGE(2);
         bool frame_ready=UzeNetFrameStep();
         MB_NET_STAGE(4);
         if(!frame_ready){
            if(mb_net_error){ MbNetBotTakeover(); }
            else{ WaitVsync(1); goto GAME_TOP; }
         }
         MbAdpcmService();
         ClearVsyncFlag();
      }
      RestoreBackground();
      if(guistate || !gamestate || (gamestate&STARTMATCH))
         manual_sprite_processing=0;
#else
      /* Before a new logical frame reads or mutates VRAM-backed gameplay/map
         state, force any published RAM-tile overlays from the previous frame
         back to their underlying logical tiles. */
      RestoreBackground();
      manual_sprite_processing=0;

      if(uzenet_active && !guistate && gamestate && !(gamestate&STARTMATCH)){
         /* Keep presenting the completed sprite tiles while the transport
            waits. Re-running the compositor in every VSync steals foreground
            time from the UART pump without producing a new simulation frame. */
         manual_sprite_processing=1;
         MB_NET_STAGE(2);
         bool frame_ready=UzeNetFrameStep();
         MB_NET_STAGE(4);
         manual_sprite_processing=0;
         if(!frame_ready){ WaitVsync(1); goto GAME_TOP; }
         /* Network wait time is not game/render work. Do not discard another
            complete frame merely because a VSync occurred during that wait. */
         ClearVsyncFlag();
      }
#endif
      Input();
      Gui();
      /* A GUI function returns when it changes to another GUI state.  Do not
         run one hidden gameplay frame between Main -> Setup -> Map Select. */
      if(guistate || !gamestate)
         goto GAME_TOP;
      Logic();
      MB_NET_STAGE(5);
      /* Logic may contain legacy blocking waits (level construction, round
         transitions), so leave automatic VSync sprite handling enabled through
         Logic().  Once state is final, claim sprite ownership and build the
         frame immediately: there is deliberately no WaitVsync() between Logic
         and ProcessSprites(). */
      manual_sprite_processing=1;
      Render();
      LevelSpecial();
#if MB_NET_TEST && MB_NET_PIPELINE && defined(MB_RESIDENT_MIDI)
      /* Composition changes private pixels, not shared simulation. Start UART
         transmission before SPI sprite work so the reply can arrive meanwhile. */
      MbNetQueueFrame();
#endif
      /* If input/logic/rendering already consumed the current frame, do not
         begin the RAM-tile compositor late. Discard that stale boundary and
         give ProcessSprites() a clean full-frame budget. */
      if(GetVsyncFlag())
         WaitFreshVsync();
      MB_NET_STAGE(6);
      ProcessSprites();
#ifdef MEGABOMBER_COPROC
      MbCoprocDrawSpeakers((u8)((roundtime>>3)&1u));
#endif
      MB_NET_STAGE(7);
#if MB_NET_TEST && MB_NET_PIPELINE
#ifndef MB_RESIDENT_MIDI
      MbNetQueueFrame();
#endif
      if(uzenet_active) WaitVsync(1);
      else WaitFreshVsync();
#else
      WaitFreshVsync();
#endif
      MB_NET_STAGE(8);
   goto GAME_TOP;

  

   return 0;
}
