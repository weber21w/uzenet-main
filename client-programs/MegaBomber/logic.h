
void KillPlayer(u8 p);
static bool BombKickBlocked(u8 b,u8 dir);
static u8 MovingBombImpactPlayer(u8 b,u8 dir,u8 off,bool guard_only);
bool IsSolid(u8 t);

#if MAP == 2
/* MAP2 uses two copies of the same 3x3 16x16 foreground structure:

      X F X
      F A F
      X F X

   X is solid background, F is walkable foreground, and A is walkable fully
   occluding foreground. PASS368: both shells sit on even 8x8 rows, so every
   cell of the structure is exactly one gameplay metatile and the X cells land
   on the authored hard-wall grid (left shell metatiles 3..5 x 3..5, right
   shell 9..11 x 5..7). Visual and logical origins are identical. */
#define MAP12_IGLOO_COUNT   2
#define MAP12_IGLOO1_DRAW_X 6
#define MAP12_IGLOO1_DRAW_Y 6
#define MAP12_IGLOO1_LOGIC_X 6
#define MAP12_IGLOO1_LOGIC_Y 6
#define MAP12_IGLOO2_DRAW_X 18
#define MAP12_IGLOO2_DRAW_Y 10
#define MAP12_IGLOO2_LOGIC_X 18
#define MAP12_IGLOO2_LOGIC_Y 10
/* Preserve the historic left-igloo names for older validators/documentation. */
#define MAP12_IGLOO_DRAW_X MAP12_IGLOO1_DRAW_X
#define MAP12_IGLOO_DRAW_Y MAP12_IGLOO1_DRAW_Y
#define MAP12_IGLOO_LOGIC_X MAP12_IGLOO1_LOGIC_X
#define MAP12_IGLOO_LOGIC_Y MAP12_IGLOO1_LOGIC_Y
#define MAP12_IGLOO_TILE_START (SPECIAL_START+8)
#define MAP12_IGLOO_TILE_END   (MAP12_IGLOO_TILE_START+35)
#define MAP12_IGLOO_NONE 0
#define MAP12_IGLOO_X    1
#define MAP12_IGLOO_F    2
#define MAP12_IGLOO_A    3

static inline u8 Map12IglooDrawX(u8 i){ return i?MAP12_IGLOO2_DRAW_X:MAP12_IGLOO1_DRAW_X; }
static inline u8 Map12IglooDrawY(u8 i){ return i?MAP12_IGLOO2_DRAW_Y:MAP12_IGLOO1_DRAW_Y; }
static inline u8 Map12IglooLogicX(u8 i){ return i?MAP12_IGLOO2_LOGIC_X:MAP12_IGLOO1_LOGIC_X; }
static inline u8 Map12IglooLogicY(u8 i){ return i?MAP12_IGLOO2_LOGIC_Y:MAP12_IGLOO1_LOGIC_Y; }

static inline u8 Map12CellTypeAtBase(u8 x,u8 y,u8 bx,u8 by){
   if(x<bx || x>=bx+6 || y<by || y>=by+6)
      return MAP12_IGLOO_NONE;
   u8 cx=(u8)((x-bx)>>1);
   u8 cy=(u8)((y-by)>>1);
   if(cx==1 && cy==1)
      return MAP12_IGLOO_A;
   if(cx==1 || cy==1)
      return MAP12_IGLOO_F;
   return MAP12_IGLOO_X;
}

static inline u8 Map12IglooCellType(u8 x,u8 y){
   u8 t=Map12CellTypeAtBase(x,y,MAP12_IGLOO1_LOGIC_X,MAP12_IGLOO1_LOGIC_Y);
   if(t!=MAP12_IGLOO_NONE)
      return t;
   return Map12CellTypeAtBase(x,y,MAP12_IGLOO2_LOGIC_X,MAP12_IGLOO2_LOGIC_Y);
}

static inline bool Map12UnderIgloo(u8 x,u8 y){
   for(u8 i=0;i<MAP12_IGLOO_COUNT;i++){
      u8 bx=Map12IglooLogicX(i), by=Map12IglooLogicY(i);
      if(x>=bx && x<bx+6 && y>=by && y<by+6)
         return true;
   }
   return false;
}

static inline u8 Map12FloorSubTile(u8 x,u8 y){
   return FLOOR_START+(x&1)+((((u8)(y-ARENA_START_Y))&1)<<1);
}

/* Return the authored visual tile at an igloo/pyramid screen coordinate, or
   255 when the coordinate is outside both 6x6 shells. This is used only on
   event-driven cleanup paths; LevelSpecial() no longer scans and repairs all
   72 shell cells every frame. */
static inline u8 Map12VisualTileAt(u8 x,u8 y){
   for(u8 i=0;i<MAP12_IGLOO_COUNT;i++){
      u8 bx=Map12IglooDrawX(i), by=Map12IglooDrawY(i);
      if(x<bx || x>=bx+6 || y<by || y>=by+6)
         continue;
      return pgm_read_byte(&IglooMap[((y-by)*6)+(x-bx)]);
   }
   return 255;
}

#define MAP12_IGLOO_UNDER_COUNT (MAP12_IGLOO_COUNT*8)

/* Map an 8x8 screen coordinate to one of the sixteen hidden logical slots.
   Do this from geometry, not from SPECIAL_OCCLUSION tile-number arithmetic.
   Besides being cheaper than reading IglooMap, this keeps old avr-gcc from
   losing the range proof and, more importantly, makes an out-of-range tile ID
   incapable of indexing igloo_under[].

   Opaque positions within each 6x6 visual shell are:
      y=1: x=2..3   slots 0..1
      y=2: x=2..3   slots 2..3
      y=3: x=1..4   slots 4..7
*/
static inline u8 Map12OpaqueIndexAt(u8 x,u8 y){
   for(u8 i=0;i<MAP12_IGLOO_COUNT;i++){
      u8 bx=Map12IglooDrawX(i), by=Map12IglooDrawY(i);
      if(x<bx || x>=bx+6 || y<by || y>=by+6)
         continue;

      u8 lx=(u8)(x-bx);
      u8 ly=(u8)(y-by);
      u8 slot;
      if(ly==1 && lx>=2 && lx<=3)
         slot=(u8)(lx-2);
      else if(ly==2 && lx>=2 && lx<=3)
         slot=(u8)(2+lx-2);
      else if(ly==3 && lx>=1 && lx<=4)
         slot=(u8)(4+lx-1);
      else
         return 255;

      return (u8)((i<<3)+slot);
   }
   return 255;
}

/* Fully opaque 8x8 graphic fragments stay resident in VRAM. Their gameplay
   state is cached separately so bombs/fire can exist beneath them. */
static u8 igloo_under[MAP12_IGLOO_UNDER_COUNT];
static bool igloo_overlay_active;

/* Thin-ice state must survive temporary bomb/fire overlays, but must reset for
   every round.  Broken is separate from cracked so an explosion cannot turn a
   fully broken patch back into the first crack frame. */
static u8 ice_on;
static u8 ice_was_on;
static u8 ice_cracked;
static u8 ice_broken;

static inline void Map12SetLogicalSubTile(u8 x,u8 y,u8 t){
   u16 off=(u16)y*VRAM_TILES_H+x;
   u8 idx=Map12OpaqueIndexAt(x,y);

   if(igloo_overlay_active && idx<MAP12_IGLOO_UNDER_COUNT){
      igloo_under[idx]=t;
      return;
   }

   vram[off]=t+RAM_TILES_COUNT;
}

/* Restore whichever static visual fragment belongs here after a bomb/fire/
   powerup leaves. Opaque fragments normally never leave VRAM (their hidden
   logical state is cached in igloo_under[]), but handle them defensively too. */
static inline void Map12RestoreSubTile(u8 x,u8 y){
   u8 tile=Map12VisualTileAt(x,y);
   u8 floor=Map12FloorSubTile(x,y);
   u8 idx=Map12OpaqueIndexAt(x,y);

   if(idx<MAP12_IGLOO_UNDER_COUNT){
      igloo_under[idx]=floor;
      if(tile!=255)
         SetTile(x,y,tile);
      return;
   }
   if(tile!=255){
      SetTile(x,y,tile);
      return;
   }
   Map12SetLogicalSubTile(x,y,floor);
}
#endif

#if MAP == 27
#define MAP27_IGLOO_NONE  0
#define MAP27_IGLOO_OPEN  1
#define MAP27_IGLOO_SOLID 2

static inline u8 Map27IglooDrawX(u8 i){ return i?MAP27_IGLOO2_DRAW_X:MAP27_IGLOO1_DRAW_X; }
static inline u8 Map27IglooDrawY(u8 i){ return i?MAP27_IGLOO2_DRAW_Y:MAP27_IGLOO1_DRAW_Y; }

static inline u8 Map27IglooLocalAt(u8 x,u8 y){
   for(u8 i=0;i<MAP27_IGLOO_COUNT;i++){
      u8 bx=Map27IglooDrawX(i), by=Map27IglooDrawY(i);
      if(x>=bx && x<bx+MAP27_IGLOO_W && y>=by && y<by+MAP27_IGLOO_H)
         return (u8)((y-by)*MAP27_IGLOO_W+(x-bx));
   }
   return 255;
}

static inline u8 Map27IglooCellType(u8 x,u8 y){
   u8 local=Map27IglooLocalAt(x,y);
   if(local==255) return MAP27_IGLOO_NONE;
   u8 lx=(u8)(local%MAP27_IGLOO_W);
   u8 ly=(u8)(local/MAP27_IGLOO_W);
   u8 cx=(u8)(lx>>1), cy=(u8)(ly>>1);
   if((cy==1 || cy==3) && (cx==0 || cx==2))
      return MAP27_IGLOO_SOLID;
   return MAP27_IGLOO_OPEN;
}

static inline bool Map27UnderIgloo(u8 x,u8 y){
   return Map27IglooLocalAt(x,y)!=255;
}

static inline u8 Map27FloorSubTile(u8 x,u8 y){
   return FLOOR_START+(x&1)+((((u8)(y-ARENA_START_Y))&1)<<1);
}

static inline u8 Map27VisualTileAt(u8 x,u8 y){
   u8 local=Map27IglooLocalAt(x,y);
   if(local==255) return 255;
   return pgm_read_byte(&SouthIglooVisualMap[local]);
}

static inline void Map27RestoreSubTile(u8 x,u8 y){
   u8 visual=Map27VisualTileAt(x,y);
   if(visual!=255) SetTile(x,y,visual);
   else SetTile(x,y,Map27FloorSubTile(x,y));
}
#endif

#if MAP == 16
#define MAP15_MAGNET_PHASE_TICKS (7*SEC)
#define MAP15_MAGNET_TOTAL_TICKS (MAP15_MAGNET_PHASE_TICKS*4U)
#define MAP15_GATE_HOLD_TICKS (2*SEC)
#define MAP15_GATE_FLASH_TOTAL 30U
#define MAP15_GATE_FLASH_STEP 5U
#define MAP15_GATE_MID_X (ARENA_START_X+(7*2))
#define MAP15_GATE_TOP_Y (ARENA_START_Y+2)
#define MAP15_GATE_BOTTOM_Y (ARENA_END_Y-2)
#define MAP15_GATE_SIDE_Y (ARENA_START_Y+(5*2))
#define MAP15_GATE_LEFT_X (ARENA_START_X+(2*2))
#define MAP15_GATE_RIGHT_X (ARENA_END_X-(2*2))

static u16 map15_magnet_tick;
static u8 map15_gate_timer;
static u8 map15_gate_v_state; /* 0=top occupied, 1=bottom occupied */
static u8 map15_gate_h_state; /* 0=left occupied, 1=right occupied */

static inline u8 Map15FloorSubTile(u8 x,u8 y){
   return FLOOR_START+(x&1)+((((u8)(y-ARENA_START_Y))&1)<<1);
}

static inline u8 Map15MagnetPhase(void){
   return (u8)(map15_magnet_tick/MAP15_MAGNET_PHASE_TICKS);
}

static inline u8 Map15MagnetDir(void){
   u8 ph=Map15MagnetPhase();
   if(ph==1) return LEFT;
   if(ph==3) return RIGHT;
   return 0;
}

static inline u8 Map15GateFlashColor(u8 blue,u8 red){
   if(map15_gate_timer>MAP15_GATE_FLASH_TOTAL)
      return blue;
   return (((MAP15_GATE_FLASH_TOTAL-map15_gate_timer)/MAP15_GATE_FLASH_STEP)&1)?red:blue;
}

static inline u8 Map15MagnetTileAt(u8 bx,u8 by){
   u8 row=(u8)((by-ARENA_START_Y)>>1);
   u8 phase=Map15MagnetPhase();
   u8 anim=(u8)((map15_magnet_tick>>2)+row);
   if(bx==ARENA_START_X){
      if(phase==1)
         return (anim&1)?MAGNET_LEFT_1:MAGNET_LEFT_0;
      return MAGNET_LEFT_0;
   }
   if(bx==ARENA_END_X){
      if(phase==3)
         return (anim&1)?MAGNET_RIGHT_1:MAGNET_RIGHT_0;
      return MAGNET_RIGHT_0;
   }
   return 255;
}

static inline u8 Map15GateTileAt(u8 bx,u8 by){
   if(bx==MAP15_GATE_MID_X){
      if(by==MAP15_GATE_TOP_Y)
         return map15_gate_v_state?GATE_EMPTY_TOP:Map15GateFlashColor(GATE_BLUE_TOP,GATE_RED_TOP);
      if(by==MAP15_GATE_BOTTOM_Y)
         return map15_gate_v_state?Map15GateFlashColor(GATE_BLUE_BOTTOM,GATE_RED_BOTTOM):GATE_EMPTY_BOTTOM;
   }
   if(by==MAP15_GATE_SIDE_Y){
      if(bx==MAP15_GATE_LEFT_X)
         return map15_gate_h_state?GATE_EMPTY_LEFT:Map15GateFlashColor(GATE_BLUE_LEFT,GATE_RED_LEFT);
      if(bx==MAP15_GATE_RIGHT_X)
         return map15_gate_h_state?Map15GateFlashColor(GATE_BLUE_RIGHT,GATE_RED_RIGHT):GATE_EMPTY_RIGHT;
   }
   return 255;
}

static inline u8 Map15VisualTileAt(u8 bx,u8 by){
   u8 t=Map15MagnetTileAt(bx,by);
   if(t!=255) return t;
   return Map15GateTileAt(bx,by);
}

static void Map15RestoreSubTile(u8 x,u8 y){
   u8 bx=(u8)(x&0xfe);
   u8 by=(u8)(ARENA_START_Y+((((u8)(y-ARENA_START_Y))>>1)<<1));
   u8 t=Map15VisualTileAt(bx,by);
   if(t!=255){
      SetTile(x,y,t+(x-bx)+((y-by)<<1));
      return;
   }
   SetTile(x,y,Map15FloorSubTile(x,y));
}

static inline void Map15DrawSpecialMeta(u8 x,u8 y,u8 t){
   if(t>=GATE_BLUE_TOP){
      SetMapTile(x,y,t);
      return;
   }
   u8 cur=GetMapTile(x,y);
   if(cur<=FLOOR_END || (cur>=GATE_EMPTY_TOP && cur<=GATE_RED_RIGHT))
      SetMapTile(x,y,t);
}

static void Map15DrawAllSpecials(void){
   for(u8 y=ARENA_START_Y;y<=ARENA_END_Y;y+=2){
      SetMapTile(ARENA_START_X,y,Map15MagnetTileAt(ARENA_START_X,y));
      SetMapTile(ARENA_END_X,y,Map15MagnetTileAt(ARENA_END_X,y));
   }
   Map15DrawSpecialMeta(MAP15_GATE_MID_X,MAP15_GATE_TOP_Y,Map15GateTileAt(MAP15_GATE_MID_X,MAP15_GATE_TOP_Y));
   Map15DrawSpecialMeta(MAP15_GATE_MID_X,MAP15_GATE_BOTTOM_Y,Map15GateTileAt(MAP15_GATE_MID_X,MAP15_GATE_BOTTOM_Y));
   Map15DrawSpecialMeta(MAP15_GATE_LEFT_X,MAP15_GATE_SIDE_Y,Map15GateTileAt(MAP15_GATE_LEFT_X,MAP15_GATE_SIDE_Y));
   Map15DrawSpecialMeta(MAP15_GATE_RIGHT_X,MAP15_GATE_SIDE_Y,Map15GateTileAt(MAP15_GATE_RIGHT_X,MAP15_GATE_SIDE_Y));
}

static void Map15CrushCell(u8 x,u8 y){
   for(u8 p=0;p<MAX_PLAYERS;p++){
      if(mb_pl[p].x==x && mb_pl[p].y==y && mb_pl[p].state!=DYING && !(mb_pl[p].attrb2&GHOST))
         KillPlayer(p);
   }
   for(u8 b=0;b<MAX_BOMBS;b++){
      if(mb_bm[b].owner==255 || (mb_bm[b].state&EXPLODE))
         continue;
      if(mb_bm[b].x==x && mb_bm[b].y==y){
         mb_bm[b].timer=EXPLODETIME-1;
         StartBombExplosion(b);
      }
   }
}

static void Map15KickGroundBombs(u8 dir){
   if(!dir) return;
   for(u8 b=0;b<MAX_BOMBS;b++){
      if(mb_bm[b].owner==255)
         continue;
      if(mb_bm[b].state&(MOVE|THROWN|CARRIED|EXPLODE))
         continue;
      if(BombKickBlocked(b,dir) || MovingBombImpactPlayer(b,dir,1,true)!=255)
         continue;
      mb_bm[b].state=(u8)(MOVE|dir);
      /* A bomb planted while the magnet is active begins inside its owner's
         16x16 body. Let it slide clear until the next aligned gameplay cell;
         other players remain valid impacts. */
      mb_bm[b].throw_mid=MAGNET_GRACE_MARK;
   }
}

static void Map15Init(void){
   map15_magnet_tick=0;
   map15_gate_timer=MAP15_GATE_HOLD_TICKS;
   map15_gate_v_state=0;
   map15_gate_h_state=0;
   Map15DrawAllSpecials();
}

static void Map15Update(void){
   Map15KickGroundBombs(Map15MagnetDir());
   map15_magnet_tick++;
   if(map15_magnet_tick>=MAP15_MAGNET_TOTAL_TICKS)
      map15_magnet_tick=0;

   if(map15_gate_timer)
      --map15_gate_timer;
   if(!map15_gate_timer){
      map15_gate_v_state^=1;
      map15_gate_h_state^=1;
      Map15CrushCell(MAP15_GATE_MID_X,map15_gate_v_state?MAP15_GATE_BOTTOM_Y:MAP15_GATE_TOP_Y);
      Map15CrushCell(map15_gate_h_state?MAP15_GATE_RIGHT_X:MAP15_GATE_LEFT_X,MAP15_GATE_SIDE_Y);
      map15_gate_timer=MAP15_GATE_HOLD_TICKS;
   }
   Map15DrawAllSpecials();
}
#endif

#if MAP == 17
#define NONSTOP_TUNNEL_JUMP_FRAMES   32U
#define NONSTOP_TUNNEL_HIDDEN_FRAMES 8U

static inline u8 NonstopEntrancePacked(u8 i){ return pgm_read_byte(&NonstopTunnelEntrancePos[i]); }
static inline u8 NonstopEntranceX(u8 i){ return (u8)(ARENA_START_X+((NonstopEntrancePacked(i)>>4)<<1)); }
static inline u8 NonstopEntranceY(u8 i){ return (u8)(ARENA_START_Y+((NonstopEntrancePacked(i)&15)<<1)); }
static inline u8 NonstopExitDir(u8 i){ return i<3?UP:DOWN; }

static s8 NonstopEntranceIndexAt(u8 x,u8 y){
   for(u8 i=0;i<NONSTOP_TUNNEL_COUNT;i++)
      if(x==NonstopEntranceX(i) && y==NonstopEntranceY(i)) return (s8)i;
   return -1;
}

static bool NonstopTunnelExitClear(u8 dst,u8 p){
   u8 ex=NonstopEntranceX(dst),ey=NonstopEntranceY(dst);
   if(GetMapTile(ex,ey)!=NONSTOP_ENTRANCE) return false;
   u8 ly=(u8)(ey+(dst<3?254:2));
   if(GetMapTile(ex,ly)>FLOOR_END || GetMapTile(ex+1,ly)>FLOOR_END ||
      GetMapTile(ex,ly+1)>FLOOR_END || GetMapTile(ex+1,ly+1)>FLOOR_END)
      return false;
   for(u8 q=0;q<MAX_PLAYERS;q++){
      if(q==p || mb_pl[q].x==255 || mb_pl[q].state==DYING || (mb_pl[q].attrb2&GHOST)) continue;
      if((u8)(mb_pl[q].x-ex+1)<3 && (u8)(mb_pl[q].y-ly+1)<3) return false;
   }
   return true;
}

static u8 NonstopTunnelPickDest(u8 src,u8 p){
   u8 start=(u8)(prand()%NONSTOP_TUNNEL_COUNT);
   for(u8 n=0;n<NONSTOP_TUNNEL_COUNT;n++){
      u8 dst=(u8)((start+n)%NONSTOP_TUNNEL_COUNT);
      if(dst!=src && NonstopTunnelExitClear(dst,p)) return dst;
   }
   return 255;
}

static bool NonstopTunnelAnyExit(u8 src,u8 p){
   for(u8 dst=0;dst<NONSTOP_TUNNEL_COUNT;dst++)
      if(dst!=src && NonstopTunnelExitClear(dst,p)) return true;
   return false;
}

static void NonstopTunnelTryStart(u8 p){
   if(NonstopTunnelPlayerActive(p) || mb_pl[p].x==255 || mb_pl[p].state==DYING ||
      (mb_pl[p].attrb2&GHOST) || mb_pl[p].offset) return;
   s8 src=NonstopEntranceIndexAt(mb_pl[p].x,mb_pl[p].y);
   if(src<0 || GetMapTile(mb_pl[p].x,mb_pl[p].y)!=NONSTOP_ENTRANCE ||
      !NonstopTunnelAnyExit((u8)src,p)) return;
   nonstop_tunnel_state[p]=(u8)(NONSTOP_TUNNEL_ENTER|(u8)src);
   mb_pl[p].anim_timer=0;
   mb_pl[p].state&=(u8)~MOVE;
   EX_SFX(MB_SFX_JUMP);
}

static void NonstopTunnelTickPlayer(u8 p){
   u8 st=nonstop_tunnel_state[p],phase=(u8)(st&NONSTOP_TUNNEL_PHASE_MASK);
   if(phase==NONSTOP_TUNNEL_ENTER){
      if(++mb_pl[p].anim_timer < NONSTOP_TUNNEL_JUMP_FRAMES) return;
      mb_pl[p].x=mb_pl[p].y=255;
      mb_pl[p].anim_timer=NONSTOP_TUNNEL_HIDDEN_FRAMES;
      nonstop_tunnel_state[p]=(u8)(NONSTOP_TUNNEL_HIDDEN|(st&NONSTOP_TUNNEL_INDEX_MASK));
      EX_SFX_NR(MB_SFX_TELEPORT);
      return;
   }
   if(phase==NONSTOP_TUNNEL_HIDDEN){
      if(mb_pl[p].anim_timer) --mb_pl[p].anim_timer;
      if(mb_pl[p].anim_timer) return;
      u8 src=(u8)(st&NONSTOP_TUNNEL_INDEX_MASK);
      u8 dst=NonstopTunnelPickDest(src,p);
      if(dst==255){ mb_pl[p].anim_timer=1; return; }
      nonstop_tunnel_state[p]=(u8)(NONSTOP_TUNNEL_EXIT|dst);
      mb_pl[p].anim_timer=0;
      EX_SFX(MB_SFX_JUMP);
      return;
   }
   if(++mb_pl[p].anim_timer < NONSTOP_TUNNEL_JUMP_FRAMES) return;
   u8 dst=(u8)(st&NONSTOP_TUNNEL_INDEX_MASK);
   u8 dir=NonstopExitDir(dst);
   mb_pl[p].x=NonstopEntranceX(dst);
   mb_pl[p].y=(u8)(NonstopEntranceY(dst)+(dir==UP?254:2));
   mb_pl[p].offset=0;
   mb_pl[p].state=(u8)(MOVE|dir);
   mb_pl[p].frame=0;
   mb_pl[p].ftime=0;
   mb_pl[p].anim_timer=0;
   nonstop_tunnel_state[p]=0;
   nonstop_slide_mask|=(u8)(1u<<p);
}

static void NonstopTunnelRender(u8 p){
   u8 st=nonstop_tunnel_state[p],phase=(u8)(st&NONSTOP_TUNNEL_PHASE_MASK);
   if(!phase || phase==NONSTOP_TUNNEL_HIDDEN) return;
   u8 t=mb_pl[p].anim_timer;
   u8 dir;
   s16 x,y;
   if(phase==NONSTOP_TUNNEL_ENTER){
      dir=(u8)(mb_pl[p].state&(UP|DOWN|LEFT|RIGHT));
      if(!dir) dir=DOWN;
      x=(s16)mb_pl[p].x<<3;
      y=((s16)mb_pl[p].y<<3)-8;
   }else{
      u8 dst=(u8)(st&NONSTOP_TUNNEL_INDEX_MASK);
      dir=NonstopExitDir(dst);
      x=(s16)NonstopEntranceX(dst)<<3;
      y=((s16)NonstopEntranceY(dst)<<3)-8;
      u8 move=(u8)(t>>1);
      if(dir==UP) y-=move; else y+=move;
   }
   u8 arc=(t<=16U)?(u8)(t<<1):(u8)((32U-t)<<1);
   y-=arc;
   DrawSpriteTile((u8)x,(u8)y,THROWSTARTFRAME+DIR_FRAME_INDEX(dir),p*BOMBER_PALLET_ENTRIES,0,0);
}
#endif

#if MAP == 18
#define SWIRL_HUB_COUNT 4
#define SWIRL_SPHERE_COUNT 8
#define SWIRL_SIDE_U 0
#define SWIRL_SIDE_R 1
#define SWIRL_SIDE_D 2
#define SWIRL_SIDE_L 3
#define SWIRL_STEP_FRAMES 3

static const u8 swirl_hubs[SWIRL_HUB_COUNT*2] PROGMEM = {3,3, 9,3, 3,7, 9,7};
static const u8 swirl_initial_side[SWIRL_SPHERE_COUNT] PROGMEM = {
   SWIRL_SIDE_L,SWIRL_SIDE_R, SWIRL_SIDE_U,SWIRL_SIDE_D,
   SWIRL_SIDE_U,SWIRL_SIDE_D, SWIRL_SIDE_U,SWIRL_SIDE_D
};
static u8 swirl_x[SWIRL_SPHERE_COUNT],swirl_y[SWIRL_SPHERE_COUNT];
static u8 swirl_side[SWIRL_SPHERE_COUNT];
/* The two spheres at a hub are a rigid pair. One shared animation cursor is
   enough because both halves always make the same quarter-turn together. */
static u8 swirl_moving,swirl_step,swirl_cw,swirl_timer;

static inline u8 Map17HubX(u8 h){ return (u8)(ARENA_START_X+(pgm_read_byte(&swirl_hubs[h<<1])<<1)); }
static inline u8 Map17HubY(u8 h){ return (u8)(ARENA_START_Y+(pgm_read_byte(&swirl_hubs[(h<<1)+1])<<1)); }
static inline u8 Map17FloorSubTile(u8 x,u8 y){ return FLOOR_START+(x&1)+((((u8)(y-ARENA_START_Y))&1)<<1); }
static void Map17SidePosition(u8 h,u8 side,u8 *x,u8 *y){
   u8 hx=Map17HubX(h),hy=Map17HubY(h); *x=hx; *y=hy;
   if(side==SWIRL_SIDE_U) *y=(u8)(hy-2); else if(side==SWIRL_SIDE_R) *x=(u8)(hx+2);
   else if(side==SWIRL_SIDE_D) *y=(u8)(hy+2); else *x=(u8)(hx-2);
}
static inline bool Map17RectOverlap(u8 ax,u8 ay,u8 bx,u8 by){ return ax<bx+2 && ax+2>bx && ay<by+2 && ay+2>by; }
static void Map17RestoreFloor(u8 x,u8 y){
   SetTile(x,y,Map17FloorSubTile(x,y)); SetTile(x+1,y,Map17FloorSubTile(x+1,y));
   SetTile(x,y+1,Map17FloorSubTile(x,y+1)); SetTile(x+1,y+1,Map17FloorSubTile(x+1,y+1));
}
static inline void Map17DrawSphere(u8 i){ SetMapTile(swirl_x[i],swirl_y[i],SWIRL_SPHERE); }
static inline bool Map17AnyMotion(void){ return swirl_moving!=255; }

/* Tangential pushes choose clockwise/counter-clockwise rotation of the whole
   two-sphere bar. Radial pushes still do nothing. */
static bool Map17RotationSense(u8 side,u8 push,u8 *cw){
   if(side==SWIRL_SIDE_U){ if(push==RIGHT){*cw=1;return true;} if(push==LEFT){*cw=0;return true;} }
   else if(side==SWIRL_SIDE_R){ if(push==DOWN){*cw=1;return true;} if(push==UP){*cw=0;return true;} }
   else if(side==SWIRL_SIDE_D){ if(push==LEFT){*cw=1;return true;} if(push==RIGHT){*cw=0;return true;} }
   else { if(push==UP){*cw=1;return true;} if(push==DOWN){*cw=0;return true;} }
   return false;
}
static inline u8 Map17TargetSide(u8 side,u8 cw){ return (u8)((side+(cw?1:3))&3); }
static inline u8 Map17SideDir(u8 side){
   if(side==SWIRL_SIDE_U) return UP;
   if(side==SWIRL_SIDE_R) return RIGHT;
   if(side==SWIRL_SIDE_D) return DOWN;
   return LEFT;
}
/* Four 8x8 steps trace the outside corner of the 16x16 hub. For example,
   U->R is R,R,D,D while the opposite D->L half simultaneously does L,L,U,U. */
static inline u8 Map17RotationStepDir(u8 side,u8 cw,u8 step){
   if(step<2) return Map17SideDir(Map17TargetSide(side,cw));
   return Map17SideDir((u8)((side+2)&3));
}
static void Map17StepCoord(u8 *x,u8 *y,u8 dir){ if(dir==UP)--*y; else if(dir==DOWN)++*y; else if(dir==LEFT)--*x; else ++*x; }
static bool Map17SpherePositionClear(u8 self,u8 nx,u8 ny,u8 oldx,u8 oldy){
   if(nx>ARENA_END_X || ny>ARENA_END_Y) return false;
   for(u8 yy=0;yy<2;yy++) for(u8 xx=0;xx<2;xx++){
      u8 tx=(u8)(nx+xx),ty=(u8)(ny+yy);
      if(tx>=oldx && tx<oldx+2 && ty>=oldy && ty<oldy+2) continue;
      /* Soft blocks deliberately count as solid here. Destroying them can
         progressively free a buried SWIRLY CANDY rotation path. */
      if(GetMapTile(tx,ty)>FLOOR_END) return false;
   }
   for(u8 q=0;q<MAX_PLAYERS;q++) if(mb_pl[q].x!=255 && mb_pl[q].state!=DYING && !(mb_pl[q].attrb2&GHOST) && Map17RectOverlap(nx,ny,mb_pl[q].x,mb_pl[q].y)) return false;
   for(u8 b=0;b<MAX_BOMBS;b++) if(mb_bm[b].owner!=255 && !(mb_bm[b].state&(THROWN|CARRIED)) && Map17RectOverlap(nx,ny,mb_bm[b].x,mb_bm[b].y)) return false;
   for(u8 s=0;s<SWIRL_SPHERE_COUNT;s++) if(s!=self && Map17RectOverlap(nx,ny,swirl_x[s],swirl_y[s])) return false;
   return true;
}
static bool Map17CanRotatePair(u8 i,u8 cw){
   u8 j=(u8)(i^1);
   u8 ax=swirl_x[i],ay=swirl_y[i],aox=ax,aoy=ay;
   u8 bx=swirl_x[j],by=swirl_y[j],box=bx,boy=by;
   for(u8 step=0;step<4;step++){
      Map17StepCoord(&ax,&ay,Map17RotationStepDir(swirl_side[i],cw,step));
      Map17StepCoord(&bx,&by,Map17RotationStepDir(swirl_side[j],cw,step));
      if(!Map17SpherePositionClear(i,ax,ay,aox,aoy) || !Map17SpherePositionClear(j,bx,by,box,boy)) return false;
      if(Map17RectOverlap(ax,ay,bx,by)) return false;
   }
   return true;
}
/* True means the attempted player step hit a sphere and must be consumed. */
static bool Map17TryPushFromPlayer(u8 px,u8 py,u8 dir){
   u8 ex=px,ey=py,ew=2,eh=1;
   if(dir==UP)--ey; else if(dir==DOWN)ey=(u8)(py+2); else if(dir==LEFT){--ex;ew=1;eh=2;} else {ex=(u8)(px+2);ew=1;eh=2;}
   for(u8 i=0;i<SWIRL_SPHERE_COUNT;i++){
      if(ex<swirl_x[i]+2 && ex+ew>swirl_x[i] && ey<swirl_y[i]+2 && ey+eh>swirl_y[i]){
         if(Map17AnyMotion()) return true;
         u8 cw;
         if(!Map17RotationSense(swirl_side[i],dir,&cw) || !Map17CanRotatePair(i,cw)) return true;
         swirl_moving=i; swirl_cw=cw; swirl_step=0; swirl_timer=1;
#ifdef MEGABOMBER_ADPCM
         MbAdpcmTriggerSfx(MB_SFX_KICK,220,true);
#endif
         return true;
      }
   }
   return false;
}
static u8 Map17VisualSubTile(u8 x,u8 y){
   for(u8 h=0;h<SWIRL_HUB_COUNT;h++){ u8 hx=Map17HubX(h),hy=Map17HubY(h); if(x>=hx&&x<hx+2&&y>=hy&&y<hy+2) return (u8)(SWIRL_HUB+(x-hx)+((y-hy)<<1)); }
   for(u8 i=0;i<SWIRL_SPHERE_COUNT;i++){ u8 sx=swirl_x[i],sy=swirl_y[i]; if(x>=sx&&x<sx+2&&y>=sy&&y<sy+2) return (u8)(SWIRL_SPHERE+(x-sx)+((y-sy)<<1)); }
   return Map17FloorSubTile(x,y);
}
static void Map17RestoreSubTile(u8 x,u8 y){ SetTile(x,y,Map17VisualSubTile(x,y)); }
static void Map17Init(void){
   swirl_moving=255; swirl_step=0; swirl_timer=0; swirl_cw=0;
   for(u8 i=0;i<SWIRL_SPHERE_COUNT;i++){ swirl_side[i]=pgm_read_byte(&swirl_initial_side[i]); Map17SidePosition((u8)(i>>1),swirl_side[i],&swirl_x[i],&swirl_y[i]); Map17DrawSphere(i); }
}
static void Map17Update(void){
   if(swirl_moving==255) return;
   if(swirl_timer){ --swirl_timer; if(swirl_timer) return; }
   u8 i=swirl_moving,j=(u8)(i^1);
   u8 aix=swirl_x[i],aiy=swirl_y[i],bjx=swirl_x[j],bjy=swirl_y[j];
   Map17StepCoord(&swirl_x[i],&swirl_y[i],Map17RotationStepDir(swirl_side[i],swirl_cw,swirl_step));
   Map17StepCoord(&swirl_x[j],&swirl_y[j],Map17RotationStepDir(swirl_side[j],swirl_cw,swirl_step));
   Map17RestoreFloor(aix,aiy); Map17RestoreFloor(bjx,bjy);
   Map17DrawSphere(i); Map17DrawSphere(j);
   if(swirl_step>=3){
      swirl_side[i]=Map17TargetSide(swirl_side[i],swirl_cw);
      swirl_side[j]=Map17TargetSide(swirl_side[j],swirl_cw);
      swirl_moving=255; swirl_step=0;
   }else{
      ++swirl_step; swirl_timer=SWIRL_STEP_FRAMES;
   }
}
#endif
#if MAP == 19
#define MNG_ROT_COUNT 4
#define MNG_ROT_TICKS SEC
static const u8 mng_rot_pos[MNG_ROT_COUNT*2] PROGMEM = {5,4, 9,4, 5,6, 9,6};
static u8 mng_rot_dir[MNG_ROT_COUNT];
static u8 mng_rot_timer,mng_rot_next;

static inline u8 Map18RotIndexAtMeta(u8 mx,u8 my){
   for(u8 i=0;i<MNG_ROT_COUNT;i++)
      if(mx==pgm_read_byte(&mng_rot_pos[i<<1]) && my==pgm_read_byte(&mng_rot_pos[(i<<1)+1]))
         return i;
   return 255;
}
static inline u8 Map18RotBase(u8 dir){
   if(dir==UP) return MNG_ROT_UP;
   if(dir==DOWN) return MNG_ROT_DOWN;
   if(dir==LEFT) return MNG_ROT_LEFT;
   return MNG_ROT_RIGHT;
}
static inline u8 Map18LogicalBase(u8 mx,u8 my){
   u8 r=Map18RotIndexAtMeta(mx,my);
   if(r!=255) return Map18RotBase(mng_rot_dir[r]);
   return pgm_read_byte(&GameMaps[(my*ARENA_W)+mx]);
}
static inline u8 Map18UnderSubTile(u8 x,u8 y){
   u8 mx=(u8)(((u8)(x-ARENA_START_X))>>1);
   u8 my=(u8)(((u8)(y-ARENA_START_Y))>>1);
   u8 q=(u8)((x&1)+((((u8)(y-ARENA_START_Y))&1)<<1));
   u8 base=Map18LogicalBase(mx,my);
   if(base==PLAYERSTART || (base>=BLOCK_START && base<=BLOCK_END))
      return FLOOR_START+(x&1)+((((u8)(y-ARENA_START_Y))&1)<<1);
   return base+q;
}
static inline void Map18RestoreSubTile(u8 x,u8 y){ SetTile(x,y,Map18UnderSubTile(x,y)); }
static inline u8 Map18ArrowDir(u8 x,u8 y){
   /* A moving bomb is 2x2 renderer tiles.  Do not let an arrow claim it when
      only the leading 8-pixel half has entered the arrow metatile: changing
      direction while the bomb straddles two metatiles can make the new leading
      edge collide with a neighboring block and stop the bomb off-grid.  Wait
      until the bomb origin reaches the arrow's 16x16 gameplay alignment. */
   if((((u8)(x-ARENA_START_X))&1) || (((u8)(y-ARENA_START_Y))&1))
      return 0;
   u8 mx=(u8)(((u8)(x-ARENA_START_X))>>1);
   u8 my=(u8)(((u8)(y-ARENA_START_Y))>>1);
   u8 r=Map18RotIndexAtMeta(mx,my);
   if(r!=255) return mng_rot_dir[r];
   u8 base=pgm_read_byte(&GameMaps[(my*ARENA_W)+mx]);
   if(base==MNG_ARROW_UP) return UP;
   if(base==MNG_ARROW_DOWN) return DOWN;
   if(base==MNG_ARROW_LEFT) return LEFT;
   if(base==MNG_ARROW_RIGHT) return RIGHT;
   return 0;
}
static inline u8 Map18Clockwise(u8 d){
   if(d==UP) return RIGHT;
   if(d==RIGHT) return DOWN;
   if(d==DOWN) return LEFT;
   return UP;
}
static inline u8 Map18CounterClockwise(u8 d){
   if(d==UP) return LEFT;
   if(d==LEFT) return DOWN;
   if(d==DOWN) return RIGHT;
   return UP;
}
static void Map18Init(void){
   /* Supplied reference: TL left, TR right, BL down, BR up. */
   mng_rot_dir[0]=LEFT; mng_rot_dir[1]=RIGHT; mng_rot_dir[2]=DOWN; mng_rot_dir[3]=UP;
   mng_rot_timer=MNG_ROT_TICKS;
   mng_rot_next=0;
}
static void Map18Update(void){
   if(mng_rot_timer){ --mng_rot_timer; if(mng_rot_timer) return; }
   mng_rot_timer=MNG_ROT_TICKS;
   u8 i=mng_rot_next;
   mng_rot_next=(u8)((mng_rot_next+1)&3);
   mng_rot_dir[i]=(i<2)?Map18Clockwise(mng_rot_dir[i]):Map18CounterClockwise(mng_rot_dir[i]);
   u8 mx=pgm_read_byte(&mng_rot_pos[i<<1]);
   u8 my=pgm_read_byte(&mng_rot_pos[(i<<1)+1]);
   u8 x=(u8)(ARENA_START_X+(mx<<1)), y=(u8)(ARENA_START_Y+(my<<1));
   /* Do not overwrite a bomb/fire/powerup even when it overlaps only half
      of this 16x16 arrow.  Redraw only while all four resident subtiles are
      still arrow art. The current direction remains authoritative, so normal
      cleanup will restore the new frame if an overlay is present now. */
   u8 t0=GetMapTile(x,y),t1=GetMapTile(x+1,y);
   u8 t2=GetMapTile(x,y+1),t3=GetMapTile(x+1,y+1);
   if(t0>=SPECIAL_START && t0<=SPECIAL_END && t1>=SPECIAL_START && t1<=SPECIAL_END &&
      t2>=SPECIAL_START && t2<=SPECIAL_END && t3>=SPECIAL_START && t3<=SPECIAL_END)
      SetMapTile(x,y,Map18RotBase(mng_rot_dir[i]));
}
#endif

#if MAP == 5
/* Sand Man is a 48x48 (6x6 8x8-tile) fully opaque background overlay.
   The source contains two stacked frames, deduplicated into MapTiles[] and
   addressed through SandManMap[].  Keep the real gameplay tile underneath
   every covered 8x8 cell so bombs/fire/floor are never encoded into the art. */
static u8 sandman_under[SANDMAN_W*SANDMAN_H];
static u8 sandman_x=SANDMAN_START_X;
static u8 sandman_y=SANDMAN_START_Y;
static u8 sandman_frame;
static u8 sandman_phase;
static u8 sandman_timer;
static u8 sandman_dir;
static bool sandman_overlay_active;

/* Sand Man also owns four fixed warp portals.  They are genuine floor cells,
   not solid terrain, and use the three retained quicksand source frames.
   Slow the ambient swirl and give the traveller longer, cleaner sink/rise
   beats: sink for 24 frames, stay hidden for 24 frames, then reappear over
   the reverse 24-frame rise. */
#define MAP4_PORTAL_COUNT             4
#define MAP4_PORTAL_FRAME_TICKS      16
#define MAP4_PORTAL_SINK_FRAMES      24
#define MAP4_PORTAL_HIDDEN_FRAMES    24
#define MAP4_PORTAL_RISE_FRAMES      24
#define MAP4_PORTAL_PHASE_NONE        0
#define MAP4_PORTAL_PHASE_SINK        1
#define MAP4_PORTAL_PHASE_HIDDEN      2
#define MAP4_PORTAL_PHASE_RISE        3
#define MAP4_PORTAL_OVERLAY_FIRST_SPRITE FIRSTSPECIALSPRITE

/* Four fixed portal anchors form a rectangle. Derive them from the index
   instead of carrying an 8-byte PROGMEM coordinate table. Screen-tile top
   lefts are (4,5), (20,5), (4,17), (20,17). */
#define MAP4_PORTAL_X0 (ARENA_START_X+4)
#define MAP4_PORTAL_Y0 (ARENA_START_Y+4)
static u8 sand_portal_timer_p[MAX_PLAYERS];
/* bits 0..1 = phase (0..3), bits 2..3 = portal index (0..3), bits 4..5 = dir0 (0..3) */
static u8 sand_portal_state[MAX_PLAYERS];
static u8 sand_portal_lock;
static u8 sand_portal_frame;
static u8 sand_portal_anim_timer;

/* Original Sand Man warning/move cadence, expressed in 60 Hz frames.  Motion
   remains tile-map based: one 8-pixel tile every 8 frames reproduces the
   original 1-pixel/frame speed without redrawing the 6x6 overlay every frame. */
#define SANDMAN_IDLE_FRAMES      132
#define SANDMAN_FLASH_FRAMES       7
#define SANDMAN_FINAL_FRAMES      16
#define SANDMAN_MOVE_FRAMES        8
#define SANDMAN_MOVE_TILES         2
#define SANDMAN_MOVE_TILES_FAR     4
#define SANDMAN_DIR_MASK            3
#define SANDMAN_DIR_FAR             4

#define SANDMAN_PHASE_IDLE         0
#define SANDMAN_PHASE_YELLOW1      1
#define SANDMAN_PHASE_NORMAL1      2
#define SANDMAN_PHASE_YELLOW2      3
#define SANDMAN_PHASE_NORMAL2      4
#define SANDMAN_PHASE_YELLOW3      5
#define SANDMAN_PHASE_NORMAL3      6
#define SANDMAN_PHASE_YELLOW4      7
#define SANDMAN_PHASE_FINAL        8
#define SANDMAN_PHASE_OUT          9
#define SANDMAN_PHASE_BACK        10

#define SANDMAN_DIR_UP             0
#define SANDMAN_DIR_DOWN           1
#define SANDMAN_DIR_LEFT           2
#define SANDMAN_DIR_RIGHT          3

static inline bool Map4SandManContains(u8 x,u8 y){
   return sandman_overlay_active &&
          x>=sandman_x && x<sandman_x+SANDMAN_W &&
          y>=sandman_y && y<sandman_y+SANDMAN_H;
}

static inline u8 Map4SandManIndex(u8 x,u8 y){
   return (u8)(((y-sandman_y)*SANDMAN_W)+(x-sandman_x));
}


static inline u8 Map4PortalCoordX(u8 i){
   return (u8)(MAP4_PORTAL_X0+((i&1)?16:0));
}

static inline u8 Map4PortalCoordY(u8 i){
   return (u8)(MAP4_PORTAL_Y0+((i&2)?12:0));
}

static s8 Map4PortalIndexAt(u8 x,u8 y){
   u8 rx=(u8)(x-MAP4_PORTAL_X0);
   u8 ry=(u8)(y-MAP4_PORTAL_Y0);
   if((rx!=0 && rx!=16) || (ry!=0 && ry!=12))
      return -1;
   return (s8)((rx?1:0)|(ry?2:0));
}

static inline bool Map4PortalContains(u8 x,u8 y){
   u8 rx=(u8)(x-MAP4_PORTAL_X0);
   u8 ry=(u8)(y-MAP4_PORTAL_Y0);
   if(rx>17 || (rx>1 && rx<16))
      return false;
   if(ry>13 || (ry>1 && ry<12))
      return false;
   return true;
}

static inline void Map4SetLogicalSubTile(u8 x,u8 y,u8 t);

static inline u8 Map4PortalFlashTile(u8 x,u8 y,u8 frame){
   return (u8)(MAP4_PORTAL0+(frame<<2)+(x&1)+((((u8)(y-MAP4_PORTAL_Y0))&1)<<1));
}

static inline bool Map4PortalRawFlash(u8 raw){
   return raw>=(u8)(RAM_TILES_COUNT+MAP4_PORTAL0) &&
          raw<=(u8)(RAM_TILES_COUNT+MAP4_PORTAL_LAST);
}

/* The authored portal frames live directly in MapTiles[]. Gameplay/map logic
   always runs outside the VSync sprite-composition pass: ProcessSprites() may
   temporarily replace a VRAM entry with a RAM tile, but RestoreBackground()
   restores every such entry before WaitVsync() returns to user code. Therefore
   portal animation only needs to update ordinary flash-backed portal cells;
   dynamic bomb/fire/powerup tiles are left alone and their cleanup path restores
   whichever portal frame is current. */
static void Map4PortalDrawFrame(u8 frame,bool force){
   u8 base=(u8)(MAP4_PORTAL0+(frame<<2));
   for(u8 i=0;i<MAP4_PORTAL_COUNT;i++){
      u8 x=Map4PortalCoordX(i), y=Map4PortalCoordY(i);
      for(u8 q=0;q<4;q++){
         u16 addr=(u16)(y+(q>>1))*VRAM_TILES_H+x+(q&1);
         u8 raw=vram[addr];
         if(force || Map4PortalRawFlash(raw))
            vram[addr]=(u8)(RAM_TILES_COUNT+base+q);
      }
   }
}

static void Map4PortalInstall(void){
   ram_tiles_reserved=0;
   ram_tiles_limit=RAM_TILES_COUNT;
   sand_portal_frame=0;
   sand_portal_anim_timer=MAP4_PORTAL_FRAME_TICKS;
   Map4PortalDrawFrame(0,true);
}

static inline void Map4RestoreSubTile(u8 x,u8 y){
   if(Map4PortalContains(x,y)){
      Map4SetLogicalSubTile(x,y,Map4PortalFlashTile(x,y,sand_portal_frame));
      return;
   }
   Map4SetLogicalSubTile(x,y,FLOOR_START+(x&1)+((((u8)(y-ARENA_START_Y))&1)<<1));
}

static inline bool Map4PortalPlayerActive(u8 p){
   return (sand_portal_state[p]&3)!=MAP4_PORTAL_PHASE_NONE;
}

static u8 Map4PortalPickDest(u8 src,u8 p){
   u8 start=(u8)(prand()&3);
   for(u8 n=0;n<MAP4_PORTAL_COUNT;n++){
      u8 dst=(u8)((start+n)&3);
      if(dst==src)
         continue;
      u8 dx=Map4PortalCoordX(dst);
      u8 dy=Map4PortalCoordY(dst);
      if(IsSolid(GetMapTile(dx,dy)))
         continue;
      bool occupied=false;
      for(u8 q=0;q<MAX_PLAYERS;q++){
         if(q==p || mb_pl[q].x==255 || mb_pl[q].state==DYING || (mb_pl[q].attrb2&GHOST) || Map4PortalPlayerActive(q))
            continue;
         if(mb_pl[q].x==dx && mb_pl[q].y==dy){
            occupied=true;
            break;
         }
      }
      if(!occupied)
         return dst;
   }
   return (u8)((src+1)&3);
}

static void Map4PortalStart(u8 p){
   s8 here=Map4PortalIndexAt(mb_pl[p].x,mb_pl[p].y);
   if(here<0)
      return;
   sand_portal_timer_p[p]=MAP4_PORTAL_SINK_FRAMES;
   sand_portal_state[p]=(u8)(MAP4_PORTAL_PHASE_SINK|(((u8)here&3)<<2)|(DIR_FRAME_INDEX(mb_pl[p].state&(UP|DOWN|LEFT|RIGHT))<<4));
   mb_pl[p].offset=0;
   mb_pl[p].frame=0;
   mb_pl[p].ftime=0;
   mb_pl[p].x=255;
   mb_pl[p].y=255;
   sand_portal_lock|=(u8)(1<<p);
   EX_SFX_NR(MB_SFX_TELEPORT);
}

static bool Map4PortalTickPlayer(u8 p){
   u8 st=sand_portal_state[p];
   u8 phase=(u8)(st&3);
   if(!phase)
      return false;

   if(sand_portal_timer_p[p])
      --sand_portal_timer_p[p];

   if(phase==MAP4_PORTAL_PHASE_SINK){
      if(!sand_portal_timer_p[p]){
         sand_portal_state[p]=(u8)((st&~3U)|MAP4_PORTAL_PHASE_HIDDEN);
         sand_portal_timer_p[p]=MAP4_PORTAL_HIDDEN_FRAMES;
      }
      return true;
   }

   if(phase==MAP4_PORTAL_PHASE_HIDDEN){
      if(!sand_portal_timer_p[p]){
         u8 dst=Map4PortalPickDest((u8)((st>>2)&3),p);
         sand_portal_state[p]=(u8)((st&0x30U)|(dst<<2)|MAP4_PORTAL_PHASE_RISE);
         sand_portal_timer_p[p]=MAP4_PORTAL_RISE_FRAMES;
      }
      return true;
   }

   if(!sand_portal_timer_p[p]){
      u8 idx=(u8)((st>>2)&3);
      sand_portal_state[p]=MAP4_PORTAL_PHASE_NONE;
      mb_pl[p].x=Map4PortalCoordX(idx);
      mb_pl[p].y=Map4PortalCoordY(idx);
      mb_pl[p].offset=0;
      mb_pl[p].state=(u8)((mb_pl[p].state&~(UP|DOWN|LEFT|RIGHT|MOVE))|DOWN);
      mb_pl[p].frame=0;
      mb_pl[p].ftime=0;
   }
   return true;
}

static inline void Map4SetLogicalSubTile(u8 x,u8 y,u8 t){
   if(Map4SandManContains(x,y)){
      sandman_under[Map4SandManIndex(x,y)]=t;
      return;
   }
   vram[((u16)y*VRAM_TILES_H)+x]=t+RAM_TILES_COUNT;
}

static void Map4SandManDrawEyes(u8 frame){
   /* Only slots 25..28 change in the yellow-eye frame. Keep one 36-byte base
      map and four alternate eye IDs instead of storing a second 36-byte map. */
   frame&=1;
   sandman_frame=frame;
   const u8 *eye=frame ? SandManEyes : &SandManMap[25];
   for(u8 x=1;x<=4;x++){
      u8 rel=pgm_read_byte(eye++);
      SetTile(sandman_x+x,sandman_y+4,SANDMAN_TILE_START+rel);
   }
}

static void Map4SandManDrawFrame(u8 frame){
   frame&=1;
   sandman_frame=0;
   for(u8 y=0;y<SANDMAN_H;y++)
   for(u8 x=0;x<SANDMAN_W;x++){
      u8 rel=pgm_read_byte(&SandManMap[(y*SANDMAN_W)+x]);
      SetTile(sandman_x+x,sandman_y+y,SANDMAN_TILE_START+rel);
   }
   if(frame)
      Map4SandManDrawEyes(1);
}

static void Map4SandManRestore(void){
   if(!sandman_overlay_active)
      return;
   for(u8 y=0;y<SANDMAN_H;y++)
   for(u8 x=0;x<SANDMAN_W;x++)
      vram[((u16)(sandman_y+y)*VRAM_TILES_H)+sandman_x+x]=
         sandman_under[(y*SANDMAN_W)+x]+RAM_TILES_COUNT;
   sandman_overlay_active=false;
}

static void Map4SandManPlace(u8 x,u8 y,u8 frame){
   Map4SandManRestore();
   sandman_x=x;
   sandman_y=y;
   for(u8 yy=0;yy<SANDMAN_H;yy++)
   for(u8 xx=0;xx<SANDMAN_W;xx++)
      sandman_under[(yy*SANDMAN_W)+xx]=
         vram[((u16)(y+yy)*VRAM_TILES_H)+x+xx]-RAM_TILES_COUNT;
   sandman_overlay_active=true;
   Map4SandManDrawFrame(frame);
}

/* Sand Man is a completely solid 3x3-metatile object. Test the complete
   two-tile sweep against the logical underlay before committing to a random
   direction. Soft blocks and hard blocks stop him. Players do
   not: moving into a player's footprint kills that player. This lets authored
   soft blocks progressively unlock directions as explosions clear the arena. */
static inline u8 Map4SandManLogicalTile(u8 x,u8 y){
   if(Map4SandManContains(x,y))
      return sandman_under[Map4SandManIndex(x,y)];
   return vram[((u16)y*VRAM_TILES_H)+x]-RAM_TILES_COUNT;
}

static inline void Map4SandManKillPlayersAt(u8 x,u8 y){
   for(u8 p=0;p<MAX_PLAYERS;p++){
      if(mb_pl[p].x==255 || mb_pl[p].state==DYING || (mb_pl[p].attrb2&GHOST))
         continue;
      /* Player collision occupies a 2x2 8x8-tile footprint. */
      if(mb_pl[p].x+1>=x && mb_pl[p].x<x+SANDMAN_W &&
         mb_pl[p].y+1>=y && mb_pl[p].y<y+SANDMAN_H)
         KillPlayer(p);
   }
}

static bool Map4SandManAreaClear(u8 nx,u8 ny){
   for(u8 yy=0;yy<SANDMAN_H;yy++)
   for(u8 xx=0;xx<SANDMAN_W;xx++){
      u8 tile=Map4SandManLogicalTile(nx+xx,ny+yy);
      if((tile>=BLOCK_START && tile<=BLOCK_END) ||
         (tile>=WALL_START && tile<=WALL_END))
         return false;
   }
   return true;
}

/* Return the farthest legal cardinal excursion in 8x8 tiles.  Two tiles are
   one gameplay metatile; four tiles are two metatiles.  If the first metatile
   is clear but the second is still blocked, Sandman now uses the shorter move
   instead of rejecting that direction entirely. */
static u8 Map4SandManDirectionDistance(u8 dir){
   s8 dx=0,dy=0;
   if(dir==SANDMAN_DIR_UP) dy=-1;
   else if(dir==SANDMAN_DIR_DOWN) dy=1;
   else if(dir==SANDMAN_DIR_LEFT) dx=-1;
   else dx=1;

   for(u8 step=1;step<=SANDMAN_MOVE_TILES_FAR;step++){
      u8 nx=(u8)(sandman_x+(dx*(s8)step));
      u8 ny=(u8)(sandman_y+(dy*(s8)step));
      if(!Map4SandManAreaClear(nx,ny))
         return (step>SANDMAN_MOVE_TILES)?SANDMAN_MOVE_TILES:0;
   }
   return SANDMAN_MOVE_TILES_FAR;
}

static bool Map4SandManChooseDirection(){
   u8 start=prand()&3;
   for(u8 n=0;n<4;n++){
      u8 dir=(start+n)&3;
      u8 dist=Map4SandManDirectionDistance(dir);
      if(dist){
         /* Bit 2 is free in the four-way direction value, so encode the long
            move there instead of spending another byte of SRAM. */
         sandman_dir=(u8)(dir|((dist==SANDMAN_MOVE_TILES_FAR)?SANDMAN_DIR_FAR:0));
         return true;
      }
   }
   return false;
}

static void Map4SandManDetonateBomb(u8 b){
   if(!sandman_overlay_active || mb_bm[b].owner==255 ||
      (mb_bm[b].state&(THROWN|CARRIED|EXPLODE))) return;
   if(mb_bm[b].x<sandman_x+SANDMAN_W && mb_bm[b].x+2>sandman_x &&
      mb_bm[b].y<sandman_y+SANDMAN_H && mb_bm[b].y+2>sandman_y){
      mb_bm[b].timer=EXPLODETIME-1;
      StartBombExplosion(b);
      BotDangerQueueBomb(b);
   }
}

static bool Map4SandManStep(bool outward){
   u8 nx=sandman_x;
   u8 ny=sandman_y;
   u8 dir=(u8)(sandman_dir&SANDMAN_DIR_MASK);
   if(dir==SANDMAN_DIR_UP){
      if(outward) --ny; else ++ny;
   }else if(dir==SANDMAN_DIR_DOWN){
      if(outward) ++ny; else --ny;
   }else if(dir==SANDMAN_DIR_LEFT){
      if(outward) --nx; else ++nx;
   }else{
      if(outward) ++nx; else --nx;
   }
   /* Recheck the single next step because newly exposed terrain may
      have changed since direction selection. Players are intentionally not an
      obstacle: Sand Man advances into their footprint and kills them. */
   if(!Map4SandManAreaClear(nx,ny))
      return false;
   Map4SandManKillPlayersAt(nx,ny);
   Map4SandManPlace(nx,ny,0);
   /* Airborne/carried bombs have different coordinates or ownership rules.
      Ground bombs, including kicked bombs, detonate beneath the opaque art. */
   for(u8 b=0;b<MAX_BOMBS;b++) Map4SandManDetonateBomb(b);
   return true;
}
#endif

#if MAP == 7 || MAP == 3
/* TRAPDOOR uses four fixed walkable 2x2 portals at the same arena anchors as
   Sand Man. The supplied source has exactly three door frames: closed, open A,
   and open B. The first four source-side frames add a tiny direct-color swoop
   overlay over open A; the player itself is hidden immediately, matching the
   reference (there is no sink/mask animation). */
#define MAP6_TRAP_COUNT                 4
#define MAP6_TRAP_SWOOP_FRAMES          4
#define MAP6_TRAP_SOURCE_OPEN_FRAMES    4
#define MAP6_TRAP_DEST_OPEN1_FRAMES     4
#define MAP6_TRAP_DEST_OPEN2_FRAMES     8
#define MAP6_TRAP_DEST_OPEN1B_FRAMES    4

#define MAP6_TRAP_PHASE_NONE            0
#define MAP6_TRAP_PHASE_SWOOP           1
#define MAP6_TRAP_PHASE_SOURCE_OPEN     2
#define MAP6_TRAP_PHASE_DEST_OPEN1      3
#define MAP6_TRAP_PHASE_DEST_OPEN2      4
#define MAP6_TRAP_PHASE_DEST_OPEN1B     5

#define MAP6_TRAP_FRAME_CLOSED          0
#define MAP6_TRAP_FRAME_OPEN1           1
#define MAP6_TRAP_FRAME_OPEN2           2

/* Four trapdoors on a 2x2 grid of gameplay cells (see Map6TrapIndexAt).
   PASS369: NINJA HOUSE (MAP 3) reuses this state machine with its own
   anchors and a 2-frame (closed/open) door. */
#if MAP == 3
#define MAP6_TRAP_CX0 4
#define MAP6_TRAP_CX1 10
#else
#define MAP6_TRAP_CX0 2
#define MAP6_TRAP_CX1 10
#endif
#define MAP6_TRAP_CY0 2
#define MAP6_TRAP_CY1 8
#define MAP6_TRAP_X0 (ARENA_START_X+(MAP6_TRAP_CX0<<1))
#define MAP6_TRAP_X1 (ARENA_START_X+(MAP6_TRAP_CX1<<1))
#define MAP6_TRAP_Y0 (ARENA_START_Y+(MAP6_TRAP_CY0<<1))
#define MAP6_TRAP_Y1 (ARENA_START_Y+(MAP6_TRAP_CY1<<1))
static const u8 Map6TrapPos[MAP6_TRAP_COUNT*2] PROGMEM = {
   MAP6_TRAP_CX0,MAP6_TRAP_CY0,
   MAP6_TRAP_CX1,MAP6_TRAP_CY0,
   MAP6_TRAP_CX0,MAP6_TRAP_CY1,
   MAP6_TRAP_CX1,MAP6_TRAP_CY1,
};

static u8 trapdoor_phase[MAX_PLAYERS];
static u8 trapdoor_timer[MAX_PLAYERS];
static u8 trapdoor_src[MAX_PLAYERS];
static u8 trapdoor_dst[MAX_PLAYERS];
static u8 trapdoor_frame[MAP6_TRAP_COUNT];
static u8 trapdoor_lock;

static inline u8 Map6TrapCoordX(u8 i){
   return (u8)(ARENA_START_X+(pgm_read_byte(&Map6TrapPos[(i<<1)+0])<<1));
}
static inline u8 Map6TrapCoordY(u8 i){
   return (u8)(ARENA_START_Y+(pgm_read_byte(&Map6TrapPos[(i<<1)+1])<<1));
}

/* A teleported player must always be able to leave a trapdoor and step back
   onto it. Keep the authored/random soft-block field intact when any cardinal
   neighbor is already open; only if all four sides are solid do we remove one
   adjacent soft block. */
static void Map6TrapEnsureEscape(u8 i){
   u8 x=Map6TrapCoordX(i), y=Map6TrapCoordY(i);
   u8 bx=255, by=0;
   for(u8 d=0;d<4;d++){
      u8 nx=x, ny=y;
      if(d==0) nx-=2;
      else if(d==1) nx+=2;
      else if(d==2) ny-=2;
      else ny+=2;
      u8 t=GetMapTile(nx,ny);
      if(!IsSolid(t))
         return;
      if(bx==255 && IsBlock(t)){
         bx=nx;
         by=ny;
      }
   }
   if(bx!=255)
      RestoreMapTile(bx,by);
}

/* O(1) lookups: GetMapTile() calls Map6TrapContains() for every tile read
   on TRAPDOOR, so the old 4-entry PROGMEM scans cost ~5K instructions per
   frame and caused 2-frame ticks. */
static s8 Map6TrapIndexForSubTile(u8 x,u8 y){
   u8 i;
   if((u8)(y-MAP6_TRAP_Y0)<2U) i=0;
   else if((u8)(y-MAP6_TRAP_Y1)<2U) i=2;
   else return -1;
   if((u8)(x-MAP6_TRAP_X0)<2U) return (s8)i;
   if((u8)(x-MAP6_TRAP_X1)<2U) return (s8)(i+1);
   return -1;
}

static s8 Map6TrapIndexAt(u8 x,u8 y){
   /* Exact metatile origin only. */
   if(((u8)(x-ARENA_START_X)|(u8)(y-ARENA_START_Y))&1U) return -1;
   return Map6TrapIndexForSubTile(x,y);
}

static inline bool Map6TrapContains(u8 x,u8 y){
   return Map6TrapIndexForSubTile(x,y)>=0;
}

static inline u8 Map6TrapFrameBase(u8 frame){
#if MAP == 3
   return frame?TRAPDOOR_OPEN1_START:TRAPDOOR_CLOSED_START;
#else
   return (u8)(TRAPDOOR_CLOSED_START+(frame<<2));
#endif
}

static inline u8 Map6TrapFloorSubTile(u8 x,u8 y){
   return FLOOR_START+(x&1)+((((u8)(y-ARENA_START_Y))&1)<<1);
}

static inline bool Map6TrapRawTile(u8 t){
   return t>=TRAPDOOR_CLOSED_START && t<=TRAPDOOR_OPEN2_START+3;
}

/* Change only resident trapdoor pixels. A bomb/fire/powerup may temporarily
   cover any of the four subtiles; its cleanup path restores the current frame. */
static void Map6TrapDrawFrame(u8 idx,u8 frame){
   u8 px=Map6TrapCoordX(idx), py=Map6TrapCoordY(idx);
   u8 base=Map6TrapFrameBase(frame);
   trapdoor_frame[idx]=frame;
   for(u8 yy=0;yy<2;yy++)
   for(u8 xx=0;xx<2;xx++){
      u16 off=(u16)(py+yy)*VRAM_TILES_H+px+xx;
      u8 raw=(u8)(vram[off]-RAM_TILES_COUNT);
      if(Map6TrapRawTile(raw))
         SetTile(px+xx,py+yy,base+xx+(yy<<1));
   }
}

#if MAP == 3
#define NINJA_TRAMP_X (ARENA_START_X+(7<<1))
#define NINJA_TRAMP_Y (ARENA_START_Y+(5<<1))
static inline bool NinjaTrampContains(u8 x,u8 y){
   return (u8)(x-NINJA_TRAMP_X)<2U && (u8)(y-NINJA_TRAMP_Y)<2U;
}
#endif

static inline u8 Map6TrapUnderSubTile(u8 x,u8 y){
   s8 si=Map6TrapIndexForSubTile(x,y);
#if MAP == 3
   if(NinjaTrampContains(x,y))
      return (u8)(TRAMPOLINE_START+(x-NINJA_TRAMP_X)+((y-NINJA_TRAMP_Y)<<1));
#endif
   if(si<0)
      return Map6TrapFloorSubTile(x,y);
   u8 i=(u8)si;
   u8 px=Map6TrapCoordX(i), py=Map6TrapCoordY(i);
   return (u8)(Map6TrapFrameBase(trapdoor_frame[i])+(x-px)+((y-py)<<1));
}

static inline bool Map6TrapPlayerActive(u8 p){
   return trapdoor_phase[p]!=MAP6_TRAP_PHASE_NONE;
}

static u8 Map6TrapPickDest(u8 src,u8 p){
   u8 start=(u8)(prand()&3);
   for(u8 n=0;n<MAP6_TRAP_COUNT;n++){
      u8 dst=(u8)((start+n)&3);
      if(dst==src)
         continue;
      u8 dx=Map6TrapCoordX(dst), dy=Map6TrapCoordY(dst);
      if(IsSolid(GetMapTile(dx,dy)))
         continue;
      bool occupied=false;
      for(u8 q=0;q<MAX_PLAYERS;q++){
         if(q==p)
            continue;
         if(Map6TrapPlayerActive(q) && trapdoor_dst[q]==dst){
            occupied=true;
            break;
         }
         if(mb_pl[q].x==255 || mb_pl[q].state==DYING || (mb_pl[q].attrb2&GHOST))
            continue;
         if(mb_pl[q].x==dx && mb_pl[q].y==dy){
            occupied=true;
            break;
         }
      }
      if(!occupied)
         return dst;
   }
   /* Wait for a clear exit instead of materializing inside a bomb/player. */
   return 255;
}

static void Map6TrapStart(u8 p){
   s8 here=Map6TrapIndexAt(mb_pl[p].x,mb_pl[p].y);
   if(here<0)
      return;
   u8 src=(u8)here;
   trapdoor_src[p]=src;
   trapdoor_dst[p]=255;
   trapdoor_phase[p]=MAP6_TRAP_PHASE_SWOOP;
   trapdoor_timer[p]=MAP6_TRAP_SWOOP_FRAMES;
   Map6TrapDrawFrame(src,MAP6_TRAP_FRAME_OPEN1);
   mb_pl[p].offset=0;
   mb_pl[p].frame=0;
   mb_pl[p].ftime=0;
   mb_pl[p].x=255;
   mb_pl[p].y=255;
   trapdoor_lock|=(u8)(1<<p);
   EX_SFX_NR(MB_SFX_TELEPORT);
}

static bool Map6TrapTickPlayer(u8 p){
   u8 phase=trapdoor_phase[p];
   if(!phase)
      return false;
   if(trapdoor_timer[p])
      --trapdoor_timer[p];
   if(trapdoor_timer[p])
      return true;

   if(phase==MAP6_TRAP_PHASE_SWOOP){
      trapdoor_phase[p]=MAP6_TRAP_PHASE_SOURCE_OPEN;
      trapdoor_timer[p]=MAP6_TRAP_SOURCE_OPEN_FRAMES;
      return true;
   }
   if(phase==MAP6_TRAP_PHASE_SOURCE_OPEN){
      u8 src=trapdoor_src[p];
      u8 dst=Map6TrapPickDest(src,p);
      if(dst==255){
         trapdoor_timer[p]=1;
         return true;
      }
      trapdoor_dst[p]=dst;
      Map6TrapDrawFrame(src,MAP6_TRAP_FRAME_CLOSED);
      Map6TrapDrawFrame(dst,MAP6_TRAP_FRAME_OPEN1);
      trapdoor_phase[p]=MAP6_TRAP_PHASE_DEST_OPEN1;
      trapdoor_timer[p]=MAP6_TRAP_DEST_OPEN1_FRAMES;
      return true;
   }
   if(phase==MAP6_TRAP_PHASE_DEST_OPEN1){
      Map6TrapDrawFrame(trapdoor_dst[p],MAP6_TRAP_FRAME_OPEN2);
      trapdoor_phase[p]=MAP6_TRAP_PHASE_DEST_OPEN2;
      trapdoor_timer[p]=MAP6_TRAP_DEST_OPEN2_FRAMES;
      return true;
   }
   if(phase==MAP6_TRAP_PHASE_DEST_OPEN2){
      Map6TrapDrawFrame(trapdoor_dst[p],MAP6_TRAP_FRAME_OPEN1);
      trapdoor_phase[p]=MAP6_TRAP_PHASE_DEST_OPEN1B;
      trapdoor_timer[p]=MAP6_TRAP_DEST_OPEN1B_FRAMES;
      return true;
   }

   u8 dst=trapdoor_dst[p];
   Map6TrapDrawFrame(dst,MAP6_TRAP_FRAME_CLOSED);
   trapdoor_phase[p]=MAP6_TRAP_PHASE_NONE;
   mb_pl[p].x=Map6TrapCoordX(dst);
   mb_pl[p].y=Map6TrapCoordY(dst);
   mb_pl[p].offset=0;
   mb_pl[p].state=(u8)((mb_pl[p].state&~(UP|DOWN|LEFT|RIGHT|MOVE))|DOWN);
   mb_pl[p].frame=0;
   mb_pl[p].ftime=0;
   return true;
}

#if MAP == 3
/* NINJA HOUSE trampoline (PASS369).  Stepping onto the centre pad launches
   the bomber straight up off the screen; they come down on a random open
   floor metatile.  While airborne x/y hold the 255 sentinel exactly like the
   trapdoor/fungus-hop travellers, so collision, fire and AI ignore them. */
#define NINJA_TRAMP_UP_FRAMES   24U
#define NINJA_TRAMP_TOTAL_FRAMES 48U
static u8 tramp_mask, tramp_lock;
static u8 tramp_t[MAX_PLAYERS], tramp_dx[MAX_PLAYERS], tramp_dy[MAX_PLAYERS];

bool NinjaTrampActive(u8 p){ return (tramp_mask&(1u<<p))!=0; }

static void NinjaTrampReset(void){ tramp_mask=0; tramp_lock=0; }

static bool NinjaTrampCellFree(u8 x,u8 y,u8 p){
   if(NinjaTrampContains(x,y) || Map6TrapContains(x,y))
      return false;
   if(GetMapTile(x,y)>FLOOR_END || GetMapTile(x+1,y)>FLOOR_END ||
      GetMapTile(x,y+1)>FLOOR_END || GetMapTile(x+1,y+1)>FLOOR_END)
      return false;
   for(u8 q=0;q<MAX_PLAYERS;q++){
      if(q==p) continue;
      if(NinjaTrampActive(q) && tramp_t[q]>=NINJA_TRAMP_UP_FRAMES &&
         tramp_dx[q]==x && tramp_dy[q]==y)
         return false;
      if(mb_pl[q].x==255 || mb_pl[q].state==DYING || (mb_pl[q].attrb2&GHOST))
         continue;
      if(MbU8Diff(mb_pl[q].x,x)<2 && MbU8Diff(mb_pl[q].y,y)<2)
         return false;
   }
   return true;
}

static void NinjaTrampPickDest(u8 p){
   u8 n=(u8)(prand()%(ARENA_W*ARENA_H));
   for(u8 k=0;k<ARENA_W*ARENA_H;k++){
      u8 cx=(u8)(n%ARENA_W), cy=(u8)(n/ARENA_W);
      u8 x=(u8)(ARENA_START_X+(cx<<1)), y=(u8)(ARENA_START_Y+(cy<<1));
      if(NinjaTrampCellFree(x,y,p)){ tramp_dx[p]=x; tramp_dy[p]=y; return; }
      if(++n>=ARENA_W*ARENA_H) n=0;
   }
   /* Nowhere open: come back down on the pad itself. */
   tramp_dx[p]=NINJA_TRAMP_X;
   tramp_dy[p]=NINJA_TRAMP_Y;
}

static void NinjaTrampStart(u8 p){
   tramp_mask|=(u8)(1u<<p);
   tramp_lock|=(u8)(1u<<p);
   tramp_t[p]=0;
   tramp_dx[p]=NINJA_TRAMP_X;
   tramp_dy[p]=NINJA_TRAMP_Y;
   mb_pl[p].offset=0;
   mb_pl[p].frame=0;
   mb_pl[p].ftime=0;
   mb_pl[p].x=255;
   mb_pl[p].y=255;
   EX_SFX(MB_SFX_JUMP);
}

static void NinjaTrampTick(u8 p){
   u8 t=++tramp_t[p];
   if(t==NINJA_TRAMP_UP_FRAMES){
      NinjaTrampPickDest(p);
      return;
   }
   if(t<NINJA_TRAMP_TOTAL_FRAMES)
      return;
   /* Re-validate: a bomb may have been planted on the chosen cell. */
   if(!NinjaTrampCellFree(tramp_dx[p],tramp_dy[p],p))
      NinjaTrampPickDest(p);
   tramp_mask&=(u8)~(1u<<p);
   mb_pl[p].x=tramp_dx[p];
   mb_pl[p].y=tramp_dy[p];
   mb_pl[p].offset=0;
   mb_pl[p].state=DOWN;
   mb_pl[p].frame=0;
   mb_pl[p].ftime=0;
#ifdef MEGABOMBER_ADPCM
   MbAdpcmTriggerSfx(MB_SFX_BOUNCE,255,true);
#else
   TriggerFx(HIT_FLOOR_FX,255,true);
#endif
}

void NinjaTrampRender(u8 p){
   u8 t=tramp_t[p];
   s16 x,y;
   if(t<NINJA_TRAMP_UP_FRAMES){
      x=(s16)NINJA_TRAMP_X<<3;
      y=((s16)NINJA_TRAMP_Y<<3)-8-(s16)((u16)t*(u16)(t+8)>>2);
   }else{
      u8 r=(u8)(NINJA_TRAMP_TOTAL_FRAMES-t);
      x=(s16)tramp_dx[p]<<3;
      y=((s16)tramp_dy[p]<<3)-8-(s16)((u16)r*(u16)(r+8)>>2);
   }
   if(y < -24)
      return;
   u8 before=spritecount;
   DrawSpriteTile((u8)x,(u8)y,THROWSTARTFRAME+DIR_FRAME_INDEX(DOWN),
                  p*BOMBER_PALLET_ENTRIES,0,0);
   if(y<0){
      u8 out=before;
      for(u8 si=before;si<spritecount;si++)
         if(sprites[si].y < (SCREEN_TILES_V*8U))
            sprites[out++]=sprites[si];
      spritecount=out;
   }
}
#endif
#endif
#if MAP == 26
/* ANCIENT CASTLE trapdoors deliberately use a much slower source cycle than
   TRAPDOOR.  The player vanishes as soon as the source begins opening:
      partial 4 -> open 24 -> partial 4 -> closed 16.
   After that closed hold, choose a random other door and make the player
   visible immediately on it.  The destination then animates underneath the
   already-visible player: partial 4 -> open 24 -> partial 4 -> closed. */
#define ANCIENT_TRAP_COUNT                 4
#define ANCIENT_TRAP_SRC_PARTIAL_FRAMES    4
#define ANCIENT_TRAP_SRC_OPEN_FRAMES      24
#define ANCIENT_TRAP_SRC_PARTIALB_FRAMES   4
#define ANCIENT_TRAP_SRC_CLOSED_FRAMES    16
#define ANCIENT_TRAP_DST_PARTIAL_FRAMES    4
#define ANCIENT_TRAP_DST_OPEN_FRAMES      24
#define ANCIENT_TRAP_DST_PARTIALB_FRAMES   4

#define ANCIENT_TRAP_PHASE_NONE            0
#define ANCIENT_TRAP_PHASE_SRC_PARTIAL     1
#define ANCIENT_TRAP_PHASE_SRC_OPEN        2
#define ANCIENT_TRAP_PHASE_SRC_PARTIALB    3
#define ANCIENT_TRAP_PHASE_SRC_CLOSED      4
#define ANCIENT_TRAP_PHASE_DST_PARTIAL     5
#define ANCIENT_TRAP_PHASE_DST_OPEN        6
#define ANCIENT_TRAP_PHASE_DST_PARTIALB    7

#define ANCIENT_TRAP_FRAME_CLOSED          0
#define ANCIENT_TRAP_FRAME_PARTIAL         1
#define ANCIENT_TRAP_FRAME_OPEN            2

static const u8 AncientTrapPos[ANCIENT_TRAP_COUNT*2] PROGMEM = {
   2,2,
   12,2,
   2,8,
   12,8,
};

static u8 ancient_trap_phase[MAX_PLAYERS];
static u8 ancient_trap_timer[MAX_PLAYERS];
static u8 ancient_trap_src[MAX_PLAYERS];
static u8 ancient_trap_dst[MAX_PLAYERS];
static u8 ancient_trap_frame[ANCIENT_TRAP_COUNT];
static u8 ancient_trap_lock;

static inline u8 AncientTrapCoordX(u8 i){
   return (u8)(ARENA_START_X+(pgm_read_byte(&AncientTrapPos[(i<<1)+0])<<1));
}
static inline u8 AncientTrapCoordY(u8 i){
   return (u8)(ARENA_START_Y+(pgm_read_byte(&AncientTrapPos[(i<<1)+1])<<1));
}

static void AncientTrapEnsureEscape(u8 i){
   u8 x=AncientTrapCoordX(i), y=AncientTrapCoordY(i);
   u8 bx=255, by=0;
   for(u8 d=0;d<4;d++){
      u8 nx=x, ny=y;
      if(d==0) nx-=2;
      else if(d==1) nx+=2;
      else if(d==2) ny-=2;
      else ny+=2;
      u8 t=GetMapTile(nx,ny);
      if(!IsSolid(t))
         return;
      if(bx==255 && IsBlock(t)){
         bx=nx;
         by=ny;
      }
   }
   if(bx!=255)
      RestoreMapTile(bx,by);
}

static s8 AncientTrapIndexAt(u8 x,u8 y){
   for(u8 i=0;i<ANCIENT_TRAP_COUNT;i++)
      if(x==AncientTrapCoordX(i) && y==AncientTrapCoordY(i))
         return (s8)i;
   return -1;
}

static s8 AncientTrapIndexForSubTile(u8 x,u8 y){
   for(u8 i=0;i<ANCIENT_TRAP_COUNT;i++){
      u8 px=AncientTrapCoordX(i), py=AncientTrapCoordY(i);
      if(x>=px && x<px+2 && y>=py && y<py+2)
         return (s8)i;
   }
   return -1;
}

static inline u8 AncientTrapFrameBase(u8 frame){
   return (u8)(ANCIENT_TRAP_CLOSED+(frame<<2));
}

static inline u8 AncientTrapFloorSubTile(u8 x,u8 y){
   return FLOOR_START+(x&1)+((((u8)(y-ARENA_START_Y))&1)<<1);
}

static inline bool AncientTrapRawTile(u8 t){
   return t>=ANCIENT_TRAP_CLOSED && t<=ANCIENT_TRAP_OPEN+3;
}

/* Never overwrite a bomb/fire/powerup that currently covers a trapdoor.
   Cleanup restores the frame recorded in ancient_trap_frame[]. */
static void AncientTrapDrawFrame(u8 idx,u8 frame){
   u8 px=AncientTrapCoordX(idx), py=AncientTrapCoordY(idx);
   u8 base=AncientTrapFrameBase(frame);
   ancient_trap_frame[idx]=frame;
   for(u8 yy=0;yy<2;yy++)
   for(u8 xx=0;xx<2;xx++){
      u16 off=(u16)(py+yy)*VRAM_TILES_H+px+xx;
      u8 raw=(u8)(vram[off]-RAM_TILES_COUNT);
      if(AncientTrapRawTile(raw))
         SetTile(px+xx,py+yy,base+xx+(yy<<1));
   }
}

static inline u8 AncientTrapUnderSubTile(u8 x,u8 y){
   s8 si=AncientTrapIndexForSubTile(x,y);
   if(si<0)
      return AncientTrapFloorSubTile(x,y);
   u8 i=(u8)si;
   u8 px=AncientTrapCoordX(i), py=AncientTrapCoordY(i);
   return (u8)(AncientTrapFrameBase(ancient_trap_frame[i])+
               (x-px)+((y-py)<<1));
}

static inline bool AncientTrapPlayerActive(u8 p){
   return ancient_trap_phase[p]!=ANCIENT_TRAP_PHASE_NONE;
}

static u8 AncientTrapPickDest(u8 src,u8 p){
   u8 start=(u8)(prand()&3);
   for(u8 n=0;n<ANCIENT_TRAP_COUNT;n++){
      u8 dst=(u8)((start+n)&3);
      if(dst==src)
         continue;
      u8 dx=AncientTrapCoordX(dst), dy=AncientTrapCoordY(dst);
      /* Do not materialize a player into a bomb or live flame.  The door may
         be temporarily covered by either, so inspect all four subtiles. */
      bool unsafe=false;
      for(u8 yy=0;yy<2 && !unsafe;yy++)
      for(u8 xx=0;xx<2;xx++){
         u8 t=GetMapTile(dx+xx,dy+yy);
         if(IsSolid(t) || (t>=FIRE_START && t<=FIRE_END) ||
            (t>=BOMB_START && t<=BOMB_END)){
            unsafe=true;
            break;
         }
      }
      if(unsafe)
         continue;
      bool occupied=false;
      for(u8 q=0;q<MAX_PLAYERS;q++){
         if(q==p)
            continue;
         if(AncientTrapPlayerActive(q) &&
            (ancient_trap_src[q]==dst || ancient_trap_dst[q]==dst)){
            occupied=true;
            break;
         }
         if(mb_pl[q].x==255 || mb_pl[q].state==DYING || (mb_pl[q].attrb2&GHOST))
            continue;
         if(mb_pl[q].x==dx && mb_pl[q].y==dy){
            occupied=true;
            break;
         }
      }
      if(!occupied)
         return dst;
   }
   return 255;
}

static void AncientTrapStart(u8 p){
   s8 here=AncientTrapIndexAt(mb_pl[p].x,mb_pl[p].y);
   if(here<0)
      return;
   u8 src=(u8)here;
   ancient_trap_src[p]=src;
   ancient_trap_dst[p]=255;
   ancient_trap_phase[p]=ANCIENT_TRAP_PHASE_SRC_PARTIAL;
   ancient_trap_timer[p]=ANCIENT_TRAP_SRC_PARTIAL_FRAMES;
   AncientTrapDrawFrame(src,ANCIENT_TRAP_FRAME_PARTIAL);
   mb_pl[p].offset=0;
   mb_pl[p].frame=0;
   mb_pl[p].ftime=0;
   mb_pl[p].x=255;
   mb_pl[p].y=255;
   ancient_trap_lock|=(u8)(1<<p);
   EX_SFX_NR(MB_SFX_TELEPORT);
}

static bool AncientTrapTickPlayer(u8 p){
   u8 phase=ancient_trap_phase[p];
   if(!phase)
      return false;
   if(ancient_trap_timer[p])
      --ancient_trap_timer[p];
   if(ancient_trap_timer[p])
      return true;

   if(phase==ANCIENT_TRAP_PHASE_SRC_PARTIAL){
      AncientTrapDrawFrame(ancient_trap_src[p],ANCIENT_TRAP_FRAME_OPEN);
      ancient_trap_phase[p]=ANCIENT_TRAP_PHASE_SRC_OPEN;
      ancient_trap_timer[p]=ANCIENT_TRAP_SRC_OPEN_FRAMES;
      return true;
   }
   if(phase==ANCIENT_TRAP_PHASE_SRC_OPEN){
      AncientTrapDrawFrame(ancient_trap_src[p],ANCIENT_TRAP_FRAME_PARTIAL);
      ancient_trap_phase[p]=ANCIENT_TRAP_PHASE_SRC_PARTIALB;
      ancient_trap_timer[p]=ANCIENT_TRAP_SRC_PARTIALB_FRAMES;
      return true;
   }
   if(phase==ANCIENT_TRAP_PHASE_SRC_PARTIALB){
      AncientTrapDrawFrame(ancient_trap_src[p],ANCIENT_TRAP_FRAME_CLOSED);
      ancient_trap_phase[p]=ANCIENT_TRAP_PHASE_SRC_CLOSED;
      ancient_trap_timer[p]=ANCIENT_TRAP_SRC_CLOSED_FRAMES;
      return true;
   }
   if(phase==ANCIENT_TRAP_PHASE_SRC_CLOSED){
      u8 src=ancient_trap_src[p];
      u8 dst=AncientTrapPickDest(src,p);
      if(dst==255){
         /* Every other door is temporarily occupied; stay hidden behind the
            closed source and retry next frame rather than overlap players. */
         ancient_trap_timer[p]=1;
         return true;
      }
      ancient_trap_dst[p]=dst;

      /* The player is visible from the first destination partial-open frame.
         Keep input frozen until the 4/24/4 destination animation finishes. */
      mb_pl[p].x=AncientTrapCoordX(dst);
      mb_pl[p].y=AncientTrapCoordY(dst);
      mb_pl[p].offset=0;
      mb_pl[p].state=(u8)((mb_pl[p].state&~(UP|DOWN|LEFT|RIGHT|MOVE))|DOWN);
      mb_pl[p].frame=0;
      mb_pl[p].ftime=0;
      AncientTrapDrawFrame(dst,ANCIENT_TRAP_FRAME_PARTIAL);
      ancient_trap_phase[p]=ANCIENT_TRAP_PHASE_DST_PARTIAL;
      ancient_trap_timer[p]=ANCIENT_TRAP_DST_PARTIAL_FRAMES;
      return true;
   }
   if(phase==ANCIENT_TRAP_PHASE_DST_PARTIAL){
      AncientTrapDrawFrame(ancient_trap_dst[p],ANCIENT_TRAP_FRAME_OPEN);
      ancient_trap_phase[p]=ANCIENT_TRAP_PHASE_DST_OPEN;
      ancient_trap_timer[p]=ANCIENT_TRAP_DST_OPEN_FRAMES;
      return true;
   }
   if(phase==ANCIENT_TRAP_PHASE_DST_OPEN){
      AncientTrapDrawFrame(ancient_trap_dst[p],ANCIENT_TRAP_FRAME_PARTIAL);
      ancient_trap_phase[p]=ANCIENT_TRAP_PHASE_DST_PARTIALB;
      ancient_trap_timer[p]=ANCIENT_TRAP_DST_PARTIALB_FRAMES;
      return true;
   }

   AncientTrapDrawFrame(ancient_trap_dst[p],ANCIENT_TRAP_FRAME_CLOSED);
   ancient_trap_phase[p]=ANCIENT_TRAP_PHASE_NONE;
   ancient_trap_src[p]=255;
   ancient_trap_dst[p]=255;
   return true;
}
#endif


#if MAP == 6 || MAP == 10
/* MAP5/MAP9 see-saws are 3x1 gameplay-cell structures (6x2 renderer tiles).
   The two outer cells are walkable/bomb-capable; the center pivot cell is
   always structurally solid. Frame 0 has the left end down, frame 1 the right.
   Both SEESAW and CLANK CLANK use the same four spaced quadrant positions. */
#define MAP5_SEESAW_COUNT 4
/* Arena Y now begins at renderer row 0.  These mechanisms are authored on
   gameplay rows 2/8, so their 8x8 renderer Y positions are 4/16.  The four
   see-saws form a 2x2 grid; Map5SeeSawIndexAt() relies on that layout. */
#define MAP5_SEESAW_X0 4
#define MAP5_SEESAW_X1 20
#define MAP5_SEESAW_Y0 4
#define MAP5_SEESAW_Y1 16
static const u8 Map5SeeSawPos[MAP5_SEESAW_COUNT*2] PROGMEM = {
   MAP5_SEESAW_X0,MAP5_SEESAW_Y0,
   MAP5_SEESAW_X1,MAP5_SEESAW_Y0,
   MAP5_SEESAW_X0,MAP5_SEESAW_Y1,
   MAP5_SEESAW_X1,MAP5_SEESAW_Y1,
};
static u8 seesaw_frame[MAP5_SEESAW_COUNT];

static inline u8 Map5SeeSawStartX(u8 i){
   return pgm_read_byte(&Map5SeeSawPos[i<<1]);
}
static inline u8 Map5SeeSawStartY(u8 i){
   return pgm_read_byte(&Map5SeeSawPos[(i<<1)+1]);
}
static inline u8 Map5SeeSawLeftX(u8 i){ return Map5SeeSawStartX(i); }
static inline u8 Map5SeeSawCenterX(u8 i){ return (u8)(Map5SeeSawStartX(i)+2); }
static inline u8 Map5SeeSawRightX(u8 i){ return (u8)(Map5SeeSawStartX(i)+4); }

/* GetMapTile() asks this for EVERY tile read on SEESAW/CLANK CLANK (bots,
   fire, collision), so it must be O(1): the old 4-entry PROGMEM scan cost
   ~6-7K instructions per frame and pushed these maps into 2-frame ticks. */
static s8 Map5SeeSawIndexAt(u8 x,u8 y){
   u8 i;
   if((u8)(y-MAP5_SEESAW_Y0)<SEESAW_H) i=0;
   else if((u8)(y-MAP5_SEESAW_Y1)<SEESAW_H) i=2;
   else return -1;
   if((u8)(x-MAP5_SEESAW_X0)<SEESAW_W) return (s8)i;
   if((u8)(x-MAP5_SEESAW_X1)<SEESAW_W) return (s8)(i+1);
   return -1;
}

static inline bool Map5SeeSawContains(u8 x,u8 y){
   return Map5SeeSawIndexAt(x,y)>=0;
}

static inline bool Map5SeeSawCenterContains(u8 x,u8 y){
   s8 i=Map5SeeSawIndexAt(x,y);
   if(i<0) return false;
   return x>=Map5SeeSawCenterX((u8)i) && x<Map5SeeSawCenterX((u8)i)+2;
}

static inline u8 Map5SeeSawEndAt(u8 i,u8 x,u8 y){
   if(y!=Map5SeeSawStartY(i))
      return 0;
   if(x==Map5SeeSawLeftX(i))
      return LEFT;
   if(x==Map5SeeSawRightX(i))
      return RIGHT;
   return 0;
}

static inline u8 Map5FloorSubTile(u8 x,u8 y){
   return FLOOR_START+(x&1)+((((u8)(y-ARENA_START_Y))&1)<<1);
}

static inline u8 Map5SeeSawVisualTile(u8 x,u8 y){
   u8 i=(u8)Map5SeeSawIndexAt(x,y);
   u8 sx=Map5SeeSawStartX(i), sy=Map5SeeSawStartY(i);
   u8 rel=(u8)(((y-sy)*SEESAW_W)+(x-sx));
   return (u8)(SEESAW_TILE_START+pgm_read_byte(&SeeSawMap[seesaw_frame[i]][rel]));
}

/* Change one seesaw tilt without erasing an active bomb/fire/powerup that
   happens to cover part of the artwork. Resident seesaw/floor pixels are safe
   to redraw. */
static void Map5SeeSawDrawFrame(u8 idx,u8 frame){
   u8 sx0=Map5SeeSawStartX(idx), sy0=Map5SeeSawStartY(idx);
   seesaw_frame[idx]=frame%SEESAW_FRAMES;
   for(u8 y=0;y<SEESAW_H;y++)
   for(u8 x=0;x<SEESAW_W;x++){
      u8 sx=sx0+x;
      u8 sy=sy0+y;
      u8 raw=vram[((u16)sy*VRAM_TILES_H)+sx]-RAM_TILES_COUNT;
      if(raw<=FLOOR_END || (raw>=SEESAW_TILE_START && raw<=SEESAW_TILE_END)){
         u8 rel=pgm_read_byte(&SeeSawMap[seesaw_frame[idx]][(y*SEESAW_W)+x]);
         SetTile(sx,sy,SEESAW_TILE_START+rel);
      }
   }
}

static inline void Map5RestoreSubTile(u8 x,u8 y){
   if(Map5SeeSawContains(x,y))
      SetTile(x,y,Map5SeeSawVisualTile(x,y));
   else
      SetTile(x,y,Map5FloorSubTile(x,y));
}

/* Press one end of a seesaw. The pressed end drops. If the opposite end
   contains a stationary bomb, launch that bomb outward using the ordinary
   throw path. ignore_bomb is the newly-arrived bomb, or 255 for player weight. */
static void Map5SeeSawPress(u8 idx,u8 side,u8 ignore_bomb){
   if(side!=LEFT && side!=RIGHT)
      return;

   u8 sy=Map5SeeSawStartY(idx);
   u8 opposite_x=(side==LEFT)?Map5SeeSawRightX(idx):Map5SeeSawLeftX(idx);
   u8 launch_dir=(side==LEFT)?RIGHT:LEFT;
   for(u8 j=0;j<MAX_BOMBS;j++){
      if(j==ignore_bomb || mb_bm[j].owner==255)
         continue;
      if(mb_bm[j].state & (MOVE|THROWN|CARRIED|EXPLODE))
         continue;
      if(mb_bm[j].x==opposite_x && mb_bm[j].y==sy){
         for(u8 yy=0;yy<2;yy++)
         for(u8 xx=0;xx<2;xx++)
            Map5RestoreSubTile(opposite_x+xx,sy+yy);
         EX_SFX(MB_SFX_JUMP);
         ThrowBomb(opposite_x,sy,launch_dir,16,j);
         break;
      }
   }

   u8 want=(side==RIGHT)?1:0;
   if(seesaw_frame[idx]!=want)
      Map5SeeSawDrawFrame(idx,want);
}

static void Map5SeeSawBombArrive(u8 b){
   s8 idx=Map5SeeSawIndexAt(mb_bm[b].x,mb_bm[b].y);
   if(idx<0)
      return;
   Map5SeeSawPress((u8)idx,Map5SeeSawEndAt((u8)idx,mb_bm[b].x,mb_bm[b].y),b);
}

/* A fully aligned player weighs the same end down just like a newly-arrived
   bomb. Rechecking while occupied is intentional: if a bomb is later placed
   on the opposite end, it is launched immediately without requiring the
   player to step off and back on. */
static void Map5SeeSawPlayerWeight(void){
   for(u8 p=0;p<numplayers;p++){
      if(mb_pl[p].x==255 || mb_pl[p].state==DYING || (mb_pl[p].attrb2&GHOST))
         continue;
      s8 idx=Map5SeeSawIndexAt(mb_pl[p].x,mb_pl[p].y);
      if(idx<0)
         continue;
      u8 side=Map5SeeSawEndAt((u8)idx,mb_pl[p].x,mb_pl[p].y);
      if(side){
         Map5SeeSawPress((u8)idx,side,255);
         return;
      }
   }
}
#endif

#if MAP == 9
/* MAP8 uses a fixed authored underlay for arrows and attached-foreground cells,
   while ordinary B blocks remain destructible soft blocks that restore to the
   checkerboard floor once cleared. */
static inline u8 Map8UnderSubTile(u8 x,u8 y){
   u8 mx=(u8)(((u8)(x-ARENA_START_X))>>1);
   u8 my=(u8)(((u8)(y-ARENA_START_Y))>>1);
   u8 q=(u8)((x&1)+((((u8)(y-ARENA_START_Y))&1)<<1));
   u8 base=pgm_read_byte(&GameMaps[(my*ARENA_W)+mx]);
   if(base==PLAYERSTART || (base>=BLOCK_START && base<=BLOCK_END))
      return FLOOR_START+(x&1)+((((u8)(y-ARENA_START_Y))&1)<<1);
   return base+q;
}

static inline u8 Map8ArrowDir(u8 x,u8 y){
   u8 ax=(u8)(x&0xfe);
   u8 ay=(u8)(ARENA_START_Y+((((u8)(y-ARENA_START_Y))>>1)<<1));
   u8 mx=(u8)(((u8)(ax-ARENA_START_X))>>1);
   u8 my=(u8)(((u8)(ay-ARENA_START_Y))>>1);
   u8 base=pgm_read_byte(&GameMaps[(my*ARENA_W)+mx]);
   if(base==HSB_ARROW_UP_START) return UP;
   if(base==HSB_ARROW_DOWN_START) return DOWN;
   if(base==HSB_ARROW_RIGHT_START) return RIGHT;
   if(base==HSB_ARROW_LEFT_START) return LEFT;
   return 0;
}

static inline void Map8RestoreSubTile(u8 x,u8 y){
   SetTile(x,y,Map8UnderSubTile(x,y));
}
#endif

#if MAP == 22
/* CURVEBOMB has no dynamic terrain: its forty arrows are fixed authored
   metatiles. Bomb/fire/powerup cleanup must restore the arrow underneath. */
static inline u8 CurvebombUnderSubTile(u8 x,u8 y){
   u8 mx=(u8)(((u8)(x-ARENA_START_X))>>1);
   u8 my=(u8)(((u8)(y-ARENA_START_Y))>>1);
   u8 q=(u8)((x&1)+((((u8)(y-ARENA_START_Y))&1)<<1));
   u8 base=pgm_read_byte(&GameMaps[(my*ARENA_W)+mx]);
   if(base==PLAYERSTART || (base>=BLOCK_START && base<=BLOCK_END))
      return FLOOR_START+(x&1)+((((u8)(y-ARENA_START_Y))&1)<<1);
   return base+q;
}
static inline void CurvebombRestoreSubTile(u8 x,u8 y){
   SetTile(x,y,CurvebombUnderSubTile(x,y));
}
static inline u8 CurvebombArrowDir(u8 x,u8 y){
   /* Redirect only when the 16x16 bomb origin is fully on the metatile. */
   if((((u8)(x-ARENA_START_X))&1) || (((u8)(y-ARENA_START_Y))&1))
      return 0;
   u8 mx=(u8)(((u8)(x-ARENA_START_X))>>1);
   u8 my=(u8)(((u8)(y-ARENA_START_Y))>>1);
   u8 base=pgm_read_byte(&GameMaps[(my*ARENA_W)+mx]);
   if(base==CURVE_ARROW_UP) return UP;
   if(base==CURVE_ARROW_DOWN) return DOWN;
   if(base==CURVE_ARROW_LEFT) return LEFT;
   if(base==CURVE_ARROW_RIGHT) return RIGHT;
   return 0;
}
#endif

#if MAP == 23
/* CHOCOLATE WARP keeps both two-frame color pairs as ordinary flash-backed
   metatiles. No ram_tiles[] are reserved: cleanup reconstructs the currently
   animated frame directly from the authored GameMaps[] cell. */
#define CHOC_WARP_COUNT 4
#define CHOC_WARP_FRAME_TICKS 16
#define CHOC_WARP_X0 (ARENA_START_X+4)
#define CHOC_WARP_Y0 (ARENA_START_Y+4)
static u8 choc_warp_frame;
static u8 choc_warp_timer;
static u8 choc_warp_lock;

static inline u8 ChocolateWarpCoordX(u8 i){
   return (u8)(CHOC_WARP_X0+((i&1)?16:0));
}
static inline u8 ChocolateWarpCoordY(u8 i){
   return (u8)(CHOC_WARP_Y0+((i&2)?12:0));
}
static s8 ChocolateWarpIndexAt(u8 x,u8 y){
   u8 rx=(u8)(x-CHOC_WARP_X0);
   u8 ry=(u8)(y-CHOC_WARP_Y0);
   if((rx!=0 && rx!=16) || (ry!=0 && ry!=12))
      return -1;
   return (s8)((rx?1:0)|(ry?2:0));
}
static inline u8 ChocolateWarpUnderSubTile(u8 x,u8 y){
   u8 mx=(u8)(((u8)(x-ARENA_START_X))>>1);
   u8 my=(u8)(((u8)(y-ARENA_START_Y))>>1);
   u8 q=(u8)((x&1)+((((u8)(y-ARENA_START_Y))&1)<<1));
   u8 base=pgm_read_byte(&GameMaps[(my*ARENA_W)+mx]);
   if(base==PLAYERSTART || (base>=BLOCK_START && base<=BLOCK_END))
      return FLOOR_START+q;
   if(base==CHOC_WARP_RED0)
      return (u8)(CHOC_WARP_RED0+(choc_warp_frame<<2)+q);
   if(base==CHOC_WARP_BLUE0)
      return (u8)(CHOC_WARP_BLUE0+(choc_warp_frame<<2)+q);
   return (u8)(base+q);
}
static inline void ChocolateWarpRestoreSubTile(u8 x,u8 y){
   SetTile(x,y,ChocolateWarpUnderSubTile(x,y));
}
static inline u8 ChocolateWarpVisualBase(u8 i){
   /* Indices 0/3 are red; 1/2 are blue. Opposite corners share a color. */
   u8 base=((i==0 || i==3)?CHOC_WARP_RED0:CHOC_WARP_BLUE0);
   return (u8)(base+(choc_warp_frame<<2));
}
static void ChocolateWarpUpdate(void){
   if(choc_warp_timer)
      --choc_warp_timer;
   if(!choc_warp_timer){
      choc_warp_timer=CHOC_WARP_FRAME_TICKS;
      choc_warp_frame^=1;
      for(u8 i=0;i<CHOC_WARP_COUNT;i++){
         u8 x=ChocolateWarpCoordX(i), y=ChocolateWarpCoordY(i);
         u8 cur=GetMapTile(x,y);
         u8 red=(u8)(cur==CHOC_WARP_RED0 || cur==CHOC_WARP_RED1);
         u8 blue=(u8)(cur==CHOC_WARP_BLUE0 || cur==CHOC_WARP_BLUE1);
         /* Do not overwrite bombs, fire, or pickups sitting on a warp. Their
            cleanup path restores whichever animation frame is current. */
         if(red || blue)
            SetMapTile(x,y,ChocolateWarpVisualBase(i));
      }
   }

   for(u8 p=0;p<MAX_PLAYERS;p++){
      if(mb_pl[p].x==255 || mb_pl[p].state==DYING || (mb_pl[p].attrb2&GHOST)){
         choc_warp_lock&=(u8)~(1<<p);
         continue;
      }
      s8 here=ChocolateWarpIndexAt(mb_pl[p].x,mb_pl[p].y);
      if(choc_warp_lock&(1<<p)){
         if(here<0)
            choc_warp_lock&=(u8)~(1<<p);
         continue;
      }
      if(here<0 || mb_pl[p].offset)
         continue;

      /* Opposite corners are the same color: 0<->3 red and 1<->2 blue. */
      u8 dst=(u8)here^3U;
      u8 dx=ChocolateWarpCoordX(dst), dy=ChocolateWarpCoordY(dst);
      if(IsSolid(GetMapTile(dx,dy)))
         continue;
      bool occupied=false;
      for(u8 q=0;q<MAX_PLAYERS;q++){
         if(q!=p && mb_pl[q].x==dx && mb_pl[q].y==dy &&
            mb_pl[q].state!=DYING && !(mb_pl[q].attrb2&GHOST)){
            occupied=true;
            break;
         }
      }
      if(occupied)
         continue;

      /* No sink, hidden, rise, or blink phase: transfer immediately and keep
         the player's direction/MOVE state so held input continues naturally. */
      mb_pl[p].x=dx;
      mb_pl[p].y=dy;
      mb_pl[p].offset=0;
      choc_warp_lock|=(u8)(1<<p);
      EX_SFX_NR(MB_SFX_TELEPORT);
   }
}
#endif

#if MAP == 24
/* Junctions reuse the uncapped body quadrants of the straight pipes. The
   source's last cell repeats a vertical end cap, not a four-way junction.
   A tee's through pipe meets the adjoining branch without another end cap. */
static inline u8 PipePanicArtTile(u8 tok,u8 q){
   u8 mask=(u8)(tok&0x0f);
   if(mask==(UP|DOWN))
      return (u8)(((tok&0x10)?PIPE_V1_BASE:PIPE_V0_BASE)+q);
   if(mask==(LEFT|RIGHT))
      return (u8)(((tok&0x10)?PIPE_H1_BASE:PIPE_H0_BASE)+q);
   if((mask&(LEFT|RIGHT))==(LEFT|RIGHT) && mask!=(UP|DOWN|LEFT|RIGHT))
      return (u8)(((q&1)?PIPE_H0_BASE:PIPE_H1_BASE)+q);
   return (u8)((q<2?PIPE_V1_BASE:PIPE_V0_BASE)+q);
}

static inline void PipePanicDrawToken(u8 x,u8 y,u8 tok){
   SetTile(x+0,y+0,PipePanicArtTile(tok,0));
   SetTile(x+1,y+0,PipePanicArtTile(tok,1));
   SetTile(x+0,y+1,PipePanicArtTile(tok,2));
   SetTile(x+1,y+1,PipePanicArtTile(tok,3));
}

static inline u8 PipePanicUnderSubTile(u8 x,u8 y){
   u8 bx=(u8)(ARENA_START_X+((((u8)(x-ARENA_START_X))>>1)<<1));
   u8 by=(u8)(ARENA_START_Y+((((u8)(y-ARENA_START_Y))>>1)<<1));
   u8 tok=PipePanicTokenAt(bx,by);
   u8 q=(u8)((x-bx)+((y-by)<<1));
   if(PipePanicIsToken(tok))
      return PipePanicArtTile(tok,q);
   return (u8)(FLOOR_START+(x&1)+((((u8)(y-ARENA_START_Y))&1)<<1));
}

static inline void PipePanicRestoreSubTile(u8 x,u8 y){
   SetTile(x,y,PipePanicUnderSubTile(x,y));
}
#endif

#if MAP == 25
/* FOREST MAZE draws connected hard rocks from the exact reusable 8x8 parts
   extracted from the Bomberman '94 reference.  Each 16-bit entry packs the
   TL/TR/BL/BR rock-part offsets as four nibbles.  The authored maze uses only
   isolated pieces, end caps, straights and elbows; unsupported T/cross masks
   deliberately fall back to the isolated rock rather than adding art that was
   not present in the source capture. */
static const u16 Map25RockPacked[16] PROGMEM = {
   0x3210, /* ---- isolated */
   0x32ba, /* U */
   0x9810, /* D */
   0x98ba, /* U+D vertical */
   0x3715, /* L */
   0x37bf, /* U+L */
   0x9e15, /* D+L */
   0x3210,
   0x6240, /* R */
   0x62ca, /* U+R */
   0xd840, /* D+R */
   0x3210,
   0x6745, /* L+R horizontal */
   0x3210,0x3210,0x3210
};

static inline bool Map25RockCell(u8 mx,u8 my){
   if(mx>=ARENA_W || my>=ARENA_H)
      return false;
   return pgm_read_byte(&GameMaps[(u16)my*ARENA_W+mx])==WALL_START;
}

static void Map25DrawRockCell(u8 mx,u8 my){
   u8 mask=0;
   if(my && Map25RockCell(mx,(u8)(my-1))) mask|=UP;
   if(my+1<ARENA_H && Map25RockCell(mx,(u8)(my+1))) mask|=DOWN;
   if(mx && Map25RockCell((u8)(mx-1),my)) mask|=LEFT;
   if(mx+1<ARENA_W && Map25RockCell((u8)(mx+1),my)) mask|=RIGHT;
   u16 parts=pgm_read_word(&Map25RockPacked[mask]);
   u8 x=(u8)(ARENA_START_X+(mx<<1));
   u8 y=(u8)(ARENA_START_Y+(my<<1));
   SetTile(x+0,y+0,(u8)(FOREST_ROCK_START+(parts&15))); parts>>=4;
   SetTile(x+1,y+0,(u8)(FOREST_ROCK_START+(parts&15))); parts>>=4;
   SetTile(x+0,y+1,(u8)(FOREST_ROCK_START+(parts&15))); parts>>=4;
   SetTile(x+1,y+1,(u8)(FOREST_ROCK_START+(parts&15)));
}
#endif


#if MAP == 28
/* PYRAMID PANIC uses the original Coliseum/Pyramid wall pieces as a connected
   8x8-part maze.  As with FOREST MAZE, each word packs TL/TR/BL/BR offsets as
   nibbles.  The original capture contained one visibly corrupted U+R inner
   corner; that quadrant intentionally reuses the nearest clean authored part
   rather than preserving the one-pixel corruption the user removed. */
static const u16 Map28WallPacked[16] PROGMEM = {
   0x3210, /* isolated */
   0x3289, /* U */
   0x8910, /* D */
   0x8989, /* U+D */
   0x3614, /* L */
   0x3210,
   0x8714, /* D+L */
   0x3210,
   0x5240, /* R */
   0x5249, /* U+R; cleaned inner quadrant */
   0x3210,0x3210,
   0x5644, /* L+R */
   0x3210,0x3210,0x3210
};

static inline bool Map28WallCell(u8 mx,u8 my){
   if(mx>=ARENA_W || my>=ARENA_H) return false;
   return pgm_read_byte(&GameMaps[(u16)my*ARENA_W+mx])==WALL_START;
}

static void Map28DrawWallCell(u8 mx,u8 my){
   u8 mask=0;
   if(my && Map28WallCell(mx,(u8)(my-1))) mask|=UP;
   if(my+1<ARENA_H && Map28WallCell(mx,(u8)(my+1))) mask|=DOWN;
   if(mx && Map28WallCell((u8)(mx-1),my)) mask|=LEFT;
   if(mx+1<ARENA_W && Map28WallCell((u8)(mx+1),my)) mask|=RIGHT;
   u16 parts=pgm_read_word(&Map28WallPacked[mask]);
   u8 x=(u8)(ARENA_START_X+(mx<<1));
   u8 y=(u8)(ARENA_START_Y+(my<<1));
   SetTile(x+0,y+0,(u8)(PYRAMID_WALL_START+(parts&15))); parts>>=4;
   SetTile(x+1,y+0,(u8)(PYRAMID_WALL_START+(parts&15))); parts>>=4;
   SetTile(x+0,y+1,(u8)(PYRAMID_WALL_START+(parts&15))); parts>>=4;
   SetTile(x+1,y+1,(u8)(PYRAMID_WALL_START+(parts&15)));
}

static inline bool PyramidIsNoBombTile(u8 t){
   return t>=PYRAMID_NO_BOMB && t<PYRAMID_NO_BOMB+4;
}

static inline u8 PyramidUnderSubTile(u8 x,u8 y){
   u8 mx=(u8)((x-ARENA_START_X)>>1);
   u8 my=(u8)((y-ARENA_START_Y)>>1);
   u8 tok=pgm_read_byte(&GameMaps[(u16)my*ARENA_W+mx]);
   u8 q=(u8)(((x-ARENA_START_X)&1)+((((u8)(y-ARENA_START_Y))&1)<<1));
   if(tok==PYRAMID_NO_BOMB) return (u8)(PYRAMID_NO_BOMB+q);
   return (u8)(FLOOR_START+q);
}

static inline void PyramidRestoreSubTile(u8 x,u8 y){
   SetTile(x,y,PyramidUnderSubTile(x,y));
}
#endif

#if MAP == 10
static u8 clank_wall_frame;
static u8 clank_wall_timer;

static void Map9AnimateWalls(u8 frame){
   u8 base=(frame&1)?CLANK_WALL_B_START:WALL_START;
   clank_wall_frame=(frame&1);
   for(u8 my=0;my<ARENA_H;my++)
   for(u8 mx=0;mx<ARENA_W;mx++){
      u8 x=(u8)(ARENA_START_X+(mx<<1));
      u8 y=(u8)(ARENA_START_Y+(my<<1));
      if(Map5SeeSawContains(x,y))
         continue;
      u8 tile=GetMapTile(x,y);
      if((tile>=WALL_START && tile<=WALL_END) ||
         (tile>=CLANK_WALL_B_START && tile<=CLANK_WALL_B_START+3))
         SetMapTile(x,y,base);
   }
}
#endif

#if MAP == 11
static u8 ring_fire_timer;

static inline u8 Map10OilBase(u8 x,u8 y){
   if(x==RING_L_X && y==RING_T_Y) return RING_OIL_TL_START;
   if(x==RING_R_X && y==RING_T_Y) return RING_OIL_TR_START;
   if(x==RING_L_X && y==RING_B_Y) return RING_OIL_BL_START;
   if(x==RING_R_X && y==RING_B_Y) return RING_OIL_BR_START;
   if((y==RING_T_Y || y==RING_B_Y) && x>RING_L_X && x<RING_R_X) return RING_OIL_H_START;
   if((x==RING_L_X || x==RING_R_X) && y>RING_T_Y && y<RING_B_Y) return RING_OIL_V_START;
   return 255;
}

static inline u8 Map10RingSubTileBase(u8 x,u8 y,u8 *bx,u8 *by){
   /* Anchor restoration to the ring itself rather than assuming arena parity.
      The authored ring occupies gameplay rows 2..8, which are renderer rows
      4..16 now that the visible arena begins at Y=0. */
   if(x<RING_L_X || x>(u8)(RING_R_X+1U) ||
      y<RING_T_Y || y>(u8)(RING_B_Y+1U))
      return 255;
   *bx=(u8)(x&0xfeU);
   *by=(u8)(RING_T_Y+((((u8)(y-RING_T_Y))>>1)<<1));
   return Map10OilBase(*bx,*by);
}

static inline void Map10RestoreSubTile(u8 x,u8 y){
   u8 bx=0,by=0;
   u8 base=Map10RingSubTileBase(x,y,&bx,&by);
   if(base!=255){
      u8 q=(u8)((x-bx)+((y-by)<<1));
      SetTile(x,y,base+q);
   }else
      SetTile(x,y,FLOOR_START+(x&1)+((((u8)(y-ARENA_START_Y))&1)<<1));
}

static void Map10DrawRingStatic(void){
   SetMapTile(RING_L_X,RING_T_Y,RING_OIL_TL_START);
   SetMapTile(RING_R_X,RING_T_Y,RING_OIL_TR_START);
   SetMapTile(RING_L_X,RING_B_Y,RING_OIL_BL_START);
   SetMapTile(RING_R_X,RING_B_Y,RING_OIL_BR_START);
   for(u8 x=RING_L_X+2;x<RING_R_X;x+=2){
      SetMapTile(x,RING_T_Y,RING_OIL_H_START);
      SetMapTile(x,RING_B_Y,RING_OIL_H_START);
   }
   for(u8 y=RING_T_Y+2;y<RING_B_Y;y+=2){
      SetMapTile(RING_L_X,y,RING_OIL_V_START);
      SetMapTile(RING_R_X,y,RING_OIL_V_START);
   }
}

static inline void Map10DrawRingFireSection(u8 x,u8 y,u8 horizontal,u8 hv){
   /* Ordinary blast fire is redrawn by ExplodeBomb() before LevelSpecial().
      If its axis crosses the ring's axis at this metatile, use the shared
      four-way/center frame rather than erasing one direction with the ring. */
   u8 t=GetMapTile(x,y);
   if((horizontal && (IsVerticalFire(t) || IsCenterFire(t))) ||
      (!horizontal && (IsHorizontalFire(t) || IsCenterFire(t))))
      SetMapTile(x,y,FIRE_CENTER+hv);
   else
      SetMapTile(x,y,(horizontal?FIRE_HORZ:FIRE_VERT)+hv);
}

static void Map10DrawRingFire(u8 frame){
   u8 hv=(u8)(frame*FIRE_TILES_PER_FRAME);
   for(u8 x=RING_L_X+2;x<RING_R_X;x+=2){
      Map10DrawRingFireSection(x,RING_T_Y,true,hv);
      Map10DrawRingFireSection(x,RING_B_Y,true,hv);
   }
   for(u8 y=RING_T_Y+2;y<RING_B_Y;y+=2){
      Map10DrawRingFireSection(RING_L_X,y,false,hv);
      Map10DrawRingFireSection(RING_R_X,y,false,hv);
   }
   /* Corners are inherently two-axis joins and always use the shared
      four-way/center fire metatile. */
   SetMapTile(RING_L_X,RING_T_Y,FIRE_CENTER+hv);
   SetMapTile(RING_R_X,RING_T_Y,FIRE_CENTER+hv);
   SetMapTile(RING_L_X,RING_B_Y,FIRE_CENTER+hv);
   SetMapTile(RING_R_X,RING_B_Y,FIRE_CENTER+hv);
}

static bool Map10MetaOverlapsRing(u8 x,u8 y){
   for(u8 yy=0;yy<2;yy++)
   for(u8 xx=0;xx<2;xx++){
      u8 bx,by;
      if(Map10RingSubTileBase((u8)(x+xx),(u8)(y+yy),&bx,&by)!=255)
         return true;
   }
   return false;
}
#endif

#if MAP == 12
/* Alternate gaps in the middle stripe ring, clockwise from its top edge.
   Preserve these four softblocks at setup and guarantee their useful drops. */
static inline bool RoadRingPowerupCell(u8 x,u8 y){
   u8 mx=(u8)((x-ARENA_START_X)>>1);
   u8 my=(u8)((y-ARENA_START_Y)>>1);
   return (my==2 && mx==6) || (my==4 && mx==10) ||
          (my==8 && mx==8) || (my==6 && mx==4);
}

/* ROAD CLOSED is ordinary gameplay over a visual-only authored road-line
   underlay. Soft blocks may cover lane markings; cleanup reveals the correct
   lane tile again without changing collision. */
static inline u8 Map11UnderSubTile(u8 x,u8 y){
   u8 mx=(u8)(((u8)(x-ARENA_START_X))>>1);
   u8 my=(u8)(((u8)(y-ARENA_START_Y))>>1);
   u8 q=(u8)((x&1)+((((u8)(y-ARENA_START_Y))&1)<<1));
   u8 tok=pgm_read_byte(&RoadUnderlay[(my*ARENA_W)+mx]);
   if(!tok)
      return FLOOR_START+(x&1)+((((u8)(y-ARENA_START_Y))&1)<<1);
   return (u8)(SPECIAL_START+((tok-1)<<2)+q);
}

static inline void Map11RestoreSubTile(u8 x,u8 y){
   SetTile(x,y,Map11UnderSubTile(x,y));
}

static void Map11DrawVisibleRoad(void){
   for(u8 my=0;my<ARENA_H;my++)
   for(u8 mx=0;mx<ARENA_W;mx++){
      u8 x=(u8)(ARENA_START_X+(mx<<1));
      u8 y=(u8)(ARENA_START_Y+(my<<1));
      u8 cur=GetMapTile(x,y);
      if(cur<=FLOOR_END)
         SetMapTile(x,y,Map11UnderSubTile(x,y));
   }
}
#endif

#if MAP == 13
#define STRANGE_PORTAL_FRAME_TICKS 8
#define STRANGE_PLAYER_BLINK_TICKS 24
static u8 strange_portal_frame;
static u8 strange_portal_timer;
static u8 strange_portal_lock;
static u8 strange_portal_blink[MAX_PLAYERS];

static inline u8 StrangePortalVisualBase(void){
   return (u8)(STRANGE_PORTAL0+(strange_portal_frame<<2));
}

static s8 StrangePortalIndexAt(u8 x,u8 y){
   for(u8 i=0;i<STRANGE_PORTAL_COUNT;i++){
      u8 mx=pgm_read_byte(&StrangePortalPos[(i<<1)+0]);
      u8 my=pgm_read_byte(&StrangePortalPos[(i<<1)+1]);
      if(x==(u8)(ARENA_START_X+(mx<<1)) && y==(u8)(ARENA_START_Y+(my<<1)))
         return (s8)i;
   }
   return -1;
}

static inline u8 StrangeUnderSubTile(u8 x,u8 y){
   u8 mx=(u8)(((u8)(x-ARENA_START_X))>>1);
   u8 my=(u8)(((u8)(y-ARENA_START_Y))>>1);
   u8 q=(u8)((x&1)+((((u8)(y-ARENA_START_Y))&1)<<1));
   u8 base=pgm_read_byte(&GameMaps[(my*ARENA_W)+mx]);
   if(base==STRANGE_PORTAL0)
      return (u8)(StrangePortalVisualBase()+q);
   if(base==WALL_START)
      return (u8)(WALL_START+q);
   if(base==PLAYERSTART || (base>=BLOCK_START && base<=BLOCK_END))
      return (u8)(FLOOR_START+(x&1)+((((u8)(y-ARENA_START_Y))&1)<<1));
   return (u8)(base+q);
}

static inline void StrangeRestoreSubTile(u8 x,u8 y){
   SetTile(x,y,StrangeUnderSubTile(x,y));
}
#endif

#if MAP == 14
#define CONTRAPTION_FRAME_TICKS 8
static u8 contraption_frame;
static u8 contraption_anim_count;

/* Return 1 for vertical conveyor, 2 for horizontal.  CONTRAPTION is four
   separate L-shaped quadrant belts, not two stage-spanning horizontal/vertical
   strips.  The horizontal corner cell owns each 90-degree turn. */
static inline u8 Map13ConveyorKind(u8 mx,u8 my){
   if(my==CONTRA_TOP_MY || my==CONTRA_BOTTOM_MY){
      if(mx<=CONTRA_L_MX || mx>=CONTRA_R_MX) return 2;
      return 0;
   }
   if(mx==CONTRA_L_MX || mx==CONTRA_R_MX){
      if(my<CONTRA_TOP_MY || my>CONTRA_BOTTOM_MY) return 1;
   }
   return 0;
}

static inline u8 Map13FrameForCell(u8 mx,u8 my){
   /* The canonical source animation advances visually UP for vertical belts
      and LEFT for horizontal belts.  Reverse only the DOWN/RIGHT runs so the
      pixels travel in the same direction as Map13ConveyorDir(). */
   u8 kind=Map13ConveyorKind(mx,my);
   if((kind==2 && mx>=CONTRA_R_MX) ||
      (kind==1 && my<CONTRA_TOP_MY))
      return (u8)(3-contraption_frame);
   return contraption_frame;
}

static inline u8 Map13FloorSubTile(u8 x,u8 y){
   return (u8)(FLOOR_START+(x&1)+((((u8)(y-ARENA_START_Y))&1)<<1));
}

static inline u8 Map13ConveyorSubTile(u8 x,u8 y){
   if(x>ARENA_END_X+1 || y<ARENA_START_Y || y>ARENA_END_Y+1)
      return 255;
   u8 mx=(u8)(((u8)(x-ARENA_START_X))>>1);
   u8 my=(u8)(((u8)(y-ARENA_START_Y))>>1);
   if(mx>=ARENA_W || my>=ARENA_H)
      return 255;
   u8 kind=Map13ConveyorKind(mx,my);
   if(!kind)
      return 255;
   /* The authored quadrant legs avoid permanent hard-wall cells. Keep this
      guard defensive; soft blocks are temporary covers and reveal the conveyor
      when destroyed. */
   if(pgm_read_byte(&GameMaps[(my*ARENA_W)+mx])==WALL_START)
      return 255;
   u8 frame=Map13FrameForCell(mx,my);
   if(kind==1){
      u8 base=(u8)(CONTRAPTION_V_START+(frame<<1));
      return (u8)(base+(x&1));
   }
   u8 base=(u8)(CONTRAPTION_H_START+(frame<<1));
   return (u8)(base+(((u8)(y-ARENA_START_Y))&1));
}

static inline u8 Map13UnderSubTile(u8 x,u8 y){
   u8 belt=Map13ConveyorSubTile(x,y);
   if(belt!=255)
      return belt;
   u8 mx=(u8)(((u8)(x-ARENA_START_X))>>1);
   u8 my=(u8)(((u8)(y-ARENA_START_Y))>>1);
   u8 q=(u8)((x&1)+((((u8)(y-ARENA_START_Y))&1)<<1));
   if(mx<ARENA_W && my<ARENA_H && pgm_read_byte(&GameMaps[(my*ARENA_W)+mx])==WALL_START)
      return (u8)(WALL_START+q);
   return Map13FloorSubTile(x,y);
}

static inline void Map13RestoreSubTile(u8 x,u8 y){
   SetTile(x,y,Map13UnderSubTile(x,y));
}

static void Map13DrawConveyorMeta(u8 mx,u8 my){
   u8 kind=Map13ConveyorKind(mx,my);
   if(!kind) return;
   u8 x=(u8)(ARENA_START_X+(mx<<1));
   u8 y=(u8)(ARENA_START_Y+(my<<1));
   u8 frame=Map13FrameForCell(mx,my);
   if(kind==1){
      u8 base=(u8)(CONTRAPTION_V_START+(frame<<1));
      SetTile(x+0,y+0,base+0); SetTile(x+1,y+0,base+1);
      SetTile(x+0,y+1,base+0); SetTile(x+1,y+1,base+1);
   }else{
      u8 base=(u8)(CONTRAPTION_H_START+(frame<<1));
      SetTile(x+0,y+0,base+0); SetTile(x+1,y+0,base+0);
      SetTile(x+0,y+1,base+1); SetTile(x+1,y+1,base+1);
   }
}

static bool Map13ConveyorMetaClear(u8 mx,u8 my){
   u8 kind=Map13ConveyorKind(mx,my);
   u8 x=(u8)(ARENA_START_X+(mx<<1));
   u8 y=(u8)(ARENA_START_Y+(my<<1));
   u8 a=GetMapTile(x,y),b=GetMapTile(x+1,y),c=GetMapTile(x,y+1),d=GetMapTile(x+1,y+1);
   if(kind==1){
      if(a<CONTRAPTION_V_START || a>=CONTRAPTION_V_START+8 || ((a-CONTRAPTION_V_START)&1)) return false;
      return b==(u8)(a+1) && c==a && d==b;
   }
   if(kind==2){
      if(a<CONTRAPTION_H_START || a>=CONTRAPTION_H_START+8 || ((a-CONTRAPTION_H_START)&1)) return false;
      return b==a && c==(u8)(a+1) && d==c;
   }
   return false;
}

static void Map13DrawVisibleConveyors(void){
   for(u8 my=0;my<ARENA_H;my++)
   for(u8 mx=0;mx<ARENA_W;mx++){
      if(!Map13ConveyorKind(mx,my)) continue;
      u8 x=(u8)(ARENA_START_X+(mx<<1));
      u8 y=(u8)(ARENA_START_Y+(my<<1));
      if(GetMapTile(x,y)<=FLOOR_END)
         Map13DrawConveyorMeta(mx,my);
   }
}

static bool Map13IsConveyorBomb(u8 b){
   return mb_bm[b].owner!=255 && mb_bm[b].throw_mid==CONVEYOR_BOMB_MARK &&
          !(mb_bm[b].state&(THROWN|CARRIED|EXPLODE));
}

static bool Map13ConveyorBombCoversTile(u8 tx,u8 ty){
   for(u8 b=0;b<MAX_BOMBS;b++){
      if(!Map13IsConveyorBomb(b)) continue;
      if(tx>=mb_bm[b].x && tx<=mb_bm[b].x+1 && ty>=mb_bm[b].y && ty<=mb_bm[b].y+1)
         return true;
   }
   return false;
}

static bool Map13PlayerStepHitsConveyorBomb(u8 x,u8 y,u8 dir){
   if(dir==UP){
      if(y<=ARENA_START_Y) return false;
      return Map13ConveyorBombCoversTile(x,y-1)||Map13ConveyorBombCoversTile(x+1,y-1);
   }
   if(dir==DOWN){
      if(y>=ARENA_END_Y) return false;
      return Map13ConveyorBombCoversTile(x,y+2)||Map13ConveyorBombCoversTile(x+1,y+2);
   }
   if(dir==LEFT){
      if(x<=ARENA_START_X) return false;
      return Map13ConveyorBombCoversTile(x-1,y)||Map13ConveyorBombCoversTile(x-1,y+1);
   }
   if(dir==RIGHT){
      if(x>=ARENA_END_X) return false;
      return Map13ConveyorBombCoversTile(x+2,y)||Map13ConveyorBombCoversTile(x+2,y+1);
   }
   return false;
}

static bool Map13ConveyorBombStepHitsPlayer(u8 b){
   int16_t bx=(int16_t)mb_bm[b].x<<3;
   int16_t by=(int16_t)mb_bm[b].y<<3;
   u8 dir=mb_bm[b].state&(UP|DOWN|LEFT|RIGHT);
   if(dir==UP) by-=8; else if(dir==DOWN) by+=8; else if(dir==LEFT) bx-=8; else if(dir==RIGHT) bx+=8;
   for(u8 p=0;p<MAX_PLAYERS;p++){
      if(mb_pl[p].x==255 || mb_pl[p].state==DYING || (mb_pl[p].attrb2&GHOST)) continue;
      int16_t px=(int16_t)mb_pl[p].x<<3;
      int16_t py=(int16_t)mb_pl[p].y<<3;
      if(mb_pl[p].offset && (mb_pl[p].state&MOVE)){
         u8 pd=mb_pl[p].state&(UP|DOWN|LEFT|RIGHT);
         if(pd==UP) py-=mb_pl[p].offset; else if(pd==DOWN) py+=mb_pl[p].offset;
         else if(pd==LEFT) px-=mb_pl[p].offset; else if(pd==RIGHT) px+=mb_pl[p].offset;
      }
      if(bx<px+16 && bx+16>px && by<py+16 && by+16>py) return true;
   }
   return false;
}
#endif

#if MAP == 15
#define MAP15_FALL_SLIDE_FRAMES 16U
#define MAP15_FALL_SMALL_FRAMES 8U
#define MAP15_FALL_STAR_FRAMES  8U
#define MAP15_FALL_TOTAL_FRAMES (MAP15_FALL_SLIDE_FRAMES+MAP15_FALL_SMALL_FRAMES+MAP15_FALL_STAR_FRAMES)
#define MAP15_PUNCH_FRAMES      8U
/* PASS369: after the 8-frame punch pose the puncher stays locked (standing,
   no move/bomb/punch) for another 22 frames: 30 frames = 0.5 s per punch. */
#define MAP15_PUNCH_RECOVER_FRAMES 22U

bool Map15FallActive(u8 p){ return (mb_pl[p].attrb&FALLING)!=0; }

static inline bool Map15PitTile(u8 t){
   return t>=SPECIAL_SOLID_START && t<=SPECIAL_SOLID_END;
}

/* X uses the same action button as FUNGII JUMP.  Punching is an action, not
   a conditional command: pressing X always shows the punch pose when the
   player is otherwise controllable.  A victim is knocked off only when their
   16x16 body is directly in front of the puncher (touching or overlapping by
   one 8x8 tile) and the victim's leading edge faces a cliff/hole or the arena
   boundary.  This deliberately does not require metatile alignment. */
static inline bool Map15VictimAtEdge(u8 v,u8 dir){
   u8 x=mb_pl[v].x, y=mb_pl[v].y;
   if(dir==BOT_DIR_UP){
      if(y<=ARENA_START_Y) return true;
      return Map15PitTile(GetMapTile(x,(u8)(y-1))) ||
             Map15PitTile(GetMapTile((u8)(x+1),(u8)(y-1)));
   }
   if(dir==BOT_DIR_DOWN){
      if(y>=ARENA_END_Y-1) return true;
      return Map15PitTile(GetMapTile(x,(u8)(y+2))) ||
             Map15PitTile(GetMapTile((u8)(x+1),(u8)(y+2)));
   }
   if(dir==BOT_DIR_LEFT){
      if(x<=ARENA_START_X) return true;
      return Map15PitTile(GetMapTile((u8)(x-1),y)) ||
             Map15PitTile(GetMapTile((u8)(x-1),(u8)(y+1)));
   }
   if(x>=ARENA_END_X-1) return true;
   return Map15PitTile(GetMapTile((u8)(x+2),y)) ||
          Map15PitTile(GetMapTile((u8)(x+2),(u8)(y+1)));
}

static inline bool Map15PunchTouchesVictim(u8 p,u8 v,u8 dir){
   s8 dx=(s8)mb_pl[v].x-(s8)mb_pl[p].x;
   s8 dy=(s8)mb_pl[v].y-(s8)mb_pl[p].y;
   /* A 16x16 player separated by two 8x8 cells is exactly adjacent; a
      separation of one cell means the bodies overlap by one 8x8 tile.  Allow
      the same one-tile tolerance on the perpendicular axis for corner slides. */
   if(dir==BOT_DIR_UP)    return dy<=-1 && dy>=-2 && dx>=-1 && dx<=1;
   if(dir==BOT_DIR_DOWN)  return dy>= 1 && dy<= 2 && dx>=-1 && dx<=1;
   if(dir==BOT_DIR_LEFT)  return dx<=-1 && dx>=-2 && dy>=-1 && dy<=1;
   return dx>=1 && dx<=2 && dy>=-1 && dy<=1;
}

bool Map15TryPunch(u8 p){
   if(Map15FallActive(p))
      return false;

   u8 dir=BotFacingDir(mb_pl[p].state);
   u8 face=(u8)(UP<<dir);

   /* Always animate the attempt.  Preserve MOVE/offset so a punch requested
      during an 8-pixel step resumes naturally when the short pose ends. */
   mb_pl[p].frame=0;
   mb_pl[p].ftime=0;
   mb_pl[p].anim=3;
   mb_pl[p].anim_timer=MAP15_PUNCH_FRAMES+MAP15_PUNCH_RECOVER_FRAMES;

   for(u8 v=0;v<MAX_PLAYERS;v++){
      if(v==p || mb_pl[v].x==255 || mb_pl[v].state==DYING ||
         (mb_pl[v].attrb2&GHOST) || Map15FallActive(v))
         continue;
      if(!Map15PunchTouchesVictim(p,v,dir) || !Map15VictimAtEdge(v,dir))
         continue;

      mb_pl[v].attrb|=FALLING;
      mb_pl[v].state=face;
      mb_pl[v].offset=0;
      mb_pl[v].frame=0;
      mb_pl[v].ftime=p; /* killer id while FALLING owns player_ftime */
      mb_pl[v].anim=0;
      mb_pl[v].anim_timer=0;
      break;
   }
   return true;
}

static void Map15FallTick(u8 p){
   if(++mb_pl[p].frame < MAP15_FALL_TOTAL_FRAMES)
      return;
   u8 killer=mb_pl[p].ftime;
   mb_pl[p].attrb&=(u8)~FALLING;
   KillPlayer(p);
   mb_pl[p].wait=killer;
}

/* CLIFF PUNCH: round hard-rock metatiles can be shoved one 16x16 cell by
   an explosion.  During EXPLODE, bomb_throw_mid is no longer needed for the
   throw arc, so MAP14 reuses that byte as the four-direction push mask. */

static bool Map14RockDestinationOpen(u8 x,u8 y){
   if(x>ARENA_END_X || y>ARENA_END_Y)
      return false;

   if(GetMapTile(x,y)>FLOOR_END || GetMapTile(x+1,y)>FLOOR_END ||
      GetMapTile(x,y+1)>FLOOR_END || GetMapTile(x+1,y+1)>FLOOR_END)
      return false;

   for(u8 p=0;p<MAX_PLAYERS;p++){
      if(mb_pl[p].x==255 || mb_pl[p].state==DYING)
         continue;
      if(mb_pl[p].x < x+2 && mb_pl[p].x+2 > x &&
         mb_pl[p].y < y+2 && mb_pl[p].y+2 > y)
         return false;
   }

   for(u8 q=0;q<MAX_BOMBS;q++){
      if(mb_bm[q].owner==255 || (mb_bm[q].state&CARRIED))
         continue;
      if(mb_bm[q].x < x+2 && mb_bm[q].x+2 > x &&
         mb_bm[q].y < y+2 && mb_bm[q].y+2 > y)
         return false;
   }
   return true;
}

static void Map14TryPushRock(u8 x,u8 y,u8 dir){
   u8 nx=x,ny=y;
   if(dir==UP){
      if(y<ARENA_START_Y+2) return;
      ny=(u8)(y-2);
   }else if(dir==DOWN){
      if(y>ARENA_END_Y-2) return;
      ny=(u8)(y+2);
   }else if(dir==LEFT){
      if(x<ARENA_START_X+2) return;
      nx=(u8)(x-2);
   }else{
      if(x>ARENA_END_X-2) return;
      nx=(u8)(x+2);
   }

   if(!Map14RockDestinationOpen(nx,ny))
      return;

   SetMapTile(x,y,FLOOR_START);
   SetMapTile(nx,ny,WALL_START);
}
#endif

#if MAP == 1
/* Shared timing keeps conveyor-carried bombs locked to the two-frame belt
   animation without adding any state beyond the two statics LevelSpecial()
   already used. */
static u8 conveyor_anim_count=30;
static bool conveyor_anim_phase;
#endif

void SetTileSet(){
   SetTileTable(MapTiles);
}

void SetRoundTimeBits(u8 t){//bottom3 bits
   gameoptions &= (u8)~0b00000111;
   gameoptions |= (t&0b00000111);
}

u8 GetRoundTimeBits(){
   return gameoptions & 0b00000111;
}



void SetNumRoundBits(u8 t){
   gameoptions &= (u8)~0b00011000;
   gameoptions |= ((t&0b00000011)<<3);
}

u8 GetNumRoundBits(){
   return (gameoptions & 0b00011000)>>3;
}

void SetPlayerRange(u8 p, u8 t){
   mb_pl[p].attrb |= (t-3);
}

u8 GetPlayerRange(u8 p){
   if(gamestate & MAXFIRE)//level has max fire
      return 13;
   return (mb_pl[p].attrb & 0b00000111)+3;
}

void SetScore(u8 p, u8 s){//0-3
   u8 shift = p<<1;

   score &= (u8)~(3<<shift);
   score |= (s&3)<<shift;
}

u8 GetScore(u8 p){
   return (score>>(p<<1))&3;
}

u8 GetSlot(u8 p){
   return (playerslots>>(p<<1))&3;
}

u8 player_speed(u8 p){
   return mb_pl[p].attrb2 & PLAYER_SPEED_MASK;
}

void SetNumRounds(u8 t){
	SetNumRoundBits(t);
}

u8 GetNumRounds(){
   u8 t = GetNumRoundBits();

   if(!t)
      t = 1;

   return t;
}

u8 FindBomb(u8 x, u8 y, u8 t){//find a bomb, given a tile fragment of it. used in MovePlayer()
   t -= BOMB_START;
   t %= 4;

   if(t == 3){//bottom right corner
      x--;
	  y--;
   }
   else if(t == 2)//bottom left corner
      y--;
   else if(t == 1)//top right corner
      x--;

   for(u8 i=0;i<MAX_BOMBS;i++){
      if(mb_bm[i].owner == 255)
	     continue;
      
	  if(mb_bm[i].x == x && mb_bm[i].y == y)
	     return i;//found it
   }

   return 255;
}

u8 BombPiece(u8 t){
   t -= BOMB_START;
   t %= 3;
   return t;
}

#if MAP == 4
#endif

#if MAP == 20
/* Keep the immutable MAP20 underlay restore even while the cart gimmick is
   temporarily compiled out.  Tracks/portals remain ordinary static tiles. */
static inline void Map20RestoreSubTile(u8 x,u8 y);
#if MYSTERY_CART_GIMMICK
static void MysteryReset(void);
#endif
#endif

void ZeroState(){
#if MAP == 17
   nonstop_slide_mask=0;
   for(u8 p=0;p<MAX_PLAYERS;p++) nonstop_tunnel_state[p]=0;
#endif
   BotResetAll();
   for(u8 i=0;i<MAX_PLAYERS;i++){
      mb_pl[i].x = 255;
	  mb_pl[i].y = 255;
	  mb_pl[i].wait =
	  mb_pl[i].offset =
	  mb_pl[i].state = 
	  mb_pl[i].attrb =
	  mb_pl[i].attrb2 =
	  mb_pl[i].frame =
	  mb_pl[i].ftime =
      mb_pl[i].anim =
      mb_pl[i].anim_timer =
	  0;

   mb_pl[i].attrb2 = 1;//base speed
   }

   for(u8 i=0;i<MAX_BOMBS;i++){
      mb_bm[i].x =
	  mb_bm[i].y =
	  mb_bm[i].offset =
	  mb_bm[i].state =
	  mb_bm[i].timer =
	  0;
      mb_bm[i].throw_mid = 0;

	  mb_bm[i].owner = 255;
   }
#if MAP == 1
   conveyor_anim_count=30;
   conveyor_anim_phase=false;
#elif MAP == 2
   igloo_overlay_active=false;
   ram_tiles_reserved=0;
   ice_on=0;
   ice_was_on=0;
   ice_cracked=0;
   ice_broken=0;
#elif MAP == 5
   sandman_overlay_active=false;
   sandman_frame=0;
   sandman_x=SANDMAN_START_X;
   sandman_y=SANDMAN_START_Y;
   sandman_phase=SANDMAN_PHASE_IDLE;
   sandman_timer=SANDMAN_IDLE_FRAMES;
   sandman_dir=SANDMAN_DIR_UP;
   sand_portal_lock=0;
   sand_portal_frame=0;
   sand_portal_anim_timer=MAP4_PORTAL_FRAME_TICKS;
   ram_tiles_reserved=0;
   ram_tiles_limit=RAM_TILES_COUNT;
   for(u8 i=0;i<MAX_PLAYERS;i++){
      sand_portal_state[i]=MAP4_PORTAL_PHASE_NONE;
      sand_portal_timer_p[i]=0;
   }
#elif MAP == 7 || MAP == 3
#if MAP == 3
   NinjaTrampReset();
#endif
   trapdoor_lock=0;
   for(u8 i=0;i<MAP6_TRAP_COUNT;i++)
      trapdoor_frame[i]=MAP6_TRAP_FRAME_CLOSED;
   for(u8 i=0;i<MAX_PLAYERS;i++){
      trapdoor_phase[i]=MAP6_TRAP_PHASE_NONE;
      trapdoor_timer[i]=0;
      trapdoor_src[i]=255;
      trapdoor_dst[i]=255;
   }
#elif MAP == 8
   Map8HopReset();
#elif MAP == 6 || MAP == 10
   for(u8 i=0;i<MAP5_SEESAW_COUNT;i++)
      seesaw_frame[i]=0;
#if MAP == 10
   clank_wall_frame=0;
   clank_wall_timer=16;
#endif
#elif MAP == 11
   ring_fire_timer=0;
   ram_tiles_reserved=0; /* all 36 tiles available during gameplay */
#elif MAP == 13
   strange_portal_frame=0;
   strange_portal_timer=STRANGE_PORTAL_FRAME_TICKS;
   strange_portal_lock=0;
   for(u8 i=0;i<MAX_PLAYERS;i++)
      strange_portal_blink[i]=0;
#elif MAP == 14
   contraption_frame=0;
   contraption_anim_count=CONTRAPTION_FRAME_TICKS;
#elif MAP == 21
   decked_anim_phase=0;
   decked_anim_count=DECK_ANIM_TICKS;
#elif MAP == 23
   choc_warp_frame=0;
   choc_warp_timer=CHOC_WARP_FRAME_TICKS;
   choc_warp_lock=0;
#elif MAP == 26
   ancient_trap_lock=0;
   for(u8 i=0;i<ANCIENT_TRAP_COUNT;i++)
      ancient_trap_frame[i]=ANCIENT_TRAP_FRAME_CLOSED;
   for(u8 i=0;i<MAX_PLAYERS;i++){
      ancient_trap_phase[i]=ANCIENT_TRAP_PHASE_NONE;
      ancient_trap_timer[i]=0;
      ancient_trap_src[i]=255;
      ancient_trap_dst[i]=255;
   }
#elif MAP == 28
   pyramid_rain_wait=(u16)(30U*SEC);
   pyramid_rain_active=0;
   pyramid_rain_mx=0;
   pyramid_rain_my=0;
   pyramid_rain_y=0;
#endif
}

void LoadLevel(){
   WaitVsync(1);
   ZeroState();

   for(u8 y=ARENA_START_Y;y<=ARENA_END_Y;y+=2)//floor fill
   for(u8 x=ARENA_START_X;x<=ARENA_END_X;x+=2)
      SetMapTile(x,y,FLOOR_START);

   u8 t;
   u8 playercount=0;
   roundtime = (GetRoundTimeBits())*(60*SEC);
   
   numplayers = 0;
#ifdef MEGABOMBER_COPROC
   u8 cp_rules = MbCoprocGetRules();
   if((cp_rules & MB_RULE_SUDDEN) && roundtime > (45*SEC))
      roundtime = (45*SEC);
   mb_stat_rd[0] = mb_stat_rd[1] = mb_stat_rd[2] = 0u;
   mb_stat_local_p = 255u;
#endif
   for(u8 i=0;i<MAX_PLAYERS;i++){
      u8 slot = GetSlot(i);

      if(slot == 2)//off
         continue;

      if(slot == 1) bot_mask |= (u8)(1u<<numplayers);
      if((gameoptions & USETEAM) && (playerteams & (1<<i)))
         mb_pl[numplayers].attrb |= TEAM2;
#if START_WITH_THROW
      mb_pl[numplayers].attrb |= GLOVE;
#endif
#ifdef MEGABOMBER_COPROC
      if(cp_rules & MB_RULE_MAXPOWER){
         mb_pl[numplayers].attrb |= (u8)(GLOVE|BOOT|0x07u);
         mb_pl[numplayers].attrb2 = (u8)((mb_pl[numplayers].attrb2 & ~PLAYER_BOMB_MASK) |
                                         (PLAYER_BOMB_BONUS_MAX<<PLAYER_BOMB_SHIFT));
      }else if(cp_rules & MB_RULE_GOLDEN){
         mb_pl[numplayers].attrb |= (u8)(BOOT|1u);
         mb_pl[numplayers].attrb2 += (u8)(1u + (1u<<PLAYER_BOMB_SHIFT));
      }
      if(!MbReplayPlaying() && mb_stat_local_p == 255u &&
         (uzenet_active ? (uzenet_local_mask & (1u<<i)) : (slot == 0u)))
         mb_stat_local_p = numplayers;
#endif
      numplayers++;
   }
#if MAP == 12
   /* ROAD CLOSED is the speed arena: everyone starts at maximum movement
      speed, so speed pickups would be redundant. */
   for(u8 i=0;i<numplayers;i++)
      mb_pl[i].attrb2=(u8)((mb_pl[i].attrb2&~PLAYER_SPEED_MASK)|PLAYER_SPEED_MAX);
#endif
#if MAP == 21
   /* DECKED OUT begins fully powered: max fire, max bombs, throw and kick.
      There are no soft blocks, so no pickup progression is required. */
   for(u8 i=0;i<numplayers;i++){
      mb_pl[i].attrb|=(u8)(GLOVE|BOOT|0x07);
      mb_pl[i].attrb2=(u8)((mb_pl[i].attrb2&~PLAYER_BOMB_MASK)|(PLAYER_BOMB_BONUS_MAX<<PLAYER_BOMB_SHIFT));
   }
#endif
#if MAP == 22
   /* CURVEBOMB is built around kicked bombs, so kick is a stage rule rather
      than progression: every human/CPU player begins the round with BOOT. */
   for(u8 i=0;i<numplayers;i++)
      mb_pl[i].attrb|=BOOT;
#endif
   
   block_z = 255;
   block_time = 0;
   if(prand() > 128){//start in upper left
      block_dir = UP|MOVE;
	  block_x = 0;
	  block_y = 1;
	  block_minx = 0;
	  block_miny = 0;
      block_maxx = ARENA_W-1;
      block_maxy = ARENA_H-1;
   }
   else{//start in lower right
      block_dir = DOWN|MOVE;
	  block_x = ARENA_W-1;
	  block_y = ARENA_H-2;
	  block_minx = 0;
	  block_miny = 0;
	  block_maxx = ARENA_W-1;
	  block_maxy = ARENA_H-1;
   }


   int moff = 0;//ARENA_CELLS*level;
   //Draw the actual level data.
   for(u8 y=0;y<ARENA_H;y++)
   for(u8 x=0;x<ARENA_W;x++){
      t = pgm_read_byte(&GameMaps[moff++]);
#if MAP == 4
      if(t==BH || t==BV)
         t=BLOCK_START;
#elif MAP == 20 && MYSTERY_CART_GIMMICK
      if(t==MYSTERY_PORTAL0)
         t=FLOOR_START;
#elif MAP == 24
      if(PipePanicIsToken(t)){
         PipePanicDrawToken((u8)((x<<1)+ARENA_START_X),
                            (u8)((y<<1)+ARENA_START_Y),t);
         continue;
      }
#endif
	  
      if(t == PLAYERSTART){
	     if(playercount < numplayers){
            mb_pl[playercount].x = (x*2)+ARENA_START_X;
		    mb_pl[playercount].y = (y*2)+ARENA_START_Y;
			mb_pl[playercount].state = DOWN;
		    playercount++;
		 }
		 t = FLOOR_START;
	  }
#if MAP == 25
      if(t==WALL_START){
         Map25DrawRockCell(x,y);
         continue;
      }
#elif MAP == 28
      if(t==WALL_START){
         Map28DrawWallCell(x,y);
         continue;
      }
#endif
//if(t != WALL_START)
//t = FLOOR_START;
	  SetMapTile((x*2)+ARENA_START_X,(y*2)+ARENA_START_Y,t);

   }


   for(u8 i=0;i<MAX_BOMBS;i++){
      mb_bm[i].owner = 255;
      mb_bm[i].offset = 0;
	  mb_bm[i].state = 0;
   }

#if MAP == 1
   /* FACTORY FLOOR is an exposed closed loop, not an underlay hidden beneath
      soft blocks.  Clear the map-authored blocks on the belt before the
      normal random block-removal pass so those 24 removals are not wasted on
      cells the conveyor must open anyway. */
   for(u8 x=CONV_L;x<=CONV_R;x+=2){
      SetMapTile(x,CONV_T,SPECIAL_START+8);
      SetMapTile(x,CONV_B,SPECIAL_START+8);
   }
   for(u8 y=CONV_T+2;y<=CONV_B-2;y+=2){
      SetMapTile(CONV_L,y,SPECIAL_START);
      SetMapTile(CONV_R,y,SPECIAL_START);
   }
#elif MAP == 2
   /* Reserve both 3x3 structure footprints before random soft-block removal. */
   for(u8 g=0;g<MAP12_IGLOO_COUNT;g++)
   for(u8 my=0;my<3;my++)
   for(u8 mx=0;mx<3;mx++)
      SetMapTile(Map12IglooLogicX(g)+(mx<<1),
                 Map12IglooLogicY(g)+(my<<1),FLOOR_START);
#elif MAP == 27
   /* SOUTH POLE owns both complete 3x4 igloo footprints. Clearing them before
      random openings guarantees the full non-solid top row and all walk-through
      O cells are free of soft blocks. */
   for(u8 g=0;g<MAP27_IGLOO_COUNT;g++){
      u8 bx=Map27IglooDrawX(g), by=Map27IglooDrawY(g);
      for(u8 my=0;my<4;my++)
      for(u8 mx=0;mx<3;mx++)
         SetMapTile((u8)(bx+(mx<<1)),(u8)(by+(my<<1)),FLOOR_START);
   }
#elif MAP == 6
   /* SEESAW mechanisms occupy three gameplay cells each and must start clear.
      Keep this explicit even though the authored map also marks these cells as
      floor: it prevents any future map-layout edit from leaving a soft block
      under an end or pivot before the seesaw overlay is drawn. */
   for(u8 g=0;g<MAP5_SEESAW_COUNT;g++){
      u8 sx=Map5SeeSawStartX(g);
      u8 sy=Map5SeeSawStartY(g);
      SetMapTile(sx,   sy,FLOOR_START);
      SetMapTile(sx+2,sy,FLOOR_START);
      SetMapTile(sx+4,sy,FLOOR_START);
   }
#endif

   /* Stage construction has one ordering rule: GameMaps[] is the maximum
      softblock template; deterministic gimmick/spawn safety carve-outs happen
      first; only then do we randomly remove softblocks.  Trap destinations
      therefore reserve one guaranteed escape before random openings rather
      than performing a second ad-hoc clearing pass afterwards. */
#if MAP == 7 || MAP == 3
   for(u8 i=0;i<MAP6_TRAP_COUNT;i++)
      Map6TrapEnsureEscape(i);
#elif MAP == 26
   for(u8 i=0;i<ANCIENT_TRAP_COUNT;i++)
      AncientTrapEnsureEscape(i);
#endif

   WaitVsync(1);

#ifndef RANDOM_OPENINGS
#define RANDOM_OPENINGS 24
#endif
#if RANDOM_OPENINGS > 0
   /* Random opening count is stage data.  Most arenas use 24; specialized
      layouts override RANDOM_OPENINGS in their map.inc, while a deliberately
      no-softblock stage may set it to zero. */
   u8 rx,ry,count=0;
   for(u8 i=0;i<RANDOM_OPENINGS;i++){
      while(GetMapTile((rx = (((prand()%ARENA_W)*2)+ARENA_START_X)),
                       (ry = (((prand()%ARENA_H)*2)+ARENA_START_Y))) != BLOCK_START
#if MAP == 12
            || RoadRingPowerupCell(rx,ry)
#endif
      ){
         if(++count > 254){
            count = 0;
            WaitVsync(1);
         }
      }
      RestoreMapTile(rx,ry);
   }
#endif

#if MAP == 4
   MinecartReset();
#elif MAP == 20 && MYSTERY_CART_GIMMICK
   MysteryReset();
#elif MAP == 2
   /* Install both 6x6 visual shells immediately. Opaque fragments use the
      cache for their logical floor state; X collision is coordinate-based and
      therefore cannot be lost when a visual tile is repaired. */
   for(u8 g=0;g<MAP12_IGLOO_COUNT;g++)
   for(u8 iy=0;iy<6;iy++)
   for(u8 ix=0;ix<6;ix++){
      u8 sx=Map12IglooDrawX(g)+ix;
      u8 sy=Map12IglooDrawY(g)+iy;
      t=pgm_read_byte(&IglooMap[(iy*6)+ix]);
      u8 oi=Map12OpaqueIndexAt(sx,sy);
      if(oi<MAP12_IGLOO_UNDER_COUNT)
         igloo_under[oi]=Map12FloorSubTile(sx,sy);
      SetTile(sx,sy,t);
   }
   igloo_overlay_active=true;
#elif MAP == 27
   /* Install the complete BG image. The keyed FG is reapplied only to RAM
      tiles touched by sprites or temporary bomb/fire/powerup art. */
   for(u8 g=0;g<MAP27_IGLOO_COUNT;g++)
   for(u8 iy=0;iy<MAP27_IGLOO_H;iy++)
   for(u8 ix=0;ix<MAP27_IGLOO_W;ix++){
      u8 local=(u8)(iy*MAP27_IGLOO_W+ix);
      SetTile((u8)(Map27IglooDrawX(g)+ix),(u8)(Map27IglooDrawY(g)+iy),
              pgm_read_byte(&SouthIglooVisualMap[local]));
   }
#elif MAP == 5
   /* The three authored portal frames are ordinary flash-backed background
      tiles, so MAP5 no longer reserves any ram_tiles for portal art. */
   Map4PortalInstall();
   /* Initial Sand Man draw is a map overlay, not a 36-component metasprite. */
   Map4SandManPlace(SANDMAN_START_X,SANDMAN_START_Y,0);
#elif MAP == 6 || MAP == 10
   /* The SeeSaw graphic is a mapped terrain overlay. Dynamic gameplay tiles
      may cover it; cleanup restores the mapped gimmick tile by coordinate. */
   for(u8 i=0;i<MAP5_SEESAW_COUNT;i++)
      Map5SeeSawDrawFrame(i,0);
#if MAP == 10
   Map9AnimateWalls(0);
#endif
#elif MAP == 11
   Map10DrawRingStatic();
#elif MAP == 12
   Map11DrawVisibleRoad();
   /* PASS369: a ring of extra-bomb powerups on the innermost lane loop (the
      eight metatiles around the centre hard block, x 6..8 / y 4..6).  They
      replace any soft block left there; collecting one restores the lane. */
   for(u8 my=4;my<=6;my++)
   for(u8 mx=6;mx<=8;mx++){
      if(mx==7 && my==5)
         continue;
      SetMapTile((u8)(ARENA_START_X+(mx<<1)),(u8)(ARENA_START_Y+(my<<1)),POWERUP_START+8);
   }
#elif MAP == 14
   Map13DrawVisibleConveyors();
#elif MAP == 16
   Map15Init();
#elif MAP == 18
   Map17Init();
#elif MAP == 19
   Map18Init();
#endif

   for(u8 i=0;i<MAX_PLAYERS;i++)
      SetPlayerRange(i,3);
   
}



u8 player_max_bombs(u8 p){
	return (u8)(((mb_pl[p].attrb2&PLAYER_BOMB_MASK)>>PLAYER_BOMB_SHIFT)+1);
}

u8 player_bombs_out(u8 p){
   u8 b = 0;
   for(u8 i=0;i<MAX_BOMBS;i++)
      if(mb_bm[i].owner == p)
	     b++;

   return b;
}

// Raw upgrade counts ignore temporary max-fire effects.
// Used when dropping a killed player's actual collected items.
u8 player_raw_speed(u8 p){
   return mb_pl[p].attrb2 & PLAYER_SPEED_MASK;
}

u8 player_raw_range_bonus(u8 p){
   return mb_pl[p].attrb & 0b00000111;
}

u8 player_raw_bomb_bonus(u8 p){
   return (mb_pl[p].attrb2 & PLAYER_BOMB_MASK)>>PLAYER_BOMB_SHIFT;
}

static inline bool IsWall(u8 t){
   if(t >= WALL_START && t <= WALL_END)
      return true;
#if MAP == 10
   if(t >= CLANK_WALL_B_START && t <= CLANK_WALL_B_START+3)
      return true;
#elif MAP == 13
   if(t >= STRANGE_WALL1 && t <= STRANGE_WALL3+3)
      return true;
#endif
   return false;
}

#if MAP == 4
static inline bool IsCartTile(u8 t){
   return t >= CT && t <= CT+3;
}
#endif

bool IsSolid(u8 t){
   if(t < 4)
      return false;

#if MAP == 4
   if(IsCartTile(t))
      return true;
#endif
   if((t >= BLOCK_START && t <= BLOCK_END) || IsWall(t) || (t >= BOMB_START && t <= BOMB_END)
#if MAP != 1
      || (t >= SPECIAL_SOLID_START && t <= SPECIAL_SOLID_END)
#endif
      )
      return true;
   
   return false;
}

bool IsSolidEx(u8 x, u8 y){//extended to check against players and moving bombs, not just tiles
   if(IsSolid(GetMapTile(x,y)))
      return true;

   for(u8 i=0;i<MAX_PLAYERS;i++){
      if(mb_pl[i].attrb2 & GHOST)
	     continue;
      
	  //...TODO
   }
     
   return false;
}

bool IsSolidForFire(u8 t){
   if(t < 4)
      return false;

#if MAP == 4
   if(IsCartTile(t))
      return true;
#endif
   if((t >= BLOCK_START && t <= BLOCK_END) || IsWall(t)
#if MAP != 1
      || (t >= SPECIAL_SOLID_START && t <= SPECIAL_SOLID_END)
#endif
      )
      return true;
   
   return false;
}



bool IsSemiSolid(u8 t){
   if(t > 3 && t < 8)
      return true;

   return false;
}

bool IsFire(u8 t){
   if(t >= FIRE_START && t <= FIRE_END)
      return true;
   return false;
}

bool IsHorizontalFire(u8 t){
   if(t < FIRE_START || t > FIRE_END)
      return false;
   t -= FIRE_START;
   t %= 28;
   if(t > 3 && t < 8)
      return true;
   if(t > 19 && t < 28)
      return true;
   return false;
}

bool IsVerticalFire(u8 t){
   if(t < FIRE_START || t > FIRE_END)
      return false;
   t -= FIRE_START;
   t %= 28;
   if(t < 4)
      return true;
   if(t > 11 && t < 20)
      return true;
   return false;
}

bool IsCenterFire(u8 t){
   if(t < FIRE_START || t > FIRE_END)
      return false;
   t -= FIRE_START;
   t %= 28;
   if(t > 7 && t < 12)
      return true;
   
   return false;
}

bool IsTipFire(u8 t){
   if(t < FIRE_START || t > FIRE_END)
      return false;
   t -= FIRE_START;
   t %= 28;
   if(t > 11)// && t < 28
      return true;
   return false;
}

bool IsBomb(u8 t){
   if(t >= BOMB_START && t <= BOMB_END)
      return true;
   return false;
}

static inline bool IsBombFace(u8 t,u8 dir){
   /* Bomb animation frames are four 8x8 subtiles in TL,TR,BL,BR order.
      BOT_DIR_* pairs U/D and L/R, so one bit selects the approached face. */
   if(t < BOMB_START || t > BOMB_END) return false;
   t=(u8)((t-BOMB_START)&3);
   if(dir&2) return (t&1)==(dir&1);       /* left/right column */
   return (t>>1)==(dir&1);                /* up/down row */
}

inline bool IsBlock(u8 t){
   if(t >= BLOCK_START && t <= BLOCK_END)
      return true;
   return false;
}

#if MAP == 4
static u8 Map3UnderTile(u8 x,u8 y){
   /* GameMaps[] is also the immutable underlay description.  Only the four
      covered straight cells need special BH/BV tokens. */
   u8 t=pgm_read_byte(&GameMaps[(((u8)(y-ARENA_START_Y)>>1)*ARENA_W)+
                                ((u8)(x-ARENA_START_X)>>1)]);
   if(t==BH) return H;
   if(t==BV) return V;
   if(t>=V && t<=C3) return t;
   if(t==C0) return C0;
   return FLOOR_START;
}
#endif

#if MAP == 1
/* Return the frame-0 conveyor tile under one physical 8x8 map tile.  The
   loop itself is exposed at LoadLevel(); this immutable underlay is used when
   temporary overlays such as bombs and fire are removed. */
static u8 Map0ConveyorSubTile(u8 x,u8 y){
   u8 bx,by,base;
   if((y==CONV_T || y==CONV_T+1) && x>=CONV_L && x<=CONV_R+1){
      bx=x&0xfe; by=CONV_T; base=SPECIAL_START+8;
   }else if((y==CONV_B || y==CONV_B+1) && x>=CONV_L && x<=CONV_R+1){
      bx=x&0xfe; by=CONV_B; base=SPECIAL_START+8;
   }else if((x==CONV_L || x==CONV_L+1) && y>=CONV_T+2 && y<CONV_B){
      bx=CONV_L; by=(u8)(CONV_T+2+((((u8)(y-(CONV_T+2)))>>1)<<1)); base=SPECIAL_START;
   }else if((x==CONV_R || x==CONV_R+1) && y>=CONV_T+2 && y<CONV_B){
      bx=CONV_R; by=(u8)(CONV_T+2+((((u8)(y-(CONV_T+2)))>>1)<<1)); base=SPECIAL_START;
   }else return 255;
   return base+(u8)(x-bx)+((u8)(y-by)<<1);
}

/* Restore one physical 8x8 tile from the immutable Map 0 underlay.  Fire and
   conveyor bombs may sit at odd tile coordinates, so restoring a whole 2x2
   metatile from only its top-left coordinate is not sufficient. */
static void Map0RestoreSubTile(u8 x,u8 y){
   u8 under=Map0ConveyorSubTile(x,y);
   if(under==255)
      under=FLOOR_START+(x&1)+((((u8)(y-ARENA_START_Y))&1)<<1);
   SetTile(x,y,under);
}

/* LevelSpecial() runs after Render(), so it must not redraw a 2x2 conveyor
   metatile when a bomb/fire/powerup overlaps even one of its four subtiles.
   Accept either animation frame (or a temporary mixture of them left by a
   trailing-edge restore); LevelSpecial() will normalize it to the current frame. */
static bool Map0ConveyorMetaClear(u8 x,u8 y,u8 base){
   u8 lo=SPECIAL_START+base;
   u8 hi=lo+7;
   u8 t=GetMapTile(x,y);
   if(t<lo || t>hi) return false;
   t=GetMapTile(x+1,y);
   if(t<lo || t>hi) return false;
   t=GetMapTile(x,y+1);
   if(t<lo || t>hi) return false;
   t=GetMapTile(x+1,y+1);
   return t>=lo && t<=hi;
}

static bool Map0IsConveyorBomb(u8 b){
   return mb_bm[b].owner!=255 && mb_bm[b].throw_mid==CONVEYOR_BOMB_MARK &&
          !(mb_bm[b].state & (THROWN|CARRIED|EXPLODE));
}

static bool Map0ConveyorBombCoversTile(u8 tx,u8 ty){
   for(u8 b=0;b<MAX_BOMBS;b++){
      if(!Map0IsConveyorBomb(b))
         continue;
      if(tx>=mb_bm[b].x && tx<=mb_bm[b].x+1 &&
         ty>=mb_bm[b].y && ty<=mb_bm[b].y+1)
         return true;
   }
   return false;
}

/* The stock bomb-face tests intentionally allow a bomber to finish stepping
   off a bomb it just placed. Conveyor bombs are different: they are external
   moving obstacles and must block a player approaching from any side. */
static bool Map0PlayerStepHitsConveyorBomb(u8 x,u8 y,u8 dir){
   if(dir==UP){
      if(y<=ARENA_START_Y) return false;
      return Map0ConveyorBombCoversTile(x,y-1) || Map0ConveyorBombCoversTile(x+1,y-1);
   }
   if(dir==DOWN){
      if(y>=ARENA_END_Y) return false;
      return Map0ConveyorBombCoversTile(x,y+2) || Map0ConveyorBombCoversTile(x+1,y+2);
   }
   if(dir==LEFT){
      if(x<=ARENA_START_X) return false;
      return Map0ConveyorBombCoversTile(x-1,y) || Map0ConveyorBombCoversTile(x-1,y+1);
   }
   if(dir==RIGHT){
      if(x>=ARENA_END_X) return false;
      return Map0ConveyorBombCoversTile(x+2,y) || Map0ConveyorBombCoversTile(x+2,y+1);
   }
   return false;
}

/* Conveyor motion is a passive one-tile transfer, not a kicked-bomb attack.
   Before the 8-pixel transfer, test the destination against each player's
   actual interpolated 16x16 position. If occupied, leave the bomb on the belt
   and retry on the next conveyor animation tick; never stun the player. */
static bool Map0ConveyorBombStepHitsPlayer(u8 b){
   int16_t bx=(int16_t)mb_bm[b].x<<3;
   int16_t by=(int16_t)mb_bm[b].y<<3;
   u8 dir=mb_bm[b].state&(UP|DOWN|LEFT|RIGHT);
   if(dir==UP) by-=8;
   else if(dir==DOWN) by+=8;
   else if(dir==LEFT) bx-=8;
   else if(dir==RIGHT) bx+=8;

   for(u8 p=0;p<MAX_PLAYERS;p++){
      if(mb_pl[p].x==255 || mb_pl[p].state==DYING || (mb_pl[p].attrb2&GHOST))
         continue;

      int16_t px=(int16_t)mb_pl[p].x<<3;
      int16_t py=(int16_t)mb_pl[p].y<<3;
      if(mb_pl[p].offset && (mb_pl[p].state&MOVE)){
         u8 pdir=mb_pl[p].state&(UP|DOWN|LEFT|RIGHT);
         if(pdir==UP) py-=mb_pl[p].offset;
         else if(pdir==DOWN) py+=mb_pl[p].offset;
         else if(pdir==LEFT) px-=mb_pl[p].offset;
         else if(pdir==RIGHT) px+=mb_pl[p].offset;
      }

      if(bx<px+16 && bx+16>px && by<py+16 && by+16>py)
         return true;
   }
   return false;
}
#endif

void RestoreMapTile(u8 x, u8 y){
#if MAP == 4
   if(IsCartTile(GetMapTile(x,y))) return;
   SetMapTile(x,y,Map3UnderTile(x,y));
#elif MAP == 1
   /* Explosions can be centered on every 8-pixel conveyor position, including
      odd x/y coordinates. Restore all four physical subtiles independently so
      fire always reveals the belt rather than a generic floor metatile. */
   Map0RestoreSubTile(x+0,y+0);
   Map0RestoreSubTile(x+1,y+0);
   Map0RestoreSubTile(x+0,y+1);
   Map0RestoreSubTile(x+1,y+1);
#elif MAP == 2
   Map12RestoreSubTile(x+0,y+0);
   Map12RestoreSubTile(x+1,y+0);
   Map12RestoreSubTile(x+0,y+1);
   Map12RestoreSubTile(x+1,y+1);
#elif MAP == 5
   Map4RestoreSubTile(x+0,y+0);
   Map4RestoreSubTile(x+1,y+0);
   Map4RestoreSubTile(x+0,y+1);
   Map4RestoreSubTile(x+1,y+1);
#elif MAP == 7 || MAP == 3
   SetTile(x+0,y+0,Map6TrapUnderSubTile(x+0,y+0));
   SetTile(x+1,y+0,Map6TrapUnderSubTile(x+1,y+0));
   SetTile(x+0,y+1,Map6TrapUnderSubTile(x+0,y+1));
   SetTile(x+1,y+1,Map6TrapUnderSubTile(x+1,y+1));
#elif MAP == 6 || MAP == 10
   Map5RestoreSubTile(x+0,y+0);
   Map5RestoreSubTile(x+1,y+0);
   Map5RestoreSubTile(x+0,y+1);
   Map5RestoreSubTile(x+1,y+1);
#elif MAP == 9
   Map8RestoreSubTile(x+0,y+0);
   Map8RestoreSubTile(x+1,y+0);
   Map8RestoreSubTile(x+0,y+1);
   Map8RestoreSubTile(x+1,y+1);
#elif MAP == 11
   Map10RestoreSubTile(x+0,y+0);
   Map10RestoreSubTile(x+1,y+0);
   Map10RestoreSubTile(x+0,y+1);
   Map10RestoreSubTile(x+1,y+1);
#elif MAP == 12
   Map11RestoreSubTile(x+0,y+0);
   Map11RestoreSubTile(x+1,y+0);
   Map11RestoreSubTile(x+0,y+1);
   Map11RestoreSubTile(x+1,y+1);
#elif MAP == 13
   StrangeRestoreSubTile(x+0,y+0);
   StrangeRestoreSubTile(x+1,y+0);
   StrangeRestoreSubTile(x+0,y+1);
   StrangeRestoreSubTile(x+1,y+1);
#elif MAP == 14
   Map13RestoreSubTile(x+0,y+0);
   Map13RestoreSubTile(x+1,y+0);
   Map13RestoreSubTile(x+0,y+1);
   Map13RestoreSubTile(x+1,y+1);
#elif MAP == 17
   SetMapTile(x,y,NonstopTunnelUnderMeta(x,y));
#elif MAP == 18
   Map17RestoreSubTile(x+0,y+0);
   Map17RestoreSubTile(x+1,y+0);
   Map17RestoreSubTile(x+0,y+1);
   Map17RestoreSubTile(x+1,y+1);
#elif MAP == 19
   Map18RestoreSubTile(x+0,y+0);
   Map18RestoreSubTile(x+1,y+0);
   Map18RestoreSubTile(x+0,y+1);
   Map18RestoreSubTile(x+1,y+1);
#elif MAP == 20
   Map20RestoreSubTile(x+0,y+0);
   Map20RestoreSubTile(x+1,y+0);
   Map20RestoreSubTile(x+0,y+1);
   Map20RestoreSubTile(x+1,y+1);
#elif MAP == 22
   CurvebombRestoreSubTile(x+0,y+0);
   CurvebombRestoreSubTile(x+1,y+0);
   CurvebombRestoreSubTile(x+0,y+1);
   CurvebombRestoreSubTile(x+1,y+1);
#elif MAP == 23
   ChocolateWarpRestoreSubTile(x+0,y+0);
   ChocolateWarpRestoreSubTile(x+1,y+0);
   ChocolateWarpRestoreSubTile(x+0,y+1);
   ChocolateWarpRestoreSubTile(x+1,y+1);
#elif MAP == 24
   PipePanicRestoreSubTile(x+0,y+0);
   PipePanicRestoreSubTile(x+1,y+0);
   PipePanicRestoreSubTile(x+0,y+1);
   PipePanicRestoreSubTile(x+1,y+1);
#elif MAP == 26
   SetTile(x+0,y+0,AncientTrapUnderSubTile(x+0,y+0));
   SetTile(x+1,y+0,AncientTrapUnderSubTile(x+1,y+0));
   SetTile(x+0,y+1,AncientTrapUnderSubTile(x+0,y+1));
   SetTile(x+1,y+1,AncientTrapUnderSubTile(x+1,y+1));
#elif MAP == 27
   Map27RestoreSubTile(x+0,y+0);
   Map27RestoreSubTile(x+1,y+0);
   Map27RestoreSubTile(x+0,y+1);
   Map27RestoreSubTile(x+1,y+1);
#elif MAP == 28
   PyramidRestoreSubTile(x+0,y+0);
   PyramidRestoreSubTile(x+1,y+0);
   PyramidRestoreSubTile(x+0,y+1);
   PyramidRestoreSubTile(x+1,y+1);
#else
   SetMapTile(x,y,FLOOR_START);
#endif
}

static void RestoreMapSubTile(u8 x,u8 y){
#if MAP == 4
   u8 bx=(u8)(x&0xfe);
   u8 by=(u8)(ARENA_START_Y+((((u8)(y-ARENA_START_Y))>>1)<<1));
   u8 base=Map3UnderTile(bx,by);
   u8 q=(u8)((x-bx)+((y-by)<<1));
   SetTile(x,y,base+q);
#elif MAP == 1
   Map0RestoreSubTile(x,y);
#elif MAP == 2
   Map12RestoreSubTile(x,y);
#elif MAP == 5
   Map4RestoreSubTile(x,y);
#elif MAP == 7 || MAP == 3
   SetTile(x,y,Map6TrapUnderSubTile(x,y));
#elif MAP == 6 || MAP == 10
   Map5RestoreSubTile(x,y);
#elif MAP == 9
   Map8RestoreSubTile(x,y);
#elif MAP == 11
   Map10RestoreSubTile(x,y);
#elif MAP == 12
   Map11RestoreSubTile(x,y);
#elif MAP == 13
   StrangeRestoreSubTile(x,y);
#elif MAP == 14
   Map13RestoreSubTile(x,y);
#elif MAP == 16
   Map15RestoreSubTile(x,y);
#elif MAP == 18
   Map17RestoreSubTile(x,y);
#elif MAP == 19
   Map18RestoreSubTile(x,y);
#elif MAP == 20
   Map20RestoreSubTile(x,y);
#elif MAP == 22
   CurvebombRestoreSubTile(x,y);
#elif MAP == 23
   ChocolateWarpRestoreSubTile(x,y);
#elif MAP == 24
   PipePanicRestoreSubTile(x,y);
#elif MAP == 26
   SetTile(x,y,AncientTrapUnderSubTile(x,y));
#elif MAP == 27
   Map27RestoreSubTile(x,y);
#elif MAP == 28
   PyramidRestoreSubTile(x,y);
#else
   SetTile(x,y,FLOOR_START+(x&1)+((((u8)(y-ARENA_START_Y))&1)<<1));
#endif
}

inline bool IsPowerUp(u8 t){
   if(t >= POWERUP_START && t <= POWERUP_END)
      return true;
   return false;
}

void DestroyBlock(u8 x, u8 y){
#if MAP == 12
   if(RoadRingPowerupCell(x,y)){
      SetMapTile(x,y,(u8)(POWERUP_START+4+((prand()&3)<<2)));
      return;
   }
#endif
   u8 t = prand();
   if(t < POWERUPCHANCE){
#if MAP == 1
      /* Soft blocks are ordinary arena blocks; the conveyor loop is opened
         separately during LoadLevel(), so a destroyed block reveals floor. */
      SetMapTile(x,y,FLOOR_START);
#else
      RestoreMapTile(x,y);
#endif
   }
   else if(t < FIRECHANCE)
      SetMapTile(x,y,POWERUP_START+4);//fire
   else if(t < SPEEDCHANCE){
#if MAP == 12
      /* ROAD CLOSED already starts everyone at maximum speed.  Eliminate the
         speed pickup completely and spread its 8/256 probability evenly over
         the four useful pickups instead (+2/256 each). */
      switch(prand()&3){
         case 0: SetMapTile(x,y,POWERUP_START+4);  break; /* fire */
         case 1: SetMapTile(x,y,POWERUP_START+8);  break; /* bomb */
         case 2: SetMapTile(x,y,POWERUP_START+12); break; /* kick */
         default:SetMapTile(x,y,POWERUP_START+16); break; /* glove */
      }
#elif MAP == 24
      /* PIPE PANIC transfers half of the normal 8/256 speed band to fire: fire
         rises from 26/256 to 30/256 while speed falls from 8/256 to 4/256.
         Reuse t itself, so this costs no second PRNG call. */
      SetMapTile(x,y,(t<209)?(POWERUP_START+4):(POWERUP_START+0));
#else
      SetMapTile(x,y,POWERUP_START+0);//speed
#endif
   }
   else if(t < BOMBCHANCE)
      SetMapTile(x,y,POWERUP_START+8);//bomb
   else if(t < KICKCHANCE){
#if MAP == 22
      /* BOOT is innate on CURVEBOMB, so never create a redundant kick icon.
         Keep the same total item rate by spreading the old kick band over the
         four other pickups. */
      u8 po=(u8)((prand()&3)<<2);
      if(po==12) po=16;
      SetMapTile(x,y,(u8)(POWERUP_START+po));
#else
      SetMapTile(x,y,POWERUP_START+12);//kick
#endif
   }
   else
      SetMapTile(x,y,POWERUP_START+16);//glove/throw
}


#if MAP == 4
#define CART_ENTER 0
#define CART_RIDE  1
#define CART_EXIT  2
#define CART_COUNT 2
/* Ride position is stored in half-pixels. Advancing 3 half-pixels/frame is
   exactly 1.5 pixels/frame. */
#define CART_STEP_HALFPIXELS 3
#define CART_RIDE_TILE_HALFPIXELS 32
#define CART_JUMP_FRAMES 32
#define CART_JUMP_HEIGHT 32
#define CART_DEBRIS_FRAMES 9
#define CART_DEBRIS_FIRST_SPRITE (FIRSTSPECIALSPRITE+9)
#define CART_ROUTE_REVERSE 0x80
#define CART_ROUTE_POS_MASK 0x7f
#define CART_ROUTE_COUNT 17
#define CART_ROUTE_LAST (CART_ROUTE_COUNT-1)

/* Left-hand logical route.  The right cart is the same five-metatile loop
   shifted inward: x'=14-x, so x=2/6 becomes x=12/8.  Both tracks remain on
   even rail columns and preserve the arena's odd/odd hardblock lattice. */
static const u8 minecart_route[CART_ROUTE_COUNT] PROGMEM={
   0x23,0x22,0x32,0x42,0x52,0x62,
   0x63,0x64,0x65,0x66,0x67,0x68,
   0x58,0x48,0x38,0x28,0x27
};

typedef struct {
   u8 phase;
   u8 owner;
   u8 x;
   u8 y;
   u8 route_pos;
   u8 offset;
   u8 debris_x;
   u8 debris_y;
   u8 debris_timer;
} MinecartState;

static MinecartState minecart[CART_COUNT];
/* Decorative wall animation uses a one-byte scan cursor so it remains
   deterministic and never consumes gameplay/network prand() state. */
static u8 minecart_wall_rng;

static __attribute__((noinline,noclone)) u8 MinecartRouteXY(u8 c,u8 pos){
   u8 xy=pgm_read_byte(&minecart_route[pos]);
   if(c){
      u8 x=(u8)(14-(xy>>4));
      xy=(u8)((x<<4)|(xy&15));
   }
   return xy;
}

static __attribute__((noinline,noclone)) u8 MinecartTravelDir(u8 c){
   MinecartState *m=&minecart[c];
   u8 pos=m->route_pos&CART_ROUTE_POS_MASK;
   u8 next=(m->route_pos&CART_ROUTE_REVERSE)?(u8)(pos-1):(u8)(pos+1);
   u8 a=MinecartRouteXY(c,pos);
   u8 b=MinecartRouteXY(c,next);
   /* Adjacent route entries change on exactly one axis. Compare packed X
      nibbles first; if they match, the low Y nibbles determine vertical
      travel. Keeping this helper outlined avoids three copies of the route
      decode in bomb impact, movement and rendering. */
   if((a&0xf0)!=(b&0xf0)) return (b>a)?RIGHT:LEFT;
   return ((b&15)>(a&15))?DOWN:UP;
}

void MinecartReset(void){
   minecart_wall_rng=0;
   for(u8 c=0;c<CART_COUNT;c++){
      MinecartState *m=&minecart[c];
      u8 bottom=(u8)(prand()&1);
      u8 pos=bottom?CART_ROUTE_LAST:0;
      u8 xy=MinecartRouteXY(c,pos);
      m->owner=255;
      m->phase=CART_RIDE;
      m->route_pos=bottom?(u8)(CART_ROUTE_REVERSE|CART_ROUTE_LAST):0;
      m->x=ARENA_START_X+((xy>>4)<<1);
      m->y=ARENA_START_Y+((xy&15)<<1);
      m->offset=0;
      m->debris_timer=0;
      SetMapTile(m->x,m->y,CT);
   }
}

static inline bool MinecartTryEnter(u8 p,u8 dir){
   u8 tx=mb_pl[p].x;
   u8 ty=mb_pl[p].y;
   if(dir == UP) ty-=2;
   else if(dir == DOWN) ty+=2;
   else if(dir == LEFT) tx-=2;
   else if(dir == RIGHT) tx+=2;
   else return false;

   for(u8 c=0;c<CART_COUNT;c++){
      MinecartState *m=&minecart[c];
      if(m->owner!=255 || tx!=m->x || ty!=m->y)
         continue;
      m->owner=p;
      m->phase=CART_ENTER;
      m->offset=0;
      mb_pl[p].attrb|=INCART;
      mb_pl[p].state=dir;
      EX_SFX(MB_SFX_JUMP);
      return true;
   }
   return false;
}

static inline void MinecartDebrisSpawn(u8 c,u8 x,u8 y){
   minecart[c].debris_x=x;
   minecart[c].debris_y=y;
   minecart[c].debris_timer=CART_DEBRIS_FRAMES;
}

/* Resting bombs are always aligned to 16x16 gameplay cells.  Once a cart
   has moved even one half-pixel toward the next route cell, its 16x16 box
   overlaps that cell, so checking the next aligned cell is exactly equivalent
   to the old four-sided pixel rectangle test while being much smaller on AVR.
   Moving/thrown/carried bombs retain their own motion semantics. */
static inline void MinecartTriggerRestingBombs(u8 c){
   MinecartState *m=&minecart[c];
   u8 tx=m->x,ty=m->y;
   u8 dir=MinecartTravelDir(c);
   if(dir==UP) ty-=2;
   else if(dir==DOWN) ty+=2;
   else if(dir==LEFT) tx-=2;
   else tx+=2;

   for(u8 b=0;b<MAX_BOMBS;b++){
      if(mb_bm[b].owner==255 || (mb_bm[b].state&(MOVE|THROWN|CARRIED|EXPLODE)))
         continue;
      if(mb_bm[b].x==tx && mb_bm[b].y==ty){
         mb_bm[b].offset=0;
         mb_bm[b].timer=EXPLODETIME-1;
         StartBombExplosion(b);
         BotDangerQueueBomb(b);
         break;
      }
   }
}

static inline void MinecartUpdateOne(u8 c){
   MinecartState *m=&minecart[c];
   if(m->debris_timer)
      --m->debris_timer;
   if(m->owner==255)
      return;

   u8 p=m->owner;
   if(m->phase != CART_RIDE){
      if(++m->offset < CART_JUMP_FRAMES)
         return;
      m->offset=0;

      if(m->phase == CART_ENTER){
         /* RestoreMapTile() protects parked CT cells from explosions, so
            explicitly restore the rail underlay when the cart departs. */
         SetMapTile(m->x,m->y,Map3UnderTile(m->x,m->y));
         mb_pl[p].x=m->x;
         mb_pl[p].y=m->y;
         m->phase=CART_RIDE;
         return;
      }

      u8 dir=mb_pl[p].state;
      mb_pl[p].x=m->x;
      mb_pl[p].y=m->y;
      if(dir == UP) mb_pl[p].y-=2;
      else if(dir == DOWN) mb_pl[p].y+=2;
      else if(dir == LEFT) mb_pl[p].x-=2;
      else mb_pl[p].x+=2;
      mb_pl[p].attrb&=(u8)~INCART;
      mb_pl[p].frame=0;
      mb_pl[p].ftime=0;
      m->route_pos^=CART_ROUTE_REVERSE;
      m->owner=255;
      return;
   }

   {
      u8 old_offset=m->offset;
      m->offset=(u8)(m->offset+CART_STEP_HALFPIXELS);
      /* Chug once whenever the moving cart crosses an 8-pixel alignment. */
      if((old_offset>>4)!=(m->offset>>4)) EX_SFX(MB_SFX_CARTMOVE);
   }
   MinecartTriggerRestingBombs(c);
   if(m->offset < CART_RIDE_TILE_HALFPIXELS)
      return;
   m->offset-=CART_RIDE_TILE_HALFPIXELS;

   u8 dir=MinecartTravelDir(c);
   u8 pos=m->route_pos&CART_ROUTE_POS_MASK;
   if(m->route_pos&CART_ROUTE_REVERSE) pos--;
   else pos++;
   m->route_pos=(m->route_pos&CART_ROUTE_REVERSE)|pos;

   u8 xy=MinecartRouteXY(c,pos);
   m->x=ARENA_START_X+((xy>>4)<<1);
   m->y=ARENA_START_Y+((xy&15)<<1);
   if(IsBlock(GetMapTile(m->x,m->y))){
      MinecartDebrisSpawn(c,m->x,m->y);
      RestoreMapTile(m->x,m->y);
   }
   mb_pl[p].x=m->x;
   mb_pl[p].y=m->y;

   for(u8 i=0;i<MAX_PLAYERS;i++){
      if(i==p || mb_pl[i].state==DYING || (mb_pl[i].attrb2&GHOST))
         continue;
      if((u8)(mb_pl[i].x-m->x+1)<3 && (u8)(mb_pl[i].y-m->y+1)<3)
         KillPlayer(i);
   }

   if(pos==0 || pos==CART_ROUTE_LAST){
      SetMapTile(m->x,m->y,CT);
      mb_pl[p].state=dir;
      m->phase=CART_EXIT;
      m->offset=0;
      EX_SFX(MB_SFX_CARTSTOP);
   }
}

static inline void MinecartAnimateOneWall(void){
   /* Toggle exactly one of the known 7x5 hardblocks per frame.  The low three
      bits hold the column and the upper bits hold the row; sequential traversal
      costs less flash than the old decorative LFSR without affecting gameplay. */
   u8 col=(u8)(minecart_wall_rng&7);
   u8 row=(u8)(minecart_wall_rng>>3);
   if(++col==7){
      col=0;
      if(++row==5) row=0;
   }
   minecart_wall_rng=(u8)((row<<3)|col);
   u8 x=(u8)(ARENA_START_X+2+(col<<2));
   u8 y=(u8)(ARENA_START_Y+2+(row<<2));
   u16 o=(u16)y*VRAM_TILES_H+x;
   s8 d=(vram[o]<(u8)(RAM_TILES_COUNT+WALL_START+4))?4:-4;
   vram[o]=(u8)(vram[o]+d);
   vram[o+1]=(u8)(vram[o+1]+d);
   vram[o+VRAM_TILES_H]=(u8)(vram[o+VRAM_TILES_H]+d);
   vram[o+VRAM_TILES_H+1]=(u8)(vram[o+VRAM_TILES_H+1]+d);
}

static inline void MinecartUpdate(void){
   for(u8 c=0;c<CART_COUNT;c++)
      MinecartUpdateOne(c);
}

static inline void MinecartRenderOne(u8 c){
   MinecartState *m=&minecart[c];
   if(m->owner==255)
      return;

   u8 p=m->owner;
   u8 riding=(m->phase==CART_RIDE);
   u8 dir=riding?MinecartTravelDir(c):mb_pl[p].state;
   s16 x=(s16)m->x<<3;
   s16 y=((s16)m->y<<3)-8;

   if(!riding && m->phase==CART_ENTER){
      x=(s16)mb_pl[p].x<<3;
      y=((s16)mb_pl[p].y<<3)-8;
   }
   u8 move=m->offset>>1;
   if(dir == UP) y-=move;
   else if(dir == DOWN) y+=move;
   else if(dir == LEFT) x-=move;
   else x+=move;

   if(!riding){
      u8 arc=(m->offset<=16)?(u8)(m->offset<<1):(u8)((32-m->offset)<<1);
      y-=arc;
      DrawSpriteTile((u8)x,(u8)y,THROWSTARTFRAME+DIR_FRAME_INDEX(dir),p*BOMBER_PALLET_ENTRIES,0,0);
   }else{
      DrawSpriteTile((u8)x,(u8)y,FIRSTSPECIALFRAME+DIR_FRAME_INDEX(dir),p,0,0);
   }
}

static inline void MinecartRender(void){
   for(u8 c=0;c<CART_COUNT;c++)
      MinecartRenderOne(c);
}

static inline void MinecartDebrisRender(void){
   for(u8 c=0;c<CART_COUNT;c++){
      MinecartState *m=&minecart[c];
      if(!m->debris_timer)
         continue;
      /* timer is rendered only while 1..8 after the update-side decrement,
         so d is already guaranteed to be 1..8. */
      u8 d=(u8)(CART_DEBRIS_FRAMES-m->debris_timer);
      s16 bx=(s16)m->debris_x<<3;
      s16 by=(s16)m->debris_y<<3;
      s16 py=by-d;
      PutSprite((u8)(bx-d),(u8)py,CART_DEBRIS_FIRST_SPRITE+0,false,0);
      PutSprite((u8)(bx+8+d),(u8)py,CART_DEBRIS_FIRST_SPRITE+1,false,0);
      PutSprite((u8)(bx+4),(u8)py,CART_DEBRIS_FIRST_SPRITE+2,false,0);
   }
}
#endif


#if MAP == 20 && !MYSTERY_CART_GIMMICK
/* Temporary no-gimmick MAP20 path: preserve the authored rails and frame-0
   portals when bombs/fire/powerups clear, without linking any cart state. */
static inline void Map20RestoreSubTile(u8 x,u8 y){
   u8 rx=(u8)(x-ARENA_START_X), ry=(u8)(y-ARENA_START_Y);
   if(rx>=ARENA_W*2U || ry>=ARENA_H*2U)
      return;
   u8 mx=(u8)(rx>>1), my=(u8)(ry>>1);
   u8 base=pgm_read_byte(&GameMaps[(u16)my*ARENA_W+mx]);
   if(base==PLAYERSTART || base==BLOCK_START) base=FLOOR_START;
   SetTile(x,y,(u8)(base+(rx&1)+((ry&1)<<1)));
}
#endif

#if MAP == 20 && MYSTERY_CART_GIMMICK
/* MYSTERY CART: one rideable cart traverses one of four portal-ended routes.
   Helpers used from both update/render paths are deliberately outlined: MAP20
   is flash-bound, and duplicating route arithmetic costs far more than CALL/RET. */
#define MYSTERY_SEGMENTS 4
#define MYSTERY_ROUTE_MAX 9
#define MYSTERY_PHASE_PARKED   0
#define MYSTERY_PHASE_ENTER    1
#define MYSTERY_PHASE_OUTBOUND 2
#define MYSTERY_PHASE_SINK     3
#define MYSTERY_PHASE_HIDE     4
#define MYSTERY_PHASE_RISE     5
#define MYSTERY_PHASE_INBOUND  6
#define MYSTERY_PHASE_EXIT     7
#define MYSTERY_STEP_HALFPIXELS 2
#define MYSTERY_TILE_HALFPIXELS 32
#define MYSTERY_JUMP_FRAMES 32
#define MYSTERY_SINK_FRAMES 24
#define MYSTERY_HIDE_FRAMES 18
#define MYSTERY_PORTAL_FRAME_TICKS 12
#define MYSTERY_DEBRIS_FRAMES 9
#define MYSTERY_DEBRIS_FIRST_SPRITE (FIRSTSPECIALSPRITE+9)
#define MYSTERY_PORTAL_SPRITE_BASE (FIRSTSPECIALSPRITE+12)
#define MYSTERY_NOINLINE __attribute__((noinline,noclone))
static const u8 mystery_route_len[MYSTERY_SEGMENTS] PROGMEM={8,6,9,7};
static const u8 mystery_route[MYSTERY_SEGMENTS][MYSTERY_ROUTE_MAX] PROGMEM={
   {0x42,0x52,0x62,0x72,0x82,0x83,0x84,0x94,0x94},
   {0x22,0x23,0x24,0x34,0x44,0x54,0x54,0x54,0x54},
   {0x98,0x88,0x78,0x68,0x58,0x48,0x47,0x46,0x56},
   {0xC3,0xC4,0xC5,0xC6,0xB6,0xA6,0x96,0x96,0x96},
};
typedef struct {
   u8 owner,segment,pos,offset,phase,timer,portal_frame,portal_timer;
   u8 debris_x,debris_y,debris_timer;
} MysteryCartState;
static MysteryCartState mystery_cart;

static u8 MYSTERY_NOINLINE MysteryXY(u8 seg,u8 pos){
   return pgm_read_byte(&mystery_route[seg][pos]);
}
static u8 MYSTERY_NOINLINE MysteryDirBetween(u8 seg,u8 from,u8 to){
   s8 d=(s8)(MysteryXY(seg,to)-MysteryXY(seg,from));
   if(d==16) return RIGHT;
   if(d==-16) return LEFT;
   return d>0?DOWN:UP;
}
static void MYSTERY_NOINLINE MysteryTileXY(u8 seg,u8 pos,u8 *x,u8 *y){
   u8 q=MysteryXY(seg,pos);
   *x=(u8)(ARENA_START_X+((q>>4)<<1));
   *y=(u8)(ARENA_START_Y+((q&15)<<1));
}

/* MAP20 keeps three authored warp frames as ordinary flash background tiles.
   Redrawing the four endpoints changes only their 2x2 tile IDs; no ram_tiles[]
   are reserved for portal art. */
static void MysteryDrawPortals(u8 frame){
   u8 base=(u8)(MYSTERY_PORTAL0+(frame<<2));
   for(u8 seg=0;seg<MYSTERY_SEGMENTS;seg++){
      u8 x,y,len=pgm_read_byte(&mystery_route_len[seg]);
      MysteryTileXY(seg,(u8)(len-1),&x,&y);
      SetMapTile(x,y,base);
   }
}

/* Restore one physical 8x8 cell from immutable GameMaps.  Portal cells select
   the current flash frame so bomb/fire cleanup cannot freeze an old phase. */
static void Map20RestoreSubTile(u8 x,u8 y){
   u8 rx=(u8)(x-ARENA_START_X), ry=(u8)(y-ARENA_START_Y);
   if(rx>=ARENA_W*2U || ry>=ARENA_H*2U)
      return;
   u8 mx=rx>>1,my=ry>>1;
   u8 base=pgm_read_byte(&GameMaps[(u16)my*ARENA_W+mx]);
   u8 sub=(u8)((rx&1)+((ry&1)<<1));
   if(base==MYSTERY_PORTAL0)
      base=(u8)(MYSTERY_PORTAL0+(mystery_cart.portal_frame<<2));
   if(base==PLAYERSTART || base==BLOCK_START) base=FLOOR_START;
   if(mystery_cart.phase==MYSTERY_PHASE_PARKED || mystery_cart.phase==MYSTERY_PHASE_ENTER || mystery_cart.phase==MYSTERY_PHASE_EXIT){
      u8 q=MysteryXY(mystery_cart.segment,0);
      if(mx==(q>>4) && my==(q&15)) base=MYSTERY_CART_STOP;
   }
   SetTile(x,y,(u8)(base+sub));
}

static void MYSTERY_NOINLINE MysteryPark(void){
   mystery_cart.owner=255;
   mystery_cart.pos=0;
   mystery_cart.offset=0;
   mystery_cart.phase=MYSTERY_PHASE_PARKED;
   u8 x,y; MysteryTileXY(mystery_cart.segment,0,&x,&y);
   SetMapTile(x,y,MYSTERY_CART_STOP);
}
static void MysteryReset(void){
   mystery_cart.segment=(u8)(prand()&3);
   mystery_cart.timer=0;
   mystery_cart.portal_frame=0;
   mystery_cart.portal_timer=MYSTERY_PORTAL_FRAME_TICKS;
   mystery_cart.debris_timer=0;
   ram_tiles_reserved=0;
   ram_tiles_limit=RAM_TILES_COUNT;
   MysteryDrawPortals(0);
   MysteryPark();
}
static bool MysteryTryEnter(u8 p,u8 dir){
   if(mystery_cart.owner!=255 || mystery_cart.phase!=MYSTERY_PHASE_PARKED) return false;
   u8 tx=mb_pl[p].x,ty=mb_pl[p].y,cx,cy;
   if(dir==UP) ty-=2; else if(dir==DOWN) ty+=2;
   else if(dir==LEFT) tx-=2; else if(dir==RIGHT) tx+=2; else return false;
   MysteryTileXY(mystery_cart.segment,0,&cx,&cy);
   if(tx!=cx || ty!=cy) return false;
   mystery_cart.owner=p;
   mystery_cart.phase=MYSTERY_PHASE_ENTER;
   mystery_cart.offset=0;
   mb_pl[p].attrb|=INCART;
   mb_pl[p].state=dir;
   mb_pl[p].offset=0;
   EX_SFX(MB_SFX_JUMP);
   return true;
}
static void MysteryKillPlayersAtPixel(u8 px,u8 py){
   for(u8 p=0;p<MAX_PLAYERS;p++){
      if(p==mystery_cart.owner || mb_pl[p].x==255 || mb_pl[p].state==DYING || (mb_pl[p].attrb2&GHOST)) continue;
      u8 qx=(u8)(mb_pl[p].x<<3),qy=(u8)(mb_pl[p].y<<3);
      if(MbU8Diff(px,qx)<16 && MbU8Diff(py,qy)<16) KillPlayer(p);
   }
}
static void MysteryTriggerRestingBombsAtPixel(u8 cx,u8 cy){
   for(u8 b=0;b<MAX_BOMBS;b++){
      if(mb_bm[b].owner==255 || (mb_bm[b].state&(MOVE|THROWN|CARRIED|EXPLODE))) continue;
      u8 bx=(u8)(mb_bm[b].x<<3),by=(u8)(mb_bm[b].y<<3);
      if(MbU8Diff(cx,bx)<16 && MbU8Diff(cy,by)<16){
         mb_bm[b].offset=0; mb_bm[b].timer=EXPLODETIME-1; mb_bm[b].state=EXPLODE;
         BotDangerQueueBomb(b);
      }
   }
}

/* Shared update/render route interpolation. */
static u8 MYSTERY_NOINLINE MysteryRidePixel(u8 from,u8 to,u8 off,u8 *px,u8 *py){
   u8 dir=MysteryDirBetween(mystery_cart.segment,from,to);
   u8 a=MysteryXY(mystery_cart.segment,from);
   u8 x=(u8)((ARENA_START_X+((a>>4)<<1))<<3);
   u8 y=(u8)((ARENA_START_Y+((a&15)<<1))<<3);
   u8 mv=off>>1;
   if(dir==RIGHT) x+=mv; else if(dir==LEFT) x-=mv; else if(dir==DOWN) y+=mv; else y-=mv;
   *px=x; *py=y; return dir;
}
static void MYSTERY_NOINLINE MysteryStepRide(u8 inbound){
   u8 len=pgm_read_byte(&mystery_route_len[mystery_cart.segment]);
   if((!inbound && mystery_cart.pos>=len-1) || (inbound && !mystery_cart.pos)) return;
   u8 from=mystery_cart.pos,to=inbound?(u8)(from-1):(u8)(from+1);
   u8 dir=MysteryDirBetween(mystery_cart.segment,from,to);
   u8 old=mystery_cart.offset;
   mystery_cart.offset=(u8)(old+MYSTERY_STEP_HALFPIXELS);
   if((old>>4)!=(mystery_cart.offset>>4)) EX_SFX(MB_SFX_CARTMOVE);
   if(mystery_cart.offset>=MYSTERY_TILE_HALFPIXELS){
      mystery_cart.offset=0; mystery_cart.pos=to; from=to;
   }
   u8 px,py;
   if(!mystery_cart.offset){
      u8 a=MysteryXY(mystery_cart.segment,from);
      px=(u8)((ARENA_START_X+((a>>4)<<1))<<3);
      py=(u8)((ARENA_START_Y+((a&15)<<1))<<3);
   }else MysteryRidePixel(from,to,mystery_cart.offset,&px,&py);
   MysteryTriggerRestingBombsAtPixel(px,py);
   if(!mystery_cart.offset){
      u8 tx=(u8)(px>>3),ty=(u8)(py>>3);
      if(IsBlock(GetMapTile(tx,ty))){
         mystery_cart.debris_x=tx; mystery_cart.debris_y=ty; mystery_cart.debris_timer=MYSTERY_DEBRIS_FRAMES;
         RestoreMapTile(tx,ty);
      }
   }
   MysteryKillPlayersAtPixel(px,py);
   if(mystery_cart.owner!=255){
      mb_pl[mystery_cart.owner].x=(u8)(px>>3); mb_pl[mystery_cart.owner].y=(u8)(py>>3);
   }
   (void)dir;
}

static void MysteryUpdate(void){
   if(mystery_cart.debris_timer) --mystery_cart.debris_timer;
   if(!--mystery_cart.portal_timer){
      mystery_cart.portal_timer=MYSTERY_PORTAL_FRAME_TICKS;
      if(++mystery_cart.portal_frame>=3) mystery_cart.portal_frame=0;
      MysteryDrawPortals(mystery_cart.portal_frame);
   }
   u8 phase=mystery_cart.phase;
   if(phase==MYSTERY_PHASE_PARKED) return;
   if(mystery_cart.owner==255){ MysteryPark(); return; }
   u8 p=mystery_cart.owner;

   if(phase==MYSTERY_PHASE_ENTER || phase==MYSTERY_PHASE_EXIT){
      if(++mystery_cart.offset<MYSTERY_JUMP_FRAMES) return;
      mystery_cart.offset=0;
      if(phase==MYSTERY_PHASE_ENTER){
         MysteryTileXY(mystery_cart.segment,0,&mb_pl[p].x,&mb_pl[p].y);
         RestoreMapTile(mb_pl[p].x,mb_pl[p].y);
         mystery_cart.phase=MYSTERY_PHASE_OUTBOUND;
      }else{
         u8 dir=mb_pl[p].state&(UP|DOWN|LEFT|RIGHT);
         MysteryTileXY(mystery_cart.segment,0,&mb_pl[p].x,&mb_pl[p].y);
         if(dir==UP) mb_pl[p].y-=2; else if(dir==DOWN) mb_pl[p].y+=2;
         else if(dir==LEFT) mb_pl[p].x-=2; else mb_pl[p].x+=2;
         mb_pl[p].attrb&=(u8)~INCART; mb_pl[p].offset=0; mb_pl[p].frame=0; mb_pl[p].ftime=0;
         MysteryPark();
      }
      return;
   }

   if(phase==MYSTERY_PHASE_OUTBOUND || phase==MYSTERY_PHASE_INBOUND){
      u8 inbound=(phase==MYSTERY_PHASE_INBOUND);
      MysteryStepRide(inbound);
      if(inbound){
         if(mystery_cart.pos) return;
         mystery_cart.offset=0; mystery_cart.phase=MYSTERY_PHASE_EXIT;
         /* Continue out in the same direction as the final inbound cart motion. */
         mb_pl[p].state=MysteryDirBetween(mystery_cart.segment,1,0);
         { u8 sx,sy; MysteryTileXY(mystery_cart.segment,0,&sx,&sy); SetMapTile(sx,sy,MYSTERY_CART_STOP); }
         EX_SFX(MB_SFX_CARTSTOP);
      }else{
         u8 len=pgm_read_byte(&mystery_route_len[mystery_cart.segment]);
         if(mystery_cart.pos<len-1) return;
         mystery_cart.offset=0; mystery_cart.phase=MYSTERY_PHASE_SINK; mystery_cart.timer=MYSTERY_SINK_FRAMES;
         EX_SFX_NR(MB_SFX_TELEPORT);
      }
      return;
   }

   if(--mystery_cart.timer) return;
   if(phase==MYSTERY_PHASE_SINK){
      mystery_cart.phase=MYSTERY_PHASE_HIDE; mystery_cart.timer=MYSTERY_HIDE_FRAMES; return;
   }
   if(phase==MYSTERY_PHASE_HIDE){
      u8 old=mystery_cart.segment,next=(u8)(prand()&3);
      if(next==old) next=(u8)((next+1+(prand()&1))&3);
      mystery_cart.segment=next;
      mystery_cart.pos=(u8)(pgm_read_byte(&mystery_route_len[next])-1);
      mystery_cart.offset=0; mystery_cart.phase=MYSTERY_PHASE_RISE; mystery_cart.timer=MYSTERY_SINK_FRAMES;
      MysteryTileXY(next,mystery_cart.pos,&mb_pl[p].x,&mb_pl[p].y);
      return;
   }
   mystery_cart.phase=MYSTERY_PHASE_INBOUND; mystery_cart.offset=0;
}

static void MysteryPortalOverlay(u8 x,u8 y){
   u8 base=(u8)(MYSTERY_PORTAL_SPRITE_BASE+(mystery_cart.portal_frame<<2));
   for(u8 q=0;q<4;q++)
      PutSprite((u8)(x+((q&1)<<3)),(u8)(y+((q>>1)<<3)),(u8)(base+q),false,0);
}
static void MYSTERY_NOINLINE MysteryRenderRide(u8 inbound){
   u8 from=mystery_cart.pos,to=inbound?(u8)(from-1):(u8)(from+1);
   u8 x,y; u8 dir=MysteryRidePixel(from,to,mystery_cart.offset,&x,&y);
   u8 p=mystery_cart.owner;
   DrawSpriteTile(x,(u8)(y-8),FIRSTSPECIALFRAME+DIR_FRAME_INDEX(dir),(p && p<4)?p:MYSTERY_CART_PALLET,0,0);
}
static void MysteryRenderPortal(u8 rising){
   u8 len=pgm_read_byte(&mystery_route_len[mystery_cart.segment]);
   u8 pos=(u8)(len-1);
   u8 dir=rising?MysteryDirBetween(mystery_cart.segment,pos,(u8)(pos-1)):
                 MysteryDirBetween(mystery_cart.segment,(u8)(pos-1),pos);
   u8 a=MysteryXY(mystery_cart.segment,pos);
   u8 x=(u8)((ARENA_START_X+((a>>4)<<1))<<3);
   u8 y=(u8)(((ARENA_START_Y+((a&15)<<1))<<3)-8);
   u8 depth=rising?mystery_cart.timer:(u8)(MYSTERY_SINK_FRAMES-mystery_cart.timer);
   y+=depth;
   u8 before=spritecount;
   u8 p=mystery_cart.owner;
   DrawSpriteTile(x,y,FIRSTSPECIALFRAME+DIR_FRAME_INDEX(dir),(p && p<4)?p:MYSTERY_CART_PALLET,0,0);
   if((u8)(spritecount-before)==6){
      if(depth>=17) spritecount=before; else if(depth>=9) spritecount=(u8)(before+2); else if(depth) spritecount=(u8)(before+4);
   }
   MysteryPortalOverlay(x,(u8)(y-depth+8));
}
static void MysteryDebrisRender(void){
   if(!mystery_cart.debris_timer) return;
   u8 d=(u8)(MYSTERY_DEBRIS_FRAMES-mystery_cart.debris_timer);
   s16 bx=(s16)mystery_cart.debris_x<<3,py=((s16)mystery_cart.debris_y<<3)-d;
   PutSprite((u8)(bx-d),(u8)py,MYSTERY_DEBRIS_FIRST_SPRITE,false,MYSTERY_DEBRIS_PALLET);
   PutSprite((u8)(bx+8+d),(u8)py,MYSTERY_DEBRIS_FIRST_SPRITE+1,false,MYSTERY_DEBRIS_PALLET);
   PutSprite((u8)(bx+4),(u8)py,MYSTERY_DEBRIS_FIRST_SPRITE+2,false,MYSTERY_DEBRIS_PALLET);
}
static void MysteryRender(void){
   u8 phase=mystery_cart.phase;
   if(phase==MYSTERY_PHASE_PARKED || phase==MYSTERY_PHASE_HIDE) return;
   if(phase==MYSTERY_PHASE_ENTER || phase==MYSTERY_PHASE_EXIT){
      u8 p=mystery_cart.owner; if(p==255) return;
      u8 dir=mb_pl[p].state&(UP|DOWN|LEFT|RIGHT); s16 x,y;
      if(phase==MYSTERY_PHASE_ENTER){ x=(s16)mb_pl[p].x<<3; y=((s16)mb_pl[p].y<<3)-8; }
      else { u8 cx,cy; MysteryTileXY(mystery_cart.segment,0,&cx,&cy); x=(s16)cx<<3; y=((s16)cy<<3)-8; }
      u8 move=mystery_cart.offset>>1;
      if(dir==UP) y-=move; else if(dir==DOWN) y+=move; else if(dir==LEFT) x-=move; else x+=move;
      u8 arc=(mystery_cart.offset<=16)?(u8)(mystery_cart.offset<<1):(u8)((32-mystery_cart.offset)<<1);
      DrawSpriteTile((u8)x,(u8)(y-arc),THROWSTARTFRAME+DIR_FRAME_INDEX(dir),p*BOMBER_PALLET_ENTRIES,0,0);
      return;
   }
   if(phase==MYSTERY_PHASE_OUTBOUND || phase==MYSTERY_PHASE_INBOUND){
      MysteryRenderRide(phase==MYSTERY_PHASE_INBOUND); return;
   }
   MysteryRenderPortal(phase==MYSTERY_PHASE_RISE);
}
#endif

#if MAP == 8
/* FUNGII JUMP hop.  The player is removed from ordinary collision/rendering
   while airborne (player_x/y == 255), just like the existing portal special
   cases.  Each arc advances one 16-pixel metatile.  A solid touchdown does not
   land: it becomes the origin of another arc in the same direction, matching
   the thrown-bomb "bounce until clear" behavior. */
#define FUNGUS_HOP_FRAMES 32
#define FUNGUS_HOP_FAST_FRAMES 8
static u8 fungus_hop_mask;
static u8 fungus_hop_x[MAX_PLAYERS];
static u8 fungus_hop_y[MAX_PLAYERS];

void Map8HopReset(void){ fungus_hop_mask=0; }

bool Map8HopActive(u8 p){
   return (fungus_hop_mask&(1u<<p)) != 0;
}

static inline bool Map8HopStep(u8 *x,u8 *y,u8 dir){
   if(dir==UP){
      if(*y < ARENA_START_Y+2) return false;
      *y-=2;
   }else if(dir==DOWN){
      if(*y > ARENA_END_Y-2) return false;
      *y+=2;
   }else if(dir==LEFT){
      if(*x < ARENA_START_X+2) return false;
      *x-=2;
   }else{
      if(*x > ARENA_END_X-2) return false;
      *x+=2;
   }
   return true;
}

static inline bool Map8HopSolid(u8 x,u8 y){
   /* Test the full 16x16 landing footprint so hops are safe even when started
      from an 8-pixel half-cell alignment. */
   return IsSolid(GetMapTile(x,y))   || IsSolid(GetMapTile(x+1,y)) ||
          IsSolid(GetMapTile(x,y+1)) || IsSolid(GetMapTile(x+1,y+1));
}

static bool Map8HopHasLanding(u8 x,u8 y,u8 dir){
   /* Do not start a hop that can only bounce out of the arena.  Dynamic bombs
      may change after takeoff, so the touchdown code still guards the edge. */
   while(Map8HopStep(&x,&y,dir))
      if(!Map8HopSolid(x,y))
         return true;
   return false;
}

bool Map8HopTryStart(u8 p){
   if(Map8HopActive(p) || mb_pl[p].x==255 || mb_pl[p].state==DYING ||
      (mb_pl[p].attrb2&GHOST) || mb_pl[p].offset)
      return false;
   /* Hops are metatile-to-metatile.  Starting from an 8-pixel half-cell made
      the 16x16 landing footprint drift off the authored gameplay grid. */
   if((((u8)(mb_pl[p].x-ARENA_START_X)) |
       ((u8)(mb_pl[p].y-ARENA_START_Y))) & 1U)
      return false;

   u8 dir=mb_pl[p].state&(UP|DOWN|LEFT|RIGHT);
   if(!dir) dir=DOWN;
   if(!Map8HopHasLanding(mb_pl[p].x,mb_pl[p].y,dir))
      return false;

   fungus_hop_x[p]=mb_pl[p].x;
   fungus_hop_y[p]=mb_pl[p].y;
   /* Reuse otherwise-idle per-player fields to remember the last legal ground
      cell while the public x/y pair is the airborne 255 sentinel. */
   mb_pl[p].wait=mb_pl[p].x;
   mb_pl[p].ftime=mb_pl[p].y;
   fungus_hop_mask|=(1u<<p);
   mb_pl[p].x=255;
   mb_pl[p].y=255;
   mb_pl[p].state=dir;
   mb_pl[p].offset=0; /* hop phase while airborne */
   mb_pl[p].frame=0;
   EX_SFX(MB_SFX_JUMP);
   return true;
}

static void Map8HopCollectLanding(u8 p){
   u8 t=GetMapTile(mb_pl[p].x,mb_pl[p].y);
   if(t < POWERUP_START || t > POWERUP_START+16)
      return;

   RestoreMapTile(mb_pl[p].x,mb_pl[p].y);
#ifdef MEGABOMBER_ADPCM
   MbAdpcmTriggerSfx(MB_SFX_PICKUP,255,true);
#else
   TriggerFx(POWERPICKUPSFX,POWERPICKUPSFXVOL,true);
#endif
   if(t == POWERUP_START+0){
      if((mb_pl[p].attrb2&PLAYER_SPEED_MASK) < PLAYER_SPEED_MAX)
         mb_pl[p].attrb2++;
   }else if(t == POWERUP_START+4){
      if((mb_pl[p].attrb&7) < 7)
         mb_pl[p].attrb++;
   }else if(t == POWERUP_START+8){
      u8 n=(mb_pl[p].attrb2&PLAYER_BOMB_MASK)>>PLAYER_BOMB_SHIFT;
      if(n < PLAYER_BOMB_BONUS_MAX){
         n++;
         mb_pl[p].attrb2&=(u8)~PLAYER_BOMB_MASK;
         mb_pl[p].attrb2|=(u8)(n<<PLAYER_BOMB_SHIFT);
      }
   }else if(t == POWERUP_START+12){
      mb_pl[p].attrb|=BOOT;
   }else if(t == POWERUP_START+16){
      mb_pl[p].attrb|=GLOVE;
   }
}

void Map8HopTick(u8 p){
   u8 dir=mb_pl[p].state&(UP|DOWN|LEFT|RIGHT);
   if(++mb_pl[p].offset < (mb_pl[p].frame?FUNGUS_HOP_FAST_FRAMES:FUNGUS_HOP_FRAMES))
      return;

   u8 nx=fungus_hop_x[p], ny=fungus_hop_y[p];
   if(!Map8HopStep(&nx,&ny,dir)){
      /* The preflight normally makes this unreachable.  If dynamic occupancy
         changed into an unbroken wall to the edge, return to the takeoff cell. */
      mb_pl[p].x=mb_pl[p].wait;
      mb_pl[p].y=mb_pl[p].ftime;
      fungus_hop_mask&=(u8)~(1u<<p);
      mb_pl[p].offset=0;
      mb_pl[p].wait=0;
      mb_pl[p].ftime=0;
      return;
   }

   if(Map8HopSolid(nx,ny)){
      /* If occupancy changed after takeoff and there is no longer any clear
         cell before the arena edge, return to the takeoff cell instead of
         ever parking the player inside a solid tile. */
      if(!Map8HopHasLanding(nx,ny,dir)){
         mb_pl[p].x=mb_pl[p].wait;
         mb_pl[p].y=mb_pl[p].ftime;
         fungus_hop_mask&=(u8)~(1u<<p);
         mb_pl[p].offset=0;
         mb_pl[p].wait=0;
         mb_pl[p].ftime=0;
         return;
      }
      fungus_hop_x[p]=nx;
      fungus_hop_y[p]=ny;
      mb_pl[p].offset=0;
      mb_pl[p].frame=1; /* later rebounds use the short bomb-like hop */
#ifdef MEGABOMBER_ADPCM
      MbAdpcmTriggerSfx(MB_SFX_BOUNCE,255,true);
#else
      TriggerFx(HIT_FLOOR_FX,255,true);
      TriggerFx(HIT_FLOOR_FX2,255,true);
#endif
      /* A bomb could have appeared farther down the route after takeoff.  If
         no legal landing remains, abort to the original hidden player cell on
         the next guard rather than ever placing the player outside the arena. */
      return;
   }

   mb_pl[p].x=nx;
   mb_pl[p].y=ny;
   fungus_hop_x[p]=nx;
   fungus_hop_y[p]=ny;
   fungus_hop_mask&=(u8)~(1u<<p);
   mb_pl[p].offset=0;
   mb_pl[p].state=dir;
   mb_pl[p].frame=0;
   mb_pl[p].wait=0;
   mb_pl[p].ftime=0;
   Map8HopCollectLanding(p);
}

void Map8HopRender(u8 p){
   u8 dir=mb_pl[p].state&(UP|DOWN|LEFT|RIGHT);
   u8 phase=mb_pl[p].offset;
   u8 fast=mb_pl[p].frame;
   u8 move=fast?(u8)(phase<<1):(u8)(phase>>1);
   s16 x=(s16)fungus_hop_x[p]<<3;
   s16 y=((s16)fungus_hop_y[p]<<3)-8;

   if(dir==UP) y-=move;
   else if(dir==DOWN) y+=move;
   else if(dir==LEFT) x-=move;
   else x+=move;

   /* First takeoff keeps the tall 32-field jump.  Once a solid mushroom is
      struck, later rebounds use a short 8-field bomb-like hop. */
   u8 arc=fast?
      (phase<=4?(u8)(phase<<1):(u8)((8-phase)<<1)):
      (phase<=16?(u8)(phase<<1):(u8)((32-phase)<<1));
   y-=arc;

   /* Keep the true signed jump height. Negative component rows are allowed to
      wrap temporarily through the u8 sprite API, then are discarded below so
      the bomber keeps rising instead of sticking at y=0 or wrapping to the
      bottom of the screen. */
   u8 before=spritecount;
   DrawSpriteTile((u8)x,(u8)y,THROWSTARTFRAME+DIR_FRAME_INDEX(dir),
                  p*BOMBER_PALLET_ENTRIES,0,0);
   if(y<0){
      u8 out=before;
      for(u8 si=before;si<spritecount;si++){
         if(sprites[si].y < (SCREEN_TILES_V*8U))
            sprites[out++]=sprites[si];
      }
      spritecount=out;
   }
}
#endif

const char bombframelist[] PROGMEM = {2,1,0,1,};
#if MAP == 4
const char blockframelist[] PROGMEM = {0,0,1,2,3,3,};
#else
const char blockframelist[] PROGMEM = {0,0,1,2,3,4,};
#endif

u8 bomb_frame(u8 b){
   if(mb_bm[b].timer > EXPLODETIME)
      return pgm_read_byte( &bombframelist[(((BOMBSTARTTIME-mb_bm[b].timer)/10)&3)] );//WAS 20
   else
      return pgm_read_byte( &blockframelist[(((EXPLODETIME  -mb_bm[b].timer)/5 ))] );
}

u8 fire_frame(u8 b){
   return pgm_read_byte(&FireSequence[mb_bm[b].timer/5]);
}

u8 FindOpenBomb(){

   for(u8 i=MAX_BOMBS-1;i<255;i--){
      if(mb_bm[i].owner == 255)//bomb is open
         return i;
   }

   return 255;
}


#if MAP == 28
#define PYRAMID_RAIN_MIN_SECONDS 3U
#define PYRAMID_RAIN_SPREAD_SECONDS 5U
#define PYRAMID_RAIN_FALL_SPEED 4U

static inline u16 PyramidRainNextWait(void){
   return (u16)((PYRAMID_RAIN_MIN_SECONDS+(prand()%PYRAMID_RAIN_SPREAD_SECONDS))*SEC);
}

static bool PyramidRainCellEmpty(u8 mx,u8 my){
   u8 x=(u8)(ARENA_START_X+(mx<<1));
   u8 y=(u8)(ARENA_START_Y+(my<<1));
   u8 t=GetMapTile(x,y);
   if(!(t<=FLOOR_END || PyramidIsNoBombTile(t))) return false;

   /* "Empty" excludes players and any live bomb, including a moving bomb whose
      renderer has already restored the floor beneath it.  This scan runs only
      once every few seconds, never in the per-frame hot path. */
   for(u8 p=0;p<MAX_PLAYERS;p++){
      if(mb_pl[p].x==255 || mb_pl[p].state==DYING || (mb_pl[p].attrb2&GHOST)) continue;
      if(MbU8Diff(mb_pl[p].x,x)<2 && MbU8Diff(mb_pl[p].y,y)<2) return false;
   }
   for(u8 b=0;b<MAX_BOMBS;b++){
      if(mb_bm[b].owner==255 || (mb_bm[b].state&THROWN)) continue;
      if(MbU8Diff(mb_bm[b].x,x)<2 && MbU8Diff(mb_bm[b].y,y)<2) return false;
   }
   return true;
}

static void PyramidRainChoose(void){
   if(FindOpenBomb()==255){ pyramid_rain_wait=SEC; return; }
   for(u8 attempt=0;attempt<32;attempt++){
      u8 mx=(u8)(prand()%ARENA_W);
      u8 my=(u8)(prand()%ARENA_H);
      if(!PyramidRainCellEmpty(mx,my)) continue;
      pyramid_rain_mx=mx;
      pyramid_rain_my=my;
      pyramid_rain_y=0;
      pyramid_rain_active=1;
      return;
   }
   pyramid_rain_wait=SEC; /* crowded board: retry soon without an unbounded search */
}

static void PyramidRainUpdate(void){
   if(!(gamestate&PLAYING) || (gamestate&VICTORY)) return;
   if(!pyramid_rain_active){
      if(pyramid_rain_wait){ --pyramid_rain_wait; return; }
      PyramidRainChoose();
      return;
   }

   u8 target=(u8)((ARENA_START_Y<<3)+(pyramid_rain_my<<4));
   if((u16)pyramid_rain_y+PYRAMID_RAIN_FALL_SPEED < target){
      pyramid_rain_y=(u8)(pyramid_rain_y+PYRAMID_RAIN_FALL_SPEED);
      return;
   }

   u8 b=FindOpenBomb();
   if(b!=255){
      u8 x=(u8)(ARENA_START_X+(pyramid_rain_mx<<1));
      u8 y=(u8)(ARENA_START_Y+(pyramid_rain_my<<1));
      /* Recheck occupancy at impact: a player/bomb may have entered while the
         sprite was falling.  Players are allowed to be there now (the normal
         four-second fuse gives them time to escape), but never overwrite a
         newly arrived block, fire, pickup or other bomb. */
      u8 t=GetMapTile(x,y);
      bool bomb_here=false;
      for(u8 q=0;q<MAX_BOMBS;q++){
         if(q==b || mb_bm[q].owner==255 || (mb_bm[q].state&THROWN)) continue;
         if(MbU8Diff(mb_bm[q].x,x)<2 && MbU8Diff(mb_bm[q].y,y)<2){
            bomb_here=true;
            break;
         }
      }
      if(!bomb_here && (t<=FLOOR_END || PyramidIsNoBombTile(t))){
         mb_bm[b].x=x;
         mb_bm[b].y=y;
         mb_bm[b].owner=MAX_PLAYERS; /* environmental owner; fixed range 1 */
         mb_bm[b].timer=BOMBSTARTTIME;
         mb_bm[b].offset=0;
         mb_bm[b].state=0;
         mb_bm[b].throw_mid=0;
         SetMapTile(x,y,BOMB_START+(bomb_frame(b)<<2));
         BotDangerQueueBomb(b);
      }
   }
   pyramid_rain_active=0;
   pyramid_rain_wait=PyramidRainNextWait();
}
#endif
/*
inline void RestoreMapTile(u8 x, u8 y){
   SetMapTile(x,y,GetMapTileRam(x,y));
}
*/

bool PlacePowerUp(u8 x, u8 y, u8 p){//returns false if position was blocked
   /* SetMapTile replaces all four subtiles. Check the complete footprint,
      including any occupied fragment whose top-left neighbor is clear.
      DispersePowerups retries once on failure, then skips the drop. */
   if(GetMapTile(x,y)>3 || GetMapTile(x+1,y)>3 ||
      GetMapTile(x,y+1)>3 || GetMapTile(x+1,y+1)>3)
      return false;
   
   SetMapTile(x,y,p);
   return true;
}

void DispersePowerups(u8 p){//take all of a killed players items and disperse them randomly around the map
   u8 i,t;
   // Use raw collected upgrades here, not effective values.
   // Keep actual collected counts independent from temporary gameplay effects.
#if MAP != 12
   t = player_raw_speed(p);
   if(t)
      t--;
   for(i=0;i<t;i++){
      if(!PlacePowerUp(((prand()%ARENA_W)<<1)+ARENA_START_X,((prand()%ARENA_H)<<1)+ARENA_START_Y,POWERUP_START+0))
         PlacePowerUp(((prand()%ARENA_W)<<1)+ARENA_START_X,((prand()%ARENA_H)<<1)+ARENA_START_Y,POWERUP_START+0);
   }
#else
   /* ROAD CLOSED's speed-7 field is a stage rule, not six collected upgrades.
      Never scatter those synthetic speed levels when a player dies. */
   t = 0;
#endif

   t = player_raw_range_bonus(p);
#if MAP == 24
   /* A PIPE PANIC fire icon represents the complete range upgrade, so a
      defeated max-fire player returns at most one such icon, not seven. */
   if(t){
      if(!PlacePowerUp(((prand()%ARENA_W)<<1)+ARENA_START_X,((prand()%ARENA_H)<<1)+ARENA_START_Y,POWERUP_START+4))
         PlacePowerUp(((prand()%ARENA_W)<<1)+ARENA_START_X,((prand()%ARENA_H)<<1)+ARENA_START_Y,POWERUP_START+4);
   }
#else
   for(i=0;i<t;i++){
      if(!PlacePowerUp(((prand()%ARENA_W)<<1)+ARENA_START_X,((prand()%ARENA_H)<<1)+ARENA_START_Y,POWERUP_START+4))
         PlacePowerUp(((prand()%ARENA_W)<<1)+ARENA_START_X,((prand()%ARENA_H)<<1)+ARENA_START_Y,POWERUP_START+4);
   }
#endif

   t = player_raw_bomb_bonus(p);
   for(i=0;i<t;i++){
      if(!PlacePowerUp(((prand()%ARENA_W)<<1)+ARENA_START_X,((prand()%ARENA_H)<<1)+ARENA_START_Y,POWERUP_START+8))
         PlacePowerUp(((prand()%ARENA_W)<<1)+ARENA_START_X,((prand()%ARENA_H)<<1)+ARENA_START_Y,POWERUP_START+8);
   }
}


static void StunPlayer(u8 p){
   /* A moving bomb may remain adjacent to a player after impact.  Repeated
      kicks must not restart the stun timer/animation every frame. */
   if(mb_pl[p].state&STUNNED)
      return;
   mb_pl[p].state |= STUNNED;
   mb_pl[p].wait = STUNLENGTH;
   mb_pl[p].frame = 0;
   mb_pl[p].ftime = 10;
   EX_VOICE_NR(MB_VOICE_STUCK);
}

void KillPlayer(u8 p){
#if MAP == 15
   mb_pl[p].attrb&=(u8)~FALLING;
#endif
#if MAP == 17
   /* A respawned/ghost player must choose a fresh direction rather than
      inheriting the direction from the life that just ended. */
   nonstop_slide_mask&=(u8)~(1u<<p);
   nonstop_tunnel_state[p]=0;
#endif
#ifdef MEGABOMBER_ADPCM
   /* The death call is the highest-priority auxiliary event.  PLAYER_DIE_FX
      maps to an explosion in the ADPCM backends; firing it first used to
      protect that clip and reject the same-priority death voice. */
   MbAdpcmTriggerVoice(MB_VOICE_DEATH,255,true);
#else
   TriggerFx(PLAYER_DIE_FX,255,false);
#endif
   mb_pl[p].state = DYING;
   mb_pl[p].offset = 0;
   mb_pl[p].frame = 0;
   mb_pl[p].ftime = 14;
   mb_pl[p].wait = 255;//set killer to NULL, FindKiller() will set it if applicable

   // Do not clear powerups here. They are dispersed after the death
   // animation completes. The dying state prevents normal control/use.
}

bool BombHasLineToPlayer(u8 b, u8 p){
   u8 bx = mb_bm[b].x;
   u8 by = mb_bm[b].y;
   u8 px = mb_pl[p].x;
   u8 py = mb_pl[p].y;
#if MAP == 28
   u8 range = (mb_bm[b].owner>=MAX_PLAYERS)?2U:(u8)(GetPlayerRange(mb_bm[b].owner)<<1);
#else
   u8 range = (u8)(GetPlayerRange(mb_bm[b].owner)<<1);
#endif
   u8 dist;
   u8 t;

   u8 dx=MbU8Diff(bx,px);
   u8 dy=MbU8Diff(by,py);

   if(dx < 2 && dy < 2)
      return true;

   if(dx < 2){
      dist = dy;
      if(dist > range)
         return false;

      if(by < py){
         for(u8 y=(u8)(by+2);y<py;y+=2){
            t = GetMapTile(bx,y);
            if(IsSolidForFire(t))
               return false;
         }
      }else{
         for(u8 y=(u8)(by-2);y>py;y-=2){
            t = GetMapTile(bx,y);
            if(IsSolidForFire(t))
               return false;
         }
      }
      return true;
   }

   if(dy < 2){
      dist = dx;
      if(dist > range)
         return false;

      if(bx < px){
         for(u8 x=(u8)(bx+2);x<px;x+=2){
            t = GetMapTile(x,by);
            if(IsSolidForFire(t))
               return false;
         }
      }else{
         for(u8 x=(u8)(bx-2);x>px;x-=2){
            t = GetMapTile(x,by);
            if(IsSolidForFire(t))
               return false;
         }
      }
      return true;
   }

   return false;
}

u8 FindKiller(u8 p){//for this player killed, determine who's bomb it was so he get's credit in modes that this matters
   u8 closestdist = 255;
   u8 closest = 255;

   for(u8 i=0;i<MAX_BOMBS;i++){
      if(mb_bm[i].owner == 255 || mb_bm[i].timer >= EXPLODETIME)
         continue;
#if MAP == 28
      if(mb_bm[i].owner>=MAX_PLAYERS) /* stage hazard never awards a kill */
         continue;
#endif

      if(BombHasLineToPlayer(i,p)){
         u8 dist = (u8)(MbU8Diff(mb_bm[i].x,mb_pl[p].x)+MbU8Diff(mb_bm[i].y,mb_pl[p].y));
         if(dist < closestdist){
            closestdist = dist;
            closest = i;
         }
      }
   }

   if(closest != 255)
      return mb_bm[closest].owner;

   return 255;//didn't find the killer
}

/* Normalize a bomb to the 16x16 gameplay metatile grid.  Player positions
   can sit on the intervening 8x8 coordinate while moving; bombs cannot.  Use
   the same facing-dependent choice the original PlaceBomb() used so pickup,
   placement and throws all choose the same neighboring cell. */
static void AlignBombGrid(u8 *x,u8 *y,u8 dir){
   if(((u8)(*x-ARENA_START_X))&1U){
      if(dir & RIGHT) (*x)--;
      else            (*x)++;
   }else if(((u8)(*y-ARENA_START_Y))&1U){
      if(dir & UP) (*y)++;
      else         (*y)--;
   }
}

void PlaceBomb(u8 p){
   mb_pl[p].state ^= BOMB;

	if(player_bombs_out(p) >= player_max_bombs(p))
		return;

   u8 b = FindOpenBomb();

   if(b == 255)//no free bomb
      return;

   u8 x = mb_pl[p].x;
   u8 y = mb_pl[p].y;
   //mb_bm[b].x = x;
   //mb_bm[b].y = y;
   mb_bm[b].offset = 0;



   u8 state = mb_pl[p].state;
   AlignBombGrid(&x,&y,state);
   
   if(IsSolid(GetMapTile(x,y)))//blocked
      return;
#if MAP == 28
   /* The purple-marked Coliseum floor is walkable/fire-passable, but a player
      may not plant a bomb on it. Kicked/thrown/environmental bombs may cross. */
   if(PyramidIsNoBombTile(GetMapTile(x,y)))
      return;
#endif

   mb_bm[b].x = x;
   mb_bm[b].y = y;
   mb_bm[b].owner = p;
#ifdef MEGABOMBER_COPROC
   if(p == mb_stat_local_p && !MbReplayPlaying() && mb_stat_rd[0] < 255u)
      mb_stat_rd[0]++;
#endif
   mb_bm[b].timer = BOMBSTARTTIME;
   mb_bm[b].offset = 0;
   mb_bm[b].state = 0;
   mb_bm[b].throw_mid = 0;
   BotDangerQueueBomb(b);
#if MAP == 6 || MAP == 10
   Map5SeeSawBombArrive(b);
#endif
   //SetMapTile(x,y,10);

   TriggerFx(PLANT_BOMB_FX,255,true);
}

void GrabBomb(u8 p){//press once to pick up a bomb, again to throw it
   mb_pl[p].state &= (u8)~GRAB;

   if(!(mb_pl[p].attrb & GLOVE))//no glove, can't interact with carried bombs
      return;

   u8 dir = mb_pl[p].state & 0b00001111;
   if(!(dir & (UP|DOWN|LEFT|RIGHT)))
      dir = DOWN;
   /* Carrying is stationary.  Clear a MOVE bit left by the frame which
      initiated the pickup (and suppress bomb placement while the glove is
      occupied), but preserve the chosen throw-facing direction. */
   mb_pl[p].state = dir;

   u8 carried=GetCarriedBomb(p);
   if(carried != 255){
      ThrowBomb(mb_pl[p].x,mb_pl[p].y,dir,6,carried);
      mb_pl[p].anim=2;
      mb_pl[p].anim_timer=(SEC>>2);
      mb_pl[p].frame=0;
      mb_pl[p].ftime=0;
#ifdef MEGABOMBER_ADPCM
      /* EX uses the spoken throw callout as the complete throw sound. */
      MbAdpcmTriggerVoice(MB_VOICE_THROW,255,true);
#else
      TriggerFx(THROW_BOMB_FX,255,true);
#endif
      return;
   }

   /* A bomber hidden beneath either igloo/pyramid may not reach down through
      the roof layer to pick up a ground bomb.  Already-carried bombs remain
      throwable, so this guard intentionally comes after the carry branch. */
#if MAP == 2
   if(Map12UnderIgloo(mb_pl[p].x,mb_pl[p].y))
      return;
#elif MAP == 27
   if(Map27UnderIgloo(mb_pl[p].x,mb_pl[p].y))
      return;
#endif

   for(u8 i=0;i<MAX_BOMBS;i++){
      if(mb_bm[i].owner == 255)
         continue;
      if(mb_bm[i].state & (MOVE|THROWN|EXPLODE|CARRIED))
         continue;

      if(MbU8Diff(mb_bm[i].x,mb_pl[p].x) < 2 && MbU8Diff(mb_bm[i].y,mb_pl[p].y) < 2){//standing on the bomb
#if MAP == 28
         RestoreMapTile(mb_bm[i].x,mb_bm[i].y);
#else
         SetMapTile(mb_bm[i].x,mb_bm[i].y,FLOOR_START);
#endif
         mb_bm[i].state = CARRIED | dir;
         mb_bm[i].offset = p; /* carrier player */
         mb_bm[i].throw_mid = 0;
         mb_bm[i].x = mb_pl[p].x;
         mb_bm[i].y = mb_pl[p].y;
         mb_pl[p].anim=1;
         mb_pl[p].anim_timer=(SEC>>2);
         mb_pl[p].frame=0;
         mb_pl[p].ftime=0;
#ifdef MEGABOMBER_ADPCM
         MbAdpcmTriggerSfx(MB_SFX_PICKUP,255,true);
#else
         TriggerFx(HIT_FLOOR_FX,255,true);
#endif
         return;
      }
   }
}

/* Return the first player overlapped by a moving bomb at a prospective
   sub-tile offset. Coordinates are evaluated in pixels so a bomb cannot skip
   through a player who is themselves between 8x8 tile positions. */
static u8 MovingBombImpactPlayer(u8 b,u8 dir,u8 off,bool guard_only){
   u16 bx=(u16)mb_bm[b].x<<3, by=(u16)mb_bm[b].y<<3;
   if(dir&UP) by-=off; else if(dir&DOWN) by+=off;
   else if(dir&LEFT) bx-=off; else bx+=off;

   for(u8 p=0;p<MAX_PLAYERS;p++){
      if(mb_pl[p].x==255 || mb_pl[p].state==DYING || (mb_pl[p].attrb2&GHOST))
         continue;
#if MAP == 16
      if(mb_bm[b].throw_mid==MAGNET_GRACE_MARK && p==mb_bm[b].owner)
         continue;
#endif
#if MAP == 15
      if(Map15FallActive(p))
         continue;
#endif
      u8 ps=mb_pl[p].state;
      if(guard_only && !(ps&STUNNED) && mb_pl[p].wait!=STUN_RECOVERY_GUARD)
         continue;
      u16 px=(u16)mb_pl[p].x<<3, py=(u16)mb_pl[p].y<<3;
      if(mb_pl[p].offset && (ps&MOVE)){
         if(ps&UP) py-=mb_pl[p].offset; else if(ps&DOWN) py+=mb_pl[p].offset;
         else if(ps&LEFT) px-=mb_pl[p].offset; else if(ps&RIGHT) px+=mb_pl[p].offset;
      }
      if(bx<px+16U && bx+16U>px && by<py+16U && by+16U>py)
         return p;
   }
   return 255;
}

/* Put a kicked bomb back on the last legal 16x16 gameplay cell before an
   impact. bomb_x/y advance in 8-pixel subtiles, so an odd relative coordinate
   is the half-cell that must be undone when motion stops. Restore the exposed
   leading 8x8 edge before snapping back; otherwise an odd-position tile bomb
   can leave one stale bomb column/row behind in VRAM. */
static void StopMovingBombAtPlayer(u8 b,u8 dir,u8 p){
   bool can_stun=(mb_bm[b].throw_mid!=KICK_GRACE_MARK);
   if(((u8)(mb_bm[b].x-ARENA_START_X))&1){
      if(dir&RIGHT){
         RestoreMapSubTile((u8)(mb_bm[b].x+1),mb_bm[b].y);
         RestoreMapSubTile((u8)(mb_bm[b].x+1),(u8)(mb_bm[b].y+1));
         --mb_bm[b].x;
      }else if(dir&LEFT){
         RestoreMapSubTile(mb_bm[b].x,mb_bm[b].y);
         RestoreMapSubTile(mb_bm[b].x,(u8)(mb_bm[b].y+1));
         ++mb_bm[b].x;
      }
   }
   if(((u8)(mb_bm[b].y-ARENA_START_Y))&1){
      if(dir&DOWN){
         RestoreMapSubTile(mb_bm[b].x,(u8)(mb_bm[b].y+1));
         RestoreMapSubTile((u8)(mb_bm[b].x+1),(u8)(mb_bm[b].y+1));
         --mb_bm[b].y;
      }else if(dir&UP){
         RestoreMapSubTile(mb_bm[b].x,mb_bm[b].y);
         RestoreMapSubTile((u8)(mb_bm[b].x+1),mb_bm[b].y);
         ++mb_bm[b].y;
      }
   }
   mb_bm[b].offset=0;
   mb_bm[b].state=0;
   mb_bm[b].throw_mid=0;
   BotDangerQueueBomb(b);
   SetMapTile(mb_bm[b].x,mb_bm[b].y,BOMB_START+(bomb_frame(b)<<2));
   if(can_stun) StunPlayer(p);
}

static bool BombKickBlocked(u8 b,u8 dir){
   u8 x=mb_bm[b].x;
   u8 y=mb_bm[b].y;

   /* A kick is an action only if the bomb can actually begin moving.  Test
      the leading 8x8 edge before changing bomb_state or firing the SFX; this
      prevents a player held against a wall from retriggering KICK every frame. */
   bool blocked;
   if(dir & UP){
      if(y<=ARENA_START_Y) return true;
      blocked=IsSolid(GetMapTile(x,y-1)) || IsSolid(GetMapTile(x+1,y-1));
   }else if(dir & DOWN){
      if(y>=ARENA_END_Y) return true;
      blocked=IsSolid(GetMapTile(x,y+2)) || IsSolid(GetMapTile(x+1,y+2));
   }else if(dir & LEFT){
      if(x<=ARENA_START_X) return true;
      blocked=IsSolid(GetMapTile(x-1,y)) || IsSolid(GetMapTile(x-1,y+1));
   }else{
      if(x>=ARENA_END_X) return true;
      blocked=IsSolid(GetMapTile(x+2,y)) || IsSolid(GetMapTile(x+2,y+1));
   }
   return blocked;
}

void KickBomb(u8 x, u8 y, u8 dir){
	u8 b = FindBomb(x,y,GetMapTile(x,y));
	if(b == 255)
		return;
#if MAP == 19
   /* A bomb already resident on an arrow is launched in the arrow direction,
      so collision is tested against the path it will actually take. */
   { u8 adir=Map18ArrowDir(mb_bm[b].x,mb_bm[b].y); if(adir) dir=adir; }
#elif MAP == 22
   { u8 adir=CurvebombArrowDir(mb_bm[b].x,mb_bm[b].y); if(adir) dir=adir; }
#endif
	if(BombKickBlocked(b,dir) || MovingBombImpactPlayer(b,dir,1,true)!=255)
		return;

	mb_bm[b].state = MOVE | dir;
   /* No impact stun until this kick reaches the next full 16x16 metatile. */
   mb_bm[b].throw_mid = KICK_GRACE_MARK;
#ifdef MEGABOMBER_ADPCM
   MbAdpcmTriggerSfx(MB_SFX_KICK,255,true);
#else
   EX_SFX(MB_SFX_KICK);
#endif
}

bool TryKickBombAt(u8 x, u8 y, u8 t, u8 dir){
	u8 b = FindBomb(x,y,t);
	if(b == 255)
		return false;
#if MAP == 19
   { u8 adir=Map18ArrowDir(mb_bm[b].x,mb_bm[b].y); if(adir) dir=adir; }
#elif MAP == 22
   { u8 adir=CurvebombArrowDir(mb_bm[b].x,mb_bm[b].y); if(adir) dir=adir; }
#endif
	if(BombKickBlocked(b,dir) || MovingBombImpactPlayer(b,dir,1,true)!=255)
		return false;

	mb_bm[b].state = MOVE | dir;
   /* No impact stun until this kick reaches the next full 16x16 metatile. */
   mb_bm[b].throw_mid = KICK_GRACE_MARK;
#ifdef MEGABOMBER_ADPCM
   MbAdpcmTriggerSfx(MB_SFX_KICK,255,true);
#else
   EX_SFX(MB_SFX_KICK);
#endif
	return true;
}

void ThrowBomb(u8 sx, u8 sy, u8 dir, u8 mag, u8 b){
   /* A carried bomb inherits the player's 8x8 position.  Snap that position
      before constructing the arc, otherwise a horizontal throw can preserve
      an even Y (one subtile below/above the legal metatile row) all the way to
      landing. */
   AlignBombGrid(&sx,&sy,dir);

   mb_bm[b].x = sx<<3; /* sprite coordinates while airborne */
   mb_bm[b].y = sy<<3;
   mb_bm[b].state = THROWN|dir;

   /* While THROWN, bomb_offset is remaining travel in pixels rather than an
      absolute target coordinate.  That makes edge wrapping natural and costs
      no extra SRAM: normal/kicked bombs still reuse bomb_offset as before.
      All current throw magnitudes fit comfortably in one byte. */
   mb_bm[b].offset = (u8)(mag<<3);
   mb_bm[b].throw_mid = mb_bm[b].offset>>1;
}


#if MAP == 24
/* One bounded PIPE PANIC blast ray. Pipes remain visually untouched; a valid
   exposed end fans the unchanged remaining range out of every other endpoint
   in that component. The authored components do not aim an exit into another
   valid pipe entrance, so secondary rays deliberately treat any later pipe as
   solid and recursion depth is fixed at one. */
static void PipePanicBlastRay(u8 sx,u8 sy,u8 dir,u8 cells,u8 fframe,
                              u8 bframe,bool end,u8 allow_pipe){
   u8 x=sx,y=sy;
   u8 vertical=(u8)((dir&(UP|DOWN))!=0);
   u8 linebase=vertical?FIRE_VERT:FIRE_HORZ;
   u8 tipbase;
   if(dir==UP) tipbase=FIRE_TOP_TIP;
   else if(dir==DOWN) tipbase=FIRE_BOTTOM_TIP;
   else if(dir==LEFT) tipbase=FIRE_LEFT_TIP;
   else tipbase=FIRE_RIGHT_TIP;

   for(u8 step=0;step<cells;step++){
      if(dir==UP){ if(y<=ARENA_START_Y) break; y=(u8)(y-2); }
      else if(dir==DOWN){ if(y>=ARENA_END_Y) break; y=(u8)(y+2); }
      else if(dir==LEFT){ if(x<=ARENA_START_X) break; x=(u8)(x-2); }
      else { if(x>=ARENA_END_X) break; x=(u8)(x+2); }

      if(PipePanicMaskAt(x,y)){
         if(allow_pipe){
            u8 entry=PipePanicFindEntry(x,y,dir);
            if(entry!=255){
               u8 comp=PipePanicEndpointComponent(entry);
               u8 remain=(u8)(cells-step); /* entering the pipe costs 0 range */
               for(u8 e=0;e<PIPE_PANIC_ENDPOINT_COUNT;e++){
                  if(e==entry || PipePanicEndpointComponent(e)!=comp) continue;
                  PipePanicBlastRay(PipePanicEndpointX(e),PipePanicEndpointY(e),
                                    PipePanicEndpointDir(e),remain,fframe,bframe,
                                    end,0);
               }
            }
         }
         break;
      }

      u8 t=GetMapTile(x,y);
      if(IsSolidForFire(t)){
         if(!end){
            if(IsBlock(t)) SetMapTile(x,y,(BLOCK_START+4)+(bframe<<2));
         }else if(IsBlock(t))
            DestroyBlock(x,y);
         break;
      }

      if(end){
         RestoreMapTile(x,y);
         continue;
      }

      bool tip=(step==(u8)(cells-1));
      if(IsCenterFire(t)){
      }else if(vertical ? IsHorizontalFire(t) : IsVerticalFire(t)){
         SetMapTile(x,y,FIRE_CENTER+fframe);
      }else if(!tip){
         SetMapTile(x,y,linebase+fframe);
      }else if(t<FIRE_START || t>FIRE_END || IsTipFire(t)){
         SetMapTile(x,y,tipbase+fframe);
      }
   }
}
#endif

void ExplodeBomb(u8 b){
#if MAP == 4 || MAP == 5
   /* Four original ray lengths fit in the two movement bytes, unused during
      EXPLODE. This prevents moving scenery from changing a live blast's reach
      or stranding fire during cleanup, without spending any extra SRAM. */
   bool first=(mb_bm[b].offset==255);
   if(first){
      u8 reach=GetPlayerRange(mb_bm[b].owner);
      mb_bm[b].offset=mb_bm[b].throw_mid=(u8)(reach|(reach<<4));
   }
#endif
#if MAP == 15
   /* A thrown bomb may leave its old arc midpoint in bomb_throw_mid. On the
      first explosion frame, recycle the byte as this explosion's push mask. */
   if(mb_bm[b].timer == EXPLODETIME-1)
      mb_bm[b].throw_mid=0;
#endif
#if MAP == 28
   u8 range = (mb_bm[b].owner>=MAX_PLAYERS)?2U:(u8)(GetPlayerRange(mb_bm[b].owner)*2U);
#else
   u8 range = GetPlayerRange(mb_bm[b].owner)*2;//TODO? COULD CHANGE VIA PICKUP DURING EXPLOSION
#endif
#if MAP == 4 || MAP == 5
   range=26; /* Scan the saved lengths, even if the owner's range changes. */
#endif
   u8 x = mb_bm[b].x;
   u8 y = mb_bm[b].y;
#if MAP == 25
   /* Ten authored dissolve frames fit the 30-tick explosion exactly: each
      frame is held for three ticks. */
   u8 bframe=(u8)((EXPLODETIME-1U-mb_bm[b].timer)/3U);
   if(bframe>9U) bframe=9U;
#elif MAP == 26 || MAP == 28
   /* Seven authored block-dissolve frames.  A four-tick cadence uses all seven
      cheaply; the final frame naturally owns the last six explosion ticks. */
   u8 bframe=(u8)((EXPLODETIME-1U-mb_bm[b].timer)>>2);
   if(bframe>6U) bframe=6U;
#elif MAP == 3 || MAP == 17 || MAP == 18 || MAP == 19
   /* Six authored dissolve frames (NINJA HOUSE, NONSTOP family): five ticks
      each across the 30-tick explosion. */
   u8 bframe=(u8)((EXPLODETIME-1U-mb_bm[b].timer)/5U);
   if(bframe>5U) bframe=5U;
#else
   u8 bframe = bomb_frame(b);
#endif
#if MAP == 16
   if(bframe>3U) bframe=3U;
#endif
   u8 fframe = fire_frame(b);
   u8 t;
   bool end = false;
   
   if(mb_bm[b].timer == 0){
      end = true;
      RestoreMapTile(x,y);
	  fframe = 0;//blank out fire
	  mb_bm[b].owner = 255;
//	  mb_bm[b].state = 0;
   }
   else if(mb_bm[b].timer == (EXPLODETIME-2)){
#ifdef MEGABOMBER_ADPCM
      /* Rotate naturally among the three supplied blast recordings. The
         protected attack window prevents a chain reaction from chopping the
         front off the previous blast on the single EX effect voice. */
      MbAdpcmTriggerSfx((u8)(MB_SFX_EXPLODE1+(prand()%3u)),255,false);
#else
      EX_SFX_NR((u8)(MB_SFX_EXPLODE1+(prand()%3u)));
#endif
   }
   else if(
#if MAP == 4 || MAP == 5
      !first &&
#endif
      (t = GetMapTile(x,y)) == FIRE_CENTER+((fframe)*28)){//same frame is already drawn, don't bother(this is expensive!)
      return;
   }
   else{
   //No need, block nullifies bomb.
      //if(!IsBlock(t))//Did a block fall on it? Then don't draw center fire
         SetMapTile(x,y,FIRE_CENTER+((fframe)*28));
   }   



#if MAP == 24
   fframe *= 28;
   u8 pipe_cells=(u8)(range>>1);
   PipePanicBlastRay(x,y,UP,pipe_cells,fframe,bframe,end,1);
   PipePanicBlastRay(x,y,DOWN,pipe_cells,fframe,bframe,end,1);
   PipePanicBlastRay(x,y,LEFT,pipe_cells,fframe,bframe,end,1);
   PipePanicBlastRay(x,y,RIGHT,pipe_cells,fframe,bframe,end,1);
#else
   /* One shared ray body replaces four near-identical U/D/L/R copies.  The
      inner direction order remains UP,DOWN,LEFT,RIGHT for every distance, so
      block destruction, prand() use, overlap drawing, and network-deterministic
      gameplay happen in exactly the same order as before. */
   u8 active=(UP|DOWN|LEFT|RIGHT);

   fframe *= 28;

   for(u8 i=2;i<=range;i+=2){
      bool tip=(i==range);
      for(u8 dir=UP;dir<=RIGHT;dir<<=1){
         if(!(active&dir))
            continue;
#if MAP == 4 || MAP == 5
         u8 *lengths=(dir&(UP|DOWN))?&mb_bm[b].offset:&mb_bm[b].throw_mid;
         u8 shift=(dir&(DOWN|RIGHT))?4:0;
         u8 reach=(u8)((*lengths>>shift)&15);
         if((i>>1)>reach){ active&=(u8)~dir; continue; }
         tip=((i>>1)==reach);
#endif

         u8 tx=x,ty=y;
         u8 linebase,tipbase;
         bool vertical=(dir&(UP|DOWN))!=0;

         if(vertical){
            linebase=FIRE_VERT;
            if(dir&UP){
               if(i>(u8)(y-ARENA_START_Y)){ active&=(u8)~dir; continue; }
               ty=(u8)(y-i);
               tipbase=FIRE_TOP_TIP;
            }else{
               if((u8)(y+i)>ARENA_END_Y){ active&=(u8)~dir; continue; }
               ty=(u8)(y+i);
               tipbase=FIRE_BOTTOM_TIP;
            }
         }else{
            linebase=FIRE_HORZ;
            if(dir&LEFT){
               if(i>(u8)(x-ARENA_START_X)){ active&=(u8)~dir; continue; }
               tx=(u8)(x-i);
               tipbase=FIRE_LEFT_TIP;
            }else{
               if((u8)(x+i)>ARENA_END_X){ active&=(u8)~dir; continue; }
               tx=(u8)(x+i);
               tipbase=FIRE_RIGHT_TIP;
            }
         }

         t=GetMapTile(tx,ty);
#if MAP == 5
         if(!first && Map4SandManContains(tx,ty))
            t=Map4SandManLogicalTile(tx,ty);
#elif MAP == 4
         /* A cart arriving after ignition hides this cell, but cannot cut off
            the remaining original ray or be erased by its cleanup. */
         if(!first && IsCartTile(t)) continue;
#endif
         if(IsSolidForFire(t)){
#if MAP == 4 || MAP == 5
            if(first){
               u8 stop=(u8)((i>>1)-(IsBlock(t)?0:1));
               *lengths=(u8)((*lengths&~(15<<shift))|(stop<<shift));
            }
#endif
#if MAP == 15
            if(!end && IsWall(t) && !(mb_bm[b].throw_mid&dir)){
               mb_bm[b].throw_mid|=dir;
               Map14TryPushRock(tx,ty,dir);
            }
#endif
            if(!end){
               if(IsBlock(t))
                  SetMapTile(tx,ty,(BLOCK_START+4)+(bframe<<2));
            }else if(IsBlock(t))
               DestroyBlock(tx,ty);

            active&=(u8)~dir;
            continue;
         }

         if(end)
            RestoreMapTile(tx,ty);
         else if(IsCenterFire(t)){
         }
         else if(vertical ? IsHorizontalFire(t) : IsVerticalFire(t))
            /* Preserve the historical overlap expression byte-for-byte in
               meaning; this pass is code compaction, not a fire-art change. */
            SetMapTile(tx,ty,FIRE_CENTER+((fframe)*28));
         else if(!tip)
            SetMapTile(tx,ty,linebase+fframe);
         else if(t<FIRE_START || t>FIRE_END || IsTipFire(t))
            SetMapTile(tx,ty,tipbase+fframe);
      }
      if(!active)
         break;
   }

#endif
}

bool IsGhost(u8 i){
   return mb_pl[i].attrb2 & GHOST;
}

/* Ghost perimeter helpers: edge 0=left,1=top,2=right,3=bottom and the
   row/column index on that edge (row for left/right, column for top/bottom).
   Positions 11 and 27 are same-cell duplicates of 10 and 28 that exist only
   so a ghost can turn a corner. */
static __attribute__((noinline)) u8 GhostEdge(u8 pos){
   if(pos<12U) return 0;
   if(pos<27U) return 1;
   if(pos<39U) return 2;
   return 3;
}
static __attribute__((noinline)) u8 GhostCell(u8 pos){
   if(pos<12U) return (pos>10U)?10U:pos;
   if(pos<27U) return (u8)(pos-12U);
   if(pos<39U) return (u8)(((pos<28U)?28U:pos)-28U);
   return (u8)(GHOST_PERIMETER_LAST-pos);
}

void UpdateGhostBomber(u8 p){
/* player_x is a compact clockwise perimeter coordinate:
     0..11  left edge (bottom -> top transition)
    12..26  top edge  (left -> right)
    27..38  right edge (top -> bottom)
    39..53  bottom edge (right -> left)
   The paired corner positions preserve the existing smooth turn behavior. */
   if(--mb_pl[p].ftime > 254){
      mb_pl[p].ftime = 8;
      if(++mb_pl[p].frame > 3) mb_pl[p].frame = 0;
   }

   if((mb_pl[p].state & MOVE) && (mb_pl[p].state & (LEFT|RIGHT))){
      mb_pl[p].offset += 2;
      if(mb_pl[p].offset > 15){
         mb_pl[p].offset = 0;
         if(mb_pl[p].state & LEFT){
            if(!mb_pl[p].x) mb_pl[p].x=GHOST_PERIMETER_LAST;
            else --mb_pl[p].x;
         }else{
            if(mb_pl[p].x>=GHOST_PERIMETER_LAST) mb_pl[p].x=0;
            else ++mb_pl[p].x;
         }

         /* Only the two same-cell duplicates (11 = row 0 left, 27 = row 0
            right) are pass-through.  Previously every corner position forced
            MOVE, so a ghost could never stop - and therefore never throw - on
            row 10 or columns 0/14. */
         if(mb_pl[p].x==11 || mb_pl[p].x==27){
            mb_pl[p].state |= MOVE;
            return;
         }
         mb_pl[p].state ^= MOVE;
      }
   }

   if(mb_pl[p].offset) return;

   if(mb_pl[p].state & BOMB){
      mb_pl[p].state ^= BOMB;
      if(!player_bombs_out(p)){
         u8 b = FindOpenBomb();
         if(b == 255) return;
         mb_bm[b].owner = p;
         mb_bm[b].timer = BOMBSTARTTIME;

         /* Every perimeter position now has a legal inward throw.  The paired
            corner positions (11/12 and 27/28) share the same arena corner, so
            clamp only those orientation-transition copies instead of skipping
            them and accidentally allocating a bomb that never launches. */
         if(mb_pl[p].x < 12U){ /* left: bottom row is pos 0 */
            u8 q=mb_pl[p].x>10U?10U:mb_pl[p].x;
            ThrowBomb(ARENA_START_X,
                      (u8)(ARENA_START_Y+((10U-q)<<1)),RIGHT,8,b);
         }else if(mb_pl[p].x < 27U){ /* top: 12..26 maps x=0..28 */
            ThrowBomb((u8)(ARENA_START_X+((mb_pl[p].x-12U)<<1)),
                      ARENA_START_Y,DOWN,6,b);
         }else if(mb_pl[p].x < 39U){ /* right */
            u8 q=mb_pl[p].x<28U?28U:mb_pl[p].x;
            ThrowBomb(ARENA_END_X,
                      (u8)(ARENA_START_Y+((q-28U)<<1)),LEFT,8,b);
         }else{ /* bottom: 39..53 maps x=28..0 */
            ThrowBomb((u8)(ARENA_START_X+((GHOST_PERIMETER_LAST-mb_pl[p].x)<<1)),
                      ARENA_END_Y,UP,6,b);
         }
      }
   }
}


void UpdatePlayers(){

   u8 state;
   u8 t;
   u8 x,y;
//   int off;
   for(u8 i=0;i<MAX_PLAYERS;i++){
#if MAP == 5
      /* Portal travel owns the player while player_x/y use the 255 sentinel.
         Tick it before the generic sentinel skip or the state machine stalls. */
      if(Map4PortalPlayerActive(i)){
         Map4PortalTickPlayer(i);
         continue;
      }
#elif MAP == 7 || MAP == 3
      if(Map6TrapPlayerActive(i)){
         Map6TrapTickPlayer(i);
         continue;
      }
#if MAP == 3
      if(NinjaTrampActive(i)){
         NinjaTrampTick(i);
         continue;
      }
#endif
#elif MAP == 26
      if(AncientTrapPlayerActive(i)){
         AncientTrapTickPlayer(i);
         /* Source travel owns a hidden player.  At the destination the player
            is intentionally visible and may move while the 4/24/4 door
            animation continues underneath. */
         if(mb_pl[i].x==255)
            continue;
      }
#elif MAP == 17
      if(NonstopTunnelPlayerActive(i)){
         NonstopTunnelTickPlayer(i);
         continue;
      }
#elif MAP == 8
      if(Map8HopActive(i)){
         Map8HopTick(i);
         continue;
      }
#endif
      if(mb_pl[i].x == 255)//player is being handled by a special case, dont think for this one
	     continue;

	  if(mb_pl[i].attrb2 & GHOST){
	     if((gameoptions & USEGHOST) && (!(gameoptions & USEBLITZ) || roundtime > (60*SEC)))//ghosts are disabled during Blitz/sudden-death only
	        UpdateGhostBomber(i);//see above
         
		 continue;       
	  }

#if MAP == 15
      if(Map15FallActive(i)){
         Map15FallTick(i);
         continue;
      }
#endif

      state = mb_pl[i].state;

      /* The frame immediately after stun clears is the first frame on which
         Input() can accept movement again. Keep the kick guard through the
         preceding recovery frame, then release it here after input sampling. */
      if(!(state&STUNNED) && mb_pl[i].wait==STUN_RECOVERY_GUARD)
         mb_pl[i].wait=0;
      
	  if(state == DYING){
	     if(!(--mb_pl[i].ftime)){
		    mb_pl[i].ftime = 14;
		    if((++mb_pl[i].frame) > 3){//done with death animation
			   if(!(gamestate & VICTORY) && mb_pl[i].wait != 255){//ghost replacement only while the round is still live
                  t = mb_pl[i].wait;
				  if(mb_pl[t].attrb2 & GHOST && roundtime > 60*SEC){//the killer was a ghost, bring him back to life           
					 mb_pl[t].x = mb_pl[i].x;
					 mb_pl[t].y = mb_pl[i].y;
					 mb_pl[t].state = 0;
					 mb_pl[t].offset = 0;
					 mb_pl[t].frame = 0;
					 mb_pl[t].ftime = 0;
					 /* Ghost state discarded every pickup, including the base speed bit. */
					 mb_pl[t].attrb2 = (u8)(1U|INVULN_FULL);
#if MAP == 21
					 /* DECKED OUT is a fully-powered stage rule, not pickup
					    progression: a revived ghost gets the same loadout as
					    the round start (max fire/bombs, throw and kick). */
					 mb_pl[t].attrb|=(u8)(GLOVE|BOOT|0x07);
					 mb_pl[t].attrb2|=(u8)(PLAYER_BOMB_BONUS_MAX<<PLAYER_BOMB_SHIFT);
#elif MAP == 22
					 mb_pl[t].attrb|=BOOT;     /* CURVEBOMB: everyone has kick */
#elif MAP == 12
					 /* ROAD CLOSED: everyone runs at max speed (no speed pickups) */
					 mb_pl[t].attrb2=(u8)(PLAYER_SPEED_MAX|INVULN_FULL);
#endif
			      }
			   }
			   DispersePowerups(i);//disperse his powerups around the map
			   //Now determine the players position as a ghost(only player_x is used for ghost)
			   mb_pl[i].attrb2 = GHOST;//get rid of all powerups
			   mb_pl[i].attrb = mb_pl[i].attrb & TEAM2;//save team bit
			   mb_pl[i].state = 0;
			   mb_pl[i].offset = 0;//make sure the ghost can recieve input
			   x = mb_pl[i].x/2; y = mb_pl[i].y/2;
               {
                  u8 dt=y, db=(u8)(10U-y), dl=x, dr=(u8)(14U-x);
                  if(dt<=dl && dt<=dr && dt<=db)      mb_pl[i].x=(u8)(12U+x);
                  else if(db<=dl && db<=dr)           mb_pl[i].x=(u8)(GHOST_PERIMETER_LAST-x);
                  else if(dl<=dr)                     mb_pl[i].x=(u8)(10U-y);
                  else                                mb_pl[i].x=(u8)(28U+y);
               }
               
			   /*if(i == 0){//human player, respawn him for debugging
			      mb_pl[i].state = 0;
                  mb_pl[i].x = mb_pl[i].y = 2;
				  mb_pl[i].ftime = 0;
				  mb_pl[i].frame = 0;
				  mb_pl[i].offset = 0;
			   }
			   */
			}
         }
		 continue;
	  }
#if MAP == 4 || (MAP == 20 && MYSTERY_CART_GIMMICK)
      /* The special-level state machine owns cart riders completely. */
      if(mb_pl[i].attrb & INCART)
         continue;
#endif

      x = mb_pl[i].x; y = mb_pl[i].y;

      //First thing, check to see if player is hit with fire against actual vram
	  if(!(gamestate & VICTORY)){
	     if(IsFire(GetMapTile(x+0,y+0)) || 
	        IsFire(GetMapTile(x+1,y+0)) || 
	        IsFire(GetMapTile(x+0,y+1)) || 
	        IsFire(GetMapTile(x+1,y+1))  ){
			if(!(mb_pl[i].attrb2 & INVULN_MASK)){
				KillPlayer(i);
				mb_pl[i].wait = FindKiller(i);//keep track of who killed him
#ifdef MEGABOMBER_COPROC
				if(!MbReplayPlaying() && mb_pl[i].wait == mb_stat_local_p){
				   u8 idx=(i == mb_stat_local_p)?2u:1u;
				   if(mb_stat_rd[idx] < 255u) mb_stat_rd[idx]++;
				}
#endif
				continue;
			}
	     }
		 if((roundtime%(SEC/2))==2){//invulnerability counts down every 1/2 second
            t = ((mb_pl[i].attrb2 & INVULN_MASK)>>5);
            mb_pl[i].attrb2 &= (u8)~INVULN_MASK;
		    if(t > 1){
		       t--;
			mb_pl[i].attrb2 |= (t<<5);
		 }
         
	     }
      }
	  else{//VICTORY: jump up and down celebrating during the victory bell.
         mb_pl[i].offset=0;
         mb_pl[i].state=DOWN;
         mb_pl[i].frame=0;
         mb_pl[i].ftime=(u8)((mb_pl[i].ftime+1u)&15u);
         continue;
      }

      if(mb_pl[i].anim_timer){
         mb_pl[i].anim_timer--;
         if(!mb_pl[i].anim_timer)
            mb_pl[i].anim=0;
      }


	  if(state & STUNNED){
			if(mb_pl[i].ftime){
			   mb_pl[i].ftime--;
            }
			else{
			   mb_pl[i].ftime = 10;
			   if(++mb_pl[i].frame > 7)
			      mb_pl[i].frame = 0;
			}  
         if(mb_pl[i].wait){
		    mb_pl[i].wait--;
			continue;
         }
		 else{
		    mb_pl[i].state ^= STUNNED;
            /* Input already ran while STUNNED was still set this frame. Mark
               this one recovery frame so an adjacent bot cannot immediately
               re-kick the stopped bomb before the player gets an input frame. */
            mb_pl[i].wait=STUN_RECOVERY_GUARD;
         }

	  }

#if MAP == 4
      /* Enter only by deliberately pressing toward the parked cart from an
         adjacent aligned cell.  The CT metatile remains solid otherwise. */
      if((state & MOVE) && !mb_pl[i].offset && MinecartTryEnter(i,state & (UP|DOWN|LEFT|RIGHT)))
         continue;
#elif MAP == 20 && MYSTERY_CART_GIMMICK
      /* MYSTERY CART is likewise inert until a player deliberately boards it. */
      if((state & MOVE) && !mb_pl[i].offset && MysteryTryEnter(i,state & (UP|DOWN|LEFT|RIGHT)))
         continue;
#endif

	  if(state & BOMB){
	     PlaceBomb(i);
	     if(mb_pl[i].ftime >= 4*SEC)//is in idle animation
		    mb_pl[i].ftime = 1;
	  }
      if(state & GRAB)
	     GrabBomb(i);

#if MAP == 5
      if(!(sand_portal_lock&(1<<i)) && !mb_pl[i].offset && mb_pl[i].state!=DYING){
         if(Map4PortalIndexAt(mb_pl[i].x,mb_pl[i].y)>=0){
            Map4PortalStart(i);
            continue;
         }
      }else if(mb_pl[i].x!=255 && Map4PortalIndexAt(mb_pl[i].x,mb_pl[i].y)<0){
         sand_portal_lock&=(u8)~(1<<i);
      }
#elif MAP == 7 || MAP == 3
      if(!(trapdoor_lock&(1<<i)) && !mb_pl[i].offset && mb_pl[i].state!=DYING){
         if(Map6TrapIndexAt(mb_pl[i].x,mb_pl[i].y)>=0){
            Map6TrapStart(i);
            continue;
         }
      }else if(mb_pl[i].x!=255 && Map6TrapIndexAt(mb_pl[i].x,mb_pl[i].y)<0){
         trapdoor_lock&=(u8)~(1<<i);
      }
#if MAP == 3
      if(!(tramp_lock&(1<<i)) && !mb_pl[i].offset && mb_pl[i].state!=DYING &&
         !(mb_pl[i].attrb2&GHOST)){
         if(mb_pl[i].x==NINJA_TRAMP_X && mb_pl[i].y==NINJA_TRAMP_Y){
            NinjaTrampStart(i);
            continue;
         }
      }else if(mb_pl[i].x!=255 && !NinjaTrampContains(mb_pl[i].x,mb_pl[i].y)){
         tramp_lock&=(u8)~(1<<i);
      }
#endif
#elif MAP == 26
      if(!AncientTrapPlayerActive(i)){
         if(!(ancient_trap_lock&(1<<i)) && !mb_pl[i].offset && mb_pl[i].state!=DYING){
            if(AncientTrapIndexAt(mb_pl[i].x,mb_pl[i].y)>=0){
               AncientTrapStart(i);
               continue;
            }
         }else if(mb_pl[i].x!=255 && AncientTrapIndexAt(mb_pl[i].x,mb_pl[i].y)<0){
            ancient_trap_lock&=(u8)~(1<<i);
         }
      }
#endif

      if(mb_pl[i].anim_timer)
         continue;
      
	  u8 speed = player_speed(i);
#if MAP == 1 || MAP == 14
      /* Keep belt motion separate from intentional walking. With no direction
         held the conveyor carries the player using a standing pose. With input,
         nudge the effective walking speed one tier up/down when walking with or
         against the belt; perpendicular movement keeps the normal speed. */
      bool conveyor_move = false;
#if MAP == 1
      u8 conveyor_dir=Map0ConveyorDir(x,y);
#else
      u8 conveyor_dir=Map13ConveyorDir(x,y);
#endif
      u8 move_dir=state & (UP|DOWN|LEFT|RIGHT);
      bool direction_held = (padstate[i] & (BTN_UP|BTN_DOWN|BTN_LEFT|BTN_RIGHT)) != 0;
      if(conveyor_dir){
         if(!direction_held){
            conveyor_move = (move_dir == conveyor_dir);
         }else if(move_dir == conveyor_dir){
            if(speed < PLAYER_SPEED_MAX) speed++;
         }else if((move_dir==UP    && conveyor_dir==DOWN) ||
                  (move_dir==DOWN  && conveyor_dir==UP)   ||
                  (move_dir==LEFT  && conveyor_dir==RIGHT)||
                  (move_dir==RIGHT && conveyor_dir==LEFT)){
            if(speed) speed--;
         }
      }
#endif

	  if(state & MOVE){
#if MAP == 1 || MAP == 14
         if(conveyor_move){
            /* Passive carry is not walking. Freeze on the directional standing
               frame while position continues to advance with the belt. */
            mb_pl[i].frame=0;
            mb_pl[i].ftime=0;
         }else
#endif
#if MAP == 17
         if(!(padstate[i] & (BTN_UP|BTN_DOWN|BTN_LEFT|BTN_RIGHT)) &&
            (nonstop_slide_mask & (u8)(1u<<i))){
            /* Coasting on NONSTOP is sliding, not walking. Keep the facing
               standing frame while position continues to advance. */
            mb_pl[i].frame=0;
            mb_pl[i].ftime=0;
         }else
#endif
         if(!mb_pl[i].ftime){
            mb_pl[i].ftime = PLAYER_FRAME_TIME-(speed);
			if(++mb_pl[i].frame > 7)
			   mb_pl[i].frame = 0;
		 }
		 else if(mb_pl[i].ftime > PLAYER_FRAME_TIME-(speed)){//get rid of idle ticks
		    mb_pl[i].ftime = PLAYER_FRAME_TIME-(speed);
		    mb_pl[i].frame = 0;
		 }
         else
		    mb_pl[i].ftime--;


	     if(!mb_pl[i].offset){//just requested to move, see if it's blocked
#if MAP == 1 || MAP == 14
            /* A conveyor-carried bomb is a real moving obstacle. Check this
               before the legacy bomb-face exception used for a freshly placed
               stationary bomb. */
#if MAP == 1
            if(Map0PlayerStepHitsConveyorBomb(x,y,state&(UP|DOWN|LEFT|RIGHT))){
#else
            if(Map13PlayerStepHitsConveyorBomb(x,y,state&(UP|DOWN|LEFT|RIGHT))){
#endif
               mb_pl[i].state ^= MOVE;
               continue;
            }
#endif
            /* One shared leading-edge gate replaces the former four copies of
               UP/DOWN/LEFT/RIGHT collision, bomb, Kick and corner-slide code.
               Keep it inside UpdatePlayers(): a separate helper would add call
               depth exactly where our measured stack margin is already tight. */
            {
               u8 dir=BotFacingDir(state);
               u8 movebit=(u8)(UP<<dir);
               u8 fx=x,fy=y,t2;

               /* BOT_DIR_* pairs vertical and horizontal directions.  Build
                  the leading 8x16/16x8 edge once instead of four copies. */
               if(dir&2){
                  if((dir&1)?(x>=ARENA_END_X):(x<ARENA_START_X+1)){
                     mb_pl[i].state^=MOVE; continue;
                  }
                  fx=(u8)(x+((dir&1)?2:255));
                  t=GetMapTile(fx,y); t2=GetMapTile(fx,y+1);
               }else{
                  if((dir&1)?(y>=ARENA_END_Y):(y<ARENA_START_Y+1)){
                     mb_pl[i].state^=MOVE; continue;
                  }
                  fy=(u8)(y+((dir&1)?2:255));
                  t=GetMapTile(x,fy); t2=GetMapTile(x+1,fy);
               }

#if MAP == 18
               if(Map17TryPushFromPlayer(x,y,movebit)){ mb_pl[i].state^=MOVE; continue; }
#endif

               if(IsBombFace(t,dir))
                  goto player_move_clear;

               if((mb_pl[i].attrb&BOOT) && IsBomb(t) &&
                  (dir!=BOT_DIR_DOWN || mb_pl[i].y < ARENA_END_Y-2)){
                  (void)TryKickBombAt(fx,fy,t,movebit);
                  mb_pl[i].state^=MOVE;
                  continue;
               }

#if MAP == 17
               /* NONSTOP player-push gimmick: an intact aligned softblock moves
                  one full metatile if the space behind it is clear. The player
                  then continues into the block's vacated cell, preserving the
                  slippery motion instead of stopping on contact. */
               if(NonstopSoftPush(i,movebit,true))
                  goto player_move_clear;
#endif

               if(!IsSolid(t) && !IsSolid(t2))
                  goto player_move_clear;

               if(!(dir&2)){
                  if(x < ARENA_END_X && !IsSolid(t2) &&
                     !IsSolid(GetMapTile(x+2,y)) && !IsSolid(GetMapTile(x+2,y+1))){
                     mb_pl[i].state^=movebit;
                     mb_pl[i].state|=RIGHT;
                     goto player_move_clear;
                  }
                  /* Preserve the historical UP asymmetry: unlike DOWN it did
                     not require explicit left-side clearance for this nudge. */
                  if((dir==BOT_DIR_UP && !IsSolid(t) && IsSolid(t2)) ||
                     (dir==BOT_DIR_DOWN && x>ARENA_START_X && !IsSolid(t) && IsSolid(t2) &&
                      !IsSolid(GetMapTile(x-1,y)) && !IsSolid(GetMapTile(x-1,y+1)))){
                     mb_pl[i].state^=movebit;
                     mb_pl[i].state|=LEFT;
                     goto player_move_clear;
                  }
               }else{
                  if(y < ARENA_END_Y && !IsSolid(t2) &&
                     !IsSolid(GetMapTile(x,y+2)) && !IsSolid(GetMapTile(x+1,y+2))){
                     mb_pl[i].state^=movebit;
                     mb_pl[i].state|=DOWN;
                     goto player_move_clear;
                  }
                  if(y > ARENA_START_Y && !IsSolid(t) && IsSolid(t2) &&
                     !IsSolid(GetMapTile(x,y-1)) && !IsSolid(GetMapTile(x+1,y-1))){
                     mb_pl[i].state^=movebit;
                     mb_pl[i].state|=UP;
                     goto player_move_clear;
                  }
               }

               mb_pl[i].state^=MOVE;
               continue;
            }
player_move_clear: ;
         }

		 ////////Calculate player's speed of movement(set near the top of function)
		 ////////Here we either apply wait ticks or double move ticks to achieve speeds in 50% increments
         ////////0 = half speed, 1 = base speed, 2 = fast speed(150% base), 3 = fastest(200% base)
		 
		 ///////TODO, NOT VERY CLEVER OR GRACEFUL :)


///////////////////////SPEEDS AREN'T RIGHT, HALF SPEED IS PROBABLY NORMAL SPEED, ETC.

#if MAP == 1 || MAP == 14
         if(conveyor_move){
#if MAP == 1
            /* FACTORY FLOOR intentionally uses the slower carry established
               for that level: one pixel every three frames. */
            if(blip)
               continue;
            mb_pl[i].offset++;
#else
            /* CONTRAPTION averages one pixel/frame, matching one 8-pixel step
               per 8-frame conveyor animation change. */
            mb_pl[i].offset++;
#endif
         }else
#endif
         {
            /* Speed 1 is the normal 1-pixel/frame cadence. Legacy speed 0
               remains only for environmental slowdown (walking against a belt).
               The first pickup used to jump straight from 8 to about 6 frames
               per 8-pixel step. Speed 2 now alternates 8/6-frame steps using
               map-coordinate parity, averaging 7 frames with no extra SRAM.
               Speeds 3/4/5 keep the useful old 6/5/4-frame cadences. */
            if((speed==0 && blip!=2) ||
               ((speed==1 || speed==2) && (gamestate&BLINK)) ||
               (speed==3 && blip==2))
               continue;

            if(speed==2 && !mb_pl[i].offset && ((x^y)&1))
               mb_pl[i].offset=(u8)(mb_pl[i].offset+2U);

            if(speed!=4)
               mb_pl[i].offset++;

            if(mb_pl[i].offset&1)
               mb_pl[i].offset++;
            mb_pl[i].offset++;
         }

         if(mb_pl[i].offset > 7){
            mb_pl[i].offset = 0;
            mb_pl[i].state ^= MOVE;

	        if(state & UP)        {mb_pl[i].y--;}
	        else if(state & DOWN) {mb_pl[i].y++;} 
            else if(state & LEFT) {mb_pl[i].x--;}
	        else                  {mb_pl[i].x++;}

            if((((u8)(mb_pl[i].x-ARENA_START_X))&1U) ||
               (((u8)(mb_pl[i].y-ARENA_START_Y))&1U))//not 16x16 arena-grid aligned
			   continue;
         
			//Now check for special tiles
			u8 t = GetMapTile(mb_pl[i].x,mb_pl[i].y);
			//if(t > POWERUP_START+11)
			//   t -= 12;//adjust for flash

			if(t >= POWERUP_START && t <= POWERUP_START+16){
               RestoreMapTile(mb_pl[i].x,mb_pl[i].y);
#ifdef MEGABOMBER_ADPCM
               MbAdpcmTriggerSfx(MB_SFX_PICKUP,255,true);
#else
			   TriggerFx(POWERPICKUPSFX,POWERPICKUPSFXVOL,true);
#endif
			   if(t == POWERUP_START+0){//speed
                  if((mb_pl[i].attrb2 & PLAYER_SPEED_MASK) < PLAYER_SPEED_MAX)
                     mb_pl[i].attrb2++;     
			   }
			   else if(t == POWERUP_START+4){//fire
#if MAP == 24
                  /* One PIPE PANIC fire pickup grants the full collectible
                     range bonus; no repeated fire pickups are required. */
                  mb_pl[i].attrb=(u8)((mb_pl[i].attrb&~0x07U)|0x07U);
#else
                  if((mb_pl[i].attrb & 0b00000111) < 7)
				     mb_pl[i].attrb++;
#endif
			   }
			   else if(t == POWERUP_START+8){//bomb
                  t=(mb_pl[i].attrb2 & PLAYER_BOMB_MASK)>>PLAYER_BOMB_SHIFT;
                  if(t < PLAYER_BOMB_BONUS_MAX){
                     t++;
                     mb_pl[i].attrb2 &= (u8)~PLAYER_BOMB_MASK;
                     mb_pl[i].attrb2 |= (u8)(t<<PLAYER_BOMB_SHIFT);
                  }
			   }
			   else if(t == POWERUP_START+12){//kick
                  mb_pl[i].attrb |= 0b10000000;
			   }
			   else if(t == POWERUP_START+16){//glove
                  mb_pl[i].attrb |= GLOVE;
			   }
            }
		 }
	  }
	  else{//not moving
		 if(++mb_pl[i].ftime < 4*SEC){//hasn't been sitting idle long enough...
            mb_pl[i].frame = 0;
			continue;
		 }
		 
		 if(mb_pl[i].ftime > 246){
            mb_pl[i].ftime = 4*SEC;//keep him above idle threshhold
			if(++mb_pl[i].frame >= NUMIDLEFRAMES)
			   mb_pl[i].frame = 0;
		 }
	     

		 //Now check to see if a player is trapped
         //TODO

		 //Check to see how long the player has been idle
	 }
   }//for each player
}



#if MAP == 21
static inline u8 Map21DeckMeta(u8 phase){ return (u8)(DECK_BLOCK0+((phase&3)<<2)); }
static inline void Map21AnimateDeck(void){
   u8 meta=Map21DeckMeta(decked_anim_phase);
   for(u8 y=ARENA_START_Y;y<=ARENA_END_Y;y+=2)
   for(u8 x=ARENA_START_X;x<=ARENA_END_X;x+=2){
      u8 t=GetMapTile(x,y);
      if(t>=DECK_BLOCK0 && t<=DECK_BLOCK3+3)
         SetMapTile(x,y,meta);
   }
}
#endif

void StartMatch(){
#if MB_NET_TEST && (!defined(MB_RESIDENT_PROTOTYPE) || MAP == 0)
   if(uzenet_active) MbNetRosterScreen();
#endif
#ifdef MEGABOMBER_COPROC
   if(MbReplayPlaying()){
      MbChatShowBanner(PSTR("REPLAY  START:EXIT"));
   }else{
      MbReplayStartRec(prng);
      if(uzenet_active && !uzenet_local_mask)
         MbChatShowBanner(PSTR("SPECTATING"));
   }
#endif
#ifdef MEGABOMBER_ADPCM
   /* GAME audio is loaded before LoadLevel() because BootFs uses ram_tiles[]
      as its transient 512-byte SD sector buffer. LoadLevel() then rebuilds the
      gameplay RAM tiles after the audio-set swap. */
   MbAdpcmPrepareMatch((u8)(prand()&1u));
#endif
   LoadLevel();
#if MB_NET_TEST
   if(uzenet_active) MbNetLoaded();
#endif
   gamestate = PLAYING;
#if STACK_DIAG
   /* Measure the battle itself, not title/setup/loading call depth. */
   InitStackWatermark();
   VideoModeDiagReset();
#endif
#ifdef MEGABOMBER_ADPCM
   /* A one-minute round begins in the Critical arrangement immediately. */
   if(roundtime <= (60*SEC))
      MbAdpcmEnterCritical();
#endif
   /* The battle theme is started by Logic() after the post-load VSync and
      raster restore. Starting it here made the first stream begin while the
      black-screen loader transition was still settling; pause/unpause worked
      because its restart happened later in an established gameplay frame. */
}

#if MB_NET_TEST
__attribute__((noinline,noclone))
#endif
void LevelSpecial(){//handle all special logic and animation for a specific level
#if MAP == 6 || MAP == 10
   Map5SeeSawPlayerWeight();
#endif
#if MAP == 21
   if(--decked_anim_count)
      return;
   decked_anim_count=DECK_ANIM_TICKS;
   decked_anim_phase=(u8)((decked_anim_phase+1)&3);
   Map21AnimateDeck();
   return;
#elif MAP == 1
   /* The belt only has two visual frames, so do the overlap scan/redraw only
      on the actual 30-frame animation tick instead of spending CPU on it every
      frame. Conveyor-carried bombs step on this same tick in UpdateBombs(). */
   if(--conveyor_anim_count)
      return;
   conveyor_anim_count=30;
   conveyor_anim_phase=!conveyor_anim_phase;

   /* LevelSpecial() executes after Render(). Only animate a belt metatile if
      all four of its subtiles are still conveyor graphics; otherwise a bomb
      straddling two metatiles would have half of its 2x2 image overwritten. */
   for(u8 y=CONV_T+2;y<=CONV_B-2;y+=2){
      if(Map0ConveyorMetaClear(CONV_L,y,0))
         SetMapTile(CONV_L,y,SPECIAL_START+(conveyor_anim_phase<<2));
      if(Map0ConveyorMetaClear(CONV_R,y,0))
         SetMapTile(CONV_R,y,SPECIAL_START+(conveyor_anim_phase<<2));
   }
   for(u8 x=CONV_L;x<=CONV_R;x+=2){
      if(Map0ConveyorMetaClear(x,CONV_T,8))
         SetMapTile(x,CONV_T,SPECIAL_START+8+(conveyor_anim_phase<<2));
      if(Map0ConveyorMetaClear(x,CONV_B,8))
         SetMapTile(x,CONV_B,SPECIAL_START+8+(conveyor_anim_phase<<2));
   }
#elif MAP == 20 && MYSTERY_CART_GIMMICK
   MysteryUpdate();
#elif MAP == 23
   ChocolateWarpUpdate();
#elif MAP == 28
   PyramidRainUpdate();
#elif MAP == 4
   MinecartUpdate();
   /* Animate exactly one known-grid hardblock per frame; no arena scan. */
   MinecartAnimateOneWall();
#elif MAP == 2 // snow/igloo / pyramid levels
   u8 t;

   /* Sample occupancy first, then advance each thin-ice patch at most once.
      The old per-player transition could advance a patch twice when two
      players entered together, and its function-local static state also
      leaked across rounds. */
   if(blip){
      ice_was_on=ice_on;
      ice_on=0;

      for(u8 i=0;i<MAX_PLAYERS;i++){
         if(mb_pl[i].x==255 || (mb_pl[i].attrb2&GHOST) ||
            !BotMapAligned(mb_pl[i].x,mb_pl[i].y))
            continue;
         u8 here=(u8)(((mb_pl[i].x-ARENA_START_X)>>1) |
                      ((mb_pl[i].y-ARENA_START_Y)<<3));
         for(u8 j=0;j<5;j++)
            if(here==pgm_read_byte(&IcePos[j]))
               ice_on|=(1<<j);
      }

      for(u8 j=0;j<5;j++){
         u8 bit=(1<<j);
         if((ice_on&bit) && !(ice_was_on&bit)){
            if(!(ice_cracked&bit))
               ice_cracked|=bit;
            else
               ice_broken|=bit;
         }
      }
   }

   /* Cracks are authoritative level state, not whatever happened to be left
      in VRAM. Bomb/fire overlays may temporarily replace them; as soon as the
      cell is floor/special again, restore the correct crack or broken frame. */
   for(u8 j=0;j<5;j++){
      u8 bit=(1<<j);
      if(!(ice_cracked&bit))
         continue;

      u8 pos=pgm_read_byte(&IcePos[j]);
      u8 ix=BotFieldX((u8)(pos&15));
      u8 iy=BotFieldY((u8)(pos>>4));
      u8 want=SPECIAL_START+((ice_broken&bit)?4:0);
      t=GetMapTile(ix,iy);
      if(t!=want && (t<=FLOOR_END || (t>=SPECIAL_START && t<SPECIAL_START+8)))
         SetMapTile(ix,iy,want);
   }

   /* The two 6x6 shells are static background art now. Cleanup restores their
      authored tile directly through Map12RestoreSubTile(), and foreground is
      composited only when a player actually overlaps it (or a dynamic doorway
      tile temporarily needs an overlay). No 72-cell repair scan and no twenty
      unconditional foreground sprites are generated here. */

#elif MAP == 14
   /* Four-frame conveyors. Redraw only on the 8-frame phase tick, and only
      where all four background subtiles are still conveyor art so bombs,
      fire, powerups, and uncleared soft blocks are never overwritten. */
   if(--contraption_anim_count)
      return;
   contraption_anim_count=CONTRAPTION_FRAME_TICKS;
   contraption_frame=(u8)((contraption_frame+1)&3);

   for(u8 mx=0;mx<=CONTRA_L_MX;mx++){
      if(Map13ConveyorMetaClear(mx,CONTRA_TOP_MY))
         Map13DrawConveyorMeta(mx,CONTRA_TOP_MY);
      if(Map13ConveyorMetaClear(mx,CONTRA_BOTTOM_MY))
         Map13DrawConveyorMeta(mx,CONTRA_BOTTOM_MY);
   }
   for(u8 mx=CONTRA_R_MX;mx<ARENA_W;mx++){
      if(Map13ConveyorMetaClear(mx,CONTRA_TOP_MY))
         Map13DrawConveyorMeta(mx,CONTRA_TOP_MY);
      if(Map13ConveyorMetaClear(mx,CONTRA_BOTTOM_MY))
         Map13DrawConveyorMeta(mx,CONTRA_BOTTOM_MY);
   }
   for(u8 my=0;my<CONTRA_TOP_MY;my++){
      if(Map13ConveyorMetaClear(CONTRA_L_MX,my))
         Map13DrawConveyorMeta(CONTRA_L_MX,my);
      if(Map13ConveyorMetaClear(CONTRA_R_MX,my))
         Map13DrawConveyorMeta(CONTRA_R_MX,my);
   }
   for(u8 my=CONTRA_BOTTOM_MY+1;my<ARENA_H;my++){
      if(Map13ConveyorMetaClear(CONTRA_L_MX,my))
         Map13DrawConveyorMeta(CONTRA_L_MX,my);
      if(Map13ConveyorMetaClear(CONTRA_R_MX,my))
         Map13DrawConveyorMeta(CONTRA_R_MX,my);
   }

#elif MAP == 16
   Map15Update();
#elif MAP == 17
   for(u8 p=0;p<MAX_PLAYERS;p++) NonstopTunnelTryStart(p);
#elif MAP == 18
   Map17Update();
#elif MAP == 19
   Map18Update();
#elif MAP == 13
   /* Portals share a three-frame animation. Hard walls do not: update only a
      couple of random wall cells per frame so their four frames drift out of
      phase without scanning the whole arena. */
   if(strange_portal_timer)
      --strange_portal_timer;
   if(!strange_portal_timer){
      strange_portal_timer=STRANGE_PORTAL_FRAME_TICKS;
      strange_portal_frame=(u8)((strange_portal_frame+1)%3);
      u8 pbase=StrangePortalVisualBase();
      for(u8 i=0;i<STRANGE_PORTAL_COUNT;i++){
         u8 mx=pgm_read_byte(&StrangePortalPos[(i<<1)+0]);
         u8 my=pgm_read_byte(&StrangePortalPos[(i<<1)+1]);
         u8 x=(u8)(ARENA_START_X+(mx<<1));
         u8 y=(u8)(ARENA_START_Y+(my<<1));
         u8 cur=GetMapTile(x,y);
         if(cur==STRANGE_PORTAL0 || cur==STRANGE_PORTAL1 || cur==STRANGE_PORTAL2)
            SetMapTile(x,y,pbase);
      }
   }

   for(u8 p=0;p<MAX_PLAYERS;p++){
      if(strange_portal_blink[p])
         --strange_portal_blink[p];
      if(mb_pl[p].x==255 || mb_pl[p].state==DYING || (mb_pl[p].attrb2&GHOST)){
         strange_portal_lock&=(u8)~(1<<p);
         continue;
      }
      s8 here=StrangePortalIndexAt(mb_pl[p].x,mb_pl[p].y);
      if(strange_portal_lock&(1<<p)){
         if(here<0)
            strange_portal_lock&=(u8)~(1<<p);
         continue;
      }
      if(here<0 || mb_pl[p].offset)
         continue;

      /* Pick another clear portal. Movement state is deliberately preserved,
         so held input moves the teleported player immediately next tick. */
      for(u8 attempt=0;attempt<STRANGE_PORTAL_COUNT*2;attempt++){
         u8 dst=(u8)(prand()%STRANGE_PORTAL_COUNT);
         if(dst==(u8)here)
            continue;
         u8 mx=pgm_read_byte(&StrangePortalPos[(dst<<1)+0]);
         u8 my=pgm_read_byte(&StrangePortalPos[(dst<<1)+1]);
         u8 dx=(u8)(ARENA_START_X+(mx<<1));
         u8 dy=(u8)(ARENA_START_Y+(my<<1));
         if(IsSolid(GetMapTile(dx,dy)))
            continue;
         bool occupied=false;
         for(u8 q=0;q<MAX_PLAYERS;q++){
            if(q!=p && mb_pl[q].x==dx && mb_pl[q].y==dy && mb_pl[q].state!=DYING && !(mb_pl[q].attrb2&GHOST)){
               occupied=true;
               break;
            }
         }
         if(occupied)
            continue;
         mb_pl[p].x=dx;
         mb_pl[p].y=dy;
         mb_pl[p].offset=0;
         strange_portal_lock|=(u8)(1<<p);
         strange_portal_blink[p]=STRANGE_PLAYER_BLINK_TICKS;
         /* STRANGE LOOP is a short warp just like the other arena transports.
            TELEPORT2 is a long source effect and was audibly wrong here. */
         EX_SFX_NR(MB_SFX_TELEPORT);
         break;
      }
   }

   for(u8 n=0;n<2;n++){
      u8 mx=(u8)(prand()%ARENA_W);
      u8 my=(u8)(prand()%ARENA_H);
      u8 x=(u8)(ARENA_START_X+(mx<<1));
      u8 y=(u8)(ARENA_START_Y+(my<<1));
      u8 wt=GetMapTile(x,y);
      if(wt==WALL_START)
         SetMapTile(x,y,STRANGE_WALL1);
      else if(wt==STRANGE_WALL1)
         SetMapTile(x,y,STRANGE_WALL2);
      else if(wt==STRANGE_WALL2)
         SetMapTile(x,y,STRANGE_WALL3);
      else if(wt==STRANGE_WALL3)
         SetMapTile(x,y,WALL_START);
   }

#elif MAP == 11
   if(ring_fire_timer){
      u8 ring_frame=pgm_read_byte(&FireSequence[ring_fire_timer/5]);
      Map10DrawRingFire(ring_frame);
      --ring_fire_timer;
      if(!ring_fire_timer)
         Map10DrawRingStatic();
   }

#elif MAP == 10
   if(clank_wall_timer)
      --clank_wall_timer;
   if(!clank_wall_timer){
      clank_wall_timer=16;
      Map9AnimateWalls((u8)(clank_wall_frame^1));
   }

#elif MAP == 9
   /* Foreground is now handled on demand in Render(): player overlap uses the
      Mode3 pixel mask, while only dynamic bomb/fire/powerup cells get an
      explicit foliage overlay. No unconditional foreground sprites here. */

#elif MAP == 5
   /* Advance resident portal background tiles in flash-ID space. Bomb/fire/
      powerup cells stay untouched and cleanup restores the current frame. */
   if(--sand_portal_anim_timer==0){
      sand_portal_anim_timer=MAP4_PORTAL_FRAME_TICKS;
      if(++sand_portal_frame>=3)
         sand_portal_frame=0;
      Map4PortalDrawFrame(sand_portal_frame,false);
   }

   /* Original warning sequence:
      132 normal, then Y/N/Y/N/Y/N/Y for 7 frames each, then 16 normal.
      After the warning choose one of four cardinal directions. Travel one
      gameplay metatile if only the near lane is open, or two metatiles if the
      farther lane has also been cleared, then return to center. One 8x8 tile
      per 8 frames keeps the existing movement speed. */
   if(sandman_timer)
      --sandman_timer;
   if(!sandman_timer){
      if(sandman_phase==SANDMAN_PHASE_IDLE){
         sandman_phase=SANDMAN_PHASE_YELLOW1;
         sandman_timer=SANDMAN_FLASH_FRAMES;
         Map4SandManDrawEyes(1);
      }else if(sandman_phase<SANDMAN_PHASE_YELLOW4){
         ++sandman_phase;
         sandman_timer=SANDMAN_FLASH_FRAMES;
         Map4SandManDrawEyes(sandman_phase&1);
      }else if(sandman_phase==SANDMAN_PHASE_YELLOW4){
         sandman_phase=SANDMAN_PHASE_FINAL;
         sandman_timer=SANDMAN_FINAL_FRAMES;
         Map4SandManDrawEyes(0);
      }else if(sandman_phase==SANDMAN_PHASE_FINAL){
         if(Map4SandManChooseDirection()){
            sandman_phase=SANDMAN_PHASE_OUT;
            sandman_timer=SANDMAN_MOVE_FRAMES;
         }else{
            /* All four exits are still obstructed. Stay centered and retry
               after another normal warning cycle. */
            sandman_phase=SANDMAN_PHASE_IDLE;
            sandman_timer=SANDMAN_IDLE_FRAMES;
         }
      }else if(sandman_phase==SANDMAN_PHASE_OUT){
         Map4SandManStep(true);
         sandman_timer=SANDMAN_MOVE_FRAMES;
         {
            u8 dir=(u8)(sandman_dir&SANDMAN_DIR_MASK);
            u8 dist=(sandman_dir&SANDMAN_DIR_FAR)?SANDMAN_MOVE_TILES_FAR:SANDMAN_MOVE_TILES;
            if((dir==SANDMAN_DIR_UP && sandman_y==SANDMAN_START_Y-dist) ||
               (dir==SANDMAN_DIR_DOWN && sandman_y==SANDMAN_START_Y+dist) ||
               (dir==SANDMAN_DIR_LEFT && sandman_x==SANDMAN_START_X-dist) ||
               (dir==SANDMAN_DIR_RIGHT && sandman_x==SANDMAN_START_X+dist))
               sandman_phase=SANDMAN_PHASE_BACK;
         }
      }else{
         Map4SandManStep(false);
         if(sandman_x==SANDMAN_START_X && sandman_y==SANDMAN_START_Y){
            sandman_phase=SANDMAN_PHASE_IDLE;
            sandman_timer=SANDMAN_IDLE_FRAMES;
         }else
            sandman_timer=SANDMAN_MOVE_FRAMES;
      }
   }
#endif
}

void DropBlocks(){
   if(block_dir & MOVE){//very first block, doesn't currently drop??
      
	  block_dir ^= MOVE;

   }

   /* block_z is the top of the 16x16 falling sprite in screen pixels.  The
      permanent metatile begins at ARENA_START_Y*8 + block_y*16; the old
      (block_y+1)*16 target was eight pixels too low. */
   if(block_z < ((ARENA_START_Y*8)+(block_y*16))){
	  block_z += 8;
	  ++block_time;
      //SetMapTile(ARENA_START_X+(block_x*2),ARENA_START_Y+(block_y*2),WALL_START);//hack to draw first drop
      return;
   }
   
   if(block_z != 255){
      block_z = 255;
      TriggerFx(BLOCK_DROP_FX,254,false);
      SetMapTile(ARENA_START_X+(block_x*2),ARENA_START_Y+(block_y*2),WALL_START);

      for(u8 i=0;i<MAX_PLAYERS;i++)
	     if(!(mb_pl[i].state == DYING) && !(mb_pl[i].attrb2 & GHOST) && MbU8Diff(mb_pl[i].x,(u8)(ARENA_START_X+(block_x*2))) < 2 && MbU8Diff(mb_pl[i].y,(u8)(ARENA_START_Y+(block_y*2))) < 2)
		    KillPlayer(i);
   }

   //TODO - rare situation where kicked bomb would be half way into the dropped block

   if(++block_time < BLOCK_TIME)
      return;

   block_z = 0;
   block_time = 0;   
     
   if(block_dir == UP){
      if(block_y > block_miny)
		 block_y--;
      else{
		 block_dir = RIGHT;
	     block_miny++;
	     block_x++;
	  }
   }
   else if(block_dir == RIGHT){
      if(block_x < block_maxx)
		 block_x++;
      else{
		 block_dir = DOWN;
	     block_maxx--;
	     block_y++;
	  }
   }
   else if(block_dir == DOWN){
      if(block_y < block_maxy)
		 block_y++;
      else{
		 block_dir = LEFT;
	     block_maxy--;
	     block_x--;
	  }
   }
   else{//LEFT
      if(block_x > block_minx)
		 block_x--;
      else{
		 block_dir = UP;
	     block_minx++;
	     block_y--;
	  }
   }

   {
      u8 bx=(u8)(ARENA_START_X+(block_x*2));
      u8 by=(u8)(ARENA_START_Y+(block_y*2));
      if(IsWall(GetMapTile(bx,by))
#if MAP == 24
         || PipePanicMaskAt(bx,by)
#endif
         )//skip existing hard wall / permanent pipe
         block_z = 255;
   }
}

void Victory(){

}

static inline bool BombExplosionAligned(u8 b){
   /* Normal bomb/map coordinates are 8x8 renderer tiles.  Explosions and
      cleanup operate on 16x16 gameplay metatiles, whose origin is
      ARENA_START_X,ARENA_START_Y.  A moving bomb may therefore be visually
      half-way through either an 8-pixel step (bomb_offset != 0) or resting on
      the odd 8x8 half of a gameplay cell.  Never start fire from either case. */
   return mb_bm[b].offset == 0 &&
          (((u8)(mb_bm[b].x-ARENA_START_X) & 1) == 0) &&
          (((u8)(mb_bm[b].y-ARENA_START_Y) & 1) == 0);
}

bool MovingBombBlocked(u8 b){
   /* Never stop a ground bomb on the odd 8x8 half of a gameplay metatile.
      Collision was already tested before it left the previous aligned cell;
      once the first half-step has happened, it must finish the second half and
      reach the next 16x16 origin before another wall-stop decision is legal. */
   if(((u8)(mb_bm[b].x-ARENA_START_X)&1) ||
      ((u8)(mb_bm[b].y-ARENA_START_Y)&1))
      return false;
   return BombKickBlocked(b,(u8)(mb_bm[b].state&(UP|DOWN|LEFT|RIGHT)));
}

void RoundFade(){
    //roundtime++;//undo what timer is about to do(freeze time in logic loop);rolls over for 65535/infinite
#ifdef MEGABOMBER_ADPCM
   /* Keep the ROUND WIN arena visible until the winning bell has actually
      finished.  The bell source is ~2.87 s long; pass 201's immediate speed-2
      video fade reached black in roughly 0.6 s and cut the cue off visually.

      Once the auxiliary channel is idle, taper GAME audio from NORMAL_VOL to
      silence over about 32 frames while the short video fade runs in parallel.
      The visual fade is slightly longer, so audio reaches zero before Logic()
      enters VictoryMenu().  No timer or persistent SRAM is needed: the mixer
      busy flag and existing masterVolume/fade state are the state machine. */
   if(MbAdpcmSfxBusy())
      return;

   if(!fadeActive && fadeStep)
      FadeOut(2,false);

   if(masterVolume)
      SetMasterVolume(masterVolume > ROUND_AUDIO_FADE_STEP ?
                      (u8)(masterVolume-ROUND_AUDIO_FADE_STEP) : 0u);
#else
   if(masterVolume == NORMAL_VOL-96)
      FadeOut(10,false);

   if((gamestate & BLINK) && masterVolume)
      masterVolume--;
#endif
}



u8 CalculateVictor(){
   
   u8 numalive=255;
   
   
   for(u8 i=0;i<numplayers;i++){//check for victory
      if(!(mb_pl[i].attrb2 & GHOST))
	     numalive++;
   }

   return numalive;

}

void SortBombs(){

}

void UpdateBombs(){
   SortBombs();
   for(u8 i=0;i<MAX_BOMBS;i++){

      if(mb_bm[i].owner == 255)
	     continue;

//TODO NO NEED FOR STEPPED OFF???!!!
	 /* if(!(mb_bm[i].state & STEPPED_OFF))//owner hasn't stepped off this bomb yet
	     if(abs(mb_pl[mb_bm[i].owner].x-mb_bm[i].x) > 1 || abs(mb_pl[mb_bm[i].owner].y-mb_bm[i].y) > 1){
		    mb_bm[i].state |= STEPPED_OFF;
		  // beep();
	  }
*/
	  if(mb_bm[i].state & THROWN){
      // Thrown bombs use pixel X/Y while airborne. bomb_offset is remaining
      // travel in pixels; when it reaches zero X/Y convert back to tile coords.
      // DrawBombs() uses that same remaining distance to calculate the arc.
      //The live fuse continues while airborne. If it reaches explosion time,
      //defer the actual explosion until the bomb lands so ExplodeBomb() still
      //receives tile coordinates rather than throw-time pixel coordinates.
      bool landed = false;
      u8 step=(mb_bm[i].offset<BOMBSPEED)?mb_bm[i].offset:BOMBSPEED;
      const u8 arena_width_px=(u8)(VRAM_TILES_H<<3); /* 30 tiles = 240 px */
      const u8 arena_top_px=(u8)(ARENA_START_Y<<3);
      const u8 arena_height_px=(u8)(ARENA_H<<4); /* 11 metatiles = 176 px */
      const u8 arena_bottom_px=(u8)(arena_top_px+arena_height_px);

      /* Preserve the original wraparound throw behavior.  Horizontal arena
         width is the full 30-tile Mode-3 screen; vertical wrapping uses only
         the 11-metatile playfield, excluding UI rows.  Remaining distance is
         independent of position, so an edge crossing changes neither length
         nor arc timing.  Keep this 8-bit: BOMBSPEED is only four pixels. */
      if(mb_bm[i].state & RIGHT){
         if(mb_bm[i].x >= (u8)(arena_width_px-step))
            mb_bm[i].x-=(u8)(arena_width_px-step);
         else
            mb_bm[i].x+=step;
      }
      else if(mb_bm[i].state & LEFT){
         if(mb_bm[i].x < step)
            mb_bm[i].x=(u8)(arena_width_px-(step-mb_bm[i].x));
         else
            mb_bm[i].x-=step;
      }
      else if(mb_bm[i].state & DOWN){
         if(mb_bm[i].y >= (u8)(arena_bottom_px-step))
            mb_bm[i].y=(u8)(arena_top_px+(mb_bm[i].y-(arena_bottom_px-step)));
         else
            mb_bm[i].y+=step;
      }
      else{
         if(mb_bm[i].y < (u8)(arena_top_px+step))
            mb_bm[i].y=(u8)(arena_bottom_px-(step-(mb_bm[i].y-arena_top_px)));
         else
            mb_bm[i].y-=step;
      }

      mb_bm[i].offset-=step;
      if(!mb_bm[i].offset)
         landed=true;

      /* A landing is immediately reprocessed as a normal bomb below (i--), so
         let that pass consume this frame's fuse tick. Otherwise decrement once
         here while the bomb remains airborne. */
      if(!landed && mb_bm[i].timer > EXPLODETIME)
         mb_bm[i].timer--;
		 
	  if(landed){//we have reached the target
#ifdef MEGABOMBER_ADPCM
            MbAdpcmTriggerSfx(MB_SFX_BOUNCE,255,true);
#else
		    TriggerFx(HIT_FLOOR_FX,255,true);
		    TriggerFx(HIT_FLOOR_FX2,255,true);
#endif
			/* Preserve the existing fuse; throwing must never restart it. */
			mb_bm[i].x /= 8;
			mb_bm[i].y /= 8;
            /* ThrowBomb() starts every arc on the legal 16x16 bomb grid and
               wrapped travel preserves that alignment.  No out-of-bounds
               discard is needed: an edge-crossing throw re-enters opposite. */

            if(IsSolid(GetMapTile(mb_bm[i].x,mb_bm[i].y))){//we hit something solid, bounce over 1 grid space
#ifdef MEGABOMBER_ADPCM
               MbAdpcmTriggerSfx(MB_SFX_BOUNCE,255,true);
#endif
			  
			   ThrowBomb(mb_bm[i].x,mb_bm[i].y,(mb_bm[i].state & 0b00001111),2,i);
			}
			else{
			   mb_bm[i].state = 0;//now a normal bomb
               mb_bm[i].throw_mid = 0; /* throw arc state is no longer live */
               BotDangerQueueBomb(i);
#if MAP == 6 || MAP == 10
               Map5SeeSawBombArrive(i);
#endif
               for(u8 k=0;k<MAX_PLAYERS;k++){
                  if(mb_pl[k].x == 255 || mb_pl[k].state == DYING || (mb_pl[k].attrb2 & GHOST))
                     continue;
                  if(MbU8Diff(mb_bm[i].x,mb_pl[k].x) < 2 && MbU8Diff(mb_bm[i].y,mb_pl[k].y) < 2){
                     StunPlayer(k);
                  }
               }
		       i--;
			   continue;//make it redraw immediately
			}
	  }


      if(mb_bm[i].x > VRAM_TILES_H*8 || mb_bm[i].y > VRAM_TILES_V*8){
         mb_bm[i].owner = 255;
	  }
         
		 continue;
	 }//state & THROWN

      if(mb_bm[i].state & CARRIED){
         u8 carrier=mb_bm[i].offset;
         if(carrier >= MAX_PLAYERS || mb_pl[carrier].x == 255 || mb_pl[carrier].state == DYING || (mb_pl[carrier].attrb2 & GHOST) ||
            (mb_pl[carrier].state & STUNNED)){
            /* If the carrier disappears/dies, drop the still-live bomb at the
               last valid carrier position and resume ordinary bomb handling.
               PASS369: a stunned carrier also drops it underneath themselves;
               once the stun ends they may pick it up again (B) or walk off it
               like a freshly planted bomb. */
            if(carrier < MAX_PLAYERS && (mb_pl[carrier].state & STUNNED)){
               /* Same metatile snap a planted bomb uses: the carrier may be
                  mid-cell, but the dropped bomb must sit on the 16x16 grid. */
               u8 dx=mb_bm[i].x, dy=mb_bm[i].y;
               AlignBombGrid(&dx,&dy,mb_pl[carrier].state);
               mb_bm[i].x=dx; mb_bm[i].y=dy;
            }
            mb_bm[i].state = 0;
            BotDangerQueueBomb(i);
            SetMapTile(mb_bm[i].x, mb_bm[i].y, BOMB_START+(bomb_frame(i)<<2));
         }else{
            /* A carried bomb stays off the tilemap; the carry player frames
               contain the visible bomb. Its fuse continues to run. */
            mb_bm[i].x=mb_pl[carrier].x;
            mb_bm[i].y=mb_pl[carrier].y;
            if(mb_bm[i].timer)
               mb_bm[i].timer--;
            if(mb_bm[i].timer < EXPLODETIME){
               StartBombExplosion(i);
               ExplodeBomb(i);
            }
            continue;
         }
      }

#if MAP == 5
      /* Also catch ground bombs dropped/kicked into his footprint between
         movement steps, before structural collision can discard the bomb. */
      Map4SandManDetonateBomb(i);
#endif
      if(mb_bm[i].timer)
	     mb_bm[i].timer--;

      /* A moving bomb may only begin its explosion on the 16x16 gameplay
         grid.  Conveyor motion advances in 8-pixel steps and kicks may be
         between steps when the fuse expires; exploding there makes the 2x2
         fire/restore footprint address the wrong metatile.  Hold the fuse at
         the first explosion tick until movement reaches a fully aligned cell.
         This applies to both passive conveyor bombs and normal kicked bombs. */
      if(mb_bm[i].timer < EXPLODETIME){
         if((mb_bm[i].state & MOVE) && !BombExplosionAligned(i)){
            mb_bm[i].timer = EXPLODETIME-1;
         }else{
            if(mb_bm[i].state & MOVE)
               mb_bm[i].timer = EXPLODETIME-1;
            if(!(mb_bm[i].state&EXPLODE)) StartBombExplosion(i);
            ExplodeBomb(i);
            continue;
         }
      }

#if MAP == 1
      if(!mb_bm[i].offset && !(mb_bm[i].state & EXPLODE)){
         u8 cdir=Map0ConveyorDir(mb_bm[i].x,mb_bm[i].y);
         /* Start resting bombs on the belt and steer only belt-driven bombs
            through corners. Kicks clear the marker so their direction is not
            overwritten immediately by conveyor logic. */
         if(cdir && (!(mb_bm[i].state & MOVE) || mb_bm[i].throw_mid==CONVEYOR_BOMB_MARK)){
            mb_bm[i].state=MOVE|cdir;
            mb_bm[i].throw_mid=CONVEYOR_BOMB_MARK;
         }
      }
#elif MAP == 14
      if(!mb_bm[i].offset && !(mb_bm[i].state & EXPLODE)){
         u8 cdir=Map13ConveyorDir(mb_bm[i].x,mb_bm[i].y);
         /* A newly planted or just-landed thrown bomb is claimed by the belt.
            Once claimed, re-steer it at each L corner.  A kicked bomb clears
            CONVEYOR_BOMB_MARK, so deliberate kick motion is never overridden. */
         if(cdir && (!(mb_bm[i].state & MOVE) || mb_bm[i].throw_mid==CONVEYOR_BOMB_MARK)){
            mb_bm[i].state=MOVE|cdir;
            mb_bm[i].throw_mid=CONVEYOR_BOMB_MARK;
         }
      }
#endif

      if(mb_bm[i].state & MOVE){
	     if(!mb_bm[i].offset){//bomb was drawn with tiles last frame, restore it TODO
#if MAP == 19
            /* A bomb already touching an arrow must turn before collision and
               movement are evaluated.  This also makes a bomb kicked while
               standing on an arrow leave in the arrow's direction. */
            u8 mngdir=Map18ArrowDir(mb_bm[i].x,mb_bm[i].y);
            if(mngdir)
               mb_bm[i].state=(u8)((mb_bm[i].state&~(UP|DOWN|LEFT|RIGHT))|MOVE|mngdir);
#elif MAP == 22
            u8 curvedir=CurvebombArrowDir(mb_bm[i].x,mb_bm[i].y);
            if(curvedir)
               mb_bm[i].state=(u8)((mb_bm[i].state&~(UP|DOWN|LEFT|RIGHT))|MOVE|curvedir);
#endif
            /* MovingBombBlocked() is intentionally a no-op on the odd 8x8
               half-step: a moving bomb may stop only on the 16x16 grid. */
			if(MovingBombBlocked(i)){
			   mb_bm[i].state = 0;
               BotDangerQueueBomb(i);
			   SetMapTile(mb_bm[i].x, mb_bm[i].y, BOMB_START+(bomb_frame(i)<<2));
               continue;
			}
		 }

#if MAP == 1
         if(mb_bm[i].throw_mid==CONVEYOR_BOMB_MARK){
            /* Stay tile-aligned and advance one 8-pixel tile only on the same
               tick that LevelSpecial() changes the conveyor animation frame. */
            if(conveyor_anim_count==1 && !Map0ConveyorBombStepHitsPlayer(i))
               mb_bm[i].offset=8;
         }else
#elif MAP == 14
         if(mb_bm[i].throw_mid==CONVEYOR_BOMB_MARK){
            if(contraption_anim_count==1 && !Map13ConveyorBombStepHitsPlayer(i))
               mb_bm[i].offset=8;
         }else
#endif
         {
            u8 dir=(u8)(mb_bm[i].state&(UP|DOWN|LEFT|RIGHT));
            u8 nextoff=(u8)(mb_bm[i].offset+BOMBSPEED);
            u8 hit=MovingBombImpactPlayer(i,dir,nextoff,false);
            if(hit!=255){
               StopMovingBombAtPlayer(i,dir,hit);
               continue;
            }
            mb_bm[i].offset=nextoff;
         }

         if(mb_bm[i].offset > 7){
            mb_bm[i].offset = 0;		    

		    if(mb_bm[i].state & UP){
               RestoreMapSubTile(mb_bm[i].x+0,mb_bm[i].y+1);
               RestoreMapSubTile(mb_bm[i].x+1,mb_bm[i].y+1);
			   mb_bm[i].y--;

			}else if(mb_bm[i].state & DOWN){
               RestoreMapSubTile(mb_bm[i].x+0,mb_bm[i].y+0);
               RestoreMapSubTile(mb_bm[i].x+1,mb_bm[i].y+0);
			   mb_bm[i].y++;
			}else if(mb_bm[i].state & LEFT){
               RestoreMapSubTile(mb_bm[i].x+1,mb_bm[i].y+0);
               RestoreMapSubTile(mb_bm[i].x+1,mb_bm[i].y+1);
			   mb_bm[i].x--;
			}else{
               RestoreMapSubTile(mb_bm[i].x+0,mb_bm[i].y+0);
               RestoreMapSubTile(mb_bm[i].x+0,mb_bm[i].y+1);
			   mb_bm[i].x++;
		   }	
         /* A newly kicked bomb needs two physical 8-pixel advances to reach
            the next 16x16 gameplay origin. Only then may player impacts stun. */
         if(
#if MAP == 16
            (mb_bm[i].throw_mid==KICK_GRACE_MARK || mb_bm[i].throw_mid==MAGNET_GRACE_MARK) &&
#else
            mb_bm[i].throw_mid==KICK_GRACE_MARK &&
#endif
            !(((u8)(mb_bm[i].x-ARENA_START_X))&1) &&
            !(((u8)(mb_bm[i].y-ARENA_START_Y))&1))
            mb_bm[i].throw_mid=0;
	  }

#if MAP == 9
      if((mb_bm[i].state & MOVE) && !mb_bm[i].offset){
         u8 adir=Map8ArrowDir(mb_bm[i].x,mb_bm[i].y);
         if(adir)
            mb_bm[i].state=(u8)((mb_bm[i].state&~(UP|DOWN|LEFT|RIGHT))|MOVE|adir);
      }
#endif

	  }

	  //if(mb_bm[i].x & 1 || !(mb_bm[i].y & 1)){//not 16 grid aligned, can't yet explode or be stopped
		 //beep();
		
		// continue; 
		 //}
      
	  u8 t;
	  //Check to see if a block fell on it
	  if( IsWall((t=GetMapTile(mb_bm[i].x+0,mb_bm[i].y+0)))
	   || IsWall((t=GetMapTile(mb_bm[i].x+1,mb_bm[i].y+1)))){//CHECK SPECIAL BOMB MOVING INTO BLOCK CASE
	     mb_bm[i].owner = 255;//mb_bm[i].timer = EXPLODETIME-1;
		 continue;
      }

	  if(BombExplosionAligned(i) &&
	  IsFire(GetMapTile(mb_bm[i].x,mb_bm[i].y))){//only ignite chain reactions on a fully aligned 16x16 cell
            mb_bm[i].timer = EXPLODETIME-1;
			StartBombExplosion(i);
			i--;
			continue;//make it explode this tick
	  }
	  else{// if(!mb_bm[i].state){//see if it's time to draw a different frame

		 SetMapTile(mb_bm[i].x, mb_bm[i].y, BOMB_START+(bomb_frame(i)<<2));

	  }

	  if(!mb_bm[i].timer){
         mb_bm[i].owner = 255;
	  }

   }
}




static inline bool PlayerCountsAliveForRound(u8 p){
   if((mb_pl[p].attrb2&GHOST) || mb_pl[p].state==DYING)
      return false;
#if MAP == 5
   if(Map4PortalPlayerActive(p))
      return true;
#elif MAP == 7 || MAP == 3
   if(Map6TrapPlayerActive(p))
      return true;
#if MAP == 3
   if(NinjaTrampActive(p))
      return true;
#endif
#elif MAP == 26
   if(AncientTrapPlayerActive(p))
      return true;
#elif MAP == 17
   if(NonstopTunnelPlayerActive(p))
      return true;
#elif MAP == 8
   /* FUNGII JUMP also parks airborne players at the 255 coordinate sentinel.
      They are still alive while the hop state machine owns them. */
   if(Map8HopActive(p))
      return true;
#endif
   return mb_pl[p].x!=255;
}

u8 CountLivePlayersForRound(){
   u8 live = 0;
   for(u8 i=0;i<MAX_PLAYERS;i++)
      if(PlayerCountsAliveForRound(i))
         live++;
   return live;
}

bool RoundHasWinner(){
   u8 team1 = 0;
   u8 team2 = 0;

   /* Portal, trapdoor, and FUNGII JUMP travel temporarily remove a player
      from ordinary arena coordinates.  Do not allow a one-frame winner
      decision while one of those state machines owns any player.  Even though
      PlayerCountsAliveForRound() treats travellers as alive, this additional
      gate makes victory immune to sentinel/state transition timing and avoids
      latching VICTORY for a single frame (which otherwise leaves every player
      doing the victory jump after the traveller reappears). */
#if MAP == 5
   for(u8 p=0;p<MAX_PLAYERS;p++)
      if(Map4PortalPlayerActive(p))
         return false;
#elif MAP == 7 || MAP == 3
   for(u8 p=0;p<MAX_PLAYERS;p++)
      if(Map6TrapPlayerActive(p)
#if MAP == 3
         || NinjaTrampActive(p)
#endif
        )
         return false;
#elif MAP == 26
   for(u8 p=0;p<MAX_PLAYERS;p++)
      if(AncientTrapPlayerActive(p))
         return false;
#elif MAP == 17
   for(u8 p=0;p<MAX_PLAYERS;p++)
      if(NonstopTunnelPlayerActive(p))
         return false;
#elif MAP == 8
   /* A fungus hop temporarily hides the player at x/y == 255 just like portal
      and trapdoor travel.  Never latch VICTORY during that transition: after
      touchdown RoundHasWinner() can become false again, but the VICTORY bit
      is intentionally sticky and would leave every survivor victory-jumping. */
   for(u8 p=0;p<MAX_PLAYERS;p++)
      if(Map8HopActive(p))
         return false;
#elif MAP == 4 || (MAP == 20 && MYSTERY_CART_GIMMICK)
   /* A cart rider must finish the route and jump out before results. */
   for(u8 p=0;p<MAX_PLAYERS;p++)
      if(mb_pl[p].attrb&INCART)
         return false;
#endif

   if(!(gameoptions & USETEAM))
      return CountLivePlayersForRound() < 2;

   for(u8 i=0;i<MAX_PLAYERS;i++){
      if(!PlayerCountsAliveForRound(i))
         continue;

      if(mb_pl[i].attrb & TEAM2)
         team2++;
      else
         team1++;
   }

   return (team1 == 0 || team2 == 0);
}

#if MB_NET_TEST
__attribute__((noinline,noclone))
#endif
void Logic(){

   if(gamestate & STARTMATCH){
      /* STARTMATCH can be entered from the map-select screen after its
         blocking FadeOut(), or from VictoryMenu while a FadeIn() is already
         active.  Restore video only for the fully-black map-select case so
         the round-to-round victory fade keeps its original timing. */
      SetTileSet();
      StartMatch();
      WaitVsync(1);
      if(!fadeActive && fadeStep == 0){
         /* First entry from map select/Bootloader5 is fully black.  Finish the
            short initial video fade before arming the battle stream, so no
            transition work lands a few tenths of a second after music start.
            Round-to-round victory transitions already own a longer active
            FadeIn(), so they keep their existing nonblocking timing below. */
         FadeIn(1,true);
      }
      /* GAME audio is resident.  At initial entry the screen transition above
         is now completely settled; this is only the stream arm. */
#ifdef MEGABOMBER_ADPCM
      StartSong(STAGE_SONG_OFFSET);
#else
      MbMidiStartBattle();
#endif
   }

   prand();
   timecost = 0;//cpu time cost counter

   UpdatePlayers();
   UpdateBombs();

   if(RoundHasWinner()){//someone wins or draw
      if(!(gamestate & VICTORY)){//first victory tick
         gamestate |= VICTORY;
#if MB_NET_TEST
         if(uzenet_active) mb_net_result_stream=120;
#endif
         TriggerFx(VICTORY_FX,255,true);
	     
	  }
      

	  RoundFade();
	  if(
#if MB_NET_TEST
         /* A wall-clock fade/SFX can finish on different logical frames while
            a peer stalls. Keep the online results boundary deterministic. */
         uzenet_active ? --mb_net_result_stream==2 :
#endif
         fadeStep == 0){//kernel done fading
         
#ifdef MEGABOMBER_COPROC
		 u8 was_replay = MbReplayPlaying();
		 MbReplayStop();
		 if(!was_replay)
#endif
		 for(u8 i=0;i<MAX_PLAYERS;i++)
		    if(PlayerCountsAliveForRound(i))
			   SetScore(i,GetScore(i)+1);		 

		 StopSong();
#ifndef MEGABOMBER_ADPCM
		 WaitVsync(8); /* legacy MIDI release tail */
#endif
		 SetMasterVolume(NORMAL_VOL);
		 FadeIn(2,false);
		 guistate = GVICTORYMENU;
		 return;
	  }
   }
   else{

#ifdef MEGABOMBER_ADPCM
      /* Both Critical streams are already resident in the GAME audio set, so
         this exact 1:00 transition performs no SD/SPI load. */
      if(roundtime == (60*SEC)){
         MbAdpcmEnterCritical();
         MbAdpcmTriggerVoice(MB_VOICE_HURRYUP,255,false);
      }
#ifdef MEGABOMBER_COPROC
      else if(roundtime == (30*SEC)){
         MbCoprocSetTempoBoost(16u);
      }else if(roundtime == (15*SEC)){
         MbCoprocSetTempoBoost(28u);
      }
#endif
#else
      if(roundtime == (60*SEC)){
         MbMidiEnterCritical();
         EX_VOICE_NR(MB_VOICE_HURRYUP);
      }
#endif

#ifdef MEGABOMBER_COPROC
      if(((gameoptions & USEBLITZ) || (MbCoprocGetRules() & MB_RULE_SUDDEN)) && roundtime < 60*SEC){//hurry up / sudden-death blocks
#else
      if((gameoptions & USEBLITZ) && roundtime < 60*SEC){//hurry up / sudden-death blocks
#endif
         if(roundtime == (60*SEC)-1){
#ifdef MEGABOMBER_ADPCM
		    TriggerFx(HURRY_FX,255,true);
#endif
            //first tick of quick time
		 }
		 DropBlocks();
      }
   
      if(!roundtime){//time up
         for(u8 i=0;i<MAX_PLAYERS;i++){
	        if(mb_pl[i].x == 255 || mb_pl[i].state == DYING || mb_pl[i].attrb2 & GHOST)
		       continue;

	        if(!mb_pl[i].offset && mb_pl[i].state & MOVE){//wait until player isn't moving, then prevent further movement(avoid flicker at end of match)
		       mb_pl[i].state ^= MOVE;
		       mb_pl[i].frame = 0;
	      
		    }
		    else
		       KillPlayer(i);
	     }

      }
      else if(roundtime < 65535)//time left and not infinite time
         roundtime--;
      }

   }
