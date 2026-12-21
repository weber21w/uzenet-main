#ifndef MEGABOMBER_BOT_H
#define MEGABOMBER_BOT_H

/*
 * MegaBomber fixed-budget battle CPU
 * ----------------------------------
 * The old arena-wide/BFS bot has deliberately been replaced.  This AI is
 * designed around the Uzebox worst-case frame budget:
 *
 *   - padstate[] is the bot's only persistent controller output;
 *   - exactly two player AI slots are serviced per video frame;
 *   - an ordinary decision is split into four equal root-direction phases;
 *   - deliberate Kick uses the ordinary direction output: a blocked root may
 *     become a bounded kick candidate without any extra per-bot RAM;
 *   - Power Glove attack planning is one cheap cardinal-alignment test per
 *     root; A+B plants/picks up in one frame and the bomb itself carries the
 *     gameplay state until a later scheduled B throw;
 *   - each root phase evaluates 9 depth-3 routes, sharing prefixes so only
 *     13 unique map steps are expanded in the worst case;
 *   - bomb danger is rebuilt coherently every gameplay frame into two 1-bit
 *     15x11 planes (ANY threat and URGENT threat), reusing the same 42 bytes;
 *   - every live bomb contributes its full current blast footprint, so newly
 *     spawned bombs appear immediately and expired danger vanishes next frame;
 *   - fuse-sensitive urgency makes fresh bombs FUTURE, mid-fuse bombs develop
 *     a short hot core, and imminent bombs mark their entire blast URGENT;
 *   - per-bot persistent work is state + best score + planned origin + one
 *     packed auxiliary byte; READY shares the upper nibble of bot_mask.
 *
 * See PASS202_UNIFIED_DANGER_MIDPOINT_FIX.txt for the base architecture,
 * PASS204_HAZARD_HYSTERESIS.txt for anti-oscillation, and
 * PASS206_POWERUP_HARD_PRIORITY_EMERGENCY_GRADIENT.txt for the powerup/escape
 * rules and PASS207_TEMPORAL_DANGER_REBUILD.txt for the current coherent
 * two-plane fuse-sensitive danger model.
 */

#define BOT_DIR_UP       0
#define BOT_DIR_DOWN     1
#define BOT_DIR_LEFT     2
#define BOT_DIR_RIGHT    3
#define BOT_DIR_NONE     255

/* Real arena indices are 0..164, leaving these values free as zero-RAM
 * substates in bot_origin[].  PENDING lasts until GrabBomb() has executed;
 * CARRY lasts through the existing pickup animation until the scheduled throw. */
#define BOT_ORIGIN_GLOVE_CARRY   253
#define BOT_ORIGIN_GLOVE_PENDING 254
#define BOT_ORIGIN_NONE          255

#define BOT_PHASE_MASK   0xC0
#define BOT_PHASE_SHIFT  6

#define BOT_STATE_DIR_MASK       0x03
#define BOT_STATE_ESCAPE_SHIFT   2
#define BOT_STATE_ESCAPE_MASK    0x0C
#define BOT_STATE_ESCAPE_VALID   0x10
#define BOT_STATE_BOMB_USEFUL    0x20

/* bot_plan_aux[] packs two pieces of unfinished-plan data into one byte.
 * Glove uses 0..3 directions plus 4=none.  The four root phases each count
 * exactly four mb_bm[].owner slots, building a saturated own-bomb count in
 * bits 3..5.  Bits 6..7 cache one opponent index; the bot's own index is the
 * no-target sentinel because a CPU can never legitimately target itself. */
#define BOT_AUX_GLOVE_MASK       0x07
#define BOT_AUX_GLOVE_NONE       0x04
#define BOT_AUX_BOMBS_SHIFT      3
#define BOT_AUX_BOMBS_MASK       0x38
#define BOT_AUX_TARGET_SHIFT     6
#define BOT_AUX_TARGET_MASK      0xC0

/* Two 1-bit planes share the previous 42-byte double-buffer allocation.
 * ANY marks every eventual blast cell. URGENT marks the high-priority subset.
 * A bomb is completely FUTURE while fresh; in the middle fuse window its
 * center/nearest two cells become urgent; during the last second all rays do. */
#define BOT_DANGER_ANY_PLANE       0
#define BOT_DANGER_URGENT_PLANE    1
#define BOT_DANGER_FULL_URGENT_AT  (EXPLODETIME+SEC)
#define BOT_DANGER_NEAR_URGENT_AT  (EXPLODETIME+(2*SEC))
#define BOT_DANGER_NEAR_RANGE      2

#define BOT_ROUTE_POWERUP_BONUS  104
#define BOT_ROUTE_POWERUP_FLOOR  31
#define BOT_ROUTE_CONTINUE_BONUS 4
#define BOT_ROUTE_WAIT_SCORE     -70
#define BOT_ROUTE_REVERSE_PENALTY 8
#define BOT_ROUTE_REVERSE_HAZARD_PENALTY 24
#define BOT_KICK_ALIGNED_BONUS  36
#define BOT_KICK_TOWARD_BONUS   10
#define BOT_KICK_BASE_PENALTY    6
#define BOT_BOMB_TACTICAL_RANGE  3
#define BOT_DANGER_ESCAPE_PROBE  8
#define BOT_CELL_WALKABLE 0x01
#define BOT_CELL_DANGER  0x02
#define BOT_CELL_POWERUP 0x04
#define BOT_CELL_URGENT  0x08

/* Functions implemented later in logic.h/rendermisc.h.  Keeping bot.h before
 * input.h lets the AI update virtual controller state before Input() consumes
 * it without introducing a second per-player controller array. */
inline u8 GetMapTile(u8 x,u8 y);
bool IsSolid(u8 t);
bool IsSolidForFire(u8 t);
bool IsFire(u8 t);
bool IsBomb(u8 t);
inline bool IsBlock(u8 t);
u8 GetPlayerRange(u8 p);
u8 player_max_bombs(u8 p);

/* straight,left,right for each incoming direction.  Immediate reversal never
 * occurs, matching the useful part of SBM5's shallow tactical enumeration. */
static const u8 bot_turns[12] PROGMEM = {
   BOT_DIR_UP,    BOT_DIR_LEFT,  BOT_DIR_RIGHT,
   BOT_DIR_DOWN,  BOT_DIR_RIGHT, BOT_DIR_LEFT,
   BOT_DIR_LEFT,  BOT_DIR_DOWN,  BOT_DIR_UP,
   BOT_DIR_RIGHT, BOT_DIR_UP,    BOT_DIR_DOWN
};

/* Dynamic shifts are surprisingly expensive on AVR.  Danger-map access is in
 * the hottest planner/ray loops, so use an 8-byte flash table for a fixed-cost
 * bit select instead of 1u<<(idx&7). */
static const u8 bot_bitmask[8] PROGMEM = {1,2,4,8,16,32,64,128};
/* low nibble = danger vision; bits4..6 = route noise mask. */
static const u8 bot_diff_params[4] PROGMEM = {
   0x72, /* fallback */
   0x72, /* 1: former easy tier */
   0x34, /* 2: former middle/default tier */
   0x0d  /* 3: former strong tier */
};

static inline u8 BotBitMask(u8 bit){
   return pgm_read_byte(&bot_bitmask[bit&7]);
}

static inline u8 BotDiffParams(void){
   /* Setup/resume/network state constrain cpu_difficulty to 1..3. Entry zero
    * is retained as a harmless fallback, so the hot lookup needs no bounds branch. */
   return pgm_read_byte(&bot_diff_params[cpu_difficulty]);
}

static inline bool BotIsCpu(u8 p){
   return (bot_mask&BotBitMask(p))!=0;
}

static inline u8 BotPhase(u8 p){
   return (u8)((bot_state[p]&BOT_PHASE_MASK)>>BOT_PHASE_SHIFT);
}

static inline bool BotReady(u8 p){
   return (bot_mask&BotBitMask((u8)(p+4)))!=0;
}

static inline void BotSetReady(u8 p){
   bot_mask|=BotBitMask((u8)(p+4));
}

static inline void BotClearReady(u8 p){
   bot_mask&=(u8)~BotBitMask((u8)(p+4));
}

static inline u8 BotGloveDir(u8 p){
   return (u8)(bot_plan_aux[p]&BOT_AUX_GLOVE_MASK);
}

static inline void BotSetGloveDir(u8 p,u8 dir){
   bot_plan_aux[p]=(u8)((bot_plan_aux[p]&~BOT_AUX_GLOVE_MASK)|dir);
}

static void BotResetPlanner(u8 p);

static inline u8 BotPlanBombCount(u8 p){
   return (u8)((bot_plan_aux[p]&BOT_AUX_BOMBS_MASK)>>BOT_AUX_BOMBS_SHIFT);
}

