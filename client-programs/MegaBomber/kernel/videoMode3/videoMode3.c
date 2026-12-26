	#include <stdbool.h>
	#include <avr/io.h>
	#include <stdlib.h>
	#include <avr/pgmspace.h>
	#include <avr/interrupt.h>

#if MAP == 9
    #include "../../arena_layout.h"
#endif

#if MAP == 0
    #include "../data/graphics/map0/tileoffsets.inc"
#elif MAP == 1
    #include "../data/graphics/map1/tileoffsets.inc"
#elif MAP == 2
    #include "../data/graphics/map2/tileoffsets.inc"
#elif MAP == 3
    #include "../data/graphics/map3/tileoffsets.inc"
#elif MAP == 4
    #include "../data/graphics/map4/tileoffsets.inc"
#elif MAP == 5
    #include "../data/graphics/map5/sandman_defs.inc"
    #include "../data/graphics/map5/tileoffsets.inc"
#elif MAP == 6
    #include "../data/graphics/map6/seesaw_defs.inc"
    #include "../data/graphics/map6/tileoffsets.inc"
#elif MAP == 7
    #include "../data/graphics/map7/tileoffsets.inc"
#elif MAP == 8
    #include "../data/graphics/map8/tileoffsets.inc"
#elif MAP == 9
    #include "../data/graphics/map9/tileoffsets.inc"
#elif MAP == 10
    #include "../data/graphics/map10/seesaw_defs.inc"
    #include "../data/graphics/map10/tileoffsets.inc"
#elif MAP == 11
    #include "../data/graphics/map11/defines.inc"
    #include "../data/graphics/map11/tileoffsets.inc"
#elif MAP == 12
    #include "../data/graphics/map12/tileoffsets.inc"
#elif MAP == 13
    #include "../data/graphics/map13/tileoffsets.inc"
#elif MAP == 14
    #include "../data/graphics/map14/tileoffsets.inc"
#elif MAP == 15
    #include "../data/graphics/map15/tileoffsets.inc"
#elif MAP == 16
    #include "../data/graphics/map16/tileoffsets.inc"
#elif MAP == 17
    #include "../data/graphics/map17/tileoffsets.inc"
#elif MAP == 18
    #include "../data/graphics/map18/tileoffsets.inc"
#elif MAP == 19
    #include "../data/graphics/map19/tileoffsets.inc"
#elif MAP == 20
    #include "../data/graphics/map20/defines.inc"
    #include "../data/graphics/map20/tileoffsets.inc"
#elif MAP == 21
    #include "../data/graphics/map21/tileoffsets.inc"
#elif MAP == 22
    #include "../data/graphics/map22/tileoffsets.inc"
#elif MAP == 23
    #include "../data/graphics/map23/tileoffsets.inc"
#elif MAP == 24
    #include "../data/graphics/map24/tileoffsets.inc"
#elif MAP == 25
    #include "../data/graphics/map25/tileoffsets.inc"
#elif MAP == 26
    #include "../data/graphics/map26/tileoffsets.inc"
#elif MAP == 27
    #include "../data/graphics/map27/igloo_defs.inc"
    #include "../data/graphics/map27/tileoffsets.inc"
#elif MAP == 28
    #include "../data/graphics/map28/tileoffsets.inc"
#else
    #error Unsupported MAP (valid: 0..28)
#endif
#if MAP == 2 || MAP == 9 || MAP == 27
    #include "../data/graphics/spriteoffsets.inc"
#endif
	#include "uzebox.h"
	

	extern unsigned char overlay_vram[];
	extern unsigned char ram_tiles[];
	extern struct SpriteStruct sprites[];
	extern unsigned char *sprites_tiletable_lo;
	extern unsigned char *tile_table_lo;
	extern struct BgRestoreStruct ram_tiles_restore[];
	extern const unsigned char pallet[] PROGMEM;


	extern void CopyTileToRam(unsigned char romTile,unsigned char ramTile);
	extern void BlitSprite(unsigned char spriteNo,unsigned char ramTileNo,unsigned int xy,unsigned int dxdy);
	extern void BlitSprite4bpp(unsigned char spriteNo,unsigned char ramTileNo,unsigned int xy,unsigned int dxdy);
    extern const char MapTiles[];
#if MAP == 2 || MAP == 9
    extern const char ForegroundMask[];
#endif
#if MAP == 9
    extern const char GameMaps[];
    extern const unsigned char Map8ForegroundMetaPos[];
#endif
#if MAP == 27
    extern const unsigned char SouthIglooVisualMap[];
    extern const unsigned char SouthFgMaskIndex[];
    extern const unsigned char SouthForegroundMask[];
    extern void MaskSouthPoleRamTile(unsigned char r,unsigned char visual,unsigned char maskIndex);
#endif
	extern void MaskRamTile(unsigned char r, unsigned char t);
	extern unsigned char ram_tiles_reserved;
	extern unsigned char ram_tiles_limit;
	extern unsigned char manual_sprite_processing;
	extern unsigned char spritecount;
	extern unsigned char guistate;
	extern unsigned char gamestate;

