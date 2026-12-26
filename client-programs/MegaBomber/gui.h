void FillScreen(u8 t){
   for(int i=0;i<VRAM_TILES_H*VRAM_TILES_V;i++)
      vram[i] = t+RAM_TILES_COUNT;
}

/*void GuiFillScreen(){
   for(u8 y=0;y<VRAM_TILES_V;y+=2)
   for(u8 x=0;x<VRAM_TILES_H;x+=2){
      SetMapTile(x  ,y  ,0);
      if(x<14){SetMapTile(x+1,y  ,1);}
      if(y<11){SetMapTile(x  ,y+1,2);}
      if(x<14 && y<11){SetMapTile(x+1,y+1,3);}
   }
}
*/
void BlankCursor(u8 x, u8 y, u8 w, u8 h){
   for(u8 j=0;j<=h;j++)
   for(u8 i=0;i<w;i++)
      SetTile(x+i,y+j,BLANKT);
}

void DrawCursor(u8 x, u8 y){
   SetMapTile(x,y,CURSORSTART);
}

static void DrawMenuRaw(u8 x,u8 y,u8 w,u8 h,u8 frame,u8 blank){
   /* frame/blank are already VRAM tile indices. Normal menus pass ROM-backed
      indices; the in-game pause menu passes RAM-backed indices. */
   vram[((u16)y*VRAM_TILES_H)+x] = frame+0;
   vram[((u16)y*VRAM_TILES_H)+x+w] = frame+1;
   vram[((u16)(y+h)*VRAM_TILES_H)+x] = frame+3;
   vram[((u16)(y+h)*VRAM_TILES_H)+x+w] = frame+2;

   bool flop=true;
   for(u8 i=x+1;i<x+w;i++){
      vram[((u16)y*VRAM_TILES_H)+i] = frame+5-flop;
      vram[((u16)(y+h)*VRAM_TILES_H)+i] = frame+4+flop;
      flop=!flop;
   }

   flop=true;
   for(u8 i=y+1;i<y+h;i++){
      vram[((u16)i*VRAM_TILES_H)+x] = frame+7-flop;
      vram[((u16)i*VRAM_TILES_H)+x+w] = frame+6+flop;
      flop=!flop;
   }

   for(u8 yy=y+1;yy<y+h;yy++)
      for(u8 xx=x+1;xx<x+w;xx++)
         vram[((u16)yy*VRAM_TILES_H)+xx]=blank;
}

void DrawMenu(u8 x,u8 y,u8 w,u8 h){
   DrawMenuRaw(x,y,w,h,(u8)(RAM_TILES_COUNT+MENUSTART),
      (u8)(RAM_TILES_COUNT+BLANKT));
}

void DrawOpeningMenu(u8 x, u8 y, u8 w, u8 h, int speed){
   u8 mt;
   u8 count;
   mt = 1;
   count = speed;
   while(mt<w+1){//open horizontally
      DrawMenu(x,y,mt,1);
	  if(speed < 0){
         WaitVsync(abs(speed));
	  }
	  else{
	     if(!count){WaitVsync(1);count=speed;}else{count--;}
	  }
	  mt++;
   }
   mt = 1;
   count = speed;
   while(mt<h+1){
      DrawMenu(x,y,w,mt);
	  if(speed < 0){
         WaitVsync(abs(speed));
	  }
	  else{
	     if(!count){WaitVsync(1);count=speed;}else{count--;}
	  }
	  mt++;
   }
}


/* User-facing failures are deliberately numeric.  The source tree keeps the
   lookup table; release ROMs carry only "ERROR" plus the number. */
#define MB_ERR_SPI_INIT       1U
#define MB_ERR_SPI_SIZE       2U
#define MB_ERR_BOOTLOADER     3U
#define MB_ERR_FS_GENERIC    10U
#define MB_ERR_ASSET_LOAD    20U
#define MB_ERR_ASSET_CHECK   21U
#define MB_ERR_AUDIO_SIZE    30U
#define MB_ERR_AUDIO_LOAD    31U
#define MB_ERR_AUDIO_CHECK   32U
#define MB_ERR_CACHE_HANDOFF 40U
#define MB_ERR_UZENET        50U

static void DrawErrorNumber(u8 x,u8 y,u8 code){
   CompPrintNum(x,y,code);
}

#if MAP == 0
static u8 BootFsUserError(u8 diag){
   if(MB_BOOTFS_DIAG_IS_FS_ERR(diag))
      return (u8)(MB_ERR_FS_GENERIC+MB_BOOTFS_DIAG_FS_ERR_CODE(diag));
   if(diag==MB_BOOTFS_DIAG_NO_LOADER) return MB_ERR_BOOTLOADER;
   if(diag==MB_BOOTFS_DIAG_SPIRAM) return MB_ERR_SPI_INIT;
   if(diag==MB_BOOTFS_DIAG_ASSET_LOAD) return MB_ERR_ASSET_LOAD;
   if(diag==MB_BOOTFS_DIAG_ASSET_VERIFY) return MB_ERR_ASSET_CHECK;
   if(diag==MB_BOOTFS_DIAG_ADPCM_CAPACITY) return MB_ERR_AUDIO_SIZE;
   if(diag==MB_BOOTFS_DIAG_ADPCM_LOAD) return MB_ERR_AUDIO_LOAD;
   if(diag==MB_BOOTFS_DIAG_ADPCM_VERIFY) return MB_ERR_AUDIO_CHECK;
   return MB_ERR_FS_GENERIC;
}

void FatalSpiRamRequirement(u8 detected_banks){
   SetTileTable(GuiTiles);
   HideSprites(0,MAX_SPRITES);
   FillScreen(BLANKT);
   RamifyFont(0,32);
   DrawMenu(7,9,15,4);
   DrawErrorNumber(13,11,detected_banks?MB_ERR_SPI_SIZE:MB_ERR_SPI_INIT);
   WaitVsync(1);
   FadeIn(1,false);
   for(;;) WaitVsync(1);
}

void FatalBootFsRequirement(u8 diag){
   SetTileTable(GuiTiles);
   HideSprites(0,MAX_SPRITES);
   FillScreen(BLANKT);
   RamifyFont(0,32);
   DrawMenu(7,9,15,4);
   DrawErrorNumber(13,11,BootFsUserError(diag));
   WaitVsync(1);
   FadeIn(1,false);
   for(;;) WaitVsync(1);
}

void FatalLoadBaseRom(void){
   SetTileTable(GuiTiles);
   HideSprites(0,MAX_SPRITES);
   FillScreen(BLANKT);
   RamifyFont(0,32);
   DrawMenu(7,9,15,4);
#ifdef MEGABOMBER_ADPCM
   DrawErrorNumber(13,11,MB_ERR_CACHE_HANDOFF);
#else
   DrawErrorNumber(13,11,MB_ERR_UZENET);
#endif
   WaitVsync(1);
   FadeIn(1,false);
   for(;;) WaitVsync(1);
}
#else
void FatalLoadBaseRom(void){
   SetTileTable(GuiTiles);
   HideSprites(0,MAX_SPRITES);
   FillScreen(BLANKT);
   RamifyFont(0,32);
   DrawMenu(7,9,15,4);
   DrawErrorNumber(13,11,MB_ERR_CACHE_HANDOFF);
   WaitVsync(1);
   FadeIn(1,false);
   for(;;) WaitVsync(1);
}
#endif

/* Title ownership lives in bundle record zero. Gameplay maps use this only
   after explicit RELOAD BASE ROM or reset. */
#ifdef MEGABOMBER_BASE_PARENT
static void ReturnToBaseTitle(void){
   u8 cache=MB_RESUME_CACHE_ASSETS;
#ifdef MEGABOMBER_ADPCM
   cache|=MbAdpcmCacheMask();
#else
   cache|=MbMidiCacheMask();
#endif
   BootFsResumeWrite((u8)(MB_RESUME_TARGET_FRONTEND|MAP),gameoptions,playerslots,
                     playerteams,cpu_difficulty,cache,uzenet_active,uzenet_local_mask,uzenet_seed);
   if(BootFsBootBase()) return;
   BootFsResumeClear();
   FatalLoadBaseRom();
}
#endif

static bool StartMapChoice(u8 choice,u8 room_state_ready);
#if MAP == 0
static bool UzeNetPendingJoinScreen(void);
static u8 UzeNetLocalPlayersMenu(void){
#if MB_NET_TEST
   return 1;
#endif
   u8 n=1;
   u8 maxlocals=DetectMultitap()?4:2;
   SetTileTable(GuiTiles);
   HideSprites(0,MAX_SPRITES);
   FillScreen(BLANKT);
   RamifyFont(0,RAM_TILES_COUNT);
   DrawMenu(5,7,20,7);
   CompPrint(8,9,PSTR("LOCAL PLAYERS"));
   CompPrint(8,12,PSTR("A/START: OK"));
   CompPrint(8,13,PSTR("B: BACK"));
   FadeIn(1,false);
   while(true){
      FillPad();
      u16 pressed=(u16)(padstate[0] & ~oldpadstate[0]);
      if(pressed&BTN_LEFT){ n=(n<=1)?maxlocals:(u8)(n-1); EX_SFX(MB_SFX_CURSOR); }
      else if(pressed&BTN_RIGHT){ n=(n>=maxlocals)?1:(u8)(n+1); EX_SFX(MB_SFX_CURSOR); }
      else if(pressed&(BTN_A|BTN_START)){ EX_SFX(MB_SFX_SELECT); FadeOut(1,true); return n; }
      else if(pressed&BTN_B){ EX_SFX(MB_SFX_BACK); FadeOut(1,true); return 0; }
      CompPrintNum(22,9,n);
      DoHideSprites();
      WaitVsync(1);
   }
}