static inline u8 BotPlanTarget(u8 p){
   return (u8)((bot_plan_aux[p]&BOT_AUX_TARGET_MASK)>>BOT_AUX_TARGET_SHIFT);
}

static inline void BotSetPlanTarget(u8 p,u8 target){
   bot_plan_aux[p]=(u8)((bot_plan_aux[p]&~BOT_AUX_TARGET_MASK)|
                        (target<<BOT_AUX_TARGET_SHIFT));
}

static inline void BotCountBombQuarter(u8 p,u8 root){
   u8 b=(u8)(root<<2);
   u8 count=BotPlanBombCount(p);
   /* player_max_bombs() is 1..4, so legal gameplay can never accumulate
    * more than four owned bombs.  The old >7 saturation branch was dead. */
   count=(u8)(count+(mb_bm[b].owner==p)+(mb_bm[b+1].owner==p)+
                    (mb_bm[b+2].owner==p)+(mb_bm[b+3].owner==p));
   bot_plan_aux[p]=(u8)((bot_plan_aux[p]&~BOT_AUX_BOMBS_MASK)|
                        (count<<BOT_AUX_BOMBS_SHIFT));
}

static inline u16 BotDirButton(u8 dir){
   /* BOT_DIR_* is 0..3 and Uzebox D-pad bits are 0x10,0x20,0x40,0x80. */
   return (u16)(BTN_UP<<dir);
}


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

static inline u8 BotStateDir(u8 p){
   return (u8)(bot_state[p]&BOT_STATE_DIR_MASK);
}

static inline u8 BotStateEscapeDir(u8 p){
   return (u8)((bot_state[p]&BOT_STATE_ESCAPE_MASK)>>BOT_STATE_ESCAPE_SHIFT);
}

static inline bool BotFieldValid(u8 cx,u8 cy){
   return cx<ARENA_W && cy<ARENA_H;
}

static inline u8 BotFieldIndex(u8 cx,u8 cy){
   return (u8)(cy*ARENA_W+cx);
}

static inline u8 BotFieldX(u8 cx){
   return (u8)(ARENA_START_X+(cx<<1));
}

static inline u8 BotFieldY(u8 cy){
   return (u8)(ARENA_START_Y+(cy<<1));
}

/* Shared by planner service, bomb-danger stamping and a few gameplay boundary
 * checks.  This is not inside the 13-step route expansion, and duplicating its
 * origin/span/parity test at every call site costs more flash than one CALL. */
static __attribute__((noinline,noclone)) bool BotMapAligned(u8 x,u8 y){
   /* Keep the coordinate conversion origin-relative even though the current
      arena begins at (0,0).  The unsigned span check also rejects wrapped
      coordinates before they can become a 15x11 field index. */
   u8 ay=(u8)(y-ARENA_START_Y);
   return x<=ARENA_END_X && ay<ARENA_H*2U && !((x|ay)&1U);
}

static inline u8 BotIndexFromMap(u8 x,u8 y){
   if(!BotMapAligned(x,y)) return 255;
   return BotFieldIndex((u8)((x-ARENA_START_X)>>1),(u8)((y-ARENA_START_Y)>>1));
}

static __attribute__((noinline,noclone)) bool BotStep(u8 cx,u8 cy,u8 dir,u8 *nx,u8 *ny){
   /* Direction encoding is deliberately paired: U/D=0/1, L/R=2/3.
    * Move one unsigned coordinate and let underflow wrap to 255; the two final
    * bounds checks replace the old four-way direction/boundary ladder. */
   if(dir&2) cx=(u8)(cx+((dir&1)?1:255));
   else      cy=(u8)(cy+((dir&1)?1:255));
   if(cx>=ARENA_W || cy>=ARENA_H) return false;
   *nx=cx; *ny=cy;
   return true;
}

static inline u8 BotIndexStep(u8 idx,u8 dir){
   if(dir&2) return (u8)(idx+((dir&1)?1:255));
   return (u8)(idx+((dir&1)?ARENA_W:(u8)(256-ARENA_W)));
}

static inline u8 BotTile(u8 cx,u8 cy){
   return GetMapTile(BotFieldX(cx),BotFieldY(cy));
}

static inline bool BotDangerAt(u8 cx,u8 cy);

static inline u8 BotDropIndex(void){
   /* DropBlocks() is only called under USEBLITZ during the final minute and
    * block_z is 255 everywhere else.  Therefore a live block_z already proves
    * both conditions and avoids a 16-bit roundtime test in every planner root. */
   if(block_z!=255 && BotFieldValid(block_x,block_y))
      return BotFieldIndex(block_x,block_y);
   return 255;
}

/* Generic cell query used by low-frequency service/boundary code. */
/* This generic query is used only by boundary/service rechecks.  The hot route
 * expansion has BotPlanCellFlags(), so keep one shared copy here instead of
 * inlining the slower fully-general path at each service call site. */
static __attribute__((noinline,noclone)) u8 BotCellFlags(u8 cx,u8 cy){
   u8 t,flags=BOT_CELL_WALKABLE;
   if(!BotFieldValid(cx,cy)) return 0;
   if(BotFieldIndex(cx,cy)==BotDropIndex()) return 0;
   t=BotTile(cx,cy);
   if(IsSolid(t) || IsFire(t)) return 0;
   if(BotDangerAt(cx,cy)) flags|=BOT_CELL_DANGER;
   if(t>=POWERUP_START && t<=POWERUP_END) flags|=BOT_CELL_POWERUP;
   return flags;
}

static inline bool BotWalkable(u8 cx,u8 cy){
   return (BotCellFlags(cx,cy)&BOT_CELL_WALKABLE)!=0;
}

static inline bool BotDangerAt(u8 cx,u8 cy){
   u8 idx=BotFieldIndex(cx,cy);
   return (bot_danger[BOT_DANGER_ANY_PLANE][idx>>3]&BotBitMask(idx))!=0;
}

static inline bool BotDangerUrgentAt(u8 cx,u8 cy){
   u8 idx=BotFieldIndex(cx,cy);
   return (bot_danger[BOT_DANGER_URGENT_PLANE][idx>>3]&BotBitMask(idx))!=0;
}

static inline void BotDangerSetIndex(u8 plane,u8 idx){
   bot_danger[plane][idx>>3]|=BotBitMask(idx);
}

#if MAP == 11
/* RING OF FIRE is a connected hazard: any bomb ray that reaches one oil-ring
 * cell will ignite the entire perimeter when it explodes.  Mirror that rule in
 * the AI danger planes without allocating another field.  OR-ing each bomb's
 * contribution means the ring automatically inherits the strongest current
 * classification: URGENT wins over ANY/future when multiple bombs can light it. */
static inline bool BotRingMapCell(u8 x,u8 y){
   return ((((y==RING_T_Y) || (y==RING_B_Y)) && x>=RING_L_X && x<=RING_R_X) ||
           (((x==RING_L_X) || (x==RING_R_X)) && y>=RING_T_Y && y<=RING_B_Y));
}

static void BotDangerStampRing(u8 plane){
   const u8 l=(u8)((RING_L_X-ARENA_START_X)>>1);
   const u8 r=(u8)((RING_R_X-ARENA_START_X)>>1);
   const u8 t=(u8)((RING_T_Y-ARENA_START_Y)>>1);
   const u8 b=(u8)((RING_B_Y-ARENA_START_Y)>>1);
   u8 c,idx;

   idx=BotFieldIndex(l,t);
   for(c=l;c<=r;c++,idx++) BotDangerSetIndex(plane,idx);
   idx=BotFieldIndex(l,b);
   for(c=l;c<=r;c++,idx++) BotDangerSetIndex(plane,idx);

   /* Corners were covered by the horizontal runs; stamp only interior sides. */
   for(c=(u8)(t+1);c<b;c++){
      BotDangerSetIndex(plane,BotFieldIndex(l,c));
      BotDangerSetIndex(plane,BotFieldIndex(r,c));
   }
}
#endif

/* Event hooks remain in gameplay code because they document when bomb position
 * changes become AI-relevant. With a coherent per-frame rebuild there is no
 * queue to maintain: the next BotFrameTick() sees the current bomb array before
 * either CPU planner runs. This compiles to nothing. */
static inline void BotDangerQueueBomb(u8 b){
   (void)b;
}

/* Planner-specialized cell query. BotStep() has already proved cx/cy valid.
 * Both bitplane pointers and the Blitz drop index are invariant for all 13
 * expansions in one root, so the hot loop performs only fixed bit tests. */