#ifdef MB_RESIDENT_PROTOTYPE
    extern unsigned char free_tile_index;
#else
	unsigned char free_tile_index;
#endif

#if STACK_DIAG
    volatile unsigned char vm3_diag_peak_tiles;
    volatile unsigned char vm3_diag_missed_frames;

    void VideoModeDiagReset(void){
        vm3_diag_peak_tiles=0;
        vm3_diag_missed_frames=0;
    }

    unsigned char VideoModeDiagPeakTiles(void){ return vm3_diag_peak_tiles; }
    unsigned char VideoModeDiagMissedFrames(void){ return vm3_diag_missed_frames; }
    void VideoModeDiagNoteMissedFrame(void){
        if(vm3_diag_missed_frames<99) vm3_diag_missed_frames++;
    }
#endif

#if MAP == 2 || MAP == 9 || MAP == 27
    /* Foreground compositing is gameplay-only.  Earlier map-specific anchor
       heuristics could accidentally become true on setup/result VRAM and let
       a child ROM rewrite GUI/font tiles after leaving its arena. Keep the
       per-frame latch in BSS rather than adding another byte to the already
       tight ProcessSprites()/VSync stack frame. */
    static unsigned char foreground_gameplay_active;
    static unsigned char ForegroundGameplayActive(void){
        return guistate==0 && (gamestate&2U); /* PLAYING == 2 */
    }
#endif

#if MAP == 9 || MAP == 27
    /* PASS368: addr/30 without the ~200-cycle __udivmodhi4 call.  Exact for
       every VRAM address (0..659): floor(a*2185/65536) == a/30 for a<700. */
    #if VRAM_TILES_H != 30
    #error VramRowOfAddr assumes VRAM_TILES_H == 30
    #endif
    static inline unsigned char VramRowOfAddr(unsigned int addr){
        return (unsigned char)(((unsigned long)addr*2185U)>>16);
    }
#endif

#if MAP == 2
    /* IGLOO uses a late, tile-aligned foreground pass.  The shell itself is
       static background data.  Only a foreground cell temporarily replaced by
       bomb/fire/powerup art is ramified here; no foreground pixels are drawn
       until after the normal sprite pass.  This mirrors the old fast Mode 3
       scheme: composite sprites first, then walk ram_tiles_restore[] once and
       put the aligned foreground back over the finished RAM tile. */
    /* PASS367: the whole igloo shell is foreground (igloo_fg.png alpha).
       Every RAM tile built from an igloo shell tile is re-masked after sprite
       composition.  Bomb/fire/powerup art can also replace a shell cell in
       VRAM (including the solid X legs, since the 16x16 gameplay grid is one
       8x8 row offset from the shell), so the prepare pass ramifies any of the
       26 shell cells that carry foreground pixels and are not one of the
       eight occlusion cells (those keep their art resident and cache gameplay
       state in igloo_under[]).  Packed y:x, generated order-free. */
    #define MAP1_IGLOO_TILE_START (SPECIAL_START+8)
    #define MAP1_IGLOO_TILE_END   (MAP1_IGLOO_TILE_START+35)
    extern const char IglooMap[];
    static const unsigned char Map1FgPos[26] PROGMEM={
        0x00,0x01,0x02,0x03,0x04,0x05,
        0x10,0x11,0x14,0x15,
        0x20,0x21,0x24,0x25,
        0x30,0x35,
        0x40,0x41,0x42,0x43,0x44,0x45,
        0x50,0x51,0x54,0x55
    };
    static unsigned char Map1ForegroundTileForAddr(unsigned int addr){
        /* Recover the shell tile a dynamic tile replaced: at most twelve row
           compares, only for RAM tiles the prepare pass created. */
        for(unsigned char g=0;g<2;g++){
            unsigned int a=(unsigned int)(g?10:6)*VRAM_TILES_H+(g?18:6);
            for(unsigned char ly=0;ly<6;ly++,a+=VRAM_TILES_H){
                if(addr>=a && addr<a+6U)
                    return (unsigned char)pgm_read_byte(&IglooMap[ly*6U+(unsigned char)(addr-a)]);
            }
        }
        return 255;
    }

    static void Map1PrepareAlignedForeground(unsigned char tile_limit){
        /* The gameplay latch is authoritative.  Child ROMs only enter this
           path while their arena is live, so do not re-probe a static anchor
           tile every frame. */
        if(!foreground_gameplay_active)
            return;
        for(unsigned char g=0;g<2;g++){
            unsigned char bx=g?18:6;
            unsigned char by=g?10:6;
            for(unsigned char f=0;f<sizeof(Map1FgPos);f++){
                unsigned char local=pgm_read_byte(&Map1FgPos[f]);
                unsigned char sx=(unsigned char)(bx+(local&15U));
                unsigned char sy=(unsigned char)(by+(local>>4));
                unsigned int addr=(unsigned int)sy*VRAM_TILES_H+sx;
                unsigned char bt=vram[addr];

                /* Resident shell art needs no RAM tile unless a sprite touches
                   it later.  Dynamic gameplay art in a shell cell must be
                   ramified now so the late foreground pass can cover it even
                   when no sprite overlaps the cell. */
                if(bt<RAM_TILES_COUNT)
                    continue;
                bt=(unsigned char)(bt-RAM_TILES_COUNT);
                if(bt>=MAP1_IGLOO_TILE_START && bt<=MAP1_IGLOO_TILE_END)
                    continue;
                if(free_tile_index>=tile_limit)
                    return;
                bt=(unsigned char)(bt+RAM_TILES_COUNT);
                ram_tiles_restore[free_tile_index].addr=addr;
                ram_tiles_restore[free_tile_index].tileIndex=bt;
                CopyTileToRam(bt,free_tile_index);
                free_tile_index++;
            }
        }
    }

    static void Map1OverlayAlignedForeground(unsigned char prepared_end){
        /* Do not re-probe the guard tile here: ordinary sprite composition may
           already have converted it to a RAM tile in this same frame. */
        if(!foreground_gameplay_active)
            return;
        for(unsigned char r=ram_tiles_reserved;r<free_tile_index;r++){
            unsigned char visual=255;
            unsigned char original=ram_tiles_restore[r].tileIndex;
            if(original>=RAM_TILES_COUNT){
                unsigned char t=(unsigned char)(original-RAM_TILES_COUNT);
                if(t>=MAP1_IGLOO_TILE_START && t<=MAP1_IGLOO_TILE_END)
                    visual=t;
            }
            /* A non-foreground restore tile can only need address recovery
               when it was proactively allocated by the foreground prepare
               pass.  Ordinary sprite RAM tiles after prepared_end cannot be
               dynamic foreground cells, so skip the expensive address walk. */
            if(visual==255 && r<prepared_end)
                visual=Map1ForegroundTileForAddr(ram_tiles_restore[r].addr);
            if(visual!=255)
                MaskRamTile(r,visual);
        }
    }
