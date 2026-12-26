extern void KillPlayer(u8 p);

/* All edge helpers used to be separate functions with the same body.  Keep
   one real out-of-line implementation so old avr-gcc/LTO cannot clone seven
   near-identical routines.  The call depth is unchanged: these were already
   real functions in the release build. */
static bool MbButtonDown(u8 i,u16 mask) __attribute__((noinline,noclone));
static bool MbButtonDown(u8 i,u16 mask){
   return (padstate[i]&mask) && !(oldpadstate[i]&mask);
}
#define StartDown(i) MbButtonDown((i),BTN_START)
#define UpDown(i)    MbButtonDown((i),BTN_UP)
#define DownDown(i)  MbButtonDown((i),BTN_DOWN)
#define LeftDown(i)  MbButtonDown((i),BTN_LEFT)
#define RightDown(i) MbButtonDown((i),BTN_RIGHT)
#define ADown(i)     MbButtonDown((i),BTN_A)
#define BDown(i)     MbButtonDown((i),BTN_B)

/* Controller wiring for the programmable multitap:
   - DATA1 is direct P1 and is sampled for all 12 standard SNES bits.
   - DATA2 is the P2/P3/P4 tap stream.  The tap advances to the next controller
     every 10 clocks, so each downstream player contributes B..X only.
   LATCH is common to all controllers.  Mouse/extension data is never sampled. */
static inline u8 MbPackSnes(u16 p){
   return (u8)(((u8)p & 0xf9U) | ((u8)(p>>7) & 0x06U));
}

/* The kernel's Wait200ns() helper is private to uzeboxCore.c, so controller
   code cannot call it as a C symbol. Keep the exact two-LPM delay locally;
   this is the same delay sequence used by the bundled kernel joypad reader. */
#define MB_WAIT_200NS() __asm__ __volatile__("lpm\n\tlpm\n\t")

void MbReadControllers(void){
   u16 p1=0,chain=0;
   u8 chainPlayer=1,chainBits=0;

   JOYPAD_OUT_PORT|=_BV(JOYPAD_LATCH_PIN);
   MB_WAIT_200NS();
   JOYPAD_OUT_PORT&=~(_BV(JOYPAD_LATCH_PIN));

   /* Thirty shared clocks read P2, P3 and P4 as three consecutive 10-bit
      segments on DATA2.  P1 needs only the first twelve clocks on DATA1. */
   for(u8 i=0;i<30;i++){
      if(i<12) p1>>=1;
      chain>>=1;

      JOYPAD_OUT_PORT&=~(_BV(JOYPAD_CLOCK_PIN));
      MB_WAIT_200NS();
      if(i<12 && (JOYPAD_IN_PORT&(1<<JOYPAD_DATA1_PIN))==0) p1|=(u16)(1U<<11);
      if((JOYPAD_IN_PORT&(1<<JOYPAD_DATA2_PIN))==0) chain|=(u16)(1U<<9);
      JOYPAD_OUT_PORT|=_BV(JOYPAD_CLOCK_PIN);
      MB_WAIT_200NS();

      if(++chainBits==10){
#ifdef MEGABOMBER_COPROC
         mb_hwpad[chainPlayer++]=(MbCoprocMicPresent() || MbChatKbPresent())?0u:MbPackSnes(chain);
#else
         mb_hwpad[chainPlayer++]=MbPackSnes(chain);
#endif
         chain=0;
         chainBits=0;
      }
   }

   /* Keep the reset-to-base chord on direct P1.  P1's full 12-bit sample is
      retained here even though normal gameplay packs only the eight buttons it uses. */
   if((p1&(BTN_B|BTN_Y|BTN_SELECT|BTN_START))==(BTN_B|BTN_Y|BTN_SELECT|BTN_START))
      MbSoftResetToBase();

#ifdef MEGABOMBER_COPROC
   mb_p1_extra=(u8)(((p1&(BTN_SL|BTN_SR))?MB_P1_EXTRA_PTT:0u)|
                    ((p1&BTN_SELECT)?MB_P1_EXTRA_SELECT:0u)|
                    ((p1&BTN_Y)?MB_P1_EXTRA_Y:0u)|
                    (u8)(p1&0xF0u));
#endif
   mb_hwpad[0]=MbPackSnes(p1);
}