static inline u8 BotPlanCellFlags(u8 cx,u8 cy,u8 idx,u8 *danger_any,
                                  u8 *danger_urgent,u8 dropidx){
   u8 t,flags=BOT_CELL_WALKABLE;
   if(idx==dropidx) return 0;
   t=BotTile(cx,cy);
   if(IsSolid(t) || IsFire(t)) return 0;
   if(danger_any[idx>>3]&BotBitMask(idx)) flags|=BOT_CELL_DANGER;
   if(danger_urgent[idx>>3]&BotBitMask(idx)) flags|=BOT_CELL_URGENT;
   if(t>=POWERUP_START && t<=POWERUP_END) flags|=BOT_CELL_POWERUP;
   return flags;
}

#if MAP == 24
/* PIPE PANIC danger propagation mirrors the gameplay pipe rule.  The authored
 * networks are static, so entry lookup is one direct PROGMEM cell read.  A
 * pipe itself is never a danger cell (it is solid); the remaining range is
 * copied to every other exposed end in that component.  Secondary rays do not
 * recurse into another pipe network; the authored MAP24 exits deliberately do
 * not face another valid entrance, bounding this to one tiny branch fan-out. */
static void BotDangerPipeRay(u8 sx,u8 sy,u8 dir,u8 cells,u8 urgent_range,
                             u8 used,u8 allow_pipe){
   u8 x=sx,y=sy;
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
               u8 remain=(u8)(cells-step); /* pipe consumes no blast length */
               u8 used_before=(u8)(used+step);
               for(u8 e=0;e<PIPE_PANIC_ENDPOINT_COUNT;e++){
                  if(e==entry || PipePanicEndpointComponent(e)!=comp) continue;
                  BotDangerPipeRay(PipePanicEndpointX(e),PipePanicEndpointY(e),
                                   PipePanicEndpointDir(e),remain,urgent_range,
                                   used_before,0);
               }
            }
         }
         break;
      }

      u8 t=GetMapTile(x,y);
      if(IsSolidForFire(t)) break;
      u8 cx=(u8)((x-ARENA_START_X)>>1);
      u8 cy=(u8)((y-ARENA_START_Y)>>1);
      u8 idx=BotFieldIndex(cx,cy);
      BotDangerSetIndex(BOT_DANGER_ANY_PLANE,idx);
      if((u8)(used+step+1)<=urgent_range)
         BotDangerSetIndex(BOT_DANGER_URGENT_PLANE,idx);
   }
}
#endif

/* Stamp one complete bomb into both planes. Validation/range setup occurs only
 * once per bomb; each blast cell is visited once. The whole footprint always
 * enters ANY. URGENT coverage grows with fuse age:
 *   timer > EXPLODETIME+2s : future only
 *   final 2s..1s           : center + first two cells of each ray urgent
 *   final ~1s              : complete blast urgent
 * timer==EXPLODETIME is still live danger: UpdateBombs() detonates it later
 * that frame. Only the actual EXPLODE state is omitted.
 * Thrown bombs use sprite-pixel coordinates and are omitted while airborne;
 * carried and moving bombs are included whenever their current logical cell is
 * aligned, so a live carried fuse also contributes danger. */
static u8 BotDangerStampBomb(u8 b){
   u8 cx,cy,range,urgent_range,dir,dist,t,edge,idx,origin_idx;
   u8 xstep,ystep,istep,x,y;
#if MAP == 11
   u8 ring_any;
#endif

   if(mb_bm[b].owner==255 || (mb_bm[b].state&(THROWN|EXPLODE)) ||
      !mb_bm[b].timer)
      return 0;
   x=mb_bm[b].x; y=mb_bm[b].y;
   if(!BotMapAligned(x,y)) return 0;

   cx=(u8)((x-ARENA_START_X)>>1);
   cy=(u8)((y-ARENA_START_Y)>>1);
   origin_idx=BotFieldIndex(cx,cy);
#if MAP == 28
   range=(mb_bm[b].owner>=MAX_PLAYERS)?1U:GetPlayerRange(mb_bm[b].owner);
#else
   range=GetPlayerRange(mb_bm[b].owner);
#endif

   if(mb_bm[b].timer<=BOT_DANGER_FULL_URGENT_AT)
      urgent_range=range;
   else if(mb_bm[b].timer<=BOT_DANGER_NEAR_URGENT_AT)
      urgent_range=(range<BOT_DANGER_NEAR_RANGE)?range:BOT_DANGER_NEAR_RANGE;
   else
      urgent_range=0;

   BotDangerSetIndex(BOT_DANGER_ANY_PLANE,origin_idx);
   if(urgent_range) BotDangerSetIndex(BOT_DANGER_URGENT_PLANE,origin_idx);
#if MAP == 11
   ring_any=BotRingMapCell(x,y);
#endif
#if MAP == 24
   BotDangerPipeRay(x,y,UP,range,urgent_range,0,1);
   BotDangerPipeRay(x,y,DOWN,range,urgent_range,0,1);
   BotDangerPipeRay(x,y,LEFT,range,urgent_range,0,1);
   BotDangerPipeRay(x,y,RIGHT,range,urgent_range,0,1);
   return 0;
#endif

   for(dir=0;dir<4;dir++){
      x=mb_bm[b].x; y=mb_bm[b].y; idx=origin_idx;
      xstep=0; ystep=0;
      if(dir&2){
         edge=(dir&1)?(u8)(ARENA_W-1-cx):cx;
         xstep=(dir&1)?2:254;
         istep=(dir&1)?1:255;
      }else{
         edge=(dir&1)?(u8)(ARENA_H-1-cy):cy;
         ystep=(dir&1)?2:254;
         istep=(dir&1)?ARENA_W:(u8)(256-ARENA_W);
      }
      if(edge>range) edge=range;

      for(dist=0;dist<edge;dist++){
         x=(u8)(x+xstep); y=(u8)(y+ystep); idx=(u8)(idx+istep);
         t=GetMapTile(x,y);
         if(IsSolidForFire(t)) break;
         BotDangerSetIndex(BOT_DANGER_ANY_PLANE,idx);
         if(dist<urgent_range)
            BotDangerSetIndex(BOT_DANGER_URGENT_PLANE,idx);
#if MAP == 11
         if(BotRingMapCell(x,y)) ring_any=1;
#endif
      }
   }
#if MAP == 11
   /* Return two local aggregation bits instead of stamping the perimeter here.
      BotDangerRebuild() then touches the 28 ring cells at most twice per frame,
      regardless of how many bombs can ignite it. */
   if(ring_any)
      return (u8)(1u | (urgent_range?2u:0u));
#endif
   return 0;
}

/* Coherent snapshot: every gameplay frame starts by clearing both 21-byte
 * planes and restamping every live bomb. A vanished/exploded/moved bomb needs
 * no cleanup; if another bomb overlaps its old blast, that other bomb simply
 * stamps the bit again. RING OF FIRE additionally aggregates all intersecting
 * rays and mirrors the strongest result onto its 28-cell perimeter once. */
static void BotDangerRebuild(void){
   memset(bot_danger,0,sizeof(bot_danger));
#if MAP == 11
   u8 ring_planes=0;
   for(u8 b=0;b<MAX_BOMBS;b++)
      ring_planes|=BotDangerStampBomb(b);
   if(ring_planes&1) BotDangerStampRing(BOT_DANGER_ANY_PLANE);
   if(ring_planes&2) BotDangerStampRing(BOT_DANGER_URGENT_PLANE);
#else
   for(u8 b=0;b<MAX_BOMBS;b++)
      (void)BotDangerStampBomb(b);
#if MAP == 28
   /* The falling stage bomb is visible before impact; reserve its destination
      as urgent danger so CPUs do not deliberately path underneath it. */
   if(pyramid_rain_active){
      u8 idx=BotFieldIndex(pyramid_rain_mx,pyramid_rain_my);
      BotDangerSetIndex(BOT_DANGER_ANY_PLANE,idx);
      BotDangerSetIndex(BOT_DANGER_URGENT_PLANE,idx);
   }
#endif
#endif
}

/* An adjacent exposed pickup is a hard tactical action, not merely a score.
 * Check the planner's preferred direction first, then the other three.  This
 * guarantees that a bot never plants a bomb instead of taking a safe pickup
 * sitting one logical cell away.  The check is bounded to four cells and uses
 * no persistent state. */
static inline u8 BotAdjacentSafePowerup(u8 cx,u8 cy,u8 prefer){
   u8 d,n,nx,ny,f;
   for(n=0;n<4;n++){
      if(!n) d=prefer;
      else{
         d=(u8)(n-1);
         if(d>=prefer) d++;
      }
      if(!BotStep(cx,cy,d,&nx,&ny)) continue;
      f=BotCellFlags(nx,ny);
      if((f&(BOT_CELL_WALKABLE|BOT_CELL_POWERUP|BOT_CELL_DANGER))==
         (BOT_CELL_WALKABLE|BOT_CELL_POWERUP))
         return d;
   }
   return BOT_DIR_NONE;
}