#endif

#if MAP == 27
    static unsigned char Map27FgInfo(unsigned int addr,unsigned char *visual,unsigned char *mask){
        unsigned char sy=VramRowOfAddr(addr);
        unsigned char sx=(unsigned char)(addr-(unsigned int)sy*VRAM_TILES_H);
        for(unsigned char g=0;g<MAP27_IGLOO_COUNT;g++){
            unsigned char bx=g?MAP27_IGLOO2_DRAW_X:MAP27_IGLOO1_DRAW_X;
            unsigned char by=g?MAP27_IGLOO2_DRAW_Y:MAP27_IGLOO1_DRAW_Y;
            if(sx<bx || sx>=bx+MAP27_IGLOO_W || sy<by || sy>=by+MAP27_IGLOO_H)
                continue;
            unsigned char local=(unsigned char)((sy-by)*MAP27_IGLOO_W+(sx-bx));
            unsigned char mi=pgm_read_byte(&SouthFgMaskIndex[local]);
            if(mi==255) return 0;
            *visual=pgm_read_byte(&SouthIglooVisualMap[local]);
            *mask=mi;
            return 1;
        }
        return 0;
    }

    /* Only 22 of the 48 8x8 positions in each SOUTH POLE igloo are both
       walkable and foreground-bearing.  Walking this compact list avoids the
       old 48-cell mask/solid test for each of the two shells every frame. */
    static const unsigned char Map27WalkFgPos[22] PROGMEM={
        0x10,0x11,0x12,0x13,0x14,0x15,0x22,0x23,0x32,0x33,
        0x40,0x41,0x42,0x43,0x44,0x45,0x50,0x51,0x52,0x53,0x54,0x55
    };

    static void Map27PrepareAlignedForeground(unsigned char tile_limit){
        if(!foreground_gameplay_active)
            return;
        /* Static BG already contains the full igloo. Only walkable foreground
           positions replaced by bomb/fire/powerup art need proactive RAM tiles. */
        for(unsigned char g=0;g<MAP27_IGLOO_COUNT;g++){
            unsigned char bx=g?MAP27_IGLOO2_DRAW_X:MAP27_IGLOO1_DRAW_X;
            unsigned char by=g?MAP27_IGLOO2_DRAW_Y:MAP27_IGLOO1_DRAW_Y;
            for(unsigned char n=0;n<sizeof(Map27WalkFgPos);n++){
                unsigned char packed=pgm_read_byte(&Map27WalkFgPos[n]);
                unsigned char lx=(unsigned char)(packed&15U);
                unsigned char ly=(unsigned char)(packed>>4);
                unsigned char sx=(unsigned char)(bx+lx);
                unsigned char sy=(unsigned char)(by+ly);
                unsigned int addr=(unsigned int)sy*VRAM_TILES_H+sx;
                unsigned char visual=pgm_read_byte(&SouthIglooVisualMap[(ly*MAP27_IGLOO_W)+lx]);
                unsigned char bt=vram[addr];
                if(bt==(unsigned char)(visual+RAM_TILES_COUNT) || bt<RAM_TILES_COUNT)
                    continue;
                if(free_tile_index>=tile_limit) return;
                ram_tiles_restore[free_tile_index].addr=addr;
                ram_tiles_restore[free_tile_index].tileIndex=bt;
                CopyTileToRam(bt,free_tile_index);
                free_tile_index++;
            }
        }
    }

    static void Map27OverlayAlignedForeground(unsigned char prepared_end){
        if(!foreground_gameplay_active)
            return;
        for(unsigned char r=ram_tiles_reserved;r<free_tile_index;r++){
            unsigned char original=ram_tiles_restore[r].tileIndex;
            if(r>=prepared_end){
                if(original<RAM_TILES_COUNT)
                    continue;
                unsigned char t=(unsigned char)(original-RAM_TILES_COUNT);
                if(t<SOUTH_IGLOO_TILE_START || t>SOUTH_IGLOO_TILE_END)
                    continue;
            }
            unsigned char visual,mask;
            if(Map27FgInfo(ram_tiles_restore[r].addr,&visual,&mask))
                MaskSouthPoleRamTile(r,visual,mask);
        }
    }
