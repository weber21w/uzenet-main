#include "gamedefines.h"
#if MAP == 24
#include "pipe_panic.h"
#endif
#if UART
#include "kernel/uart_ring.h"
#endif
#include "uzenet.h"
#include "debug_eeprom.h"

/* bot.h is included before logic.h, but the bot boundary commit path uses the
   shared igloo-footprint predicates implemented in logic.h.  Give C99 their
   exact internal-linkage signatures here so those calls cannot become implicit
   extern declarations.  The definitions remain single-source in logic.h. */
#if MAP == 2
static inline bool Map12UnderIgloo(u8 x,u8 y);
#elif MAP == 27
static inline bool Map27UnderIgloo(u8 x,u8 y);
#endif

#if defined(MEGABOMBER_COPROC)
u8 *MbPhaseScratch(void){ return mb_phase_scratch; }
#elif !defined(MB_DISABLE_AI)
/* AI danger, sprite source bytes and menu names have disjoint lifetimes.
 * BotFrameTick rebuilds danger before using it and blocks automatic sprite
 * composition while it owns the scratch. BotResetAll clears it on round start. */
_Static_assert(sizeof(bot_danger)>=32,"phase scratch holds one packed sprite");
u8 *MbPhaseScratch(void){ return bot_danger[0]; }
#endif

#ifdef MB_DISABLE_AI
/* NO_AI removes the planner itself, not the tiny direction/grid helpers that
   shared gameplay code also uses. Keep those helpers here so an AI-isolation
   build is otherwise source-identical to release. */
#define BOT_DIR_UP       0
#define BOT_DIR_DOWN     1
#define BOT_DIR_LEFT     2
#define BOT_DIR_RIGHT    3
#define BOT_DIR_NONE     255
static inline bool BotIsCpu(u8 p){ return (bot_mask&(u8)(1u<<p))!=0; }
static inline u8 BotPadDir(u16 pad){
   if(pad&BTN_UP) return BOT_DIR_UP;
   if(pad&BTN_DOWN) return BOT_DIR_DOWN;
   if(pad&BTN_LEFT) return BOT_DIR_LEFT;
   if(pad&BTN_RIGHT) return BOT_DIR_RIGHT;
   return BOT_DIR_NONE;
}
static inline u8 BotFacingDir(u8 state){
   if(state&UP) return BOT_DIR_UP;
   if(state&LEFT) return BOT_DIR_LEFT;
   if(state&RIGHT) return BOT_DIR_RIGHT;
   return BOT_DIR_DOWN;
}
static inline u8 BotFieldX(u8 cx){ return (u8)(ARENA_START_X+(cx<<1)); }
static inline u8 BotFieldY(u8 cy){ return (u8)(ARENA_START_Y+(cy<<1)); }
static inline bool BotMapAligned(u8 x,u8 y){
   /* Keep the coordinate conversion origin-relative even though the current
      arena begins at (0,0).  The unsigned span check also rejects wrapped
      coordinates before they can become a 15x11 field index. */
   u8 ay=(u8)(y-ARENA_START_Y);
   return x<=ARENA_END_X && ay<ARENA_H*2U && !((x|ay)&1U);
}
static void BotFrameTick(void){
   for(u8 p=0;p<MAX_PLAYERS;p++) if(BotIsCpu(p)) padstate[p]=0;
}
static void BotResetAll(void){ bot_mask=0; }
static inline void BotDangerQueueBomb(u8 b){ (void)b; }
#elif defined(MEGABOMBER_COPROC)
#include "coproc/coproc_bot.h"
#else
#include "bot.h"
#endif
/* input.h uses IsBombFace() in the MAP17 movement gate, while the inline
   definition lives later in logic.h.  Give C99 the exact linkage/signature
   before input.h so this does not become an implicit external declaration. */
static inline bool IsBombFace(u8 t,u8 dir);
#ifdef MEGABOMBER_COPROC
#include "coproc/coproc_chat.h"
#endif
#include "input.h"
#include "previewstream.h"
#include "bootfs.h"
#ifdef MB_DEBUG_EEPROM
#include "bundle.h"
#include "kernel/spiram.h"
#ifdef MEGABOMBER_ADPCM
#include "data/adpcm4_music.inc"
#endif
static void MbDbgSpi24(u8 slot,u32 addr,u8 len){
   while(len--){ MbDbgWrite(slot++,SpiRamReadU8((u8)(addr>>16),(u16)addr)); addr++; }
}
#endif
#include "logic.h"
#include "gui.h"
#include "render.h"