static inline bool BotSameTeam(u8 a,u8 b){
   return (gameoptions&USETEAM) &&
          ((mb_pl[a].attrb&TEAM2)==(mb_pl[b].attrb&TEAM2));
}

static inline bool BotTargetLive(u8 q){
   return mb_pl[q].x!=255 && mb_pl[q].state!=DYING && !(mb_pl[q].attrb2&GHOST);
}

static inline bool BotTargetValid(u8 p,u8 q){
   return q<numplayers && q!=p && BotTargetLive(q) && !BotSameTeam(p,q);
}

/* Keep one opponent rather than rescanning all players and computing distance
 * on every root.  The cached target costs no RAM: it occupies the two high
 * bits of bot_plan_aux[].  Only an invalid cache performs a bounded three-slot
 * cyclic search. */
static u8 BotEnsureTarget(u8 p){
   u8 q=BotPlanTarget(p);
   if(BotTargetValid(p,q)) return q;
   for(u8 n=1;n<MAX_PLAYERS;n++){
      q=(u8)((p+n)&3);
      if(BotTargetValid(p,q)){
         BotSetPlanTarget(p,q);
         return q;
      }
   }
   BotSetPlanTarget(p,p);
   return 255;
}

/* Return the logical cell from which the next decision must be made.  While a
 * bot is traversing a metatile this is the destination cell; when standing it
 * is the current cell.  If BotBoundaryApply() has just committed a new pad
 * direction, use that pad immediately so planning can overlap movement. */
static u8 BotPlannedOrigin(u8 p,u8 *cx,u8 *cy){
   u8 x=mb_pl[p].x,y=mb_pl[p].y;
   u8 dir;

   if(x==255 || y==255) return 255;

   /* Standing on a true logical boundary may use the freshly committed pad.
    * Everywhere else the existing player_state facing is authoritative.  This
    * folds two identical four-way state decoders into one. */
   if(!mb_pl[p].offset && !(mb_pl[p].state&MOVE) && BotMapAligned(x,y)){
      dir=BotPadDir(padstate[p]);
      if(dir==BOT_DIR_NONE){
         *cx=(u8)((x-ARENA_START_X)>>1);
         *cy=(u8)((y-ARENA_START_Y)>>1);
         return BotFieldIndex(*cx,*cy);
      }
   }else{
      if(!(mb_pl[p].state&(UP|DOWN|LEFT|RIGHT))) return 255;
      dir=BotFacingDir(mb_pl[p].state);
   }

   /* At the 8-pixel midpoint, one tile in the committed direction reaches the
    * next logical boundary.  At an aligned boundary, step one whole metatile.
    * Use BotStep() for the latter so edge handling is shared with the planner. */
   if(!BotMapAligned(x,y)){
      if(dir&2) x=(u8)(x+((dir&1)?1:255));
      else      y=(u8)(y+((dir&1)?1:255));
      if(!BotMapAligned(x,y)) return 255;
      *cx=(u8)((x-ARENA_START_X)>>1);
      *cy=(u8)((y-ARENA_START_Y)>>1);
      return BotFieldIndex(*cx,*cy);
   }

   *cx=(u8)((x-ARENA_START_X)>>1);
   *cy=(u8)((y-ARENA_START_Y)>>1);
   if(!BotStep(*cx,*cy,dir,cx,cy)) return 255;
   return BotFieldIndex(*cx,*cy);
}

/* One blast direction is checked in each matching root phase.  A destructible
 * block or the already-selected opponent in that ray makes planting useful.
 * Reusing tx/ty avoids player rescans.  The deliberate-bomb test is capped at
 * the guaranteed three-cell base fire range: distant targets/blocks are better
 * approached first, and max-fire no longer turns one root into a 13-cell ray. */
static bool BotBombUsefulDir(u8 ocx,u8 ocy,u8 tx,u8 ty,u8 dir){
   u8 range=BOT_BOMB_TACTICAL_RANGE;
   u8 edge,dist,idx=BotFieldIndex(ocx,ocy);
   u8 target_idx=(tx==255)?255:BotFieldIndex(tx,ty);
   u8 x=BotFieldX(ocx),y=BotFieldY(ocy);
   u8 xstep=0,ystep=0,istep;

   /* As with danger stamping, direction is invariant for the whole ray.
    * Precompute edge distance and increments so the bounded scan is one map
    * read + classification per cell, with no BotStep()/bounds/index rebuild. */
   if(dir&2){
      edge=(dir&1)?(u8)(ARENA_W-1-ocx):ocx;
      xstep=(dir&1)?2:254;
      istep=(dir&1)?1:255;
   }else{
      edge=(dir&1)?(u8)(ARENA_H-1-ocy):ocy;
      ystep=(dir&1)?2:254;
      istep=(dir&1)?ARENA_W:(u8)(256-ARENA_W);
   }
   if(range>edge) range=edge;

   for(dist=0;dist<range;dist++){
      u8 t;
      x=(u8)(x+xstep); y=(u8)(y+ystep); idx=(u8)(idx+istep);
      t=GetMapTile(x,y);
      if(IsBlock(t)) return true;
      if(IsSolidForFire(t)) break;
      if(idx==target_idx) return true;
   }
   return false;
}

/* Power Glove attack candidate.  This runs inside the already scheduled root
 * phase and uses the target BotPlanRoot() already selected, so it adds no bomb
 * scan and no extra player scan.  Restrict deliberate glove attacks to the
 * strongest of the 1..3 CPU tiers and to an opponent at least two
 * logical cells away on the same row/column.  The throw travels three logical
 * cells and can hop intervening terrain, making this useful without turning
 * every bomb placement into a glove trick. */
static inline bool BotGloveRootCandidate(u8 p,u8 tx,u8 ty,u8 ocx,u8 ocy,u8 root){
   if(cpu_difficulty<3 || !(mb_pl[p].attrb&GLOVE) || tx==255) return false;
   if(root&2){
      if(ty!=ocy) return false;
      return (root&1)?(tx>ocx+1):(tx+1<ocx);
   }
   if(tx!=ocx) return false;
   return (root&1)?(ty>ocy+1):(ty+1<ocy);
}

/* Deliberate Kick is intentionally root-only.  We do not make bomb cells
 * globally walkable, which would complicate every depth-3 route and could
 * cause a CPU to plan through a bomb it cannot actually move.  A kick probe
 * is constant work: one adjacent bomb test plus the two 8x8 leading-edge
 * collision reads used by the gameplay kick itself.  No MAX_BOMBS scan and
 * no persistent kick state are required. */
static bool BotKickCellClear(u8 bcx,u8 bcy,u8 dir){
   u8 x=BotFieldX(bcx),y=BotFieldY(bcy);
   if(dir&2){
      if((dir&1)?(x>=ARENA_END_X):(x<=ARENA_START_X)) return false;
      x=(u8)(x+((dir&1)?2:254));
      return !IsSolid(GetMapTile(x,y)) && !IsSolid(GetMapTile(x,y+1));
   }
   if((dir&1)?(y>=ARENA_END_Y):(y<=ARENA_START_Y)) return false;
   y=(u8)(y+((dir&1)?2:254));
   return !IsSolid(GetMapTile(x,y)) && !IsSolid(GetMapTile(x+1,y));
}

static bool BotKickPossible(u8 p,u8 ocx,u8 ocy,u8 dir,u8 *bcx,u8 *bcy){
   if(!(mb_pl[p].attrb&BOOT) || cpu_difficulty<2) return false;
   if(!BotStep(ocx,ocy,dir,bcx,bcy)) return false;
   if(!IsBomb(BotTile(*bcx,*bcy))) return false;
   return BotKickCellClear(*bcx,*bcy,dir);
}

static int8_t BotKickValue(u8 p,u8 tx,u8 ty,u8 ocx,u8 ocy,u8 dir){
   u8 bcx,bcy;
   int8_t score;
   bool toward=false,aligned=false;

   if(tx==255 || !BotKickPossible(p,ocx,ocy,dir,&bcx,&bcy)) return -127;

   if(dir&2){
      toward=(dir&1)?(tx>bcx):(tx<bcx);
      aligned=toward && ty==bcy;
   }else{
      toward=(dir&1)?(ty>bcy):(ty<bcy);
      aligned=toward && tx==bcx;
   }

   /* Range is bounded: Manhattan distance <=24, so this entire score fits in
    * signed 8-bit (-54..30).  Avoid 16-bit math and saturation on AVR. */
   score=(int8_t)(-((int8_t)(MbU8Diff(bcx,tx)+MbU8Diff(bcy,ty))<<1)-BOT_KICK_BASE_PENALTY);
   if(aligned) score=(int8_t)(score+BOT_KICK_ALIGNED_BONUS);
   else if(toward) score=(int8_t)(score+BOT_KICK_TOWARD_BONUS);
   else return -127;
   return score;
}