#endif

#if MAP == 9
    /* HIDE SEEK BOOM does not use foliage sprites.  Its vegetation stays as
       resident background art and is restored as a late, tile-aligned mask
       over any RAM tile touched by gameplay sprites or temporary map art. */
    static unsigned char Map8ForegroundTileForAddr(unsigned int addr){
        unsigned char sy=VramRowOfAddr(addr);
        unsigned char sx=(unsigned char)(addr-(unsigned int)sy*VRAM_TILES_H);
        if(sx<ARENA_START_X || sx>ARENA_END_X+1 ||
           sy<ARENA_START_Y || sy>ARENA_END_Y+1)
            return 255;

        unsigned char lx=(unsigned char)(sx-ARENA_START_X);
        unsigned char ly=(unsigned char)(sy-ARENA_START_Y);
        unsigned char mx=(unsigned char)(lx>>1);
        unsigned char my=(unsigned char)(ly>>1);
        if(mx>=ARENA_W || my>=ARENA_H)
            return 255;

        unsigned char base=(unsigned char)pgm_read_byte(&GameMaps[(my*ARENA_W)+mx]);
        if(base!=HSB_WALKFG_START)
            return 255;
        return (unsigned char)(SPECIAL_FOREGROUND_START+(lx&1)+((ly&1)<<1));
    }

    static void Map8PrepareAlignedForeground(unsigned char tile_limit){
        if(!foreground_gameplay_active)
            return;

        /* Only the 27 authored foliage metatiles can need a late overlay.
           Static foliage is left in ROM until a sprite actually touches it.
           A bomb/fire/powerup which temporarily replaced the resident tile is
           copied to RAM here so foliage can be keyed back over it even when no
           player sprite overlaps that cell this frame. */
        for(unsigned char i=0;i<MAP8_FOREGROUND_META_COUNT;i++){
            unsigned char packed=pgm_read_byte(&Map8ForegroundMetaPos[i]);
            unsigned char mx=(unsigned char)(packed&0x0f);
            unsigned char my=(unsigned char)(packed>>4);
            unsigned char base=(unsigned char)pgm_read_byte(&GameMaps[(my*ARENA_W)+mx]);
            if(base!=HSB_WALKFG_START)
                continue;
            unsigned char sx=(unsigned char)(ARENA_START_X+(mx<<1));
            unsigned char sy=(unsigned char)(ARENA_START_Y+(my<<1));

            for(unsigned char q=0;q<4;q++){
                unsigned char x=(unsigned char)(sx+(q&1));
                unsigned char y=(unsigned char)(sy+(q>>1));
                unsigned int addr=(unsigned int)y*VRAM_TILES_H+x;
                unsigned char expected=(unsigned char)(base+q);
                unsigned char bt=vram[addr];

                if(bt==(unsigned char)(expected+RAM_TILES_COUNT) || bt<RAM_TILES_COUNT)
                    continue;
                if(free_tile_index>=tile_limit)
                    return;

                ram_tiles_restore[free_tile_index].addr=addr;
                ram_tiles_restore[free_tile_index].tileIndex=bt;
                CopyTileToRam(bt,free_tile_index);
                free_tile_index++;
            }
        }
    }

    static void Map8OverlayAlignedForeground(unsigned char prepared_end){
        /* Do not re-probe VRAM here: an ordinary sprite standing beside a hard
           wall can ramify one of the anchor tiles during this same pass. */
        if(!foreground_gameplay_active)
            return;
        for(unsigned char r=ram_tiles_reserved;r<free_tile_index;r++){
            unsigned char visual=255;
            unsigned char original=ram_tiles_restore[r].tileIndex;
            if(original>=RAM_TILES_COUNT){
                unsigned char t=(unsigned char)(original-RAM_TILES_COUNT);
                if(t>=SPECIAL_FOREGROUND_START && t<=SPECIAL_FOREGROUND_END)
                    visual=t;
            }
            if(visual==255 && r<prepared_end)
                visual=Map8ForegroundTileForAddr(ram_tiles_restore[r].addr);
            if(visual!=255)
                MaskRamTile(r,visual);
        }
    }
