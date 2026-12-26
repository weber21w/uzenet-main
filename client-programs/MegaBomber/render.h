/* Bit 1 normally marks a direct-color level sprite. Foreground stages reuse it as
   a front-layer marker for shared bomb sprite tiles; videoMode3 disambiguates
   the two cases by tileIndex (special direct-color indices are local/small,
   while bomb sprite indices are FIRSTBOMBSPRITE..FIRSTSPECIALSPRITE-1). */
#define SPR_DIRECT_COLOR 2
#define SPR_FRONT_LAYER  2

#include "rendermisc.h"

bool PutSprite(u8 x, u8 y, u8 t, bool flip, u8 pallet){
   if(spritecount >= MAX_SPRITES){return false;}//covers roll over for decrementing count on blink
   /* u8 Y coordinates 249..255 represent -7..-1 for a sprite component
      crossing the new arena top. Mode 3 clips those fragments against row 0.
      248 is exactly -8, so the entire 8x8 component is offscreen and remains
      rejected along with ordinary right/bottom offscreen coordinates. */
   if(x >= (SCREEN_TILES_H*TILE_WIDTH) ||
      (y >= (SCREEN_TILES_V*TILE_HEIGHT) && y <= 248U))
      return false;

   sprites[spritecount].x=x;
   sprites[spritecount].y=y;
   sprites[spritecount].flags = flip ? SPR_FLIP_X : 0;

   /* Shared sprites are packed 4bpp palette indices. Level-specific sprites
      are direct BBGGGRRR and live in SpecialSprites[] as a separate table. */
#if MAP == 15
   /* CLIFF PUNCH punch/fall art is appended packed 4bpp player art. */
   sprites[spritecount].tileIndex=t;
   sprites[spritecount].flags |= pallet<<2;
#elif MAP == 20 && MYSTERY_CART_GIMMICK
   /* Cart/debris tiles are packed 4bpp and appended to GameSprites. Warp
      overlay pseudo-tiles use the direct path but alias the three flash MapTiles
      frames, so no duplicate portal sprite bank or reserved portal RAM exists.
      Non-white Mystery Cart riders (pallet 1..3) also route through SlowBlitSprite
      to remap only the 7 bomber colors while keeping the cart shell untouched. */
   if(t >= FIRSTSPECIALSPRITE+12){
      sprites[spritecount].tileIndex=(u8)(t-(FIRSTSPECIALSPRITE+12));
      sprites[spritecount].flags |= SPR_DIRECT_COLOR;
   }else if(t >= FIRSTSPECIALSPRITE && t < FIRSTSPECIALSPRITE+9 && pallet < 4){
      sprites[spritecount].tileIndex=t;
      sprites[spritecount].flags |= (u8)(SPR_DIRECT_COLOR | (pallet<<2));
   }else{
      sprites[spritecount].tileIndex=t;
      sprites[spritecount].flags |= pallet<<2;
   }
#else
   if(t >= FIRSTSPECIALSPRITE){
      sprites[spritecount].tileIndex = t-FIRSTSPECIALSPRITE;
#if MAP == 4
      sprites[spritecount].flags |= (u8)(SPR_DIRECT_COLOR | (pallet<<2));
#else
      sprites[spritecount].flags |= SPR_DIRECT_COLOR;
#endif
   }else{
      sprites[spritecount].tileIndex=t;
      sprites[spritecount].flags |= pallet<<2;
   }
#endif

   spritecount++;
   return true;
}



#if MAP == 9
/* HIDE SEEK BOOM foliage is composited by Mode3 as an aligned late foreground
   mask.  It deliberately queues no vegetation sprites here: players, bombs,
   fire and powerups are drawn first, then green foliage pixels are restored
   over the completed RAM tile while brown/gray gaps remain transparent. */
#endif

#if MAP == 5
static inline void Map4DrawPortalOverlay(u8 x,u8 y){
   u8 first=(u8)(MAP4_PORTAL_OVERLAY_FIRST_SPRITE+(sand_portal_frame<<2));
   for(u8 q=0;q<4;q++)
      PutSprite((u8)(x+((q&1)<<3)),(u8)(y+((q>>1)<<3)),
                (u8)(first+q),false,0);
}

