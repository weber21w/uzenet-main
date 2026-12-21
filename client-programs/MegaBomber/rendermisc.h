
#define STACK_WATERMARK_BYTE 0xA5
#define STACK_WATERMARK_MARGIN 96

extern u8 __heap_start;

void InitStackWatermark(){
#if STACK_DIAG
   u8 *p = &__heap_start;
   u16 sp = SP;
   u8 *end;

   if(sp <= (u16)&__heap_start + STACK_WATERMARK_MARGIN)
      return;

   end = (u8 *)(sp - STACK_WATERMARK_MARGIN);
   while(p < end)
      *p++ = STACK_WATERMARK_BYTE;
#endif
}

u16 StackUnused(){
#if STACK_DIAG
   u8 *p = &__heap_start;
   u16 unused = 0;

   while((u16)p <= RAMEND && *p == STACK_WATERMARK_BYTE){
      p++;
      unused++;
   }

   return unused;
#else
   return 0;
#endif
}

u8 StackUnusedCapped(){
   u16 v = StackUnused();
   if(v > 255)
      return 255;
   return (u8)v;
}


void SetMapTile(u8 x, u8 y, u8 t){
#if MAP == 4
   /* Parked carts remain visible when a live explosion animates underneath. */
   u8 old=vram[(u16)y*VRAM_TILES_H+x]-RAM_TILES_COUNT;
   if(t>=FIRE_START && t<=FIRE_END && old>=CT && old<=CT+3) return;
#endif
#if MAP == 11
   /* Any standard explosion metatile whose 2x2 footprint touches the authored
      oil ring ignites the complete ring. This catches odd-tile moving-bomb
      explosions without a costly full-ring scan each frame. */
   if(!ring_fire_timer && t>=FIRE_START && t<=FIRE_END && Map10MetaOverlapsRing(x,y))
      ring_fire_timer=EXPLODETIME-1;
#endif
#if MAP == 2
   /* Preserve the eight fully opaque roof tiles in VRAM while updating the
      logical bomb/fire/floor fragments hidden underneath them. */
   Map12SetLogicalSubTile(x+0,y+0,t+0);
   Map12SetLogicalSubTile(x+1,y+0,t+1);
   Map12SetLogicalSubTile(x+0,y+1,t+2);
   Map12SetLogicalSubTile(x+1,y+1,t+3);
#elif MAP == 5
   /* Sand Man is also an opaque visual overlay. Route each 8x8 fragment into
      its cached underlay when covered instead of punching holes in the art. */
   Map4SetLogicalSubTile(x+0,y+0,t+0);
   Map4SetLogicalSubTile(x+1,y+0,t+1);
   Map4SetLogicalSubTile(x+0,y+1,t+2);
   Map4SetLogicalSubTile(x+1,y+1,t+3);
#else
   int off = (y*30)+x;//((y<<1)*30)+(x<<1);
   t+=RAM_TILES_COUNT;//t = (t<<2)+RAM_TILES_COUNT;//t = (tileset*(NUMTILES*4)) + (t*4) + RAM_TILES_COUNT;
   
   vram[off+ 0] = t++;
   vram[off+ 1] = t++;
   vram[off+30] = t++;
   vram[off+31] = t;
#endif
}