#endif


    /* Foreground-time sprite preparation must not publish temporary RAM-tile
       indices into logical VRAM. The video ISR may preempt ProcessSprites() on
       a heavy frame; if it sees a temporary index it can mistake that value for
       the true background and preserve the RAM index. Reuse already-built RAM
       tiles by searching the small restore list instead. */
    /* PASS368: hot path (one call per sprite 8x8 component).  Kept out of
       line with a pointer walk so the counter and pointer stay in registers;
       the inlined indexed form spilled the counter and recomputed r*3 every
       iteration (~22 instructions/entry, now ~9). */
    unsigned char __attribute__((noinline)) RamTileForAddr(unsigned int addr){
        unsigned char r=free_tile_index;
        unsigned char lo=ram_tiles_reserved;
        struct BgRestoreStruct *p=&ram_tiles_restore[r];
        while(r>lo){
            --r; --p;
            if(p->addr==addr)
                return r;
        }
        return 255;
    }

#ifndef MB_RESIDENT_PROTOTYPE
	void RestoreBackground(){
		unsigned char i,j;
		unsigned int a;
		for(i=0;i<free_tile_index;i++){			
			a=ram_tiles_restore[i].addr;
			j=ram_tiles_restore[i].tileIndex;
			vram[a]=j;
			//vram[ram_tiles_restore[i].addr]=ram_tiles_restore[i].tileIndex;
		}	
	}
#endif

#ifdef MB_RESIDENT_MIDI
extern void MbReadSpriteTile(unsigned char tile,void *dst);
#ifndef MB_DISABLE_AI
extern unsigned char *MbPhaseScratch(void);
#endif
#else
extern const unsigned char GameSprites[];
#endif
#if MAP == 4 || MAP == 7
extern const unsigned char SpecialSprites[];
#endif

/* Shared game sprites are packed 4bpp and are composited by the AVR
   BlitSprite4bpp() path in videoMode3core.s. */



/* Keep the portal's pixel-loop temporaries out of ProcessSprites' hot frame.
   Other maps retain their tiny assembly-blitter wrappers for inlining. */