#undef MB_WAIT_200NS

u8 MbReadPackedPad(u8 i){ return i<MAX_PLAYERS?mb_hwpad[i]:0; }
u16 MbReadJoypad(u8 i){
   u8 p=MbReadPackedPad(i);
   return (u16)((u16)(p&0xf9U) | ((u16)(p&0x06U)<<7));
}

#if MAP == 17
#define NONSTOP_TUNNEL_INDEX_MASK 0x07
#define NONSTOP_TUNNEL_PHASE_MASK 0x60
#define NONSTOP_TUNNEL_ENTER      0x20
#define NONSTOP_TUNNEL_HIDDEN     0x40
#define NONSTOP_TUNNEL_EXIT       0x60

static inline bool NonstopTunnelPlayerActive(u8 p){ return nonstop_tunnel_state[p]!=0; }

/* Return the exact authored tunnel metatile beneath this gameplay cell, or
   ordinary ice floor when the coordinate is not part of the tunnel network.
   The compact pair table lets pushed/destroyed softblocks reveal tunnels. */
static inline u8 NonstopTunnelUnderMeta(u8 x,u8 y){
   u8 mx=(u8)((x-ARENA_START_X)>>1);
   u8 my=(u8)((y-ARENA_START_Y)>>1);
   u8 pos=(u8)(my*ARENA_W+mx);
   for(u8 n=0;n<NONSTOP_TUNNEL_PIECE_COUNT;n++)
      if(pgm_read_byte(&NonstopTunnelUnderlay[n*2])==pos)
         return (u8)(SPECIAL_START+(pgm_read_byte(&NonstopTunnelUnderlay[n*2+1])<<2));
   return FLOOR_START;
}

static inline bool NonstopMetaClearForBlock(u8 x,u8 y){
   u8 under=NonstopTunnelUnderMeta(x,y);
   if(under==FLOOR_START)
      return GetMapTile(x,y)<=FLOOR_END && GetMapTile(x+1,y)<=FLOOR_END &&
             GetMapTile(x,y+1)<=FLOOR_END && GetMapTile(x+1,y+1)<=FLOOR_END;
   return GetMapTile(x,y)==under && GetMapTile(x+1,y)==under+1 &&
          GetMapTile(x,y+1)==under+2 && GetMapTile(x+1,y+1)==under+3;
}

/* NONSTOP softblocks are pushable by a player exactly one 16x16 metatile when
   the player is lined up with the block, the destination metatile is empty,
   and the block is not being pushed off the arena edge.  The intact block is
   always the first four BLOCK_* subtiles; dissolve frames are deliberately not
   movable.  do_push==false is used by the sliding input preflight so a legal
   push can interrupt the current coast without mutating the map twice. */
static inline bool NonstopSoftPush(u8 p,u8 dir,bool do_push){
   u8 px=mb_pl[p].x,py=mb_pl[p].y,fx=px,fy=py;
   if(dir&2){
      if((dir&1)?(px>=ARENA_END_X):(px<ARENA_START_X+1)) return false;
      fx=(u8)(px+((dir&1)?2:255));
   }else{
      if((dir&1)?(py>=ARENA_END_Y):(py<ARENA_START_Y+1)) return false;
      fy=(u8)(py+((dir&1)?2:255));
   }
   u8 t=GetMapTile(fx,fy);
   if(t<BLOCK_START || t>(BLOCK_START+3)) return false;
   u8 q=(u8)(t-BLOCK_START);
   u8 bx=(u8)(fx-(q&1)),by=(u8)(fy-(q>>1));

   /* Require full face alignment; an 8-pixel corner graze keeps the normal
      corner-slide behavior instead of shoving a whole 16x16 block. */
   if((dir&2)?(py!=by):(px!=bx)) return false;

   u8 nx=bx,ny=by;
   if(dir==UP){ if(by<ARENA_START_Y+2) return false; ny=(u8)(by-2); }
   else if(dir==DOWN){ if(by>ARENA_END_Y-2) return false; ny=(u8)(by+2); }
   else if(dir==LEFT){ if(bx<ARENA_START_X+2) return false; nx=(u8)(bx-2); }
   else { if(bx>ARENA_END_X-2) return false; nx=(u8)(bx+2); }

   if(!NonstopMetaClearForBlock(nx,ny))
      return false;

   for(u8 i=0;i<MAX_PLAYERS;i++){
      if(i==p || mb_pl[i].x==255 || mb_pl[i].state==DYING || (mb_pl[i].attrb2&GHOST))
         continue;
      if(mb_pl[i].x<nx+2 && mb_pl[i].x+2>nx &&
         mb_pl[i].y<ny+2 && mb_pl[i].y+2>ny)
         return false;
   }

   if(do_push){
      SetMapTile(bx,by,NonstopTunnelUnderMeta(bx,by));
      SetMapTile(nx,ny,BLOCK_START);
   }
   return true;
}