/* Evaluate one root direction = 9 complete depth-3 routes.  Prefixes are
 * shared, so the maximum route work in one bot service is 1 root + 3 second +
 * 9 third expansions = 13 unique map steps.  The fixed scheduler services two
 * players/frame, giving at most 26 route-cell expansions in a gameplay frame. */
static void BotPlanRoot(u8 p,u8 ocx,u8 ocy,u8 root){
   u8 target;
   u8 tx=255,ty=0;
   u8 x1,y1,i1,f1;
   u8 noise_bonus;
   u8 dropidx=BotDropIndex();
   u8 *danger_any=bot_danger[BOT_DANGER_ANY_PLANE];
   u8 *danger_urgent=bot_danger[BOT_DANGER_URGENT_PLANE];
   u8 origin_idx=BotFieldIndex(ocx,ocy);
   int8_t root_bonus=0;

   /* Capacity accounting is fixed work: root 0/1/2/3 inspect bomb slots
    * 0..3/4..7/8..11/12..15 respectively. */
   BotCountBombQuarter(p,root);

   /* Root zero establishes/repairs the sticky target. BotEnsureTarget() has
    * already validated what it returns, so do not immediately repeat the
    * target-state/team tests. Later roots revalidate the cached two-bit ID in
    * case that opponent died or otherwise became invalid during the 4 slices. */
   if(!root) target=BotEnsureTarget(p);
   else{
      target=BotPlanTarget(p);
      /* numplayers/team membership cannot change inside one battle decision;
       * only death/removal/ghost state needs rechecking on roots 1..3. */
      if(target==p || !BotTargetLive(target)) target=255;
   }

   /* Root-invariant context is computed once.  In particular, the active
    * danger-bank pointer and Blitz drop cell used to be rediscovered for every
    * one of the 13 candidate-cell expansions. */
   if(target!=255){
      tx=(u8)((mb_pl[target].x-ARENA_START_X)>>1);
      ty=(u8)((mb_pl[target].y-ARENA_START_Y)>>1);
   }
   /* One preference per direction, shared by short and complete routes.
    * Per-route noise gave a long corridor nine chances to outscore a short
    * branch, even when the branch made equally useful progress. */
   noise_bonus=(u8)((prng^(u8)(p*29u)^(u8)(root*117u))&((BotDiffParams()>>4)&7));

   /* Reuse target after tx/ty have been extracted: from here onward it is a
    * one-byte "origin is dangerous" flag.  When already inside a blast, the
    * normal depth-3 search can have several routes whose first three cells are
    * all dangerous and therefore tie.  Add a bounded straight-line gradient
    * for the root direction: the sooner that direction reaches a non-danger
    * cell (up to eight cells out), the better it scores.  If safety is beyond
    * the probe horizon, the ordinary continuation bonus keeps the bot moving
    * in the same outward direction until safety comes into view. */
   if(danger_urgent[origin_idx>>3]&BotBitMask(origin_idx)) target=2;
   else if(danger_any[origin_idx>>3]&BotBitMask(origin_idx)) target=1;
   else target=0;

   /* Prefer continuing a useful route over repeatedly reversing. A safe
    * ordinary U-turn has a modest cost; a reversal toward nearby bomb danger
    * has the stronger shelter penalty. Dead-end retreat and safe pickups stay
    * legal. Never penalize an escape direction while the origin is dangerous. */
   /* Reuse the ordinary root temporaries for the bounded reverse probe so the
    * hysteresis feature adds no planner-local storage (important with STK 41). */
   /* Service can start the next plan immediately after commit, before Input
    * updates facing. Use the committed direction then; at a stopped boundary
    * padstate is clear and the retained facing is the arrival direction. */
   f1=BotPadDir(padstate[p]);
   if(f1==BOT_DIR_NONE) f1=BotFacingDir(mb_pl[p].state);
   if(root==f1) root_bonus=BOT_ROUTE_CONTINUE_BONUS;
   if(target){
      /* Temporal escape gradient.  An URGENT origin strongly rewards the first
       * root that reaches non-urgent space and rewards fully SAFE space a bit
       * more.  A merely FUTURE-threatened origin uses the same 8-cell horizon
       * with half-strength reward for reaching safety.  This lets a shallow
       * planner run toward a distant corner without treating a fresh bomb like
       * one about to explode. */
      x1=ocx; y1=ocy; i1=origin_idx;
      for(f1=0;f1<BOT_DANGER_ESCAPE_PROBE;f1++){
         if(!BotStep(x1,y1,root,&x1,&y1)) break;
         i1=BotIndexStep(i1,root);
         if(target==2){
            if(!(danger_urgent[i1>>3]&BotBitMask(i1))){
               root_bonus=(int8_t)(root_bonus+(BOT_DANGER_ESCAPE_PROBE-f1));
               if(!(danger_any[i1>>3]&BotBitMask(i1))) root_bonus=(int8_t)(root_bonus+4);
               break;
            }
         }else if(!(danger_any[i1>>3]&BotBitMask(i1))){
            root_bonus=(int8_t)(root_bonus+((BOT_DANGER_ESCAPE_PROBE-f1+1)>>1));
            break;
         }
      }
   }else if(root==(u8)(f1^1u)){
      root_bonus=-BOT_ROUTE_REVERSE_PENALTY;
      x1=ocx; y1=ocy; i1=origin_idx;
      for(f1=0;f1<BOT_BOMB_TACTICAL_RANGE;f1++){
         if(!BotStep(x1,y1,root,&x1,&y1)) break;
         i1=BotIndexStep(i1,root);
         if(danger_any[i1>>3]&BotBitMask(i1)){
            root_bonus=-BOT_ROUTE_REVERSE_HAZARD_PENALTY;
            break;
         }
      }
   }

   if(BotGloveRootCandidate(p,tx,ty,ocx,ocy,root))
      BotSetGloveDir(p,root);

   if(BotStep(ocx,ocy,root,&x1,&y1) &&
      ((i1=BotIndexStep(origin_idx,root)),
       (f1=BotPlanCellFlags(x1,y1,i1,danger_any,danger_urgent,dropidx))&BOT_CELL_WALKABLE)){
      u8 d1=(u8)(((f1&BOT_CELL_DANGER)?1:0)|((f1&BOT_CELL_URGENT)?2:0));
      u8 p1=(f1&BOT_CELL_POWERUP)?1:0;

      /* Score useful safe prefixes as well as complete three-step routes.
       * Corner starts and short branches may have no depth-3 continuation.
       * The danger score bands preserve the safety ordering:
       * SAFE routes remain best, FUTURE blast routes are usable when needed,
       * WAIT beats entering imminent danger from a safe pocket, and URGENT
       * routes remain a last resort. This adds no search nodes. */
      /* Reuse f1 as the tiny safe-fallback bonus accumulator rather than
       * introducing another planner local; stack headroom is currently more
       * valuable than keeping the original cell flags after d1/p1 are made. */
      if(d1){
         int8_t partial;
         if(d1&2) partial=(int8_t)(-120+((target==2)?root_bonus:0));
         else partial=(int8_t)(-74+(target?root_bonus:0));
         if(bot_best[p] < partial){
            bot_best[p]=partial;
            bot_state[p]=(u8)((bot_state[p]&~BOT_STATE_DIR_MASK)|root);
         }
      }else{
         int8_t partial;
         f1=0;
         if(root_bonus>0) f1++;
         if(tx!=255 && ((root==BOT_DIR_UP && ty<ocy) ||
                        (root==BOT_DIR_DOWN && ty>ocy) ||
                        (root==BOT_DIR_LEFT && tx<ocx) ||
                        (root==BOT_DIR_RIGHT && tx>ocx)))
            f1++;
         /* All MegaBomber pickups are beneficial.  A safe pickup one step
          * away therefore outranks every safe no-powerup full route (whose
          * absolute maximum is +11).  This also gives commit code a cheap
          * score threshold that means "the chosen route contains a pickup"
          * without allocating another per-bot flag. */
         if(p1) partial=(int8_t)(BOT_ROUTE_POWERUP_FLOOR+(int8_t)f1+noise_bonus);
         else{
            /* A useful short branch must compete with a complete route.
             * Giving every short route -60 made CPUs pace past T-junctions
             * whose side exit had fewer than three open cells. */
            partial=(int8_t)(root_bonus+noise_bonus);
            if(tx!=255)
               partial=(int8_t)(partial-((MbU8Diff(x1,tx)+MbU8Diff(y1,ty))<<1));
            if(root_bonus==-BOT_ROUTE_REVERSE_HAZARD_PENALTY &&
               partial>=BOT_ROUTE_WAIT_SCORE)
               partial=(int8_t)(BOT_ROUTE_WAIT_SCORE-1);
         }
         if(partial>bot_best[p]){
            bot_best[p]=partial;
            bot_state[p]=(u8)((bot_state[p]&~BOT_STATE_DIR_MASK)|root);
         }
      }

      for(u8 a=0;a<3;a++){
         u8 dir2=pgm_read_byte(&bot_turns[root*3+a]);
         u8 x2,y2,i2,f2;
         if(!BotStep(x1,y1,dir2,&x2,&y2)){
            continue;
         }
         i2=BotIndexStep(i1,dir2);
         if(!((f2=BotPlanCellFlags(x2,y2,i2,danger_any,danger_urgent,dropidx))&BOT_CELL_WALKABLE)){
            continue;
         }
         u8 d2=(u8)(d1|((f2&BOT_CELL_DANGER)?1:0)|((f2&BOT_CELL_URGENT)?2:0));
         u8 p2=(u8)(p1+((f2&BOT_CELL_POWERUP)?1:0));

         /* A pickup at a two-cell dead end is useful without a third step.
          * Reuse already queried cells; unsafe approaches do not qualify. */
         if(!d2 && p2 && bot_best[p]<BOT_ROUTE_POWERUP_FLOOR){
            bot_best[p]=BOT_ROUTE_POWERUP_FLOOR;
            bot_state[p]=(u8)((bot_state[p]&~BOT_STATE_DIR_MASK)|root);
         }

         /* A two-step L is already a valid self-bomb escape because it has
          * left both the bomb's row and column.  This is critical for standard
          * corner spawns, where the next soft block often prevents any third
          * walkable step even though the classic around-the-corner retreat is
          * perfectly safe.  No additional route nodes are evaluated. */
         if(!(bot_state[p]&BOT_STATE_ESCAPE_VALID) && !d2 && x2!=ocx && y2!=ocy){
            bot_state[p]=(u8)((bot_state[p]&~BOT_STATE_ESCAPE_MASK)|
                               (root<<BOT_STATE_ESCAPE_SHIFT)|BOT_STATE_ESCAPE_VALID);
         }

         for(u8 b=0;b<3;b++){
            u8 dir3=pgm_read_byte(&bot_turns[dir2*3+b]);
            u8 x3,y3,i3,f3;
            int8_t value;
            u8 danger,power;

            if(!BotStep(x2,y2,dir3,&x3,&y3))
               continue;
            i3=BotIndexStep(i2,dir3);
            if(!((f3=BotPlanCellFlags(x3,y3,i3,danger_any,danger_urgent,dropidx))&BOT_CELL_WALKABLE))
               continue;

            danger=(u8)(d2|((f3&BOT_CELL_DANGER)?1:0)|((f3&BOT_CELL_URGENT)?2:0));
            power=(u8)(p2+((f3&BOT_CELL_POWERUP)?1:0));

            /* Two danger planes make fuse timing explicit. SAFE routes retain
             * rich target/powerup scoring; FUTURE blast paths are usable but
             * discounted; URGENT paths are only selected when escape requires
             * them. */
            if(danger&2){
               /* URGENT routes are a last resort. The gradient can distinguish
                * which direction escapes urgency sooner, but this score band
                * remains below FUTURE and SAFE actions. */
               value=-96;
               if(target==2) value=(int8_t)(value+root_bonus);
               value=(int8_t)(value+noise_bonus);
            }else if(danger&1){
               /* FUTURE danger is traversable: a fresh bomb's eventual blast
                * can be crossed when no safe complete route exists.  Keep it
                * below the safe-partial band, yet above WAIT for a useful full
                * route, so young bombs do not freeze the arena. */
               value=-76;
               if(target==1) value=(int8_t)(value+root_bonus);
               if(power) value=(int8_t)(value+8);
               value=(int8_t)(value+noise_bonus);
            }else{
               value=0;
               if(tx!=255)
                  value=(int8_t)(-((int8_t)(MbU8Diff(x3,tx)+MbU8Diff(y3,ty))<<1));
               /* One reachable powerup is enough: MegaBomber has no negative
                * pickups.  +104 keeps the entire signed-8-bit
                * score range safe while making any safe powerup route score
                * at least +32: above every no-pickup route and the maximum
                * deliberate Kick score (+30), even with the -24 hazard
                * reversal penalty. */
               if(power) value=(int8_t)(value+BOT_ROUTE_POWERUP_BONUS);
               value=(int8_t)(value+root_bonus);
               value=(int8_t)(value+noise_bonus);
               /* While sheltered, never U-turn back toward an active blast
                * merely to improve target distance.  WAIT must win that tie.
                * A visible powerup is the one intentional exception: taking a
                * real gain can justify leaving the pocket before the fuse ends. */
               if(root_bonus==-BOT_ROUTE_REVERSE_HAZARD_PENALTY && !power && value>=BOT_ROUTE_WAIT_SCORE)
                  value=(int8_t)(BOT_ROUTE_WAIT_SCORE-1);
            }

            if(value>bot_best[p]){
               bot_best[p]=value;
               bot_state[p]=(u8)((bot_state[p]&~BOT_STATE_DIR_MASK)|root);
            }

            /* Cheap SBM5-style self-trap proof for a hypothetical bomb at the
             * decision origin: the route must reach a cell outside both the
             * origin row and origin column, and must not cross known danger. */
            if(!(bot_state[p]&BOT_STATE_ESCAPE_VALID) && !danger && x3!=ocx && y3!=ocy){
               bot_state[p]=(u8)((bot_state[p]&~BOT_STATE_ESCAPE_MASK)|
                                  (root<<BOT_STATE_ESCAPE_SHIFT)|BOT_STATE_ESCAPE_VALID);
            }
         }
      }
   }else{
      int8_t kick=BotKickValue(p,tx,ty,ocx,ocy,root);
      if(kick>bot_best[p]){
         bot_best[p]=kick;
         bot_state[p]=(u8)((bot_state[p]&~BOT_STATE_DIR_MASK)|root);
      }
   }

   if(BotBombUsefulDir(ocx,ocy,tx,ty,root))
      bot_state[p]|=BOT_STATE_BOMB_USEFUL;
}