inline u8 GetMapTile(u8 x, u8 y){
   u8 raw=vram[(y*30)+x];
   u8 t=raw-RAM_TILES_COUNT;
#if MAP == 2
   /* PASS368: both shells are metatile aligned, so every cell of the 3x3
      structure is one whole gameplay metatile and the shell art itself tells
      the cell type (igloo slot rel = t-MAP12_IGLOO_TILE_START):
        rel  0..15  X corner cells (solid)
        rel 24..31  fully opaque cells; gameplay state lives in igloo_under[]
        other       walkable F/A shell art -> floor
      Anything else (dynamic bomb/fire/powerup art in an F/A cell, or ordinary
      arena tiles) is returned unchanged.  This replaces two per-call 6x6 range
      tests that every bot/fire/collision probe used to pay. */
   if(t>=MAP12_IGLOO_TILE_START && t<=MAP12_IGLOO_TILE_END){
      u8 rel=(u8)(t-MAP12_IGLOO_TILE_START);
      if(rel<16U)
         return WALL_START;
      if(rel>=24U && rel<=31U){
         u8 idx=Map12OpaqueIndexAt(x,y);
         if(idx<MAP12_IGLOO_UNDER_COUNT)
            return igloo_under[idx];
      }
      return Map12FloorSubTile(x,y);
   }
#elif MAP == 27
   /* SOUTH POLE collision is structural. Resident igloo BG is logical floor
      in O cells; dynamic bomb/fire/powerup tiles keep their normal identity. */
   u8 southcell=Map27IglooCellType(x,y);
   if(southcell==MAP27_IGLOO_SOLID)
      return WALL_START;
   if(southcell==MAP27_IGLOO_OPEN &&
      t>=SOUTH_IGLOO_TILE_START && t<=SOUTH_IGLOO_TILE_END)
      return Map27FloorSubTile(x,y);
#elif MAP == 5
   /* Every Sand Man tile is structural collision.  Do not expose the cached
      underlay to gameplay while the 6x6 visual object occupies the cell.
      The four portals themselves remain ordinary floor while their resident
      quicksand art is visible, but dynamic overlays such as bombs/fire still
      report their true tile IDs. */
   if(Map4SandManContains(x,y))
      return WALL_START;
   if(Map4PortalContains(x,y) && t>=MAP4_PORTAL0 && t<=MAP4_PORTAL_LAST)
      return FLOOR_START+(x&1)+((((u8)(y-ARENA_START_Y))&1)<<1);
#elif MAP == 7 || MAP == 3
   /* Resident trapdoor art is logical floor. Dynamic bomb/fire/powerup tiles
      placed over a trapdoor still report their real IDs. */
   if(Map6TrapRawTile(t) && Map6TrapContains(x,y)) /* cheap tile test first */
      return Map6TrapFloorSubTile(x,y);
#if MAP == 3
   /* The NINJA HOUSE trampoline pad is walkable floor too. */
   if(t>=TRAMPOLINE_START && t<=TRAMPOLINE_START+3)
      return Map6TrapFloorSubTile(x,y);
#endif
#elif MAP == 6 || MAP == 10
   /* The pivot is structural collision independent of artwork. The two ends
      are walkable; resident mapped art reads as floor while dynamic overlays
      such as bombs/fire/powerups remain visible to gameplay. */
   {
      s8 si=Map5SeeSawIndexAt(x,y);   /* one O(1) lookup for both tests */
      if(si>=0){
         u8 cx=Map5SeeSawCenterX((u8)si);
         if(x>=cx && x<cx+2)
            return WALL_START;
         if(t>=SEESAW_TILE_START && t<=SEESAW_TILE_END)
            return Map5FloorSubTile(x,y);
      }
   }
#endif
   return t;//return (vram[122+(y*30)+x]-RAM_TILES_COUNT);
}


void CompPrint(u8 x, u8 y,const char *string){
	int i=0;
	char c;

	while(true){
	    if(x > 29)
		   return;
		c=pgm_read_byte(&(string[i++]));		
		if(c!=0){
		if(c == ' '){
		   SetTile(x,y,BLANKT);
		   x++;
		   continue;
        }
        
		if(c > '9')
		   c=((c&127)-('A'-6));	
		else
		   c -= '0';	

		    vram[(y*30)+(x++)] = c; 
		}else{
			break;
		}
	}	
}

void CompPrintRam(u8 x,u8 y,const char *string){
   char c;
   while((c=*string++)!=0){
      if(x>29) return;
      if(c==' '){ SetTile(x++,y,BLANKT); continue; }
      if(c>='0' && c<='9') c-='0';
      else{
         c=(char)(c&127);
         if(c<'A' || c>'Z'){ SetTile(x++,y,BLANKT); continue; }
         c=(char)(c-('A'-6));
      }
      vram[(y*30)+(x++)]=(u8)c;
   }
}