/* Keep an existing slide unless the newly held direction can really start a
   step now.  A pushable softblock counts as a valid step because UpdatePlayers
   will shift it before allowing the player into the vacated cell. */
static inline bool Map17CanStartMoveNow(u8 i,u8 next_state){
   u8 x=mb_pl[i].x,y=mb_pl[i].y,t,t2,fx=x,fy=y;
   u8 dir=BotFacingDir(next_state);
   if(NonstopSoftPush(i,(u8)(UP<<dir),false)) return true;
   if(dir&2){
      if((dir&1)?(x>=ARENA_END_X):(x<ARENA_START_X+1))
         return false;
      fx=(u8)(x+((dir&1)?2:255));
      t=GetMapTile(fx,y);
      t2=GetMapTile(fx,y+1);
   }else{
      if((dir&1)?(y>=ARENA_END_Y):(y<ARENA_START_Y+1))
         return false;
      fy=(u8)(y+((dir&1)?2:255));
      t=GetMapTile(x,fy);
      t2=GetMapTile(x+1,fy);
   }
   if(IsBombFace(t,dir))
      return true;
   if((mb_pl[i].attrb&BOOT) && IsBomb(t) &&
      (dir!=BOT_DIR_DOWN || mb_pl[i].y < ARENA_END_Y-2))
      return true;
   return !IsSolid(t) && !IsSolid(t2);
}
#endif

void FillPad(void){
#if MB_NET_TEST
   if(uzenet_active && (guistate==GSETUPMENU || guistate==GMAPSELECTMENU)){
      padstate[0]=MbNetMenuPad();
      return;
   }
#endif
   /* Menus are controlled only by physical player 0. */
   MbReadControllers();
   oldpadstate[0]=padstate[0];
   padstate[0]=MbReadJoypad(0);
}

bool DetectMultitap(){ return false; }