#if !defined(MEGABOMBER_BASE_PARENT)
void MainMenu(){
   u8 cursorpos = 0;
   u8 assets_ok=1;

   SetTileTable(GuiTiles);
   HideSprites(0,MAX_SPRITES);
   FillScreen(BLANKT);
   /* ADPCM storage diagnostics moved to the dedicated INTRO ROM in pass291.
      By the time MAP0 reaches the title, its low asset cache is already valid. */
   u8 have_logo=assets_ok?TitlePrepareRam():0;
   WaitVsync(1);

   DrawOpeningMenu(9,13,10,5,-3);
   if(have_logo){
      TitleDrawLogo(10,7);
      TitleDrawText(12,15,strLocal);
      TitleDrawText(12,16,strNetwork);
   }else{
      print(12,15,strLocal);
      print(12,16,strNetwork);
   }

   while(true){
      prand();
      FillPad();
      u16 pressed=(u16)(padstate[0] & ~oldpadstate[0]);

	  if(pressed&(BTN_START|BTN_A)){
         EX_SFX(MB_SFX_SELECT);

         /* Do not start the setup loop on top of the title SELECT one-shot.
            Fade the title completely to black first, keep servicing the
            scanline mixer until the shared SFX/voice channel is idle, then
            switch screens/music and fade the already-built setup screen in. */
         FadeOut(1,true);
#ifdef MEGABOMBER_ADPCM
         while(MbAdpcmSfxBusy()) WaitVsync(1);
#else
         WaitVsync(1);
#endif

	     if(cursorpos == 0){//Local
		    guistate = GSETUPMENU;
            /* The dedicated title cue is one-shot. Setup/map-select use the
               original looping Pre-Battle Preparations track. */
            StartSong(SETUP_SONG_OFFSET);
		 }else{//UzeNet
            u8 local_count=UzeNetLocalPlayersMenu();
            if(local_count && UzeNetConnect(local_count)){
               /* A random player may have reserved a bot/open seat in a match
                  already in progress.  Stay entirely outside that simulation
                  until Room admits the seat at its next ALLOW_JOIN barrier. */
               if((uzenet_local_mask & (u8)~uzenet_network_mask) && !UzeNetPendingJoinScreen()){
                  UzeNetLeave();
                  guistate=GMAINMENU;
                  FadeIn(1,false);
                  return;
               }
               /* Online is always four active bombers. Room owns human seats;
                  every other seat is a replaceable CPU. */
               playerslots=UzeNetSlotsFromMask(uzenet_network_mask);
               guistate = GSETUPMENU;
               StartSong(SETUP_SONG_OFFSET);
            }else{
               guistate = GMAINMENU;
               FadeIn(1,false);
            }
		 }
         /* LOCAL deliberately stays black here. SetupMenu() builds its complete
            screen first and owns the single FadeIn(), avoiding two overlapping
            fade state machines around the continuing menu stream. */
         return;
	  }   
	  else if(pressed&BTN_UP){
	     if(--cursorpos > 254)
		    cursorpos = 1;
         EX_SFX(MB_SFX_CURSOR);
	  }else if(pressed&BTN_DOWN){
	     if(++cursorpos > 1)
		    cursorpos = 0;
         EX_SFX(MB_SFX_CURSOR);
	  }  
	  

          
		  BlankCursor(10,15,2,2);
		  DrawCursor(10,15+cursorpos);
		  
	  WaitVsync(1);
   }
}
#endif /* legacy MAP0-owned title */
#endif /* MAP == 0 UzeNet bootstrap helpers */

/* Room STATE, rather than an asynchronous gameplay event, tells us that new
   seats were admitted.  This keeps FRAME_DATA branch-free: after the barrier
   compare masks, request only the names actually needed, show the alert, then
   return to the ordinary setup/sync UI. */
static void UzeNetJoinPopup(void){
#if MB_NET_TEST
   /* Ready-start membership is fixed until the session ends. */
   return;
#elif MAP == 0
   /* MAP0 is the only ROM that can initially attach to an already-running
      room, so keep the richer account-alias notification here. Child ROMs
      use the smaller generic barrier popup below. */
   u8 mask=uzenet_join_mask;
   if(!uzenet_active || !mask) return;
   uzenet_join_mask=0;

   for(u8 slot=0;slot<4;slot++,mask>>=1){
      if(!(mask&1U)) continue;
      char name[14];
      if(!UzeNetGetPlayerName(slot,name,13)){
         name[0]='P'; name[1]='L'; name[2]='A'; name[3]='Y'; name[4]='E'; name[5]='R'; name[6]=0;
      }else{
         /* The compact GUI font is uppercase alphanumeric only. Account aliases
            may use mixed case or punctuation, so normalize only this local
            presentation copy; the server/account name itself is unchanged. */
         for(u8 i=0;i<13;i++){
            char c=name[i];
            if(c>='a' && c<='z') c=(char)(c-('a'-'A'));
            if(!((c>='A' && c<='Z') || (c>='0' && c<='9') || c==' ')) c=' ';
            name[i]=c;
         }
         for(int8_t i=12;i>=0;i--){ if(name[(u8)i]==' ') name[(u8)i]=0; else break; }
      }
      u8 len=0; while(name[len] && len<13) len++;

      SetTileTable(GuiTiles);
      HideSprites(0,MAX_SPRITES);
      FillScreen(BLANKT);
      RamifyFont(0,RAM_TILES_COUNT);
      DrawMenu(5,7,20,8);
      CompPrintRam((u8)((30-len)>>1),9,name);
      CompPrint(11,11,PSTR("JOINED"));
      CompPrint(12,13,PSTR("AS P"));
      vram[16+(13*30)]=(u8)(slot+1); /* compact-font digit tiles are 0..9 */
      FadeIn(1,false);
      for(u8 t=0;t<120;t++){
         FillPad();
         if(ADown(0) || StartDown(0)) break;
         WaitVsync(1);
      }
      FadeOut(1,true);
   }
#else
   /* Child ROMs can only gain seats at the post-match ALLOW_JOIN barrier. The
      exact account alias is not needed to resume setup, and carrying the UART
      player-name parser in every arena costs hundreds of bytes of scarce flash.
      Collapse any newly admitted seats into one short generic notification. */
   if(!uzenet_active || !uzenet_join_mask) return;
   uzenet_join_mask=0;
   SetTileTable(GuiTiles);
   HideSprites(0,MAX_SPRITES);
   FillScreen(BLANKT);
   RamifyFont(0,RAM_TILES_COUNT);
   DrawMenu(5,7,20,6);
   CompPrint(8,10,PSTR("PLAYER JOINED"));
   FadeIn(1,false);
   for(u8 t=0;t<120;t++){
      FillPad();
      if(ADown(0) || StartDown(0)) break;
      WaitVsync(1);
   }
   FadeOut(1,true);
#endif
}

#if MAP == 0
static bool UzeNetPendingJoinScreen(void){
   u8 agreed=selected_map;
   SetTileTable(GuiTiles);
   HideSprites(0,MAX_SPRITES);
   FillScreen(BLANKT);
   RamifyFont(0,RAM_TILES_COUNT);
   DrawMenu(4,7,22,8);
   CompPrint(6,9,PSTR("MATCH IN PROGRESS"));
   CompPrint(7,11,PSTR("SEAT RESERVED"));
   CompPrint(6,13,PSTR("WAITING FOR SYNC"));
   FadeIn(1,false);
   if(!UzeNetWaitPending(&agreed)){
      FadeOut(1,true);
      return false;
   }
   selected_map=agreed;
   FadeOut(1,true);
   UzeNetJoinPopup();
   return true;
}
#endif

#ifdef MEGABOMBER_BASE_PARENT
static u8 ConfirmReloadBaseRom(void){
   u8 yes=0; /* default NO: an accidental A/START must not rewrite flash */

   SetTileTable(GuiTiles);
   HideSprites(0,MAX_SPRITES);
   FillScreen(BLANKT);
   RamifyFont(0,RAM_TILES_COUNT);
   DrawMenu(5,7,20,7);
   CompPrint(7,9,PSTR("RELOAD BASE ROM?"));
   CompPrint(10,12,PSTR("YES"));
   CompPrint(18,12,PSTR("NO"));
   FadeIn(1,false);

   while(true){
      FillPad();
      u16 pressed=(u16)(padstate[0] & ~oldpadstate[0]);
      if(pressed&(BTN_LEFT|BTN_RIGHT|BTN_UP|BTN_DOWN)){
         yes=!yes;
         EX_SFX(MB_SFX_CURSOR);
      }else if(pressed&BTN_B){
         EX_SFX(MB_SFX_BACK);
         return 0;
      }else if(pressed&(BTN_A|BTN_START)){
         EX_SFX(MB_SFX_SELECT);
         return yes;
      }

      BlankCursor(8,12,2,1);
      BlankCursor(16,12,2,1);
      DrawCursor(yes?8:16,12);
      DoHideSprites();
      WaitVsync(1);
   }
}
#endif

#if MAP == 0 && defined(MEGABOMBER_COPROC)
extern const uint8_t mb_chat_font[] PROGMEM;

static void ExtrasPrintU16(u8 x,u8 y,u16 v){
   u16 div=1000u;
   u8 started=0u;
   for(u8 i=0u;i<4u;i++){
      u8 d=0u;
      while(v>=div){ v=(u16)(v-div); d++; }
      if(d || started || i==3u){
         vram[(y*30)+x+i]=(d<=5u)?d:(u8)(26u+d);
         started=1u;
      }else{
         SetTile((u8)(x+i),y,BLANKT);
      }
      div=(u16)(div/10u);
   }
}