#if MAP == 4 || MAP == 5 || (MAP == 20 && MYSTERY_CART_GIMMICK)
__attribute__((noinline))
#endif
void SlowBlitSprite(unsigned char spriteNo,unsigned char ramTileNo,unsigned int xy,unsigned int dxdy){

#if MAP == 4 || MAP == 5 || (MAP == 20 && MYSTERY_CART_GIMMICK)
#if MAP == 20 && MYSTERY_CART_GIMMICK
          u8 pid=(u8)((sprites[spriteNo].flags>>2)&3u);
          if(pid){
             /* Packed 4bpp Mystery Cart with non-white rider (pid 1..3): remap
                only the 7 bomber indices (2..5, 9..11) to pallet[1+pid*9+c],
                leaving cart body/wheel indices untouched. */
             static const u8 k_mcart_bi[16] PROGMEM = {
                0, 0, 1, 2, 3, 4, 0, 0, 0, 7, 5, 6, 0, 0, 0, 0
             };
             const u8 *src4=(const u8 *)GameSprites+
                (((unsigned int)sprites[spriteNo].tileIndex)*32u);
             u8 *dest4=ram_tiles+(ramTileNo*TILE_HEIGHT*TILE_WIDTH);
             u8 fl=sprites[spriteNo].flags;
             u8 y=xy>>8,x=xy&0xff,dy=dxdy>>8,dx=dxdy&0xff;
             u8 first_sx,width,xdiffDest,first_sy,height;
             if(x==0){
                first_sx=0; dest4+=dx; width=(u8)(TILE_WIDTH-dx); xdiffDest=dx;
             }else{
                first_sx=(u8)(TILE_WIDTH-dx); width=dx; xdiffDest=(u8)(TILE_WIDTH-dx);
             }
             u8 sx=(fl&SPRITE_FLIP_X)?(u8)((TILE_WIDTH-1u)-first_sx):first_sx;
             u8 sstep=(fl&SPRITE_FLIP_X)?0xFFu:1u;
             if(y==0){
                first_sy=0; height=(u8)(TILE_HEIGHT-dy); dest4+=(dy*TILE_WIDTH);
             }else{
                first_sy=(u8)(TILE_HEIGHT-dy); height=dy;
             }
             u8 pbase=(u8)(1u+(pid*9u));
             for(u8 r=0;r<height;r++){
                const u8 *rsrc=src4+(((u8)(first_sy+r))<<2);
                u8 csx=sx;
                for(u8 col=0;col<width;col++){
                   u8 b=pgm_read_byte(rsrc+(csx>>1));
                   u8 nib=(csx&1u)?(u8)(b&0x0Fu):(u8)(b>>4);
                   if(nib){
                      u8 bi=pgm_read_byte(&k_mcart_bi[nib]);
                      *dest4=bi?pgm_read_byte(&pallet[pbase+bi]):pgm_read_byte(&pallet[53u+nib]);
                   }
                   dest4++;
                   csx=(u8)(csx+sstep);
                }
                dest4+=xdiffDest;
             }
             return;
          }
#endif
#if MAP == 4
          u8 pid=(u8)((sprites[spriteNo].flags>>2)&3u);
          if(!pid){
             BlitSprite(spriteNo,ramTileNo,xy,dxdy);
             return;
          }
          const u8 *src=(const u8 *)SpecialSprites+
             (((unsigned int)sprites[spriteNo].tileIndex)*(8*TILE_WIDTH));
#else
          /* MAP5 and MAP20 alias direct-color portal overlay sprites straight
             from their flash MapTiles[] frames; neither reserves portal RAM. */
          u8 portalTile=sprites[spriteNo].tileIndex;
#if MAP == 5
          const u8 *src=(const u8 *)MapTiles+
             (((unsigned int)(MAP4_PORTAL0+portalTile))*(8*TILE_WIDTH));
#else
          const u8 *src=(const u8 *)MapTiles+
             (((unsigned int)(MYSTERY_PORTAL0+portalTile))*(8*TILE_WIDTH));
#endif
#endif
#define PORTAL_SOURCE_BYTE(p) pgm_read_byte(p)
          u8 *dest=ram_tiles+(ramTileNo*TILE_HEIGHT*TILE_WIDTH);

          u8 flags=sprites[spriteNo].flags;
          u8 y=xy>>8,x=xy&0xff,dy=dxdy>>8,dx=dxdy&0xff;
          u8 xdiffSrc,xdiffDest,ydiff,x2,y2,px;

          if(x==0){
             dest+=dx;
             xdiffDest=dx;
             xdiffSrc=dx;
             if(flags&SPRITE_FLIP_X){
                src+=(TILE_WIDTH-1);
                xdiffSrc=16-dx;
             }
          }else{
             xdiffDest=(TILE_WIDTH-dx);
             if((flags&SPRITE_FLIP_X)==0){
                xdiffSrc=xdiffDest;
                src+=xdiffDest;
             }else{
                xdiffSrc=TILE_WIDTH+dx;
                src+=dx;
                src-=1;
             }
          }

          if(y==0){
             dest+=(dy*TILE_WIDTH);
             ydiff=dy;
          }else{
             src+=((8-dy)*TILE_WIDTH);
             ydiff=(8-dy);
          }

          for(y2=ydiff;y2<TILE_HEIGHT;y2++){
             for(x2=xdiffDest;x2<TILE_WIDTH;x2++){
                if(flags&SPRITE_FLIP_X){
                   px=PORTAL_SOURCE_BYTE(src); src--;
                }else{
                   px=PORTAL_SOURCE_BYTE(src); src++;
                }
                if(px!=TRANSLUCENT_COLOR){
#if MAP == 4
                   /* Recolor WHITE_PALLET bomber pixels inside the minecart to rider pid (1..3);
                      cart body/wheel colors are disjoint and pass through untouched. */
                   for(u8 c=1u;c<8u;c++){
                      if(px==pgm_read_byte(&pallet[1u+c])){
                         px=pgm_read_byte(&pallet[1u+(pid*9u)+c]);
                         break;
                      }
                   }
#endif
                   *dest=px;
                }
                dest++;
             }
             src+=xdiffSrc;
             dest+=xdiffDest;
          }
#undef PORTAL_SOURCE_BYTE
#elif MAP == 7
          /* MAP7 retains raw 8bpp flash special sprites. */
          BlitSprite(spriteNo,ramTileNo,xy,dxdy);
#else
          /* All other sprite art is packed 4bpp; this path is defensive only. */
          BlitSprite4bpp(spriteNo,ramTileNo,xy,dxdy);
#endif
       }



	void ProcessSprites(){
#ifdef MB_RESIDENT_MIDI
#ifndef MB_DISABLE_AI
        unsigned char *sprite_pixels=MbPhaseScratch();
#else
        unsigned char sprite_pixels[32];
#endif
        unsigned char cached_sprite=255;
        SetSpritesTileTable((const char *)sprite_pixels);
#endif

	
		unsigned char i,bx,by,dx,dy,bt,x,y,tx=1,ty=1,wx,wy;
		unsigned int ramPtr,ssx,ssy;
#if MAP != 9
		unsigned char tile=0;
#endif
        /* Gameplay renders a fresh compact sprite list immediately before this
           call.  Menus still use the legacy automatic VSync path, so retain the
           MAX_SPRITES scan there for compatibility with older direct slot use. */
        unsigned char sprite_end=manual_sprite_processing?spritecount:MAX_SPRITES;
        if(sprite_end>MAX_SPRITES) sprite_end=MAX_SPRITES;
#if MAP == 2 || MAP == 9 || MAP == 27
        unsigned char front=0,front_first=255,front_last=0;
        unsigned char sprite_pass=0,scan_start=0,scan_end=sprite_end;
#endif
#if MAP == 2 || MAP == 9 || MAP == 27
        unsigned char foreground_prepared_end=ram_tiles_reserved;
#endif

		/* Never let a bad reservation/limit pair make the restore table walk
		   beyond ram_tiles[].  When all dynamic tiles are consumed, later sprite
		   fragments which need a new background tile are simply clipped; fragments
		   touching an already-ramified tile may still composite normally. */
		u8 sprite_tile_limit=ram_tiles_limit;
		if(sprite_tile_limit>RAM_TILES_COUNT) sprite_tile_limit=RAM_TILES_COUNT;
		free_tile_index=ram_tiles_reserved;
		if(free_tile_index>sprite_tile_limit) free_tile_index=sprite_tile_limit;
#if MAP == 2 || MAP == 9 || MAP == 27
        foreground_gameplay_active=ForegroundGameplayActive();
#endif
#if MAP == 2
        if(foreground_gameplay_active) Map1PrepareAlignedForeground(sprite_tile_limit);
        foreground_prepared_end=free_tile_index;
#elif MAP == 9
        if(foreground_gameplay_active) Map8PrepareAlignedForeground(sprite_tile_limit);
        foreground_prepared_end=free_tile_index;
#elif MAP == 27
        if(foreground_gameplay_active) Map27PrepareAlignedForeground(sprite_tile_limit);
        foreground_prepared_end=free_tile_index;
#endif

#if MAP == 2 || MAP == 9 || MAP == 27
        for(;;){
            if(sprite_pass){
                /* Foreground stages use the same priority rule: restore the
                   keyed shell after ordinary sprites/fire, then revisit only
                   the compact airborne-bomb range so thrown bombs stay above. */
#if MAP == 2
                Map1OverlayAlignedForeground(foreground_prepared_end);
#elif MAP == 9
                Map8OverlayAlignedForeground(foreground_prepared_end);
#else
                Map27OverlayAlignedForeground(foreground_prepared_end);
#endif
                if(front_first==255)
                    break;
                scan_start=front_first;
                scan_end=(unsigned char)(front_last+1U);
            }
#endif
		for(i=
#if MAP == 2 || MAP == 9 || MAP == 27
            scan_start
#else
            0
#endif
            ;i<
#if MAP == 2 || MAP == 9 || MAP == 27
            scan_end
#else
            sprite_end
#endif
            ;i++){
			bx=sprites[i].x;
#if MAP == 2 || MAP == 9 || MAP == 27
            /* Bit 1 is direct-color for some local special sprites, but the
               foreground stages also use it on thrown bomb components as a
               front-layer marker. Restrict the split pass to bomb tiles. */
            front=0;
            if(foreground_gameplay_active)
                front=((sprites[i].flags&0b00000010) &&
                       sprites[i].tileIndex>=FIRSTBOMBSPRITE &&
                       sprites[i].tileIndex<FIRSTSPECIALSPRITE);
            if(foreground_gameplay_active){
                if(!sprite_pass && front){
                    if(front_first==255) front_first=i;
                    front_last=i;
                    continue;
                }
                if(sprite_pass && !front)
                    continue;
            }
#endif

			/* PutSprite encodes a partially visible negative Y as u8 249..255
			   (-7..-1). Treat it as one tile before row zero: overlap row 255 is
			   discarded and the second overlap lands on screen row zero. */
			if(bx<(SCREEN_TILES_H*TILE_WIDTH) &&
			   (sprites[i].y < SCREEN_TILES_V*TILE_HEIGHT || sprites[i].y>248U)){
				//get tile's screen section offsets
					ssx=sprites[i].x;
					ssy=sprites[i].y;

				tx=1;
				ty=1;

				//get the BG tiles that are overlapped by the sprite
				bx=ssx>>3;
				dx=ssx&0x7;
				if(dx>0) tx++;
	
				if(ssy>248U){
					by=255U;
					dy=ssy&0x7U;
					ty=2;
				}else{
					by=ssy/TILE_HEIGHT;
					dy=ssy%TILE_HEIGHT;
					if(dy>0) ty++;
				}

				for(y=0;y<ty;y++){
					wy=(unsigned char)(by+y);
					if(wy>=VRAM_TILES_V) continue;

					for(x=0;x<tx;x++){
						wx=bx+x;
						if(wx>=VRAM_TILES_H) continue;

						ramPtr=(wy*VRAM_TILES_H)+wx;
						/* No foreground mask unless this exact overlap copied a ROM tile.
						   Keeping the previous overlap's tile ID corrupts unrelated RAM tiles. */
#if MAP != 9
						tile=255;
#endif
                        /* Keep vram[] logical while building. Reuse a RAM tile
                           already associated with this VRAM address, otherwise
                           copy the current flash-backed background into a new
                           slot. */
                        unsigned char mapped=RamTileForAddr(ramPtr);
                        unsigned char new_ram=0;
                        if(mapped!=255){
                            bt=mapped;
#if MAP == 2 || MAP == 27
                            u8 original=ram_tiles_restore[bt].tileIndex;
                            if(original>=RAM_TILES_COUNT)
                                tile=original-RAM_TILES_COUNT;
#endif
                        }else{
                            bt=vram[ramPtr];
#if SPECIAL_OCCLUSION_START != 255
                            if(
#if MAP == 2 || MAP == 9 || MAP == 27
                               foreground_gameplay_active &&
#endif
#if MAP == 2 || MAP == 27
                               !front &&
#endif
                               bt >= SPECIAL_OCCLUSION_START+RAM_TILES_COUNT &&
                               bt <= SPECIAL_OCCLUSION_END+RAM_TILES_COUNT)
                               continue;
#endif
                            if((bt>=RAM_TILES_COUNT) && (free_tile_index<sprite_tile_limit)){
                                ram_tiles_restore[free_tile_index].addr=ramPtr;
                                ram_tiles_restore[free_tile_index].tileIndex=bt;
                                CopyTileToRam(bt,free_tile_index);
#if MAP != 9
                                tile=(unsigned char)(bt-RAM_TILES_COUNT);
#endif
                                bt=free_tile_index;
                                new_ram=1;
                            }
                        }
#if MAP == 2 || MAP == 27
                        /* Later ordinary sprites must still respect the original
                           opaque igloo identity of an already-built RAM tile. */
                        if(foreground_gameplay_active
#if MAP == 2
                           && !front
#endif
                           && tile>=SPECIAL_OCCLUSION_START &&
                              tile<=SPECIAL_OCCLUSION_END)
                            continue;
#endif

                        if(bt<RAM_TILES_COUNT){

#ifdef MB_RESIDENT_MIDI
       if(cached_sprite!=sprites[i].tileIndex){
          cached_sprite=sprites[i].tileIndex;
          MbReadSpriteTile(cached_sprite,sprite_pixels);
       }
#endif
	if((sprites[i].flags & 0b00000010)
#if MAP == 2 || MAP == 9 || MAP == 27
	   && !front
#endif
	  )
	   SlowBlitSprite(i,bt,(y<<8)+x,(dy<<8)+dx);
	else {
       BlitSprite4bpp(i,bt,(y<<8)+x,(dy<<8)+dx);
    }
#if MAP != 2 && MAP != 3 && MAP != 9 && MAP != 27
	if(tile >= SPECIAL_FOREGROUND_START && tile <= SPECIAL_FOREGROUND_END)
       MaskRamTile(bt,tile);
#endif
                            /* Publish a new slot only after its complete tile has
                               been copied and composited. An interrupt can see
                               only a coherent prefix of completed RAM tiles. */
                            if(new_ram)
                                free_tile_index++;
//	BlitSprite(i,bt,x,y,dx,dy);
						}


					}//end for X
				}//end for Y
	
			}//	if(bx<(SCREEN_TILES_H*TILE_WIDTH))		
		}
#if MAP == 2 || MAP == 9 || MAP == 27
            if(!foreground_gameplay_active || sprite_pass)
                break;
            sprite_pass=1;
        }
#endif

#if STACK_DIAG
        if(free_tile_index>vm3_diag_peak_tiles)
            vm3_diag_peak_tiles=free_tile_index;
#endif
        /* Logical VRAM was never modified here. The scanline renderer inserts
           active RAM indices immediately before display and RestoreBackground()
           removes them at the end of scanout. */

	}


	//Callback invoked by UzeboxCore.Initialize()
	void InitializeVideoMode(){

		//disable sprites
		for(int i=0;i<MAX_SPRITES;i++){
			sprites[i].x=(SCREEN_TILES_H*TILE_WIDTH);		
		}

	}

	//Callback invoked during hsync
	void VideoModeVsync(){
		ProcessFading();
		/* Gameplay normally prepares sprites in foreground time immediately after
		   Logic/Render/LevelSpecial.  Keep the legacy VSync compositor active for
		   menus and blocking GUI routines, where manual_sprite_processing is clear.
		   If foreground sprite work overruns a VSync, the flag stays set here so a
		   second ProcessSprites() can never run on top of the first one.  Gameplay
		   builds never use the intro loader's zero-line raster gate, so testing
		   render_lines_count here only spent flash in every map ROM. */
#ifndef MEGABOMBER_INTRO
		if(!manual_sprite_processing)
			ProcessSprites();
#endif
	}