static void BotPlanPhase(u8 p,u8 origin,u8 cx,u8 cy){
   u8 root=BotPhase(p);

   if(!root || origin!=bot_origin[p]){
      /* Root zero initializes a decision.  A changed origin restarts the same
       * initialization instead of carrying a completed slice to another cell. */
      root=0;
      bot_origin[p]=origin;
      bot_best[p]=(!BotDangerAt(cx,cy) && !IsFire(BotTile(cx,cy)))?
                  BOT_ROUTE_WAIT_SCORE:-127;
      bot_plan_aux[p]=(u8)((bot_plan_aux[p]&BOT_AUX_TARGET_MASK)|BOT_AUX_GLOVE_NONE);
      bot_state[p]=0;
      BotClearReady(p);
   }

   BotPlanRoot(p,cx,cy,root);
   if(root==3)
      BotSetReady(p);
   else
      bot_state[p]=(u8)(bot_state[p]+0x40u); /* next root phase */
}

static void BotResetPlanner(u8 p){
   bot_state[p]=0;
   bot_best[p]=-127;
   bot_origin[p]=BOT_ORIGIN_NONE;
   bot_plan_aux[p]=(u8)((bot_plan_aux[p]&BOT_AUX_TARGET_MASK)|BOT_AUX_GLOVE_NONE);
   BotClearReady(p);
}

static u8 __attribute__((noinline,noclone)) BotGhostRingDist(u8 a,u8 b){
   u8 d=MbU8Diff(a,b);
   return d>(GHOST_PERIMETER_COUNT/2U)?(u8)(GHOST_PERIMETER_COUNT-d):d;
}