#if MB_NET_TEST
/* Initialization buffers must leave the stack before the battle loop starts. */
__attribute__((noinline,noclone))
#endif
void EngineInit(){
#if UART
   UartInit();
#endif
   MbDbgWrite(0x7F,0xE9); /* pass149 direct cache-handoff trace version */
   MbDbgWrite(0,0xE0);
   u8 resume_options=0;
   u8 resume_slots=0;
   u8 resume_teams=0;
   u8 resume_difficulty=2;
   u8 resume_adpcm_cache=0;
   u8 resume_source_map=MAP;
   u8 resume_net_active=0,resume_net_local_mask=0,resume_net_seed=1;
#if MAP == 0 && defined(MEGABOMBER_BASE_PARENT)
   u8 resume_net_request=0;
#endif
   u8 resume=BootFsResumeRead(MAP,&resume_options,&resume_slots,&resume_teams,&resume_difficulty,&resume_adpcm_cache,&resume_source_map,
                              &resume_net_active,&resume_net_local_mask,&resume_net_seed);
   if(resume){
      /* Pass266 exposes only three CPU tiers. Legacy 4..6 resumes map to the
         new middle tier and 7..9 to the new high tier. */
      if(!resume_difficulty) resume_difficulty=1;
      else if(resume_difficulty>3) resume_difficulty=(resume_difficulty>=7)?3:2;
      resume_adpcm_cache=BootFsAdoptResumeCache(resume_adpcm_cache);
   }

/* Gameplay ROMs are records in the same bundle and are entered only after the
   title loader has sized SPI RAM and verified the persistent caches.  A valid
   one-shot handoff is therefore the only child-side storage gate. */
#ifdef MEGABOMBER_ADPCM
   if(!resume) FatalLoadBaseRom();
   resume_adpcm_cache|=(MB_RESUME_CACHE_ASSETS|MB_ADPCM_CACHE_MENU|MB_ADPCM_CACHE_GAME);
#else
#ifdef MEGABOMBER_BASE_PARENT
   if(!resume) FatalLoadBaseRom();
#else
#if MAP != 0
   if(!resume) FatalLoadBaseRom();
#endif
#endif
#endif

#ifdef MEGABOMBER_ADPCM
   MbDbgWrite(1,0xE1);
   PreviewStreamInit();
#ifdef MB_DEBUG_EEPROM
   MbDbgWrite(0x20,0xC1);
   MbDbgSpi24(0x22,(u32)(MB_BUNDLE_PREVIEW_SPI_BASE+(MB_BUNDLE_PREVIEW_COUNT-1U)*MB_BUNDLE_PREVIEW_SLOT_SIZE),8);
   MbDbgSpi24(0x2A,(u32)MB_BUNDLE_PREVIEW_SPI_BASE,8);
   MbDbgSpi24(0x32,(u32)MB_BUNDLE_ASSET_SIG_ADDR,8);
   MbDbgSpi24(0x3A,(u32)(MB_BUNDLE_TROPHY_SPI_BASE+512U),8);
   MbDbgWrite(0x6B,BootFsDebugSpiBanks());
#endif
   MbDbgWrite(2,0xE2);
   MbAdpcmInit(resume_adpcm_cache,(u8)(resume==MB_RESUME_GAME));
#ifdef MEGABOMBER_COPROC
   MbChatInit();
#endif
#ifdef MB_DEBUG_EEPROM
   MbDbgSpi24(0x43,(u32)(MB_BUNDLE_PREVIEW_SPI_BASE+(MB_BUNDLE_PREVIEW_COUNT-1U)*MB_BUNDLE_PREVIEW_SLOT_SIZE),8);
   MbDbgSpi24(0x4B,(u32)MB_BUNDLE_PREVIEW_SPI_BASE,8);
   MbDbgSpi24(0x53,(u32)MB_BUNDLE_ASSET_SIG_ADDR,8);
   MbDbgSpi24(0x5B,((u32)MB_BUNDLE_ADPCM_SPI_BANK<<16)+MB_ADPCM4_COMMON_AUDIO_BYTES,8);
   MbDbgSpi24(0x63,((u32)MB_BUNDLE_ADPCM_SPI_BANK<<16),8);
   MbDbgWrite(0x6C,MbAdpcmReady()?0xD1:0xD0);
#endif
   MbDbgWrite(3,0xE3);
#else
#ifdef MEGABOMBER_BASE_PARENT
   if(!MusicStreamInit() || !PreviewStreamInit()) FatalLoadBaseRom();
#else
#if MAP == 0
   MusicStreamInit();
   PreviewStreamInit();
#else
   if(!MusicStreamInit() || !PreviewStreamInit()) FatalLoadBaseRom();
#endif
#endif
#endif
#ifndef MEGABOMBER_ADPCM
   InitMusicPlayer(patches);
   MbMidiRestoreTheme(resume_adpcm_cache);
#endif
#ifndef MB_RESIDENT_MIDI
   SetSpritesTileTable((const char *)GameSprites);
#endif
   level = 0;
   SetTileSet();
   HideSprites(0,MAX_SPRITES);
   SetMasterVolume(NORMAL_VOL);

   if(resume){
      gameoptions=resume_options;
      playerslots=resume_slots;
      playerteams=resume_teams;
      cpu_difficulty=resume_difficulty;
#if MAP == 0 && defined(MEGABOMBER_BASE_PARENT)
      resume_net_request=(resume_net_active==MB_RESUME_NET_CONNECT);
#endif
      uzenet_active=(resume_net_active==1U);
      uzenet_local_mask=resume_net_local_mask;
      uzenet_seed=resume_net_seed;
      uzenet_network_mask=uzenet_active?uzenet_local_mask:0;
      uzenet_epoch=0;

#ifdef MB_RESIDENT_FRONTEND
      if(uzenet_active && !UzeNetResume()) FatalLoadBaseRom();
      {
         extern u8 mb_resident_target;
         u8 state[4]; SpiRamReadInto(1,0xd024,state,4);
         if(mb_resident_target==29 && state[0]==0x4d && (state[1]==GVICTORYMENU || state[1]==GSETUPMENU || state[1]==GMAPSELECTMENU) && state[3]<=4){
            SpiRamWriteU8(1,0xd024,0);
            selected_map=resume_source_map;
            guistate=state[1];gamestate=0;score=guistate==GVICTORYMENU?state[2]:0;numplayers=state[3];
            SpiRamReadInto(1,0xd028,mb_pl,sizeof mb_pl);
            SeedPrng(uzenet_active?uzenet_seed:7);
            if(guistate!=GVICTORYMENU) StartSong(SETUP_SONG_OFFSET);
            FadeIn(2,false);
            return;
         }
         SpiRamWriteU8(1,0xd024,0); /* a cold title entry must not reuse old UI state */
      }
#endif
      if(resume==MB_RESUME_GAME){
         selected_map=MAP;
         score=0;
#ifdef MB_RESIDENT_MIDI
         if(SpiRamReadU8(1,0xd024)==0x47) score=SpiRamReadU8(1,0xd026);
         SpiRamWriteU8(1,0xd024,0);
#endif
         /* Room is authoritative after a ROM flash: discard stale UART bytes,
            rediscover !M masks, and reacquire the fixed STATE snapshot. */
         if(uzenet_active && !UzeNetResume()){ uzenet_active=0; FatalLoadBaseRom(); }
         SeedPrng(uzenet_active?uzenet_seed:7);
         if(uzenet_active && !UzeNetGameLoaded()){ uzenet_active=0; FatalLoadBaseRom(); }
         guistate=0;
         gamestate=STARTMATCH;

         /* Kernel startup already left the DAC black before any gameplay
            resume/SD loading. Keep fade state black until STARTMATCH builds
            the arena. */
         fadeStep=0;
         fadeActive=false;
         return;
      }
      /* FRONTEND/SETUP handoffs preserve the most recently selected arena.
         The dedicated BASE consumes the title and sends MAP0 a SETUP handoff. */
      selected_map=resume_source_map;
   }

   if(resume!=MB_RESUME_FRONTEND && resume!=MB_RESUME_SETUP){
      numplayers = 3;
      playerslots = 0x54U; /* MAN,CPU,CPU,CPU packed as four 2-bit slots */
   }

#if MAP == 0 && defined(MEGABOMBER_BASE_PARENT)
   if(resume==MB_RESUME_SETUP){
      /* BASE selected LOCAL or UZENET in Mode 1.  The connection transaction
         stays in MAP0 so the proven Mode-3 UART ring/timing remains unchanged;
         once it completes we enter setup directly. */
      if(resume_net_request){
         u8 local_count=UzeNetLocalPlayersMenu();
         if(!local_count || !UzeNetConnect(local_count)){
            if(uzenet_active) UzeNetLeave();
            ReturnToBaseTitle();
            return;
         }
         if((uzenet_local_mask & (u8)~uzenet_network_mask) && !UzeNetPendingJoinScreen()){
            UzeNetLeave();
            ReturnToBaseTitle();
            return;
         }
         playerslots=UzeNetSlotsFromMask(uzenet_network_mask);
      }
      StartSong(SETUP_SONG_OFFSET);
      guistate=GSETUPMENU;
      gamestate=STARTMATCH;
      SeedPrng(uzenet_active?uzenet_seed:7);
      return;
   }
#endif

   FadeIn(1,false);
   //Intro();

#if !defined(MEGABOMBER_BASE_PARENT) && !defined(MEGABOMBER_ADPCM)
StartSong(TITLE_SONG_OFFSET);
#else
/* Dedicated-BASE builds never own the title in gameplay MAP0. */
StartSong(SETUP_SONG_OFFSET);
#endif

u8 f=32;



for(int i=0;i<VRAM_TILES_V*VRAM_TILES_H;i++)
vram[i] = RAM_TILES_COUNT+15;
while(false){
f++;
//f = 1;

if(f > 1)
f = 0;
SetTileTable(GuiTiles);
DoHideSprites();
ResetSpriteCount();
DrawSpriteTile(16,16,0 ,0,0,0);

  WaitVsync(15);

  }

#ifdef MEGABOMBER_BASE_PARENT
  guistate = GSETUPMENU;
#else
  guistate = GMAINMENU;
#endif
  gamestate = STARTMATCH;
  SeedPrng(7);
//  srand(122);



}


void Engine(){
/*   EngineInit();

   while(true){
      Input();
      Logic();
      Render();
   }
*/
}