#if MB_NET_TEST
__attribute__((noinline,noclone))
#endif
void Input(){
   /* GUI loops own controller input while a menu is active.  Letting gameplay
      Input() run first caused START to open the in-game pause menu underneath
      Setup/Map Select, which in turn loaded GAME audio and rendered gameplay
      between GUI states. */
   if(guistate) return;
   if(!roundtime)
      return;

   /* Snapshot previous logical controller state before either physical input
      or AI changes padstate[].  This is what makes one-frame AI A/B pulses
      work without a second per-bot controller-state array. */
   for(u8 i=0;i<MAX_PLAYERS;i++)
      oldpadstate[i]=padstate[i];

#ifdef MEGABOMBER_COPROC
   static u8 replay_prev_hw;
   if(MbReplayPlaying()){
      MbReadControllers();
      u8 hw=mb_hwpad[0];
      u8 exit_now=(u8)((hw & (u8)(BTN_START|BTN_B)) && !(replay_prev_hw & (u8)(BTN_START|BTN_B)));
      replay_prev_hw=hw;
      u8 rp[4];
      if(exit_now || !MbReplayStep(rp)){
         MbReplayStop();
         StopSong();
         fadeStep=0;
         FadeIn(2,false);
         guistate=GVICTORYMENU;
         return;
      }
      for(u8 i=0;i<MAX_PLAYERS;i++)
         padstate[i]=UzeNetUnpackPad(rp[i]);
      goto replay_apply_pads;
   }
   replay_prev_hw=0xFFu;
#endif

   if(uzenet_active){
      /* Fixed-slot Room frames always contain P1..P4. Only slots in the
         authoritative network mask consume them; CPU slots remain available
         to BotFrameTick(), and any accidental non-network MAN slot is neutral. */
      u8 rp=0;
      u8 nm=uzenet_network_mask;
      for(u8 slot=0;slot<MAX_PLAYERS;slot++,nm>>=1){
         u8 type=(playerslots>>(slot<<1))&3;
         if(type==2) continue;
#if MB_NET_TEST && MB_NET_DISTRIBUTED
         if(type!=2)
#else
         if(nm&1U)
#endif
            padstate[rp]=UzeNetUnpackPad(uzenet_frame_pad[slot]);
         else if(type==0)
            padstate[rp]=0;
         rp++;
      }
   }else{
      MbReadControllers();
      for(u8 i=0;i<numplayers;i++)
         if(!BotIsCpu(i))
            padstate[i]=MbReadJoypad(i);
   }

   /* Rebuild one coherent temporal danger snapshot and service exactly two AI
      player slots. BotFrameTick() writes directly into padstate[]; Input()
      below treats CPU and human controller states identically from here on. */
#if MB_NET_TEST && MB_NET_DISTRIBUTED
   if(!uzenet_active)
#endif
   BotFrameTick();

#ifdef MEGABOMBER_COPROC
   if(mb_replay_mode == 1u){
      u8 rp[4];
      for(u8 i=0;i<MAX_PLAYERS;i++) rp[i]=MbPackSnes((u16)(padstate[i] & ~BTN_START));
      MbReplayStep(rp);
   }
replay_apply_pads:
#endif

   for(u8 i=0;i<numplayers;i++){

      if(mb_pl[i].state == DYING)
	     continue;
#if MAP == 4 || (MAP == 20 && MYSTERY_CART_GIMMICK)
      /* Minecart entry/ride/exit owns movement while this bit is set.  The
         controller snapshot still ran above, so player 1 can pause normally. */
      if(mb_pl[i].attrb & INCART)
         continue;
#elif MAP == 17
      if(NonstopTunnelPlayerActive(i))
         continue;
#elif MAP == 8
      /* FUNGII JUMP owns movement while a hop is airborne.  Controller input
         was already sampled above, so START remains responsive during the arc. */
      if(Map8HopActive(i))
         continue;
#endif

      // Stun must lock controls. Without this, pressing a direction overwrote
      // mb_pl[].state with MOVE|DIR before UpdatePlayers() could count the
      // stun timer down, effectively cancelling kicked/thrown-bomb stun.
      if(mb_pl[i].state & STUNNED)
         continue;
#if MAP == 15
      if(Map15FallActive(i))
         continue;
#endif

      if(mb_pl[i].anim_timer)
         continue;

      /* A glove-held bomb is a stationary carry/aim state.  The old input
         path treated CARRIED as an animation only, so ordinary D-pad input
         immediately recreated MOVE and conveyors could also drag the carrier.
         Direction still changes the throw facing, and B throws, but walking,
         conveyor motion and planting another bomb are suppressed until the
         carried bomb is released. */
      if(GetCarriedBomb(i) != 255){
         /* D-pad bits and player-facing bits share the same U/D/L/R order.
            Decode once through the bot/controller helper instead of carrying
            another four-way ladder in the gameplay input path. */
         u8 dir=BotPadDir(padstate[i]);
         if(dir!=BOT_DIR_NONE) mb_pl[i].state=(u8)(UP<<dir);
         if(BDown(i)) mb_pl[i].state|=GRAB;
         continue;
      }
 
      //if(StartDown(0)){guistate=GINGAMEMENU|GUIJUSTSTARTED;}

	  if(!mb_pl[i].offset){
#if MAP == 17
         /* NONSTOP ice applies only to living bombers inside the arena. Ghost
            bombers move around the perimeter with the ordinary ghost controls;
            carrying the slide bit into ghost state made a released direction
            keep driving them around the border. */
         if(mb_pl[i].attrb2 & GHOST){
            nonstop_slide_mask&=(u8)~(1u<<i);
            u8 dir=BotPadDir(padstate[i]);
            if(dir!=BOT_DIR_NONE)
               mb_pl[i].state=(u8)(MOVE|(UP<<dir));
         }else{
            /* The first deliberate direction starts the slide. Thereafter
               neutral input re-arms MOVE with the previous facing direction;
               a new direction replaces it only if that step can actually be
               started from the current aligned cell. Holding a blocked turn
               therefore no longer cancels the existing slide. */
            u8 next=0;
            if(padstate[i] & BTN_UP)          next=(u8)(MOVE|UP);
            else if(padstate[i] & BTN_DOWN)  next=(u8)(MOVE|DOWN);
            else if(padstate[i] & BTN_LEFT)  next=(u8)(MOVE|LEFT);
            else if(padstate[i] & BTN_RIGHT) next=(u8)(MOVE|RIGHT);
            if(next){
               if(Map17CanStartMoveNow(i,next)){
                  mb_pl[i].state=next;
                  nonstop_slide_mask|=(u8)(1u<<i);
               }else if(nonstop_slide_mask & (u8)(1u<<i)){
                  mb_pl[i].state=(u8)(MOVE | (mb_pl[i].state & (UP|DOWN|LEFT|RIGHT)));
               }
            }else if(nonstop_slide_mask & (u8)(1u<<i))
               mb_pl[i].state = (u8)(MOVE | (mb_pl[i].state & (UP|DOWN|LEFT|RIGHT)));
         }
#else
         {
            u8 dir=BotPadDir(padstate[i]);
            if(dir!=BOT_DIR_NONE)
               mb_pl[i].state=(u8)(MOVE|(UP<<dir));
         }
#endif

#if MAP == 1 || MAP == 14
         /* No direction held: let the belt carry the player one 8-pixel step.
            Deliberate direction input wins so the player can walk off or fight
            the conveyor rather than being hard-locked to it. */
         if(!(padstate[i] & (BTN_UP|BTN_DOWN|BTN_LEFT|BTN_RIGHT))){
#if MAP == 1
            u8 cdir=Map0ConveyorDir(mb_pl[i].x,mb_pl[i].y);
#else
            u8 cdir=Map13ConveyorDir(mb_pl[i].x,mb_pl[i].y);
#endif
            if(cdir) mb_pl[i].state=MOVE|cdir;
         }
#endif

#if MAP == 8
         /* A already plants bombs and B owns glove pickup/throw.  X is unused
            by normal MegaBomber play, so FUNGII JUMP uses X for hopping.
            Direction input above may change facing on this same frame. */
         if((padstate[i] & BTN_X) && !(oldpadstate[i] & BTN_X))
            if(Map8HopTryStart(i))
               continue;
#elif MAP == 15
         /* CLIFF PUNCH uses the same X action button for a ledge punch. */
         if((padstate[i] & BTN_X) && !(oldpadstate[i] & BTN_X))
            if(Map15TryPunch(i))
               continue;
#endif
         /* Throw/grab is independent of movement so B+direction chooses the
            throw direction instead of the direction test swallowing B. */
         if(BDown(i))
            mb_pl[i].state |= GRAB;
	  }      

	  if(padstate[i] & BTN_A && !(oldpadstate[i] & BTN_A))         {mb_pl[i].state |= BOMB;}
   }
   
#ifdef MEGABOMBER_COPROC
   if(!uzenet_active && !MbReplayPlaying() && (padstate[0] & BTN_START) && !(oldpadstate[0] & BTN_START) && !(gamestate & VICTORY))
#else
   if(!uzenet_active && padstate[0] & BTN_START && !(oldpadstate[0] & BTN_START) && !(gamestate & VICTORY))
#endif
      InGameMenu();
}