static bool Map4PortalRenderPlayer(u8 p,bool blip){
   static const u8 stand_base[4] PROGMEM={WALK_UP_STARTFRAME,WALK_DOWN_STARTFRAME,WALK_LEFT_STARTFRAME,WALK_RIGHT_STARTFRAME};
   u8 st=sand_portal_state[p];
   u8 phase=(u8)(st&3);
   if(!phase)
      return false;
   if(phase==MAP4_PORTAL_PHASE_HIDDEN)
      return true;

   u8 remain=sand_portal_timer_p[p];
   u8 prog=(phase==MAP4_PORTAL_PHASE_SINK)?(u8)(MAP4_PORTAL_SINK_FRAMES-remain):(u8)remain;
   u8 idx=(u8)((st>>2)&3);
   u8 px=(u8)(Map4PortalCoordX(idx)<<3);
   u8 py=(u8)(Map4PortalCoordY(idx)<<3);
   u8 spin=(u8)(((st>>4)+(prog>>1))&3);
   u8 poff=p*BOMBER_PALLET_ENTRIES;
   /* Portal anchors are safely inside the screen, so this range is 32..148
      and does not need signed 16-bit clamp arithmetic. */
   u8 draw_y=(u8)(py-8+prog);

   if(!(blip && (mb_pl[p].attrb2&INVULN_MASK))){
      u8 before=spritecount;
      DrawSpriteTile(px,draw_y,pgm_read_byte(&stand_base[spin]),poff,0,0);

      /* Standing frames are three rows of two 8x8 sprites. Clip by complete
         rows against the portal's 16-pixel bottom edge.  At prog 1 the bottom
         row would extend below the swirl, at prog 9 the middle row would, and
         at prog 17 even the head row would.  Drop each row at that exact point
         so no bomber pixels can ever appear underneath the quicksand graphic.
         Rise naturally uses the same thresholds in reverse. */
      if((u8)(spritecount-before)==6){
         if(prog>=17)
            spritecount=before;
         else if(prog>=9)
            spritecount=(u8)(before+2);
         else if(prog>=1)
            spritecount=(u8)(before+4);
      }
   }
   Map4DrawPortalOverlay(px,py);
   return true;
}
#endif

#if MAP == 7
/* The reference's first four disappearance frames are only the open-A door
   plus six rows of swoop streaks; the bomber is already hidden. Two 8x8
   direct-color sprites reproduce those streaks without another 2x2 ROM frame. */
static void Map6TrapRenderEffects(void){
   u8 shown=0;
   for(u8 p=0;p<MAX_PLAYERS;p++){
      if(trapdoor_phase[p]!=MAP6_TRAP_PHASE_SWOOP)
         continue;
      u8 src=trapdoor_src[p];
      u8 bit=(u8)(1<<src);
      if(shown&bit)
         continue;
      shown|=bit;
      u8 x=(u8)(Map6TrapCoordX(src)<<3);
      u8 y=(u8)(Map6TrapCoordY(src)<<3);
      PutSprite(x,y,FIRSTSPECIALSPRITE+0,false,0);
      PutSprite(x+8,y,FIRSTSPECIALSPRITE+1,false,0);
   }
}
#endif

void DoHideSprites(){
   /* Only slots which were visible last frame but were not rewritten this frame
      can stick around.  The old loop hid spritecount..MAX_SPRITES every frame,
      doing as many as 31 needless stores even when the sprite count was stable. */
   for(u8 i=spritecount;i<last_spritecount;i++)
      sprites[i].x=SCREEN_TILES_H*TILE_WIDTH;
   last_spritecount=spritecount;
}

/* Draw the live held bomb with the already-linked logical bomb frame.
   Frame rows are [empty,bomb,bomb], so y=248 deliberately wraps the two
   visible rows to 0/8 when the carrier is against the top edge. */
static void DrawCarriedBombSprite(u8 p,u8 b,s8 xoff,s16 player_top){
   u8 frame=bomb_frame(b);
   u8 y=(player_top<=16)?248:(u8)(player_top-24);
   if(frame>2) frame=2;
   DrawSpriteTile((u8)((mb_pl[p].x<<3)+xoff),y,
                  (u8)(BOMBSTARTFRAME+frame),BOMB_PALLET,0,0);
}