static const char k_ex_bgm[] PROGMEM =
   "TITLE   \0SETUP   \0PREGAME \0TROPHY  \0DRAW    \0"
   "CHAMPION\0BATTLE 1\0HURRY 1 \0BATTLE 2\0HURRY 2 ";
static const char k_ex_rules[] PROGMEM =
   "GOLDEN START\0SUDDEN DEATH\0MAX POWER\0RANDOM ARENA";
static const char k_ex_stats[] PROGMEM =
   "MATCHES\0WINS\0ROUNDS\0KILLS\0BOMBS\0STREAK";

static void ExtrasPrintIdx(u8 x,u8 y,const char *tbl,u8 idx){
   while(idx--){ while(pgm_read_byte(tbl++)){} }
   CompPrint(x,y,tbl);
}

static void __attribute__((noinline)) CoprocExtrasMenu(void){
   u8 page=0u, cur=0u, bgm=6u, sfx=0u, voc=0u, dirty=1u, bgm_changed=0u;
   u8 rules=MbCoprocGetRules();
   MbCareerStats_t st;
   MbCoprocStatsLoad(&st);

   SetTileTable(GuiTiles);
   HideSprites(0,MAX_SPRITES);
   RamifyFont(0,RAM_TILES_COUNT);
   /* Render missing digits '6'..'9' from 6x7 resident mb_chat_font into RAM tiles 32..35! */
   for(u8 d=0u;d<4u;d++){
      u8 *dst=&ram_tiles[(u16)(32u+d)*64u];
      for(u8 y=0u;y<8u;y++){
         u8 bits=(y<7u)?pgm_read_byte(&mb_chat_font[(u16)y*64u+(u8)('6'-32u+d)]):0u;
         for(u8 x=0u;x<8u;x++){ *dst++=(bits&0x80u)?0xFFu:0u; bits<<=1; }
      }
   }
   MbChatShowBanner(PSTR("X:TAB  A:TOGGLE/PLAY  B:BACK"));

   while(true){
      if(dirty){
         dirty=0u;
         FillScreen(BLANKT);
         DrawMenu(3,1,24,18);
         if(page==0u){
            CompPrint(8,3,PSTR("CUSTOM RULES"));
            for(u8 i=0u;i<4u;i++) ExtrasPrintIdx(7,(u8)(6u+(i<<1)),k_ex_rules,i);
            CompPrint(6,16,PSTR("X NEXT   B BACK"));
         }else if(page==1u){
            CompPrint(9,3,PSTR("SOUND TEST"));
            CompPrint(7,6,PSTR("BGM"));
            CompPrint(7,9,PSTR("SFX"));
            CompPrint(7,12,PSTR("VOICE"));
            CompPrint(6,16,PSTR("A PLAY   X NEXT"));
         }else{
            CompPrint(8,3,PSTR("CAREER STATS"));
            static const u8 k_st_off[6] PROGMEM = { 0u, 2u, 1u, 4u, 3u, 6u };
            for(u8 i=0u;i<6u;i++){
               ExtrasPrintIdx(6,(u8)(6u+(i<<1)),k_ex_stats,i);
               u8 idx=pgm_read_byte(&k_st_off[i]);
               u16 v=(idx==6u)?(u16)st.streak:((const u16 *)&st)[idx];
               ExtrasPrintU16(i==5u?13u:19u,(u8)(6u+(i<<1)),v);
            }
            CompPrint(18,16,PSTR("HI"));
            ExtrasPrintU16(20,16,st.best_streak);
         }
         if(fadeStep==0) FadeIn(1,false);
      }

      if(page==0u){
         for(u8 i=0u;i<4u;i++)
            CompPrint(21,(u8)(6u+(i<<1)),(rules&(1u<<i))?strOn:strOff);
         BlankCursor(5,6,2,8);
         DrawCursor(5,(u8)(6u+(cur<<1)));
      }else if(page==1u){
         ExtrasPrintU16(12,6,bgm);
         ExtrasPrintIdx(17,6,k_ex_bgm,bgm);
         ExtrasPrintU16(12,9,sfx);
         ExtrasPrintU16(12,12,voc);
         BlankCursor(5,6,2,8);
         DrawCursor(5,(u8)(6u+cur*3u));
      }

      FillPad();
      u16 pressed=(u16)(padstate[0] & ~oldpadstate[0]);
      if(pressed&(BTN_B|BTN_START)){
         EX_SFX(MB_SFX_BACK);
         if(bgm_changed) StartSong(SETUP_SONG_OFFSET);
         return;
      }
      if(pressed&BTN_X){
         EX_SFX(MB_SFX_CURSOR);
         page=(u8)((page+1u)%3u);
         cur=0u;
         dirty=1u;
         continue;
      }
      if(page==0u){
         if(pressed&BTN_UP){ EX_SFX(MB_SFX_CURSOR); cur=(cur==0u)?3u:(u8)(cur-1u); }
         else if(pressed&BTN_DOWN){ EX_SFX(MB_SFX_CURSOR); cur=(u8)((cur+1u)&3u); }
         else if(pressed&(BTN_A|BTN_LEFT|BTN_RIGHT)){
            EX_SFX(MB_SFX_SELECT);
            rules^=(u8)(1u<<cur);
            MbCoprocSetRules(rules);
         }
      }else if(page==1u){
         if(pressed&BTN_UP){ EX_SFX(MB_SFX_CURSOR); cur=(cur==0u)?2u:(u8)(cur-1u); }
         else if(pressed&BTN_DOWN){ EX_SFX(MB_SFX_CURSOR); cur=(u8)((cur+1u)%3u); }
         else if(pressed&(BTN_LEFT|BTN_RIGHT)){
            s8 d=(pressed&BTN_LEFT)?-1:1;
            EX_SFX(MB_SFX_CURSOR);
            if(cur==0u)      bgm=(u8)((bgm+10u+d)%10u);
            else if(cur==1u) sfx=(u8)((sfx+MB_SFX_COUNT+d)%MB_SFX_COUNT);
            else             voc=(u8)((voc+MB_VOICE_COUNT+d)%MB_VOICE_COUNT);
         }else if(pressed&BTN_A){
            if(cur==0u){ MbCoprocPlayTrackId(bgm); bgm_changed=1u; }
            else if(cur==1u) MbAdpcmTriggerSfx(sfx,255u,true);
            else             MbAdpcmTriggerVoice(voc,255u,true);
         }
      }
      DoHideSprites();
      WaitVsync(1);
   }
}
#endif