static void BotGhostTick(u8 p){
   u8 target=BotEnsureTarget(p);
   u8 pos,bestpos=255,bestdist=255,cand,d;
   u8 tx,ty;

   if(target==255){ padstate[p]=0; return; }

   pos=mb_pl[p].x;
   tx=(u8)((mb_pl[target].x-ARENA_START_X)>>1);
   ty=(u8)((mb_pl[target].y-ARENA_START_Y)>>1);

   /* One exact firing coordinate exists on every side for every aligned target
    * row/column.  Do not clamp edge rows/columns inward: doing so made ghosts
    * slide past row 0/10 and column 0/14 to a different wall before throwing.
    * Bottom is a real fourth candidate as well, not merely a transit side. */
   cand=(u8)(10U-ty);                 /* left,  y=20..0 */
   bestpos=cand; bestdist=BotGhostRingDist(pos,cand);

   cand=(u8)(12U+tx);                 /* top,   x=0..28 */
   d=BotGhostRingDist(pos,cand);
   if(d<bestdist){ bestdist=d; bestpos=cand; }

   cand=(u8)(28U+ty);                 /* right, y=0..20 */
   d=BotGhostRingDist(pos,cand);
   if(d<bestdist){ bestdist=d; bestpos=cand; }

   cand=(u8)(GHOST_PERIMETER_LAST-tx); /* bottom, x=28..0 */
   d=BotGhostRingDist(pos,cand);
   if(d<bestdist){ bestdist=d; bestpos=cand; }

   if(pos!=bestpos){
      /* RIGHT increments the compact perimeter coordinate.  Choose the short
         wrapped direction so 0 and 53 are treated as adjacent positions. */
      u8 cw=(bestpos>=pos)?(u8)(bestpos-pos):
                            (u8)(GHOST_PERIMETER_COUNT-pos+bestpos);
      padstate[p]=(cw<=GHOST_PERIMETER_COUNT/2U)?BTN_RIGHT:BTN_LEFT;
   }else{
      u8 n,q;
      padstate[p]=BTN_A;

      /* Do not camp on one victim forever.  Once a throw has been requested,
       * rotate cyclically to the next valid opponent.  The cached target bits
       * provide all required state, so this costs no additional SRAM. */
      for(n=1;n<MAX_PLAYERS;n++){
         q=(u8)((target+n)&3);
         if(BotTargetValid(p,q)){ BotSetPlanTarget(p,q); return; }
      }
      BotSetPlanTarget(p,p);
   }
}


/* Cheap every-frame boundary gate.  It never runs a search.  The expensive
 * planner is serviced below on exactly two fixed player slots per frame. */
#if MAP == 8
/* PASS369: FUNGII JUMP CPUs use the X hop.  A hop arcs one metatile at a time
 * in the facing direction and only lands on the first non-solid cell, exactly
 * like Map8HopTryStart()/Map8HopTick().  The CPU hops when
 *   - it is standing in danger and has no usable walking escape, or
 *   - occasionally, to clear an obstacle (soft block, wall or bomb) when the
 *     landing cell is safe.  Landing cells must be walkable and danger-free. */
static bool BotHopLand(u8 *cx,u8 *cy,u8 dir,bool *over){
   u8 nx,ny,x=*cx,y=*cy;
   *over=false;
   for(u8 n=0;n<16;n++){
      if(!BotStep(x,y,dir,&nx,&ny)) return false;
      x=nx; y=ny;
      if(BotCellFlags(x,y)&BOT_CELL_WALKABLE){ *cx=x; *cy=y; return true; }
      *over=true;
   }
   return false;
}

static bool BotTryHop(u8 p,u8 pcx,u8 pcy,bool escape){
   u8 start=(u8)(prand()&3U);
   for(u8 k=0;k<4;k++){
      u8 d=(u8)((start+k)&3U);
      u8 lx=pcx, ly=pcy;
      bool over;
      if(!BotHopLand(&lx,&ly,d,&over)) continue;
      if(!escape && !over) continue;        /* opportunistic hops clear something */
      if(BotDangerAt(lx,ly)) continue;
      padstate[p]=(u16)(BotDirButton(d)|BTN_X);
      BotResetPlanner(p);
      return true;
   }
   return false;
}
#endif

static void BotBoundaryApply(u8 p){
   u8 here;
   u16 out;

   if(!BotIsCpu(p)) return;

   /* AI buttons are one-frame pulses.  Direction remains persistent. */
   padstate[p]&=(u16)(BTN_UP|BTN_DOWN|BTN_LEFT|BTN_RIGHT);

   if(mb_pl[p].state==DYING || mb_pl[p].x==255){
      padstate[p]=0;
      BotResetPlanner(p);
      return;
   }
   if(mb_pl[p].attrb2&GHOST)
      return;

   if(mb_pl[p].offset) return;

   /* player_offset reaches zero after EACH 8-pixel movement step, but AI
    * decisions are on the 16x16 gameplay grid.  At the halfway point the
    * held direction must survive unconditionally: clearing it here strands
    * the bot exactly eight pixels from logical alignment.  This check must
    * therefore precede the danger-update gate below. */
   here=BotIndexFromMap(mb_pl[p].x,mb_pl[p].y);
   if(here==255){
      /* Exactly one 8-pixel tile into a 16x16 logical crossing is not a
       * decision boundary. Keep (or reconstruct) the direction retained by
       * mb_pl[].state. Pass 201 let BotService() clear padstate here; Input()
       * then had no way to re-arm MOVE and the CPU was stranded forever. */
      if(mb_pl[p].state&(UP|DOWN|LEFT|RIGHT))
         padstate[p]=BotDirButton(BotFacingDir(mb_pl[p].state));
      return;
   }

   if(BotReady(p)){
      if(here==bot_origin[p]){
         u8 dir=BotStateDir(p);
         if(bot_best[p]==-127 && BotGloveDir(p)==BOT_AUX_GLOVE_NONE){
#if MAP == 8
            {
               u8 hx=(u8)((mb_pl[p].x-ARENA_START_X)>>1);
               u8 hy=(u8)((mb_pl[p].y-ARENA_START_Y)>>1);
               /* No walking plan: hop out of danger, or sometimes hop out of
                  a boxed-in pocket. */
               if((BotDangerAt(hx,hy) || !(prand()&3U)) &&
                  BotTryHop(p,hx,hy,BotDangerAt(hx,hy)))
                  return;
            }
#endif
            padstate[p]=0;
            BotResetPlanner(p);
            return;
         }
         u8 pcx=(u8)((mb_pl[p].x-ARENA_START_X)>>1);
         u8 pcy=(u8)((mb_pl[p].y-ARENA_START_Y)>>1);
         u8 kx,ky;
         bool kicking=bot_best[p]!=-127 && BotStep(pcx,pcy,dir,&kx,&ky) &&
                      (mb_pl[p].attrb&BOOT) && IsBomb(BotTile(kx,ky));
         bool glove_plan=BotGloveDir(p)!=BOT_AUX_GLOVE_NONE;
         bool bomb_plan=(bot_state[p]&BOT_STATE_BOMB_USEFUL) &&
                        (bot_state[p]&BOT_STATE_ESCAPE_VALID);
         bool power_route=bot_best[p]>=BOT_ROUTE_POWERUP_FLOOR;
         bool canbomb=false;
         bool glove=false,bomb=false;

         /* Adjacent safe pickups are absolute.  Reuse kx after the Kick test
          * so this hard rule adds no planner-state byte and no new local. */
         kx=BotAdjacentSafePowerup(pcx,pcy,dir);
         if(kx!=BOT_DIR_NONE){
            dir=kx;
            kicking=false;
            power_route=true;
         }

         /* A four-root decision spans several frames, so a bomb can cross an
          * urgency threshold after an early root was scored.  Do not let a
          * stale result move a non-urgent bot into a cell that is urgent NOW.
          * Kick is the deliberate exception because entering the bomb cell is
          * not the resulting movement; the ordinary kick pushes it away. */
         if(!kicking && BotStep(pcx,pcy,dir,&kx,&ky) &&
            (!(BotCellFlags(kx,ky)&BOT_CELL_WALKABLE) ||
             (!BotDangerUrgentAt(pcx,pcy) && BotDangerUrgentAt(kx,ky)))){
            /* A four-root plan is several frames old at commit time. Recheck
               actual fire/solid occupancy for every CPU slot before emitting
               the direction; the later two-slot service pass may not see p. */
#if MAP == 8
            if(BotDangerAt(pcx,pcy) && BotTryHop(p,pcx,pcy,true))
               return;
#endif
            padstate[p]=0;
            BotResetPlanner(p);
            return;
         }

         /* Bomb capacity was counted four slots at a time during the planner
          * phases, so commit never performs a 16-slot bomb-array scan.  A
          * winning powerup route always takes precedence over planting or an
          * offensive glove sequence; otherwise an exposed pickup can be
          * destroyed by the very bomb the CPU chose instead of collecting it. */
         if(power_route){
            glove_plan=false;
            bomb_plan=false;
         }
#if MAP == 28
         /* PYRAMID PANIC's marked floor is deliberately walkable, so the
            planner may route through it, but never commit a plant/glove bomb
            while standing on the no-bomb metatile. */
         {
            u8 pt=BotTile(pcx,pcy);
            if(pt>=PYRAMID_NO_BOMB && pt<PYRAMID_NO_BOMB+4){
               glove_plan=false;
               bomb_plan=false;
            }
         }
#endif
#if MAP == 2
         /* Gameplay forbids reaching down to pick up a bomb while hidden
            beneath an igloo. Do not start the A+B offensive-glove sequence
            there; ordinary bomb placement is still legal. */
         if(Map12UnderIgloo(BotFieldX(pcx),BotFieldY(pcy)))
            glove_plan=false;
#elif MAP == 27
         if(Map27UnderIgloo(BotFieldX(pcx),BotFieldY(pcy)))
            glove_plan=false;
#endif
         if(!kicking && (glove_plan || bomb_plan) && !BotDangerAt(pcx,pcy)){
            canbomb=BotPlanBombCount(p)<player_max_bombs(p);
            glove=canbomb && glove_plan;
            bomb=canbomb && !glove && bomb_plan;
         }

         if(glove){
            /* A and B are both edge-triggered in Input().  PlaceBomb() runs
             * before GrabBomb(), so this creates a bomb and picks that exact
             * bomb up in one gameplay frame.  The chosen throw direction is
             * also written as the facing direction preserved by GrabBomb(). */
            dir=BotGloveDir(p);
            out=(u16)(BotDirButton(dir)|BTN_A|BTN_B);
            padstate[p]=out;
            BotResetPlanner(p);
            bot_origin[p]=BOT_ORIGIN_GLOVE_PENDING;
            return;
         }

         if(bomb){
            dir=BotStateEscapeDir(p);
            out=(u16)(BotDirButton(dir)|BTN_A);
            padstate[p]=out;
            /* Escape remains ordinary tactical planning. PlaceBomb() happens
             * after this AI tick; the next frame's coherent danger rebuild sees
             * the new bomb before either scheduled CPU planner is serviced. */
            BotResetPlanner(p);
            return;
         }
#if MAP == 8
         /* Occasional obstacle hop instead of waiting or walking the long way
            round; never in place of a powerup grab or a planned bomb. */
         if(!power_route && !bomb && !glove && !kicking &&
            !(prand()&((bot_best[p]==BOT_ROUTE_WAIT_SCORE)?3U:15U)) &&
            BotTryHop(p,pcx,pcy,false))
            return;
#endif
         /* kx was overwritten by the destination recheck, so it no longer
          * says whether the adjacent-pickup override succeeded. A real pickup
          * sets power_route. Never confuse an escape score of -70 with WAIT. */
         if(bot_best[p]==BOT_ROUTE_WAIT_SCORE && !power_route && !BotDangerAt(pcx,pcy)){
            padstate[p]=0;
            BotResetPlanner(p);
            return;
         }
         out=BotDirButton(dir);
         padstate[p]=out;
         BotResetPlanner(p);
         return;
      }

      /* The world changed while the four planner slices were in flight.
       * Never leave a READY result attached to the wrong logical cell: that
       * would also prevent BotService() from ever planning again. */
      BotResetPlanner(p);
   }

   /* A logical-cell arrival with no valid completed result waits here.  This
    * keeps the previous direction from accidentally launching another cell. */
   padstate[p]=0;
}