void DrawBombs(){

  //Draw the bombs with sprites if they have an offset(ie they are moving: kicked/thrown)
   char xoff,yoff;
   u8 state;
   xoff = yoff = 0;

   for(u8 i=0;i<MAX_BOMBS;i++){
      if(mb_bm[i].owner == 255)
	     continue;

      state = mb_bm[i].state;

	  if(state & THROWN){
         /* While airborne bomb_offset is the remaining travel distance.  The
            arc therefore stays continuous even when X/Y wraps at an edge. */
         u8 dist=mb_bm[i].offset;
	     u8 bomb_z;

		 // Arc midpoint is independent from the live bomb fuse.
		 u8 mid=mb_bm[i].throw_mid;
		 if(dist > mid)//less than half way, upwards arc
		    bomb_z = abs((mid*2)-dist);
		 else//greater than half way, downwards arc
		    bomb_z = (abs(mid*2)-dist)-abs(mid-dist);
         /* Bomb frames have a blank top row. Anchor their visible 16x16
            body to the logical landing cell, including every rebound. */
#if MAP == 2 || MAP == 9 || MAP == 27
         /* Thrown bombs intentionally remain above the keyed aligned foreground
            overlays used by IGLOO, HIDE SEEK BOOM, and SOUTH POLE. */
         DrawSpriteTile(mb_bm[i].x, (u8)(mb_bm[i].y-bomb_z-8), BOMBSTARTFRAME,BOMB_PALLET, 0, 1);
#else
         DrawSpriteTile(mb_bm[i].x, (u8)(mb_bm[i].y-bomb_z-8), BOMBSTARTFRAME,BOMB_PALLET, 0, 0);
#endif
		 continue;  
	  }

	  if(false && mb_bm[i].offset){       

		 xoff = yoff = 0;
         
         if(state & UP)        {yoff = -mb_bm[i].offset;}
	     else if(state & DOWN) {yoff =  mb_bm[i].offset;} 
         else if(state & LEFT) {xoff = -mb_bm[i].offset;}
	     else                  {xoff =  mb_bm[i].offset;}

		 DrawSpriteTile((mb_bm[i].x<<3)+xoff,((mb_bm[i].y<<3)+yoff)-8,BOMBSTARTFRAME,0,0,0);
	  }
	  else{//draw with tiles
         

	  }
   }

}

#if MAP == 28
static void DrawPyramidRainBomb(void){
   if(!pyramid_rain_active) return;
   u8 x=(u8)((ARENA_START_X<<3)+(pyramid_rain_mx<<4));
   DrawSpriteTile(x,(u8)(pyramid_rain_y-8),BOMBSTARTFRAME,BOMB_PALLET,0,0);
}
#endif

void DrawBlock(){
   if(block_z == 255)
      return;   
   
   u8 target_y=(u8)((ARENA_START_Y*8)+(block_y*16));
   bool smallshadow=(block_z+16U < target_y);

   //if(spritecount >= MAX_SPRITES){
      if(blip)
         spritecount = MAX_SPRITES-4;//sprite overflow, steal last 4 sprites
      else{
         PutSprite((ARENA_START_X*8)+(block_x*16)+smallshadow,target_y+8,SHADOW_SPRITE,false,0);
		 PutSprite((ARENA_START_X*8)+(block_x*16)+8-smallshadow,target_y+8,SHADOW_SPRITE,true,0);
	     return;//draw shadow instead
	  }
   //}
   //use the last 4 sprites
   u8 x = (ARENA_START_X*8)+(block_x*16);
   u8 y = block_z;//(block_y*16)+16;
   u8 t = (roundtime%12)/4;

   PutSprite(x+0,y+0,BLOCK_SPRITE+t,false,BLOCK_PALLET);
   PutSprite(x+8,y+0,BLOCK_SPRITE+t,true,BLOCK_PALLET);
   PutSprite(x+0,y+8,BLOCK_SPRITE+t,false,BLOCK_PALLET);
   PutSprite(x+8,y+8,BLOCK_SPRITE+t,true,BLOCK_PALLET);
}

#if MAP == 15
#define MAP15_PUNCH_UP_TILE    (FIRSTSPECIALSPRITE+0)
#define MAP15_PUNCH_DOWN_TILE  (FIRSTSPECIALSPRITE+6)
#define MAP15_PUNCH_LEFT_TILE  (FIRSTSPECIALSPRITE+12)
#define MAP15_FALL_BIG_TILE    (FIRSTSPECIALSPRITE+18)
#define MAP15_FALL_SMALL_TILE  (FIRSTSPECIALSPRITE+22)
#define MAP15_FALL_STAR_TILE   (FIRSTSPECIALSPRITE+23)