void SetupMenu(){
   /* No preview is active while setup is on-screen. Clear only the compact
      name marker so a network client that skips Map Select cannot flash stale
      preview glyph positions during its pregame cue. */
   PreviewStageName()[0]=0;

   /* Only the console owning the lowest current network seat edits rules/map.
      Every other console READYs immediately and waits for Room's authoritative
      STATE.  This prevents a remote setup screen from appearing editable even
      though its values would be ignored. */
   if(uzenet_active && !UzeNetSetupHost()){
      u8 agreed=selected_map;
      SetTileTable(GuiTiles);
      HideSprites(0,MAX_SPRITES);
      FillScreen(BLANKT);
      RamifyFont(0,RAM_TILES_COUNT);
      DrawMenu(5,7,20,7);
      CompPrint(7,9,PSTR("WAITING FOR HOST"));
      CompPrint(8,11,PSTR("SELECTING RULES"));
      FadeIn(1,false);
      if(!UzeNetReady(agreed,&agreed)){
         uzenet_active=0;
         FadeOut(1,true);
         guistate=GSETUPMENU;
         return;
      }
      selected_map=agreed;
      FadeOut(1,true);
      UzeNetJoinPopup();
      /* STATE already contains the host's authoritative map. Skip an editable
         Map Select screen entirely and launch that exact choice. */
      if(!StartMapChoice(agreed,1)) guistate=GSETUPMENU;
      return;
   }

   unsigned char cursorpos = 0;
   u8 ptype[4];
   u8 teams = playerteams;
   u8 difficulty = cpu_difficulty;
   bool useteams = (gameoptions & USETEAM)?true:false;
   u8 roundtime = GetRoundTimeBits();
   u8 numrounds = GetNumRoundBits();
   bool useghosts = (gameoptions & USEGHOST)?true:false;
   bool useblitz = (gameoptions & USEBLITZ)?true:false;

   for(u8 i=0;i<4;i++)
      ptype[i] = GetSlot(i);
   u8 locked_net_mask=uzenet_active ? uzenet_network_mask : 0;
   if(uzenet_active){
      u8 lm=locked_net_mask;
      for(u8 i=0;i<4;i++,lm>>=1) ptype[i]=(lm&1U)?0:1;
   }

#ifdef MEGABOMBER_BASE_PARENT
setup_redraw:
#endif
   SetTileTable(GuiTiles);
   HideSprites(0,MAX_SPRITES);
   RamifyFont(0,RAM_TILES_COUNT);
   SetupPrepareVram();
   WaitVsync(1);

   FadeIn(1,false);
#if MAP == 0 && defined(MEGABOMBER_COPROC)
   MbCoprocStatsPrime(); /* prime/flush Bank 1 mirror <-> ESP Flash KV */
   u8 prev_ex_y=(u8)(mb_p1_extra & MB_P1_EXTRA_Y);
   if(!uzenet_active) MbChatShowBanner(PSTR("X OR Y: RULES / JUKEBOX / STATS"));
#endif

   while(true){
      FillPad();
      u16 pressed=(u16)(padstate[0] & ~oldpadstate[0]);
#if MAP == 0 && defined(MEGABOMBER_COPROC)
      {
         u8 cur_ex_y=(u8)(mb_p1_extra & MB_P1_EXTRA_Y);
         u8 open_ex=(u8)(!uzenet_active && ((pressed&BTN_X) || (cur_ex_y && !prev_ex_y)));
         prev_ex_y=cur_ex_y;
         if(open_ex){
            EX_SFX(MB_SFX_SELECT);
            FadeOut(1,true);
            CoprocExtrasMenu();
            FadeOut(1,true);
            goto setup_redraw;
         }
      }
#endif
      if(pressed&(BTN_START|BTN_A)){
         EX_SFX(MB_SFX_SELECT);
         cpu_difficulty=difficulty;
         SetNumRoundBits(numrounds);
         SetRoundTimeBits(roundtime);
         gameoptions &= (u8)~(USETEAM|USEBLITZ|USEGHOST);
         if(useteams){gameoptions |= USETEAM;}
         if(useblitz){gameoptions |= USEBLITZ;}
         if(useghosts){gameoptions |= USEGHOST;}

         playerslots=(u8)(ptype[0] | (ptype[1]<<2) | (ptype[2]<<4) | (ptype[3]<<6));
         playerteams=teams;

         FadeOut(1,true);
         /* Match options are committed here; choose the arena next. */
         guistate = GMAPSELECTMENU;
         return;
      }
      else if(pressed&BTN_DOWN){
         EX_SFX(MB_SFX_CURSOR);
         cursorpos++;
         if(cursorpos > (useteams?13:9))
            cursorpos=0;
      }
      else if(pressed&BTN_UP){
         EX_SFX(MB_SFX_CURSOR);
         if(cursorpos==0)
            cursorpos=useteams?13:9;
         else
            cursorpos--;
      }
      else if(pressed&(BTN_LEFT|BTN_RIGHT)){
         /* Opposite D-pad directions cannot coexist on the supported physical
            controllers. Diagonals are still legal; vertical choices above keep
            their historical precedence over horizontal adjustment. */
         s8 setup_adjust=(pressed&BTN_LEFT)?-1:1;
         EX_SFX(MB_SFX_CURSOR);
         if(cursorpos >= 10){
            teams^=(u8)(1u<<(cursorpos-10));
         }
         else if(cursorpos >= 6){
            u8 pi=(u8)(cursorpos-6);
            if(!uzenet_active){
               if(setup_adjust<0){ if(ptype[pi]) ptype[pi]--; }
               else if(ptype[pi]<2) ptype[pi]++;
            }
         }
         else if(cursorpos == 0){
            if(setup_adjust<0){ if(difficulty>1) difficulty--; }
            else if(difficulty<3) difficulty++;
         }
         else if(cursorpos == 1){
            useteams = !useteams;
         }
         else if(cursorpos == 2){
            if(setup_adjust<0){ if(roundtime>1) roundtime--; }
            else if(roundtime<5) roundtime++;
         }
         else if(cursorpos == 3){
            if(setup_adjust<0){ if(numrounds>1) numrounds--; }
            else if(numrounds<3) numrounds++;
         }
         else if(cursorpos == 4){
            useghosts = !useghosts;
         }
         else if(cursorpos == 5){
            useblitz = !useblitz;
         }
      }
      else if(pressed&BTN_B){
#if MAP == 0 && !defined(MEGABOMBER_BASE_PARENT)
         /* Legacy MAP0-owned title path. */
         EX_SFX(MB_SFX_BACK);
         if(uzenet_active) UzeNetLeave();
         guistate = GMAINMENU;
         WaitVsync(1);
         FadeOut(1,true);
         SetTileTable(MapTiles);
         StartSong(TITLE_SONG_OFFSET);
         FadeIn(1,false);
         return;
#else
         /* Gameplay ROMs intentionally have no title. Keep setup/map-select
            local unless the player explicitly reloads BASE. */
         EX_SFX(MB_SFX_BACK);
         FadeOut(1,true);
         if(ConfirmReloadBaseRom()){
            if(uzenet_active) UzeNetLeave();
            FadeOut(1,true);
            ReturnToBaseTitle();
            return;
         }
         FadeOut(1,true);
         goto setup_redraw;
#endif
      }

      CompPrintNum(19,4,difficulty);
      if(useteams){CompPrint(17,6,strOn);}else{CompPrint(17,6,strOff);}
      CompPrintNum(15,8,roundtime);
      CompPrintNum(15,10,numrounds);
      if(useghosts){CompPrint(17,12,strOn);}else{CompPrint(17,12,strOff);}
      if(useblitz){CompPrint(17,14,strOn);}else{CompPrint(17,14,strOff);}

      for(u8 i=0;i<4;i++){//draw man,cpu,off
         if(ptype[i] == 0)
            CompPrint(11,16+i,strMan);
         else if(ptype[i] == 1)
            CompPrint(11,16+i,strCpu);
         else
            CompPrint(11,16+i,strOff);

         if(useteams){
            CompPrint(17,16+i,strTeam);
            CompPrintNum(20,16+i,(u8)(((teams>>i)&1U)+1U));
         }
         else
            CompPrint(17,16+i,PSTR("        "));
      }

      BlankCursor(6,4,2,11);
      BlankCursor(6,16,2,4);
      BlankCursor(15,16,2,4);
      if(cursorpos < 6)
         DrawCursor(6,4+(cursorpos*2));
      else if(cursorpos < 10)
         DrawCursor(6,16+(cursorpos-6));
      else
         DrawCursor(15,16+(cursorpos-10));

      DoHideSprites();
      prand();
      WaitVsync(1);
   }
}

static void MapSelectPregameJingle(void){
   /* Replace the menu loop with the original battle-flow cue. MUSIC.DAT's
      pregame sequence contains no loop marker, so playSong drops false at its
      end and this wait is finite. While a real preview is present, flash its
      stage name during the cue so the confirm has immediate visual feedback.
      The name row itself already owns the generated glyph tiles; preserve only
      its <=15 visible VRAM indices on the stack rather than spending permanent
      SRAM on a second copy. */
   char *name=PreviewStageName();
   u8 len=0;
   u8 name_x=0;
   u8 flash_tick=0;
   u8 name_hidden=0;
   u8 saved[PREVIEW_STAGE_META_BYTES-1U];

   while(name[len] && len<(PREVIEW_STAGE_META_BYTES-1U)) len++;
   if(len){
      name_x=(u8)((VRAM_TILES_H-len)>>1);
      for(u8 i=0;i<len;i++)
         saved[i]=vram[((u16)19U*VRAM_TILES_H)+name_x+i];
   }

   StopSong();
   StartSong(PREGAME_SONG_OFFSET);
   while(playSong){
      WaitVsync(1);
      if(len && ++flash_tick>=8U){
         flash_tick=0;
         name_hidden^=1U;
         for(u8 i=0;i<len;i++)
            vram[((u16)19U*VRAM_TILES_H)+name_x+i]=name_hidden ?
               (u8)(RAM_TILES_COUNT+BLANKT) : saved[i];
      }
   }
   /* Always leave the selected name visible for the following fade-out. */
   if(len && name_hidden)
      for(u8 i=0;i<len;i++)
         vram[((u16)19U*VRAM_TILES_H)+name_x+i]=saved[i];
#ifndef MEGABOMBER_ADPCM
   WaitVsync(6); /* legacy MIDI patch-envelope decay */
#endif
}

static u8 MapSelectLoad(u8 choice){
   MbDbgWrite(4,0x40); MbDbgWrite(5,choice);
   u8 count;
   char *name;

   /* The stage name is made from ram_tiles[] immediately above the preview
      art tiles. Blank its VRAM references before PreviewLoad() starts replacing
      ram_tiles[], otherwise the old name briefly turns into pieces of the
      incoming preview. Show the blank row for one frame so even a blocking
      foreground SPI read can never expose those transient pixels. */
   for(u8 x=0;x<VRAM_TILES_H;x++)
      SetTile(x,19,BLANKT);
#ifndef MEGABOMBER_ADPCM
   /* EX PreviewLoad() already begins with MbAdpcmWaitVsync(1). */
   WaitVsync(1);
#endif

   /* A preview is a blocking foreground SPI-RAM read. The EX scanline mixer
      does not need to survive it: quiesce first, then restart the setup loop
      only after all preview bytes are safely in RAM/VRAM. */
   count=PreviewLoad(choice,8,3);
   MbDbgWrite(27,count);
   if(!count)
      return 0;

   u8 textBase=count;
   name=PreviewStageName();
   u8 len=0; while(name[len] && len<(PREVIEW_STAGE_META_BYTES-1U)) len++;
   PreviewDrawText((u8)((30U-len)>>1),19,name,textBase,count);
   /* Keep the compact name metadata until the next PreviewLoad(). The confirm
      jingle uses it only to locate the existing VRAM glyphs for flashing; the
      next preview load overwrites all 16 bytes from SPI RAM. */
   return 1;
}