static void BotService(u8 p){
   u8 cx,cy,origin;

   if(!BotIsCpu(p) || mb_pl[p].state==DYING || mb_pl[p].x==255) return;
   if(mb_pl[p].attrb2&GHOST){ BotGhostTick(p); return; }

   /* Hard midpoint invariant: service may not plan, stop, or clear controller
    * state while x/y are on the intervening 8-pixel tile. BoundaryApply() owns
    * that state and guarantees the current 16x16 crossing completes. */
   if(!BotMapAligned(mb_pl[p].x,mb_pl[p].y)) return;

   /* Power Glove is a tiny scheduled state machine stored in bot_origin[].
    * The pickup itself is confirmed by the existing animation, avoiding an
    * extra GetCarriedBomb() 16-slot scan.  During CARRY the facing bits left
    * by GrabBomb() are the planned throw direction, so no direction byte is
    * retained across the animation. */
   if(bot_origin[p]==BOT_ORIGIN_GLOVE_PENDING){
      /* BoundaryApply() may have emitted A+B only a few instructions ago.
       * If this player is also one of today's two service slots, gameplay has
       * not consumed the pulse yet; preserve it exactly like the Kick guard. */
      if(padstate[p]&(BTN_A|BTN_B)) return;
      if(mb_pl[p].anim_timer && mb_pl[p].anim==1)
         bot_origin[p]=BOT_ORIGIN_GLOVE_CARRY;
      else if(!mb_pl[p].anim_timer)
         BotResetPlanner(p); /* A+B could not allocate/pick up a bomb */
      return;
   }
   if(bot_origin[p]==BOT_ORIGIN_GLOVE_CARRY){
      if(mb_pl[p].anim_timer) return;
      padstate[p]=(u16)(BotDirButton(BotFacingDir(mb_pl[p].state))|BTN_B);
      BotResetPlanner(p);
      return;
   }

   if(BotReady(p)) return;

   origin=BotPlannedOrigin(p,&cx,&cy);
   if(origin==255) return;

   /* Only a projected destination must be walkable. The current cell can
    * contain the bomb we just planted: rejecting it strands a stopped bot,
    * and resetting it each service would prevent the four roots completing.
    * Alignment/bounds were checked above; route cells still use BotWalkable
    * or BotPlanCellFlags normally. */
   if(origin!=BotFieldIndex((u8)((mb_pl[p].x-ARENA_START_X)>>1),
                           (u8)((mb_pl[p].y-ARENA_START_Y)>>1)) &&
      !BotWalkable(cx,cy)){
      /* BoundaryApply may have just committed a one-frame kick direction.
       * BotPlannedOrigin then projects into the still-stationary bomb before
       * Input()/UpdatePlayers() has had a chance to execute TryKickBombAt().
       * Preserve that command for this frame; this branch is reached only for
       * an already-blocked projected destination, so open-root planner cost is
       * unchanged. */
      if(!mb_pl[p].offset && (mb_pl[p].attrb&BOOT) &&
         BotMapAligned(mb_pl[p].x,mb_pl[p].y) && IsBomb(BotTile(cx,cy)))
         return;

      padstate[p]=0;
      cx=(u8)((mb_pl[p].x-ARENA_START_X)>>1);
      cy=(u8)((mb_pl[p].y-ARENA_START_Y)>>1);
      origin=BotFieldIndex(cx,cy);
      BotResetPlanner(p);
   }

   BotPlanPhase(p,origin,cx,cy);
}

void BotFrameTick(void){
#ifdef MB_RESIDENT_MIDI
   u8 previous_manual=manual_sprite_processing;
   manual_sprite_processing=1;
   __asm__ __volatile__("":::"memory");
#endif
   u8 first=(gamestate&BLINK)?1:0;

#if MB_NET_TEST && MB_NET_DISTRIBUTED
   u8 owned=uzenet_active?mb_net_bot_mask:15;
#else
   const u8 owned=15;
#endif
   if(bot_mask&owned&0x0F) BotDangerRebuild();

   /* Boundary application is deliberately cheap and runs for all four so a
    * completed plan takes effect exactly at a tile boundary.  Keeping this
    * before service also preserves one-frame ghost A pulses. */
   for(u8 p=0,mask=owned;p<MAX_PLAYERS;p++,mask>>=1) if(mask&1U) BotBoundaryApply(p);

   /* Fixed worst-case scheduler: two AI service slots every gameplay frame.
    * Each service evaluates only one of the four root directions.  A freshly
    * committed Kick is protected by the blocked-destination guard in
    * BotService(), without changing the scheduler order. */
   if(owned&BotBitMask(first)) BotService(first);
   if(owned&BotBitMask(first+2)) BotService((u8)(first+2));
#ifdef MB_RESIDENT_MIDI
   __asm__ __volatile__("":::"memory");
   manual_sprite_processing=previous_manual;
#endif
}

#if MB_NET_TEST && MB_NET_DISTRIBUTED
static void MbNetPlanBots(void){
   /* Planning is private to the owner. Restore shared inputs and simulation
      randomness before hashing or executing authoritative commands. */
#ifdef MB_RESIDENT_MIDI
   /* The reply has been consumed before planning, and the next receive is
      polled only after we return. Keep its rolling hash at bytes 22..25. */
   u8 *saved=mb_net.rx.data;
   u16 rng=prng;
#else
   u16 saved[4],rng=prng;
#endif
   memcpy(saved,padstate,sizeof padstate);
   for(u8 p=0,mask=mb_net_bot_mask;p<4;p++,mask>>=1) if(mask&1U)
      padstate[p]=UzeNetUnpackPad(mb_net_bot_pad[p]);
   prng=mb_net_bot_rng;
   BotFrameTick();
   mb_net_bot_rng=prng;
   prng=rng;
   for(u8 p=0,mask=mb_net_bot_mask;p<4;p++,mask>>=1) if(mask&1U)
      mb_net_bot_pad[p]=UzeNetPackPad(padstate[p]);
   memcpy(padstate,saved,sizeof padstate);
}
#endif

void BotResetAll(void){
   bot_mask=0;
   memset(bot_danger,0,sizeof(bot_danger));
   for(u8 p=0;p<MAX_PLAYERS;p++){
      BotResetPlanner(p);
      padstate[p]=0;
      oldpadstate[p]=0;
   }
}

#endif