static void Map15Draw2x3(u8 x,u8 y,u8 base,bool flip,u8 pal){
   for(u8 yy=0;yy<3;yy++) for(u8 xx=0;xx<2;xx++){
      u8 sx=flip?(u8)(1U-xx):xx;
      PutSprite((u8)(x+(xx<<3)),(u8)(y+(yy<<3)),
                (u8)(base+(yy<<1)+sx),flip,pal);
   }
}

static bool Map15PunchRender(u8 p){
   if(mb_pl[p].anim!=3 || mb_pl[p].anim_timer<=MAP15_PUNCH_RECOVER_FRAMES) return false;
   u8 dir=BotFacingDir(mb_pl[p].state);
   u8 base=(dir==BOT_DIR_UP)?MAP15_PUNCH_UP_TILE:
           (dir==BOT_DIR_DOWN)?MAP15_PUNCH_DOWN_TILE:MAP15_PUNCH_LEFT_TILE;
   bool flip=(dir==BOT_DIR_RIGHT);
   s16 x=(s16)mb_pl[p].x<<3;
   s16 y=((s16)mb_pl[p].y<<3)-8;
   if((mb_pl[p].state&MOVE) && mb_pl[p].offset){
      u8 md=BotFacingDir(mb_pl[p].state);
      if(md==BOT_DIR_UP) y-=mb_pl[p].offset;
      else if(md==BOT_DIR_DOWN) y+=mb_pl[p].offset;
      else if(md==BOT_DIR_LEFT) x-=mb_pl[p].offset;
      else x+=mb_pl[p].offset;
   }
   Map15Draw2x3((u8)x,(u8)y,base,flip,(u8)(p*BOMBER_PALLET_ENTRIES));
   return true;
}

static void Map15FallRender(u8 p){
   u8 f=mb_pl[p].frame;
   u8 dir=BotFacingDir(mb_pl[p].state);
   s16 x=(s16)mb_pl[p].x<<3;
   s16 y=(s16)mb_pl[p].y<<3;
   u8 d=(f<MAP15_FALL_SLIDE_FRAMES)?f:MAP15_FALL_SLIDE_FRAMES;
   if(dir==BOT_DIR_UP) y-=d; else if(dir==BOT_DIR_DOWN) y+=d;
   else if(dir==BOT_DIR_LEFT) x-=d; else x+=d;
   u8 pal=(u8)(p*BOMBER_PALLET_ENTRIES);
   if(f<MAP15_FALL_SLIDE_FRAMES){
      PutSprite((u8)x,(u8)y,MAP15_FALL_BIG_TILE+0,false,pal);
      PutSprite((u8)(x+8),(u8)y,MAP15_FALL_BIG_TILE+1,false,pal);
      PutSprite((u8)x,(u8)(y+8),MAP15_FALL_BIG_TILE+2,false,pal);
      PutSprite((u8)(x+8),(u8)(y+8),MAP15_FALL_BIG_TILE+3,false,pal);
   }else{
      x+=4; y+=4;
      PutSprite((u8)x,(u8)y,
         (f<MAP15_FALL_SLIDE_FRAMES+MAP15_FALL_SMALL_FRAMES)?MAP15_FALL_SMALL_TILE:MAP15_FALL_STAR_TILE,
         false,pal);
   }
}
#endif