static bool StartMapChoice(u8 choice,u8 room_state_ready){
   selected_map=choice;

   if(uzenet_active && !room_state_ready){
      u8 agreed=choice;
      if(!UzeNetReady(choice,&agreed)){
         uzenet_active=0; guistate=GSETUPMENU; return true;
      }
      choice=agreed; selected_map=choice;
      /* Also catches a client that joined while everyone was already in setup,
         after the preceding post-match barrier notification had finished. */
      UzeNetJoinPopup();
   }

   MapSelectPregameJingle();
   /* The bulk cache load already happened in BASE. Black here is only the
      ordinary preview -> arena transition; EX merely selects its resident GAME
      audio bank/theme before the local load or child-ROM handoff. */
   FadeOut(1,true);
#ifdef MEGABOMBER_ADPCM4
   MbAdpcmSelectMatch();
#else
   MbMidiSelectMatch();
#endif

   if(choice != MAP
#ifdef MB_RESIDENT_FRONTEND
      || true
#endif
      ){
      if(uzenet_active) UzeNetHandoff();
#ifdef MB_RESIDENT_MIDI
      SpiRamWriteU8(1,0xd024,0x47);
      SpiRamWriteU8(1,0xd026,score);
#endif
#ifndef MEGABOMBER_ADPCM4
      FadeOut(1,true);
#endif
#ifdef MEGABOMBER_ADPCM
      BootFsResumeWrite(choice,gameoptions,playerslots,playerteams,cpu_difficulty,
                        (u8)(MB_RESUME_CACHE_ASSETS|MbAdpcmCacheMask()),uzenet_active,uzenet_local_mask,uzenet_seed);
#else
      BootFsResumeWrite(choice,gameoptions,playerslots,playerteams,cpu_difficulty,
                        (u8)(MB_RESUME_CACHE_ASSETS|MbMidiCacheMask()),uzenet_active,uzenet_local_mask,uzenet_seed);
#endif
      if(BootFsBootBundle(choice)) return true; /* success never returns */
      BootFsResumeClear();
#if MAP == 0
      MapSelectLoad(choice);
      FadeIn(1,false);
#ifndef MEGABOMBER_ADPCM
      beep();
#endif
      WaitVsync(1);
      return false;
#else
      FatalLoadBaseRom();
      return true;
#endif
   }

   SetTileTable(MapTiles);
   if(uzenet_active){
      SeedPrng(uzenet_seed);
      if(!UzeNetGameLoaded()){ uzenet_active=0; guistate=GSETUPMENU; return true; }
   }
   gamestate=STARTMATCH;
   guistate=0;
   return true;
}

void MapSelectMenu(){
   u8 choice=selected_map;
#if MB_NET_TEST && !defined(MB_RESIDENT_PROTOTYPE)
   const u8 selectable_maps=1U; /* Current v4 Ready cartridge has MAP0 only. */
#elif defined(MB_RESIDENT_PROTOTYPE)
   const u8 selectable_maps=MB_BUNDLE_MAP_COUNT;
#else
   const u8 selectable_maps=PREVIEW_COUNT;
#endif

   SetTileTable(GuiTiles);
   HideSprites(0,MAX_SPRITES);
   FillScreen(BLANKT);
   DrawMenu(7,2,15,15);

   if(choice>=selectable_maps)
      choice=MAP;
#ifdef MEGABOMBER_COPROC
   if(!uzenet_active && (MbCoprocGetRules() & MB_RULE_RANDOM_MAP)){
      u8 r=(u8)(prand() & 31u);
      if(r>=selectable_maps) r=(u8)(r-selectable_maps);
      if(r==choice && selectable_maps>1u) r=(u8)((r+1u==selectable_maps)?0u:(r+1u));
      choice=r;
   }
#endif
   if(!MapSelectLoad(choice)){
      choice=MAP;
      MapSelectLoad(choice);
   }
   selected_map=choice;
   FadeIn(1,false);

   while(true){
      FillPad();
      u16 pressed=(u16)(padstate[0] & ~oldpadstate[0]);

      if(pressed&(BTN_LEFT|BTN_RIGHT)){
         u8 next=choice;
         if(pressed&BTN_LEFT)
            next=(choice==0)?(selectable_maps-1):(choice-1);
         else
            next=(choice==(selectable_maps-1))?0:(choice+1);

         /* PreviewLoad() replaces ram_tiles[] and temporarily borrows the
            bottom VRAM row for stage-name metadata. Some preview pairs expose
            those intermediate tile indices for a field on real hardware.
            Fire the cursor sound immediately on the button edge, then finish
            the fade to black before touching either buffer. */
         EX_SFX(MB_SFX_CURSOR);
         FadeOut(1,true);
         if(MapSelectLoad(next)){
            choice=next;
            selected_map=choice;
         }else{
            EX_SFX(MB_SFX_BACK);
#ifndef MEGABOMBER_ADPCM
            beep();
#endif
         }
         FadeIn(1,false);
      }else if(pressed&BTN_B){
         EX_SFX(MB_SFX_BACK);
         FadeOut(1,true);
         guistate=GSETUPMENU;
         return;
      }else if(pressed&(BTN_A|BTN_START)){
         EX_SFX(MB_SFX_SELECT);
         if(StartMapChoice(choice,0)) return;
      }

      DoHideSprites();
      WaitVsync(1);
   }
}


void UzeNetMenu(){/*
   unsigned char cursorpos = 0;
//   int pings[8];
   char snames[16];
   u8 numservers = 5;
//   u8 page;


   SetTileTable(GuiTiles);
   HideSprites(0,MAX_SPRITES);
   //FillScreen();

   //DrawOpeningMenu(4,3,21,18,0);   
   DrawMap2(0,0,GuiMap);
   spritecount=0;
   DoHideSprites();
   FadeOut(1,true);
   SetupCrowd();
   DoHideSprites();
   AnimateCrowd();
   FadeIn(1,false);
   
   WaitVsync(1);
   DrawMenu(2,2,24,20);
   

   print(9,4,PSTR("PLEASE WAIT"));
   if(!UzeNetConnect()){//try to connect with PC host
      print(9,4,PSTR("LINK FAILED"));
	  WaitVsync(150);
	  guistate = GMAINMENU;
	  FadeOut(1,true);
	  FadeIn(1,false);
	  return;
   }
   else
      print(7,4,PSTR("RETRIEVING LIST"));

   if(!UzeNetGetList()){
      print(7,4,PSTR("GET LIST FAILED"));
      print(7,4,PSTR("CHECK CONNECTION"));
   }
   else
      print(7,4,PSTR("UZENET    GAMES"));
	  printb(14,4,numservers);
   
   UzeNetServerNames(snames,0,1);

      printram(7,8,snames);

   print(5,6,PSTR("NAME"));
   print(11,6,PSTR("PLAYERS"));
   print(21,6,PSTR("PING"));
   print(5,19,PSTR("HOST"));
   print(5,20,PSTR("BACK"));

   

   while(true){
      FillPad();
	  if(StartDown(0)){
         if(cursorpos == 10){//host
            guistate = GLOBBYMENU;
			return;
		 }
		 else if(cursorpos == 11){//back
		    FadeOut(1,true);
			FadeIn(1,false);
		    guistate = GMAINMENU;
			return;
		 }
	  }
	  else if(DownDown(0) && cursorpos < 11){cursorpos++;}
	  else if(UpDown(0) && cursorpos > 0){cursorpos--;}


     
      
	  BlankCursor(3,7,2,15);
	  DrawCursor(3,8+cursorpos+(cursorpos>9));


      

	  DoHideSprites();
      WaitVsync(1);
   }
*/
}

void UzeNetLobby(){
//   unsigned char cursorpos = 0;

/*

   SetTileTable(GuiTiles);
   HideSprites(0,MAX_SPRITES);
   //FillScreen();

   //DrawOpeningMenu(4,3,21,18,0);   
   DrawMap2(0,0,GuiMap);
   spritecount=0;
   DoHideSprites();
   FadeOut(1,true);
   SetupCrowd();
   DoHideSprites();
   AnimateCrowd();
   FadeIn(1,false);
   
   WaitVsync(1);
   DrawMenu(1,1,27,23);
   print(11,2,PSTR("GAME LOBBY"));
   

   while(true){
      FillPad();
	  if(StartDown(0)){
         if(cursorpos == 10){//host
            guistate = GLOBBYMENU;
			return;
		 }
		 else if(cursorpos == 11){//back
		    FadeOut(1,true);
			FadeIn(1,false);
		    guistate = GMAINMENU;
			return;
		 }
	  }
	  else if(DownDown(0) && cursorpos < 11){cursorpos++;}
	  else if(UpDown(0) && cursorpos > 0){cursorpos--;}


     
      
	  BlankCursor(3,7,2,15);
	  DrawCursor(3,8+cursorpos+(cursorpos>9));


      

	  DoHideSprites();
      WaitVsync(1);
   }
   */
}

void LiveMenu(){
 /*  unsigned char cursorpos = 9;

   mb_pl[0].ftime = mb_pl[0].frame = 1;

   SetTileTable(GuiTiles);
   HideSprites(0,MAX_SPRITES);
   FillScreen();
   DrawOpeningMenu(4,2,21,21,1);   

   print(10,3,strUzeboxLive);
   print(8,22,strGettingList);
   print(20,5,strPing);
   print(6,18,strBack);
   print(6,19,strRefresh);

   for(u8 i=0;i<8;i++){
      print(6,i+6,strEmpty);
   }

   WaitVsync(110);
   print(8,22,strNoGames);
   
   while(true){
      FillPad();
	  if(StartDown(0)){
	     if(cursorpos == 8){
	        guistate = GMAINMENU;
		    return;
		 }
		 else{//refresh
            return;
		 }

	  }
	  else if(UpDown(0) && cursorpos)
	     cursorpos--;
	  else if(DownDown(0) && cursorpos < 9)
	     cursorpos++;   
   
      for(u8 i=0;i<8;i++){SetTile(4,6+i,MENUSTART+2);}
	  if(cursorpos < 8){
	     SetTile(4,6+cursorpos,MENUSTART+4);
	     SetTile(4,18,MENUSTART+2);
	     SetTile(4,19,MENUSTART+2);
      }
	  else{
	     SetTile(4,18+(cursorpos>8),MENUSTART+4);
	     SetTile(4,19-(cursorpos<9),MENUSTART+4);
	  }
	  
      WaitVsync(1);
   }
   */
}