void CompPrintNum(u8 x, u8 y, u8 val){
	u8 c = val%10;
	vram[(x+2)+(y*30)] = c;
	
	c=(val/10)%10;
	if(!c){SetTile(x+1,y,BLANKT);}else{vram[(x+1)+(y*30)]=c;}
}
void SwapColors(int start, int length, u8 key, u8 replace){
   while(length--){
      if(ram_tiles[start] == key)
	     ram_tiles[start] = replace;
      start++;
   }
}

#if MAP == 2
/* Safe early-out for one aligned 8x8 sprite component. The video mode already
   discards sprite pixels beneath a SPECIAL_OCCLUSION tile; skipping the sprite
   entry here saves that work without hiding any partially visible component. */
static inline bool MapSpriteCellFullyOccluded(u8 x,u8 y){
   if((x&7) || (y&7))
      return false;
   u8 tx=x>>3;
   u8 ty=(u8)(y>>3);
   if(tx>=VRAM_TILES_H || ty>=VRAM_TILES_V)
      return false;
   u8 t=vram[((u16)ty*VRAM_TILES_H)+tx];
   return t>=SPECIAL_OCCLUSION_START+RAM_TILES_COUNT &&
          t<=SPECIAL_OCCLUSION_END+RAM_TILES_COUNT;
}
#if MAP == 2
/* Preserve the established MAP1/2 helper name for validation/documentation;
   the implementation is now shared with MAP4. */
static inline bool Map12SpriteCellFullyOccluded(u8 x,u8 y){
   return MapSpriteCellFullyOccluded(x,y);
}
#endif
#endif

void DrawSpriteTile(u8 x, u8 y, u8 f, u8 p, u8 offset, u8 overflow){
   /* Logical frame numbers stay stable across all maps.  FrameMap folds the
      repeated/mirrored shared poses onto one compact physical table.
      MAP4/20 append three cart records for four logical orientations. */
   f=pgm_read_byte(&FrameMap[f]);
   u8 xmirror=(u8)(f>>7);
   f&=0x7fU;
   u16 fo=(u16)f*7U;
   u8 mirrors=pgm_read_byte(&FrameTable[fo+6]);
   if(xmirror){
      /* Whole-frame X mirror: swap each row's two mirror bits, then invert
         them because every source tile is itself mirrored.  Tile indices use
         to^1 below, so no duplicate right-facing FrameTable rows are needed. */
      mirrors=(u8)(((mirrors&0x15U)<<1)|((mirrors&0x2aU)>>1));
      mirrors^=0x3fU;
   }
   u8 to=0;

   for(u8 j=0;j<3;j++){
   for(u8 i=0;i<2;i++){
      u8 t=pgm_read_byte(&FrameTable[fo+(to^xmirror)]);
      u8 m=mirrors&1;
      mirrors>>=1;
      if(t==255){
         x+=8;
         to++;
         continue;
      }
      t+=offset;

#if MAP == 2
      if(overflow || !MapSpriteCellFullyOccluded(x,y)){
         u8 si=spritecount;
         if(PutSprite(x,y,t,m,p) && overflow)
            sprites[si].flags|=SPR_FRONT_LAYER;
      }
#elif MAP == 9 || MAP == 27
      /* HIDE SEEK BOOM and SOUTH POLE use the same late keyed-foreground
         priority as IGLOO. overflow is used only by airborne bombs here, so
         tag those sprite components for the compact post-foreground pass. */
      {
         u8 si=spritecount;
         if(PutSprite(x,y,t,m,p) && overflow)
            sprites[si].flags|=SPR_FRONT_LAYER;
      }
#else
      PutSprite(x,y,t,m,p);
#endif
      x += 8;
	  to++;
   }
      x -= 16;
      y += 8;
   }
}






inline void IncSpriteCount(){spritecount++;}//if(blink){spritecount++;}else{spritecount--;}}
inline void ResetSpriteCount(){spritecount=0;}//if(blink){spritecount = 0;}else{spritecount = MAX_SPRITES-1;}}