#if MB_NET_TEST
__attribute__((noinline,noclone))
#endif
void Render(){
   spritecount = 0;
#ifdef MEGABOMBER_COPROC
   MbCoprocBeginSpeakers(uzenet_local_mask);
#endif

   char xoff,yoff;
   s16 draw_y;
   u8 foff=0;
   u8 poff;
   u8 t=0;
   u8 state;
   
   u8 yorder[4]; u8 Y[4];

   for(u8 i=0;i<numplayers;i++)
      yorder[i] = i;

  if((gamestate & BLINK)){//distribute some cpu time every other frame for time safety
     //Sort back to front
     for (u8 i = 0; i < numplayers; i++) {
       //if(mb_pl[i].state == 255)//dead and done with animation(totally dead, not drawn)
	      //continue;

       yorder[i] = i;
#if MAP == 5
       if(Map4PortalPlayerActive(i))
          Y[i] = (u8)(Map4PortalCoordY((sand_portal_state[i]>>2)&3)<<3);
       else
#endif
       Y[i] = (mb_pl[i].y<<3);

      if(mb_pl[i].state & UP)
         Y[i] -= mb_pl[i].offset;
      else if(mb_pl[i].state & DOWN)
         Y[i] += mb_pl[i].offset;
     }
  
  

     u8 p;  

     for (u8 i=0;i<numplayers;i++){
        for (u8 j=i+1;j<numplayers;j++){
           if (Y[j] < Y[i]) {
              p = Y[i];
              Y[i] = Y[j];
              Y[j] = p;
              p = yorder[i];
              yorder[i] = yorder[j];
              yorder[j] = p;
         }
       }
     }

  }

   
   //Precalculate our ram tile usage, so that we can determine how to best rotate the sprites
//   u8 rtcount = 0;
/*
   for(u8 i=0;i<numplayers;i++){
	  if(mb_pl[i].attrb2 & GHOST){
		 if(mb_pl[i].offset)
			rtcount += 3;
         else
			rtcount += 2;
         continue;
      }

	  if(mb_pl[i].offset){

         state = mb_pl[i].state;
         
		 if(state & LEFT || state & RIGHT){//worst case for 2x3 sprites
            rtcount += 4;
		 }
		 else{
            rtcount += 4;
		 }
	  }
	  else{
         rtcount += 4;
	  }
   }
   
   for(u8 i=0;i<MAX_BOMBS;i++){
      if(mb_bm[i].owner < 255 && mb_bm[i].offset){//it is being drawn with sprites
         rtcount += 6;//ouch!
	  }
   
   } 
   */  

#if MAP != 2
   if((gamestate & BLINK))//draw bombs first on blink, last on !blink. Give players and moving bombs a fair shair of ram tiles
      DrawBombs();
#endif

   for(u8 i=0;i<numplayers;i++){
      xoff = yoff = 0;
	  t = yorder[i];

#if MAP == 5
      if(Map4PortalRenderPlayer(t,blip))
         continue;
#elif MAP == 17
      if(NonstopTunnelPlayerActive(t)){
         NonstopTunnelRender(t);
         continue;
      }
#elif MAP == 8
      if(Map8HopActive(t)){
         Map8HopRender(t);
         continue;
      }
#elif MAP == 3
      if(NinjaTrampActive(t)){
         NinjaTrampRender(t);
         continue;
      }
#elif MAP == 15
      if(Map15FallActive(t)){
         Map15FallRender(t);
         continue;
      }
      if(Map15PunchRender(t))
         continue;
#endif
      if(mb_pl[t].x == 255)//player is being used or drawn by a special object, ignore here
		 continue;
#if MAP == 13
      /* Portal travel is movement-neutral; only suppress drawing for a few
         short phases to reproduce the post-teleport blink. */
      if(strange_portal_blink[t] && (strange_portal_blink[t]&4))
         continue;
#endif

	  state = mb_pl[t].state;	  
      
	  if(blip && mb_pl[t].attrb2 & INVULN_MASK)//invulnerable
	     continue;
#if MAP == 4 || (MAP == 20 && MYSTERY_CART_GIMMICK)
      if(mb_pl[t].attrb & INCART)
         continue;
#endif

      if(mb_pl[t].attrb2 & GHOST){
         if(blip || !(gameoptions & USEGHOST) || (roundtime < 60*SEC && (gameoptions & USEBLITZ)))
            continue;

         state=(u8)(pgm_read_byte(&bombframelist[mb_pl[t].frame])*4U);
         {
            /* Perimeter layout (see UpdateGhostBomber): left 0..10 = rows
               10..0 (+11 duplicate of row 0), top 12..26 = cols 0..14, right
               28..38 = rows 0..10 (+27 duplicate of row 0), bottom 39..53 =
               cols 14..0.  The walk offset is applied only when the next
               perimeter step stays on the same edge AND changes cell, so the
               duplicate/corner hand-offs never slide the sprite off-cell. */
            u8 gpos=mb_pl[t].x,gnext,gcell,goff=mb_pl[t].offset;
            bool cw=(mb_pl[t].state&LEFT)==0;
            if(cw) gnext=(gpos>=GHOST_PERIMETER_LAST)?0:(u8)(gpos+1U);
            else   gnext=gpos?(u8)(gpos-1U):GHOST_PERIMETER_LAST;
            gcell=GhostCell(gpos);
            u8 e=GhostEdge(gpos);
            if(e!=GhostEdge(gnext) || GhostCell(gnext)==gcell)
               goff=0;
            {
               /* Left/bottom cells count against screen X/Y, so clockwise
                  motion moves the sprite toward smaller coordinates there. */
               u8 base=(u8)(gcell<<4);
               u8 dl=(((e==0U)||(e==3U))==cw)?(u8)(-goff):goff;
               u8 gx,gy,dx=0,dy=0;
               if(e&1U){ /* top/bottom: one 8-pixel strip of the bomb */
                  gx=(u8)(base+dl); gy=(e==1U)?0U:(u8)((SCREEN_TILES_V*8)-8); dx=8;
               }else{    /* left/right: 8-pixel column overlapping the arena */
                  gx=(e==0U)?0U:(u8)(29*8);
                  gy=(u8)(((e==0U)?(u8)(160U-base):base)+dl); dy=8;
               }
               u8 t1=(e==1U)?2U:((e==3U)?0U:1U);
               PutSprite(gx,gy,(FIRSTBOMBSPRITE+t1)+state,e==2U,BOMB_PALLET);
               PutSprite((u8)(gx+dx),(u8)(gy+dy),(FIRSTBOMBSPRITE+t1+((e&1U)?1U:2U))+state,e==2U,BOMB_PALLET);
#ifdef MEGABOMBER_COPROC
               if(mb_spk_mask&(1u<<t))
                  MbCoprocQueueSpeaker((u8)(gx>>3),(e==1u || gy<8u)?1u:(u8)((gy-8u)>>3));
#endif
            }
         }
         continue;
      }

      u8 carried=GetCarriedBomb(t);
      
	  poff = (t*BOMBER_PALLET_ENTRIES);

	  if(mb_pl[t].ftime >= 4*SEC){//player is in idle animation
         foff = IDLESTARTFRAME;
	  }       
	  else if(state & UP)   {yoff = -mb_pl[t].offset; foff = WALK_UP_STARTFRAME;}
	  else if(state & DOWN) {yoff =  mb_pl[t].offset; foff = WALK_DOWN_STARTFRAME;} 
      else if(state & LEFT) {xoff = -mb_pl[t].offset; foff = WALK_LEFT_STARTFRAME;}
	  else                  {xoff =  mb_pl[t].offset; foff = WALK_RIGHT_STARTFRAME;}

	  if(state == DYING)    {poff = DEATH_PALLET;foff = DEATHSTARTFRAME;}
	  else if(state & STUNNED){foff = STUNNEDSTARTFRAME;}
      else if(mb_pl[t].anim_timer
#if MAP == 15
              && mb_pl[t].anim!=3 /* punch recovery: plain standing pose */
#endif
             ){
         if(mb_pl[t].anim == 1)
            foff = PICKUPSTARTFRAME+DIR_FRAME_INDEX(state & (UP|DOWN|LEFT|RIGHT));
         else
            foff = THROWSTARTFRAME+DIR_FRAME_INDEX(state & (UP|DOWN|LEFT|RIGHT));
         mb_pl[t].frame = 0;
         xoff = yoff = 0;
      }
      else if(carried != 255){
         if(state & UP)         {yoff = -mb_pl[t].offset; foff = CARRY_UP_STARTFRAME;}
         else if(state & DOWN)  {yoff =  mb_pl[t].offset; foff = CARRY_DOWN_STARTFRAME;}
         else if(state & LEFT)  {xoff = -mb_pl[t].offset; foff = CARRY_LEFT_STARTFRAME;}
         else if(state & RIGHT) {xoff =  mb_pl[t].offset; foff = CARRY_RIGHT_STARTFRAME;}
         else                   {foff = CARRY_DOWN_STARTFRAME;}
      }
	  
	  if((gamestate & VICTORY) && state != DYING){
	     u8 hop=mb_pl[t].ftime;
	     if(hop < 8u){
	        yoff = -(s8)((hop < 4u ? hop : (u8)(8u - hop)) << 1);
	        foff = THROW_DOWN_FRAME;
	     }
	  }
                                                                     
	  /* player_y is the logical 16x16 cell anchor; the 16x24 bomber begins
	     eight pixels above it.  Preserve the signed -8 top at arena row zero;
	     PutSprite() clips only the offscreen component row instead of shifting
	     the whole player down. */
	  draw_y = ((s16)mb_pl[t].y<<3)+yoff-8;
	  DrawSpriteTile((mb_pl[t].x<<3)+xoff,(u8)draw_y,mb_pl[t].frame+foff,poff,0,0);

      /* Pickup/throw animations own their own transition pose.  Once the
         pickup animation ends, keep the independently animated live bomb
         visibly above the carrier's head until B throws it. */
      if(carried != 255)
         DrawCarriedBombSprite(t,carried,xoff,draw_y);
#ifdef MEGABOMBER_COPROC
      if(mb_spk_mask&(1u<<t))
         MbCoprocQueuePlayerSpeaker((u8)((mb_pl[t].x<<3)+xoff),(u8)(draw_y+8),carried!=255);
#endif

   }//FOR PLAYERS

#if MAP == 7
   Map6TrapRenderEffects();
#endif
#if MAP == 4
   MinecartRender();
   MinecartDebrisRender();
#endif

#if MAP == 2
   /* IGLOO foreground is composited as aligned background masks in Mode 3;
      only thrown bombs remain an explicit front sprite layer. */
   DrawBombs();
#elif MAP == 9
   if(!(gamestate & BLINK))
      DrawBombs();
#else
   if(!(gamestate & BLINK))
      DrawBombs();
#endif
#if MAP == 20 && MYSTERY_CART_GIMMICK
   /* Keep the MYSTERY CART, debris, and sink-mask portal above ground bombs on
      both BLINK phases; this avoids alternating bomb/cart priority. */
   MysteryRender();
   MysteryDebrisRender();
#endif
#if MAP == 28
   DrawPyramidRainBomb();
#endif
   
   DrawBlock();   

   DoHideSprites();

   if(gamestate & BLINK)
      gamestate ^= BLINK;
   else
      gamestate |= BLINK;

   blip--;
   if(blip == 255)
   
      blip = 2;
}