#define PAUSE_FONT_RAM_TILES 27U
#define PAUSE_BLANK_RAM_TILE 27U
#define PAUSE_FRAME_RAM_FIRST 28U

static void LoadPauseFrameToRam(void){
   /* Every ROM now keeps the original decorative GUI tiles.  Pause copies the
      eight frame tiles to RAM because gameplay still has MapTiles selected. */
   for(u8 t=0;t<8;t++){
      u16 src=((u16)(MENUSTART+t))<<6;
      u16 dst=((u16)(PAUSE_FRAME_RAM_FIRST+t))<<6;
      for(u8 i=0;i<64;i++)
         ram_tiles[dst+i]=pgm_read_byte(&GuiTiles[src+i]);
   }
}

void InGameMenu(){//This is running with the gamefield drawn...
   u8 cursorpos=0;
   u8 restore_tiles[10*6];
   u8 restorepos=0;
   u8 old_reserved=ram_tiles_reserved;
   u8 old_limit=ram_tiles_limit;

   /* Pause is a one-shot cue, not a music track. The old ADPCM pause track
      is loop-tagged, so starting both it and the SFX made the pause sound
      repeat indefinitely. Stop battle music and fire only the one-shot SFX. */
   StopSong();
   EX_SFX(MB_SFX_PAUSE);

   /* Restore every background tile touched by the sprite blitter and hide all
      sprites first.  Keep the completed gameplay VRAM visible while pause
      assets are prepared: the old WaitVsync() here exposed a sprite-free frame
      before the menu existed and looked like a black/blank transition. */
   RestoreBackground();
   HideSprites(0,MAX_SPRITES);
   /* Disable sprite RAM allocation while paused.  Do not set
      ram_tiles_reserved=RAM_TILES_COUNT: ProcessSprites() treats every index
      below free_tile_index as a restore entry. */
   ram_tiles_reserved=0;
   ram_tiles_limit=0;

   /* Save the covered gameplay cells before touching the visible window.  The
      font/frame load may cross one or more VSyncs; that is harmless because
      sprites are hidden and the old arena remains intact until DrawMenuRaw(). */
   for(u8 y=10;y<16;y++)
      for(u8 x=10;x<20;x++)
         restore_tiles[restorepos++]=vram[x+((u16)y*VRAM_TILES_H)];

   RamifyFont(0,PAUSE_FONT_RAM_TILES);
   for(u8 i=0;i<64;i++)
      ram_tiles[((u16)PAUSE_BLANK_RAM_TILE<<6)+i]=0;
   LoadPauseFrameToRam();

   /* PASS369: no "PAUSED" title row; the frame hugs CONTINUE/QUIT (rows
      12/13, unchanged). Rows 10..15 are still saved/restored above. */
   DrawMenuRaw(10,11,9,3,PAUSE_FRAME_RAM_FIRST,PAUSE_BLANK_RAM_TILE);
   WaitVsync(1);

   blip=2;
   while(true){
      FillPad();
      u16 pressed=(u16)(padstate[0] & ~oldpadstate[0]);

      if(pressed&(BTN_START|BTN_A)){
         EX_SFX(MB_SFX_SELECT);
         restorepos=0;
         for(u8 y=10;y<16;y++)
            for(u8 x=10;x<20;x++)
               vram[x+((u16)y*VRAM_TILES_H)]=restore_tiles[restorepos++];

         ram_tiles_reserved=old_reserved;
         ram_tiles_limit=old_limit;
         if(cursorpos){
            StopSong();
            gamestate=0;
            /* Do not leave the live arena on screen while MENU audio/assets
               are selected.  Once DDRC reaches black, BootFs can also shorten
               the raster during any fallback SD transfer. */
            FadeOut(1,true);
            /* QUIT returns to the setup screen in the current ROM. This is
               deliberately local on child maps so quitting never rewrites
               AVR flash. Setup/map-select remain resident in every map ROM. */
            guistate=GSETUPMENU;
#ifdef MEGABOMBER_ADPCM
            MbAdpcmPrepareMenu();
#endif
            StartSong(SETUP_SONG_OFFSET);
         }else{
#ifdef MEGABOMBER_ADPCM
            /* StopSong() mutes the existing stream without destroying it.
               Resume it instead of constructing STAGE from segment zero. */
            ResumeSong();
#else
            StartSong(STAGE_SONG_OFFSET);
#endif
         }
         return;
      }
      else if(pressed&(BTN_UP|BTN_DOWN)){
         cursorpos=!cursorpos;
         EX_SFX(MB_SFX_CURSOR);
      }

      CompPrint(11,12,PSTR("CONTINUE"));
      CompPrint(13,13,strQuit);
#if STACK_DIAG
      CompPrint(13,14,PSTR("STK"));
      CompPrintNum(16,14,StackUnusedCapped());
      /* Keep both counters inside the existing saved 10x6 pause window:
         Rxx = peak temporary RAM-tile index, Mxx = missed VSync count. */
      CompPrint(11,15,PSTR("R"));
      CompPrintNum(11,15,VideoModeDiagPeakTiles());
      CompPrint(15,15,PSTR("M"));
      CompPrintNum(15,15,VideoModeDiagMissedFrames());
#endif

      if(!(blip&1)){
         for(u8 x=11;x<19;x++)
            vram[((u16)(12+cursorpos)*VRAM_TILES_H)+x]=PAUSE_BLANK_RAM_TILE;
      }

      blip^=1;
      WaitVsync(3);
   }
}


static void DrawWinnerLabel(u8 x,u8 y){
   /* Winner labels are generated after the trophy entrance into RAM tiles
      22..26: W/I/N/E/R. N is reused for the fourth letter. */
   u16 o=(u16)y*VRAM_TILES_H+x;
   vram[o+0]=RESULT_LABEL_RAM_FIRST+0;
   vram[o+1]=RESULT_LABEL_RAM_FIRST+1;
   vram[o+2]=RESULT_LABEL_RAM_FIRST+2;
   vram[o+3]=RESULT_LABEL_RAM_FIRST+2;
   vram[o+4]=RESULT_LABEL_RAM_FIRST+3;
   vram[o+5]=RESULT_LABEL_RAM_FIRST+4;
}

static void DrawDrawLabel(u8 x,u8 y){
   /* Draw screens generate D/R/A/W sequentially into RAM tiles 22..25. */
   u16 o=(u16)y*VRAM_TILES_H+x;
   vram[o+0]=RESULT_LABEL_RAM_FIRST+0;
   vram[o+1]=RESULT_LABEL_RAM_FIRST+1;
   vram[o+2]=RESULT_LABEL_RAM_FIRST+2;
   vram[o+3]=RESULT_LABEL_RAM_FIRST+3;
}

static void DrawMatchWinLabel(u8 x,u8 y){
   /* MATCH WIN uses eight unique glyphs in nine cells (one literal space). */
   u16 o=(u16)y*VRAM_TILES_H+x;
   vram[o+0]=RESULT_LABEL_RAM_FIRST+0; /* M */
   vram[o+1]=RESULT_LABEL_RAM_FIRST+1; /* A */
   vram[o+2]=RESULT_LABEL_RAM_FIRST+2; /* T */
   vram[o+3]=RESULT_LABEL_RAM_FIRST+3; /* C */
   vram[o+4]=RESULT_LABEL_RAM_FIRST+4; /* H */
   vram[o+5]=(u8)(RAM_TILES_COUNT+BLANKT);
   vram[o+6]=RESULT_LABEL_RAM_FIRST+5; /* W */
   vram[o+7]=RESULT_LABEL_RAM_FIRST+6; /* I */
   vram[o+8]=RESULT_LABEL_RAM_FIRST+7; /* N */
}

static __attribute__((noinline,noclone)) void ClearResultLabel(u8 x,u8 y,u8 w){
   u16 o=(u16)y*VRAM_TILES_H+x;
   u8 blank=(u8)(RAM_TILES_COUNT+BLANKT);
   while(w--) vram[o++]=blank;
}

#ifdef MEGABOMBER_ADPCM
#define RESULT_TROPHY_INTRO_FRAMES 66U
#else
#define RESULT_TROPHY_INTRO_FRAMES 12U
#endif
#define RESULT_TROPHY_FLOOR_Y 150U

static __attribute__((noinline,noclone)) void DrawTrophyRam(u8 x,u8 y){
   u8 t=RESULT_TROPHY_RAM_FIRST;
   for(u8 yy=0;yy<3;yy++)
      for(u8 xx=0;xx<2;xx++)
         vram[((u16)(y+yy)*VRAM_TILES_H)+x+xx]=t++;
}

/* Copy one result-screen background tile into a temporary RAM tile. The result
   panel uses either our persistent portrait/trophy RAM tiles or GuiTiles ROM,
   so this does not need Mode 3's gameplay restore bookkeeping. */
static void ResultCopyBackgroundTile(u8 src,u8 dst){
   u8 *d=ram_tiles+((u16)dst<<6);
   if(src<RAM_TILES_COUNT){
      const u8 *p=ram_tiles+((u16)src<<6);
      for(u8 i=0;i<64;i++) d[i]=p[i];
   }else{
      const char *p=GuiTiles+((u16)(src-RAM_TILES_COUNT)<<6);
      for(u8 i=0;i<64;i++) d[i]=(u8)pgm_read_byte(p+i);
   }
}

static u8 ResultTrophyPixel(u8 x,u8 y){
   u8 tile=(u8)(RESULT_TROPHY_RAM_FIRST+((y>>3)<<1)+(x>>3));
   return ram_tiles[((u16)tile<<6)+(((u16)(y&7U))<<3)+(x&7U)];
}

/* Four cheap width/mirror phases keep the trophy visibly spinning without
   carrying a 128-byte remap table.  AnimateResultTrophy derives the phase from
   remaining horizontal distance so each phase lasts four fields and the final
   landing frame is always the authored full-width trophy. */
static u8 ResultTrophySpinPixel(u8 x,u8 y,u8 phase){
   u8 sx;
   phase&=3U;
   if(phase==0U)
      sx=x;
   else if(phase==2U){
      if(x<6U || x>9U) return 0U;
      sx=(u8)((x-6U)<<2);
   }else{
      if(x<4U || x>11U) return 0U;
      sx=(u8)((x-4U)<<1);
      if(phase==3U) sx=(u8)(15U-sx);
   }
   return ResultTrophyPixel(sx,y);
}

/* Composite the 16x24 trophy at arbitrary pixel coordinates. A misaligned
   2x3-tile sprite can cover at most 3x4=12 background tiles. During this phase
   tiles 22..35 are scratch (14 available), because WINNER/DRAW has not been
   generated yet. Black trophy pixels are transparent. */
static void ResultTrophyPixelFrame(u8 px,u8 py,u8 spin){
   u8 bx=(u8)(px>>3), by=(u8)(py>>3);
   u8 tw=(px&7U)?3U:2U;
   u8 th=(py&7U)?4U:3U;
   u8 under[12];
   u8 n=0;

   for(u8 yy=0;yy<th;yy++){
      for(u8 xx=0;xx<tw;xx++){
         u16 a=(u16)(by+yy)*VRAM_TILES_H+(u8)(bx+xx);
         u8 src=vram[a];
         u8 dst=(u8)(RESULT_ANIM_RAM_FIRST+n);
         under[n++]=src;
         ResultCopyBackgroundTile(src,dst);
         vram[a]=dst;
      }
   }

   for(u8 sy=0;sy<24U;sy++){
      u8 yy=(u8)(py+sy);
      for(u8 sx=0;sx<16U;sx++){
         u8 c=ResultTrophySpinPixel(sx,sy,spin);
         if(c){
            u8 xx=(u8)(px+sx);
            u8 tx=(u8)((xx>>3)-bx);
            u8 ty=(u8)((yy>>3)-by);
            u8 dst=(u8)(RESULT_ANIM_RAM_FIRST+(ty*tw)+tx);
            ram_tiles[((u16)dst<<6)+(((u16)(yy&7U))<<3)+(xx&7U)]=c;
         }
      }
   }

   WaitVsync(1);
   n=0;
   for(u8 yy=0;yy<th;yy++)
      for(u8 xx=0;xx<tw;xx++)
         vram[((u16)(by+yy)*VRAM_TILES_H)+bx+xx]=under[n++];
}

/* Bounce velocity in 1/8-pixel units. Rows are player/result rows (top to
   bottom); columns are the three possible trophy score slots (left to right).
   The matching gravity is 2,4,8 eighth-pixels per field for slots 0,1,2.  This
   keeps the entire arc incremental: no 32-bit multiply/divide helpers and no
   horizontal waypoint pauses. */
static const s8 ResultTrophyBounceV[12] PROGMEM={
   -67,-93,-120,
   -62,-85,-104,
   -58,-79, -92,
   -53,-71, -78
};

static void AnimateResultTrophy(u8 tx,u8 ty){
   const u8 target_x=(u8)(tx<<3);
   u8 x=224U;
   u8 bounced=0U;
   u8 slot=(u8)((tx-11U)>>2);
   u8 row=(u8)((ty-4U)>>2);
   s16 y=(s16)((u16)((ty>=4U)?(ty-4U):0U)<<3); /* 1/8 pixel. */
   s8 vy=56;                                  /* fast initial drop. */
   s8 bounce_v=(s8)pgm_read_byte(&ResultTrophyBounceV[(row*3U)+slot]);
   u8 gravity=(u8)(2U<<slot);

   /* Every displayed field advances X by two pixels.  The fixed-point Y
      integrator makes one low contact followed by a broad player-aware rebound;
      the tuned velocities finish within a few pixels of the final row, where
      DrawTrophyRam() installs the exact static position. */
   while(x>target_x){
      x=(u8)(x-2U);
      y=(s16)(y+vy);
      if(!bounced){
         vy++;
         if(y>=(s16)(RESULT_TROPHY_FLOOR_Y<<3)){
            y=(s16)(RESULT_TROPHY_FLOOR_Y<<3);
            vy=bounce_v;
            bounced=1U;
         }
      }else{
         vy=(s8)(vy+(s8)gravity);
      }
      /* Two pixels of X per field and an 8-pixel phase span = four fields per
         spin phase (one full rotation per 16 fields), substantially calmer
         than the former one-phase-per-field spin.  Distance-derived phase 0
         at target_x also eliminates any orientation pop on landing. */
      ResultTrophyPixelFrame(x,(u8)(y>>3),(u8)(((x-target_x)>>3)&3U));
   }
   DrawTrophyRam(tx,ty);
}

static __attribute__((noinline,noclone)) void DrawResultHead(u8 x,u8 y,u8 p){
   u8 t=(u8)(RESULT_HEAD_RAM_FIRST+(p*RESULT_HEAD_TILES_PER_PLAYER));
   u16 o=(u16)y*VRAM_TILES_H+x;
   vram[o]=t;
   vram[o+1]=t+1;
   vram[o+VRAM_TILES_H]=t+2;
   vram[o+VRAM_TILES_H+1]=t+3;
}

static __attribute__((noinline,noclone)) u8 RoundWinner(u8 p){
   return (p < numplayers && mb_pl[p].x != 255 &&
           mb_pl[p].state != DYING && !(mb_pl[p].attrb2 & GHOST));
}

static __attribute__((noinline,noclone)) u8 MatchWinner(u8 p){
   return (p<numplayers && GetScore(p)>=GetNumRounds());
}

static __attribute__((noinline,noclone)) void ClearResultRect(u8 x,u8 y,u8 w,u8 h){
   u8 blank=(u8)(RAM_TILES_COUNT+BLANKT);
   for(u8 yy=0;yy<h;yy++){
      u16 o=(u16)(y+yy)*VRAM_TILES_H+x;
      for(u8 xx=0;xx<w;xx++) vram[o+xx]=blank;
   }
}

static void BounceMatchTrophy(u8 x,u8 y){
   /* Match-only ceremony: lift one earned trophy by one tile and settle it.
      This is deliberately silent; the looping match-win music owns the audio
      once the championship result is reached. */
   ClearResultRect(x,y,2,3);
   DrawTrophyRam(x,(u8)(y-1U));
   WaitVsync(3);
   ClearResultRect(x,(u8)(y-1U),2,3);
   DrawTrophyRam(x,y);
   WaitVsync(2);
}

/* Bump the Nth earned trophy among all match winners. Returning zero lets the
   caller wrap N back to zero without storing a separate trophy count. */
static u8 BounceMatchTrophyIndex(u8 n){
   for(u8 p=0;p<numplayers;p++) if(MatchWinner(p)){
      u8 s=GetScore(p);
      if(s>3U) s=3U;
      for(u8 i=0;i<s;i++){
         if(n==0U){
            BounceMatchTrophy((u8)(11U+(i*4U)),(u8)(4U+(p*4U)));
            return 1U;
         }
         n--;
      }
   }
   return 0U;
}

static bool MatchVictoryDismiss(void){
   for(u8 p=0;p<numplayers;p++)
      if(StartDown(p)) return true;
   return false;
}

static void MatchVictoryCeremony(void){
   /* First make the completed set itself feel important: every trophy belonging
      to a match winner bounces left-to-right, including the one that just landed. */
   for(u8 p=0;p<numplayers;p++) if(MatchWinner(p)){
      u8 s=GetScore(p);
      if(s>3U) s=3U;
      for(u8 i=0;i<s;i++)
         BounceMatchTrophy((u8)(11U+(i*4U)),(u8)(4U+(p*4U)));
   }

   ResultPrepareMatchCelebration();
   for(u8 p=0;p<numplayers;p++) if(MatchWinner(p))
      DrawMatchWinLabel(10,(u8)(2U+(p*4U)));

#ifdef MEGABOMBER_ADPCM
   /* The ordinary TROPHY cue owns the award entrance. Only after the completed
      trophy set settles do we switch to the dedicated looping championship
      theme and one-shot applause.  Let the one-shot TROPHY cue finish first:
      switching immediately cut its last ~0.5 s off on every match win.  The
      cap only guards against a stream that never reports completion. */
   for(u8 w=120U;playSong && w;w--)
      WaitVsync(1);
   StartSong(MATCHWIN_SONG_OFFSET);
   MbAdpcmTriggerSfx(MB_SFX_APPLAUSE,255,true);
#else
   /* The entrance already presents the award. Start the championship theme
      now so its one-shot predecessor cannot delay accepting START. */
   StartSong(MATCHWIN_SONG_OFFSET);
   EX_SFX(MB_SFX_APPLAUSE);
#endif

   /* VictoryMenu keeps cycling silent trophy bumps while this looping theme
      plays. The normal single-round result path never enters this ceremony. */
}