#if MAP == 2 || MAP == 9 || MAP == 27
/* Shared MSB-first foreground copy. The AVR implementation unrolls all eight
   rows/pixels, with separate empty/full-row paths; see foreground_mask.s. */
void MaskTileRows(u8 *dst,const char *src,const char *mask);
#endif

#if MAP == 27
void MaskSouthPoleRamTile(u8 r,u8 visual,u8 maskIndex){
   MaskTileRows(&ram_tiles[(u16)r<<6],&MapTiles[(u16)visual<<6],
                &SouthForegroundMask[(u16)maskIndex<<3]);
}
#endif

void MaskRamTile(u8 r, u8 t){
#if MAP == 2
   /* IGLOO: the whole shell is foreground (igloo_fg.png alpha), aligned to
      the tile grid.  t is the igloo tile the RAM tile was built from; masks
      are deduplicated through IglooFgMaskIndex.  Mode 3 calls this only from
      its late ram_tiles_restore[] pass, after ordinary sprite composition and
      before front-layer thrown bombs. */
   u8 mi=pgm_read_byte(&IglooFgMaskIndex[(u8)(t-(SPECIAL_START+8))]);
   if(mi==255U)
      return;
   MaskTileRows(&ram_tiles[(u16)r<<6],&MapTiles[(u16)t<<6],&ForegroundMask[(u16)mi<<3]);
#elif MAP == 9
   /* HIDE SEEK BOOM has eight authored foliage fragments.  The generated
      masks mark only green-dominant vegetation pixels as foreground. Brown or
      gray ground details are transparent, so a player or bomb below them is
      still visible instead of being covered by the entire 8x8 source tile. */
   MaskTileRows(&ram_tiles[(u16)r<<6],&MapTiles[(u16)t<<6],
                &ForegroundMask[(u16)(u8)(t-SPECIAL_FOREGROUND_START)<<3]);
#else
   /* Legacy full-tile fallback for the remaining map-specific users. */
   u16 roff=((u16)r<<6);
   u16 toff=((u16)t<<6);
   for(u8 i=0;i<64;i++)
      ram_tiles[roff+i]=pgm_read_byte(&MapTiles[toff+i]);
#endif
}