void VictoryMenu(){
   u8 flash = 0;
   bool matchdone = false;
   bool round_draw = true;
   u8 trophy_loop_wait = 12U;
   u8 trophy_loop_index = 0U;
   u8 trophy_delay = 0U;
   u8 result_ok;

   for(u8 i=0;i<MAX_PLAYERS;i++){
      if(GetScore(i) >= GetNumRounds())
         matchdone = true;
      if(RoundWinner(i))
         round_draw = false;
   }
#ifdef MEGABOMBER_COPROC
   if(mb_stat_local_p < MAX_PLAYERS){
      u8 fl=0u;
      if(!round_draw && RoundWinner(mb_stat_local_p)) fl|=1u;
      if(matchdone){ fl|=2u; if(GetScore(mb_stat_local_p) >= GetNumRounds()) fl|=4u; }
      MbCoprocStatsCommitRound(fl);
   }
#endif

#ifdef MEGABOMBER_ADPCM
   /* MENU audio owns SPI during its set swap, so finish that before the result
      portraits/trophies are copied from the persistent asset cache. */
   MbAdpcmPrepareMenu();
#endif
   /* The last gameplay frame may still have Mode 3 sprite-restore bookkeeping
      live in ram_tiles[]. Restore it and hide sprites first, but deliberately
      leave the old VRAM/tile table visible while the slower result asset load
      runs.  Previously FillScreen(BLANKT) happened before ResultPrepareRam(),
      so any SPI load crossing VSync exposed a black result frame. */
   RestoreBackground();
   HideSprites(0,MAX_SPRITES);
   /* ResultPrepareRam() owns the low RAM tiles as static result graphics.
      Keep Mode 3's gameplay sprite allocator disabled: the smooth trophy uses
      its own phase-local compositor in tiles 22..35, then those same slots are
      reused for WINNER/DRAW glyphs after the entrance completes. */
   ram_tiles_reserved=0;
   ram_tiles_limit=0;
   result_ok=ResultPrepareRam();

   /* Commit the result screen only after its persistent heads/trophy tiles are
      ready.  SetTileTable/FillScreen/DrawMenu are now a short visible commit,
      rather than the beginning of a potentially multi-frame load. */
   SetTileTable(GuiTiles);
   FillScreen(BLANKT);
   DrawMenu(5,1,20,18);
   if(result_ok){
      for(u8 y=0;y<numplayers;y++){
         u8 s=GetScore(y);
         DrawResultHead(7,4+(y*4),y);
         /* The score was already incremented before VictoryMenu().  Leave the
            newest winner trophy out initially so it can enter from the right. */
         if(!round_draw && RoundWinner(y) && s){
            s--;
            /* The flight is 2 px/field from x=224 to the slot, so slot 0 takes
               68 fields and slots 1/2 take 52/36.  Hold the shorter flights
               back (16 fields per slot) so every trophy lands on the same beat
               of the TROPHY cue, regardless of the winner's existing score. */
            trophy_delay=(u8)((s>2U)?32U:(s<<4));
         }
         for(u8 x=0;x<s;x++)
            DrawTrophyRam(11+(x*4),4+(y*4));
      }
   }

   StartSong(round_draw?DRAW_SONG_OFFSET:TROPHY_SONG_OFFSET);

   /* Allow the fade-in to finish before the award starts moving. MIDI needs
      only a brief settling hold; waiting for a musical beat made START feel
      unresponsive, especially when the match ceremony added another wait. */
   {
      u8 intro_hold=0;
      trophy_delay=(u8)(trophy_delay+RESULT_TROPHY_INTRO_FRAMES);
      while(intro_hold<trophy_delay || fadeActive){
         WaitVsync(1);
         if(intro_hold<trophy_delay)
            intro_hold++;
      }
   }

   if(result_ok && !round_draw){
      for(u8 y=0;y<numplayers;y++) if(RoundWinner(y)){
         u8 s=GetScore(y);
         if(s){
            AnimateResultTrophy((u8)(11U+((s-1U)*4U)),(u8)(4U+(y*4U)));
         }
      }
   }
   if(result_ok){
      if(matchdone && !round_draw)
         MatchVictoryCeremony();
      else{
         /* Trophy/head tiles 0..21 and the ROM-backed GUI frame remain exactly
            as displayed.  Only the now-free animation scratch slots 22..26 are
            filled from the SPI font cache; no screen clear or result reload is
            performed, so the landed trophy stays visible during this work. */
         ResultPrepareLabels(round_draw);
      }
   }
   if(round_draw)
      EX_VOICE_NR(MB_VOICE_DRAWGAME);

#if MB_NET_TEST
   u8 network_dismiss=0;
   if(uzenet_active) UzeNetResultBegin();
#endif
#ifdef MEGABOMBER_COPROC
   u8 replay_go=0u;
   if(!uzenet_active && MbReplayHasData()) MbChatShowBanner(PSTR("X/Y:REPLAY"));
#endif
   while(true){
      FillPad();

#ifdef MEGABOMBER_COPROC
      if(!replay_go && !uzenet_active && MbReplayHasData() && fadeStep == FADER_STEPS+1 &&
         (MbButtonDown(0,BTN_X) || (mb_p1_extra & MB_P1_EXTRA_Y))){
         replay_go=1u;
         EX_SFX(MB_SFX_SELECT);
         FadeOut(2,false);
      }
#endif
      bool dismiss = matchdone ? MatchVictoryDismiss() : StartDown(0);
#if MB_NET_TEST
      if(uzenet_active){
         if(!network_dismiss && UzeNetResultInput()) network_dismiss=1;
         dismiss=(network_dismiss==1);
      }
#endif
      if(dismiss && fadeStep == FADER_STEPS+1){
#if MB_NET_TEST
         /* A peer may still be finishing its fade-in when START arrives.
            Latch the shared decision and stop exchanging pads; all consoles
            meet here before any enters its end/next-round barrier. */
         if(uzenet_active){ UzeNetResultDismiss(); network_dismiss=2; }
#endif
         EX_SFX(MB_SFX_SELECT);
#if defined(MEGABOMBER_ADPCM) || defined(MEGABOMBER_COPROC)
         FadeOut(2,false);
#else
         FadeOut(6,false);
#endif
      }

      /* Normal rounds reuse the scratch area for WINNER/DRAW; final matches
         keep the wider MATCH WIN glyph set prepared by MatchVictoryCeremony().
         The championship label stays solid while the trophies keep moving.
         Ordinary round WINNER/DRAW labels retain their established flash. */
      if(result_ok && !(matchdone && !round_draw)) for(u8 y=0;y<numplayers;y++){
         u8 ly=(u8)(3+(y*4));
         if(flash < 30){
            if(round_draw)
               DrawDrawLabel(11,ly);
            else if(RoundWinner(y))
               DrawWinnerLabel(10,ly);
            else
               ClearResultLabel(10,ly,6);
         }else{
            ClearResultLabel(10,ly,6);
         }
      }

      if(++flash > 60)
         flash = 0;
      /* While the dedicated match-win theme loops, keep lifting one earned
         trophy at a time. Cycle left-to-right across every match winner and
         wrap indefinitely until START dismisses the result. */
      if(matchdone && !round_draw && fadeStep == FADER_STEPS+1 && --trophy_loop_wait==0U){
         if(!BounceMatchTrophyIndex(trophy_loop_index)){
            trophy_loop_index=0U;
            (void)BounceMatchTrophyIndex(trophy_loop_index);
         }
         trophy_loop_index++;
         trophy_loop_wait=12U;
      }

      WaitVsync(1);

      if(!fadeActive && fadeStep == 0){
         ram_tiles_reserved=0;
         ram_tiles_limit=RAM_TILES_COUNT;
         StopSong();

#ifdef MEGABOMBER_COPROC
         if(replay_go){
            prng=MbReplayBeginPlay();
            goto start_next_round;
         }
#endif
         if(matchdone){
            if(uzenet_active){
               if(!UzeNetMatchDoneWait()) uzenet_active=0;
               else UzeNetJoinPopup();
            }
            score = 0;
            gamestate = 0;
            /* Clear result VRAM while black so returning to setup never exposes stale tiles. */
            FillScreen(BLANKT);
            WaitVsync(1);
            /* Finished matches return to setup in-place. No child -> MAP0
               chainload means no unnecessary AVR flash erase/program cycle. */
            guistate = GSETUPMENU;
            StartSong(SETUP_SONG_OFFSET);
         }
         else{
#ifdef MEGABOMBER_COPROC
         start_next_round:
#endif
            /* Keep screen black while switching to arena tiles: Logic()'s
               STARTMATCH calls SetTileSet(); StartMatch(); WaitVsync(1); FadeIn(1,true);
               so victory-menu VRAM is never rendered with ArenaTiles! */
            FillScreen(BLANKT);
            WaitVsync(1);
            gamestate = STARTMATCH;
            guistate = 0;
         }
         return;
      }
   }
}

void PreGameMenu(){
   int count = 100;
   while(count--){

      WaitVsync(1);
   }
}

#if MB_NET_TEST || defined(MB_RESIDENT_MIDI)
__attribute__((noinline,noclone))
#endif
void Gui(){
   while(guistate){
#if MAP == 0 && !defined(MEGABOMBER_BASE_PARENT)
   switch(guistate){
   case 0:
      return;
   case GSETUPMENU:
      SetupMenu();
      return;
   case GMAPSELECTMENU:
      MapSelectMenu();
      return;
   case GVICTORYMENU:
      VictoryMenu();
      return;
   default:
      MainMenu();
      return;
   }
#else
   switch(guistate){
   case 0:
      return;
   case GSETUPMENU:
      SetupMenu();
      return;
   case GMAPSELECTMENU:
      MapSelectMenu();
      return;
   case GVICTORYMENU:
      VictoryMenu();
      return;
   default:
      /* Gameplay ROMs have no title/main menu. Never turn an unexpected GUI
         state into an unconfirmed flash rewrite. */
      guistate=GSETUPMENU;
      return;
   }
#endif
   }
}
