	#include <stdbool.h>
	#include <avr/io.h>
	#include <stdlib.h>
	#include <avr/pgmspace.h>
	#include <avr/interrupt.h>

#if MAP == 3 || MAP == 9
    #include "../../arena_layout.h"
#endif

#if MAP == 0
    #include "../data/graphics/map0/tileoffsets.inc"
#elif MAP == 1
    #include "../data/graphics/map1/tileoffsets.inc"
#elif MAP == 2
    #include "../data/graphics/map2/tileoffsets.inc"
#elif MAP == 3
    #include "../data/graphics/map3/tree_defs.inc"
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
    #include "../data/graphics/map20/tileoffsets.inc"
#elif MAP == 21
    #include "../data/graphics/map21/tileoffsets.inc"
#else
    #error Unsupported MAP (valid: 0..21)
#endif
#if MAP == 5
    #define LEVEL_PORTAL_RAM_BASE MAP4_PORTAL_RAM_BASE
#endif
#if MAP == 2 || MAP == 3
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
#elif MAP == 3
    extern const unsigned char TreeForegroundMask[];
    extern const signed char TreePos[];
    extern const unsigned char TreeMap[];
#endif
#if MAP == 9
    extern const char GameMaps[];
    extern const unsigned char Map8ForegroundMetaPos[];
#endif
	extern void MaskRamTile(unsigned char r, unsigned char t);
	extern unsigned char ram_tiles_reserved;
	extern unsigned char ram_tiles_limit;
	extern unsigned char tick_tracker;

	unsigned char free_tile_index;

#if MAP == 2
    /* IGLOO uses a late, tile-aligned foreground pass.  The shell itself is
       static background data.  Only a foreground cell temporarily replaced by
       bomb/fire/powerup art is ramified here; no foreground pixels are drawn
       until after the normal sprite pass.  This mirrors the old fast Mode 3
       scheme: composite sprites first, then walk ram_tiles_restore[] once and
       put the aligned foreground back over the finished RAM tile. */
    static const unsigned char Map1FgPos[10] PROGMEM={7,10,2,3,13,18,16,23,26,27};
    static unsigned char map1_foreground_active;

    static unsigned char Map1IglooActive(void){
        /* Local cell 8 of the left shell is an always-resident opaque fragment
           while the arena is active.  This cheap guard keeps the MAP1-specific
           pre/post passes completely out of menus and interstitial screens. */
        unsigned char t=vram[(8U*VRAM_TILES_H)+8U];
        return t>=(SPECIAL_OCCLUSION_START+RAM_TILES_COUNT) &&
               t<=(SPECIAL_OCCLUSION_END+RAM_TILES_COUNT);
    }

    static unsigned char Map1ForegroundTileForAddr(unsigned int addr){
        /* Fast path for dynamic gameplay tiles that replaced an aligned shell
           cell.  There are only twenty candidate addresses (ten per igloo),
           and this fallback is only needed when the restore tile itself is no
           longer in SPECIAL_FOREGROUND_START..END. */
        for(unsigned char g=0;g<2;g++){
            unsigned int base=(unsigned int)(g?11:7)*VRAM_TILES_H+(g?18:6);
            for(unsigned char f=0;f<10;f++){
                unsigned char local=pgm_read_byte(&Map1FgPos[f]);
                unsigned int a=base+(unsigned int)(local/6)*VRAM_TILES_H+(local%6);
                if(a==addr)
                    return (unsigned char)(SPECIAL_FOREGROUND_START+f);
            }
        }
        return 255;
    }

    static void Map1PrepareAlignedForeground(unsigned char tile_limit){
        /* Latch this before any sprite can ramify the opaque anchor tile.
           Re-probing VRAM in the post-pass caused the foreground mask to be
           skipped whenever a player overlapped that anchor. */
        map1_foreground_active=Map1IglooActive();
        if(!map1_foreground_active)
            return;
        for(unsigned char g=0;g<2;g++){
            unsigned char bx=g?18:6;
            unsigned char by=g?11:7;
            for(unsigned char f=0;f<10;f++){
                unsigned char local=pgm_read_byte(&Map1FgPos[f]);
                unsigned char sx=(unsigned char)(bx+(local%6));
                unsigned char sy=(unsigned char)(by+(local/6));
                unsigned int addr=(unsigned int)sy*VRAM_TILES_H+sx;
                unsigned char visual=(unsigned char)(SPECIAL_FOREGROUND_START+f);
                unsigned char bt=vram[addr];

                /* Static authored foreground needs no RAM tile unless a sprite
                   touches it later.  Dynamic gameplay art at this coordinate
                   must be ramified now so the late foreground pass can cover
                   it even when no sprite overlaps the cell. */
                if(bt==(unsigned char)(visual+RAM_TILES_COUNT) || bt<RAM_TILES_COUNT)
                    continue;
                if(free_tile_index>=tile_limit)
                    continue;
                ram_tiles_restore[free_tile_index].addr=addr;
                ram_tiles_restore[free_tile_index].tileIndex=bt;
                CopyTileToRam(bt,free_tile_index);
                vram[addr]=free_tile_index;
                free_tile_index++;
            }
        }
    }

    static void Map1OverlayAlignedForeground(void){
        /* Do not re-probe the guard tile here: ordinary sprite composition may
           already have converted it to a RAM tile in this same frame. */
        if(!map1_foreground_active)
            return;
        for(unsigned char r=0;r<free_tile_index;r++){
            unsigned char visual=255;
            unsigned char original=ram_tiles_restore[r].tileIndex;
            if(original>=RAM_TILES_COUNT){
                unsigned char t=(unsigned char)(original-RAM_TILES_COUNT);
                if(t>=SPECIAL_FOREGROUND_START && t<=SPECIAL_FOREGROUND_END)
                    visual=t;
            }
            if(visual==255)
                visual=Map1ForegroundTileForAddr(ram_tiles_restore[r].addr);
            if(visual!=255)
                MaskRamTile(r,visual);
        }
    }
#endif

#if MAP == 3
    /* TREE TOPS uses the same late aligned composition strategy as the newer
       foliage maps. Resident tree tiles need no work until a sprite touches
       them. If bomb/fire/powerup art temporarily replaces a tree tile, copy
       that background into RAM here so the tree can be keyed back over it. */
    static unsigned char Map2TreeActive(void){
        /* Two opaque root pixels from interior trees are structural and cannot
           be replaced by gameplay, making a cheap guard against menus/screens. */
        const unsigned char gi[2]={2,3};
        for(unsigned char n=0;n<2;n++){
            unsigned char g=gi[n];
            signed char bx=(signed char)pgm_read_byte(&TreePos[(g<<1)+0]);
            signed char by=(signed char)pgm_read_byte(&TreePos[(g<<1)+1]);
            signed char sx=(signed char)(bx+1), sy=(signed char)(by+7);
            if(sx<0 || sx>=VRAM_TILES_H || sy<0 || sy>=VRAM_TILES_V)
                return 0;
            unsigned char code=pgm_read_byte(&TreeMap[57]);
            unsigned char expected=(unsigned char)(TREE_TILE_START+code-4+RAM_TILES_COUNT);
            if(vram[(unsigned int)(unsigned char)sy*VRAM_TILES_H+(unsigned char)sx]!=expected)
                return 0;
        }
        return 1;
    }

    static unsigned char Map2ForegroundTileForAddr(unsigned int addr){
        signed char sy=(signed char)(addr/VRAM_TILES_H);
        signed char sx=(signed char)(addr-(unsigned int)(unsigned char)sy*VRAM_TILES_H);
        unsigned char visual=255;
        for(unsigned char g=0;g<6;g++){
            signed char bx=(signed char)pgm_read_byte(&TreePos[(g<<1)+0]);
            signed char by=(signed char)pgm_read_byte(&TreePos[(g<<1)+1]);
            signed char lx=(signed char)(sx-bx), ly=(signed char)(sy-by);
            if(lx<0 || lx>=8 || ly<0 || ly>=8)
                continue;
            unsigned char code=pgm_read_byte(&TreeMap[((unsigned char)ly<<3)+(unsigned char)lx]);
            if(code>=4)
                visual=(unsigned char)(TREE_TILE_START+code-4);
        }
        return visual;
    }

    static void Map2PrepareAlignedForeground(unsigned char tile_limit){
        if(!Map2TreeActive())
            return;
        for(unsigned char g=0;g<6;g++){
            signed char bx=(signed char)pgm_read_byte(&TreePos[(g<<1)+0]);
            signed char by=(signed char)pgm_read_byte(&TreePos[(g<<1)+1]);
            for(unsigned char pos=0;pos<64;pos++){
                unsigned char code=pgm_read_byte(&TreeMap[pos]);
                if(code<4)
                    continue;
                signed char sx=(signed char)(bx+(signed char)(pos&7));
                signed char sy=(signed char)(by+(signed char)(pos>>3));
                if(sx<ARENA_START_X || sx>ARENA_END_X+1 ||
                   sy<ARENA_START_Y || sy>ARENA_END_Y+1)
                    continue;
                unsigned char expected=(unsigned char)(TREE_TILE_START+code-4);
                unsigned int addr=(unsigned int)(unsigned char)sy*VRAM_TILES_H+(unsigned char)sx;
                unsigned char bt=vram[addr];
                if(bt==(unsigned char)(expected+RAM_TILES_COUNT) || bt<RAM_TILES_COUNT)
                    continue;
                if(free_tile_index>=tile_limit)
                    continue;
                ram_tiles_restore[free_tile_index].addr=addr;
                ram_tiles_restore[free_tile_index].tileIndex=bt;
                CopyTileToRam(bt,free_tile_index);
                vram[addr]=free_tile_index;
                free_tile_index++;
            }
        }
    }

    static void Map2OverlayAlignedForeground(void){
        if(!Map2TreeActive())
            return;
        for(unsigned char r=ram_tiles_reserved;r<free_tile_index;r++){
            unsigned char visual=255;
            unsigned char original=ram_tiles_restore[r].tileIndex;
            if(original>=RAM_TILES_COUNT){
                unsigned char t=(unsigned char)(original-RAM_TILES_COUNT);
                if(t>=TREE_TILE_START && t<=TREE_TILE_END)
                    visual=t;
            }
            if(visual==255)
                visual=Map2ForegroundTileForAddr(ram_tiles_restore[r].addr);
            if(visual!=255)
                MaskRamTile(r,visual);
        }
    }
#endif

#if MAP == 9
    /* HIDE SEEK BOOM does not use foliage sprites.  Its vegetation stays as
       resident background art and is restored as a late, tile-aligned mask
       over any RAM tile touched by gameplay sprites or temporary map art. */
    static unsigned char map8_foreground_active;

    static unsigned char Map8HideSeekActive(void){
        /* Three permanent hard-wall anchors are never replaced during play.
           Requiring all three keeps this map-specific pass out of menus and
           interstitial screens without introducing another gameplay flag. */
        const unsigned char ax[3]={4,11,1};
        const unsigned char ay[3]={1,1,3};
        for(unsigned char i=0;i<3;i++){
            unsigned char sx=(unsigned char)(ARENA_START_X+(ax[i]<<1));
            unsigned char sy=(unsigned char)(ARENA_START_Y+(ay[i]<<1));
            unsigned int addr=(unsigned int)sy*VRAM_TILES_H+sx;
            if(vram[addr]!=(unsigned char)(WALL_START+RAM_TILES_COUNT))
                return 0;
        }
        return 1;
    }

    static unsigned char Map8ForegroundTileForAddr(unsigned int addr){
        unsigned char sy=(unsigned char)(addr/VRAM_TILES_H);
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
        if(base<HSB_HARDFG_START || base>HSB_WALKFG_START)
            return 255;
        if(base!=HSB_HARDFG_START && base!=HSB_WALKFG_START)
            return 255;
        return (unsigned char)(base+(lx&1)+((ly&1)<<1));
    }

    static void Map8PrepareAlignedForeground(unsigned char tile_limit){
        map8_foreground_active=Map8HideSeekActive();
        if(!map8_foreground_active)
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
                    continue;

                ram_tiles_restore[free_tile_index].addr=addr;
                ram_tiles_restore[free_tile_index].tileIndex=bt;
                CopyTileToRam(bt,free_tile_index);
                vram[addr]=free_tile_index;
                free_tile_index++;
            }
        }
    }

    static void Map8OverlayAlignedForeground(void){
        /* Do not re-probe VRAM here: an ordinary sprite standing beside a hard
           wall can ramify one of the anchor tiles during this same pass. */
        if(!map8_foreground_active)
            return;
        for(unsigned char r=ram_tiles_reserved;r<free_tile_index;r++){
            unsigned char visual=255;
            unsigned char original=ram_tiles_restore[r].tileIndex;
            if(original>=RAM_TILES_COUNT){
                unsigned char t=(unsigned char)(original-RAM_TILES_COUNT);
                if(t>=SPECIAL_FOREGROUND_START && t<=SPECIAL_FOREGROUND_END)
                    visual=t;
            }
            if(visual==255)
                visual=Map8ForegroundTileForAddr(ram_tiles_restore[r].addr);
            if(visual!=255)
                MaskRamTile(r,visual);
        }
    }
#endif

#if MAP == 11
    /* The lit oil ring is a foreground fire layer. LevelSpecial() installs the
       ring into VRAM before this VSync sprite pass. If a sprite ramifies one of
       those fire tiles, restore the visible flame pixels once after every
       sprite has composited. This guarantees thrown bombs cannot punch through
       the ring while keeping black gaps and static/unlit oil underneath. */
    static unsigned char Map10RingSubTileAddr(unsigned int addr){
        unsigned char x=(unsigned char)(addr%VRAM_TILES_H);
        unsigned char y=(unsigned char)(addr/VRAM_TILES_H);
        if((y>=RING_T_Y && y<=RING_T_Y+1) ||
           (y>=RING_B_Y && y<=RING_B_Y+1))
            return x>=RING_L_X && x<=RING_R_X+1;
        if((x>=RING_L_X && x<=RING_L_X+1) ||
           (x>=RING_R_X && x<=RING_R_X+1))
            return y>=RING_T_Y && y<=RING_B_Y+1;
        return 0;
    }

    static void Map10MaskRingFire(unsigned char r,unsigned char t){
        unsigned int roff=(unsigned int)r<<6;
        unsigned int toff=(unsigned int)t<<6;
        /* Fire art uses BBGGGRRR black as its transparent/background color.
           Restore only visible flame pixels so the ring sits in front of a
           bomb/player without replacing the entire 8x8 cell with black. */
        for(unsigned char k=0;k<64;k++){
            unsigned char px=pgm_read_byte(&MapTiles[toff+k]);
            if(px)
                ram_tiles[roff+k]=px;
        }
    }

    static void Map10OverlayRingFire(void){
        for(unsigned char r=ram_tiles_reserved;r<free_tile_index;r++){
            unsigned char original=ram_tiles_restore[r].tileIndex;
            if(original<RAM_TILES_COUNT || !Map10RingSubTileAddr(ram_tiles_restore[r].addr))
                continue;
            unsigned char t=(unsigned char)(original-RAM_TILES_COUNT);
            if(t>=FIRE_START && t<=FIRE_END)
                Map10MaskRingFire(r,t);
        }
    }
#endif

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

extern const unsigned char GameSprites[];
#if MAP == 4 || MAP == 7
extern const unsigned char SpecialSprites[];
#endif

/* Shared game sprites are packed 4bpp and are composited by the AVR
   BlitSprite4bpp() path in videoMode3core.s. */



void SlowBlitSprite(unsigned char spriteNo,unsigned char ramTileNo,unsigned int xy,unsigned int dxdy){

#if MAP == 5
          /* Portal foreground aliases four immutable RAM tiles, so its late
             overlay cannot use flash LPM. */
          /* Direct-marked sprites in these maps are portal RAM pseudo-tiles. */
          u8 portalTile=sprites[spriteNo].tileIndex;
          const u8 *src=ram_tiles+
             (((unsigned int)(LEVEL_PORTAL_RAM_BASE+portalTile))*(8*TILE_WIDTH));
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
                   px=*src--;
                   if(px!=TRANSLUCENT_COLOR) *dest=px;
                   dest++;
                }else{
                   px=*src++;
                   if(px!=TRANSLUCENT_COLOR) *dest=px;
                   dest++;
                }
             }
             src+=xdiffSrc;
             dest+=xdiffDest;
          }
#elif MAP == 4 || MAP == 7
          /* Only MAP4/MAP7 retain raw 8bpp flash special sprites. */
          BlitSprite(spriteNo,ramTileNo,xy,dxdy);
#else
          /* All other sprite art is packed 4bpp; this path is defensive only. */
          BlitSprite4bpp(spriteNo,ramTileNo,xy,dxdy);
#endif
       }



	void ProcessSprites(){
	
		unsigned char i,bx,by,dx,dy,bt,x,y,tx=1,ty=1,wx,wy;
		unsigned int ramPtr,ssx,ssy;
		unsigned char tile=0;
#if MAP == 2 || MAP == 3
		unsigned char front;
#endif

		/* Never let a bad reservation/limit pair make the restore table walk
		   beyond ram_tiles[].  When all dynamic tiles are consumed, later sprite
		   fragments which need a new background tile are simply clipped; fragments
		   touching an already-ramified tile may still composite normally. */
		u8 sprite_tile_limit=ram_tiles_limit;
		if(sprite_tile_limit>RAM_TILES_COUNT) sprite_tile_limit=RAM_TILES_COUNT;
		free_tile_index=ram_tiles_reserved;
		if(free_tile_index>sprite_tile_limit) free_tile_index=sprite_tile_limit;
#if MAP == 2
        Map1PrepareAlignedForeground(sprite_tile_limit);
#elif MAP == 3
        Map2PrepareAlignedForeground(sprite_tile_limit);
#elif MAP == 9
        Map8PrepareAlignedForeground(sprite_tile_limit);
#endif
	
#if MAP == 2 || MAP == 3
        for(unsigned char sprite_pass=0;sprite_pass<2;sprite_pass++){
            if(sprite_pass){
#if MAP == 2
                Map1OverlayAlignedForeground();
#else
                Map2OverlayAlignedForeground();
#endif
            }
#endif
		for(i=0;i<MAX_SPRITES;i++){
			bx=sprites[i].x;
#if MAP == 2 || MAP == 3
			/* Bit 1 is direct-color for local special sprites, but DrawSpriteTile()
			   also sets it on thrown bomb components as a front-layer marker. The
			   shared bomb tile range makes the two meanings unambiguous. */
			front=((sprites[i].flags&0b00000010) &&
			       sprites[i].tileIndex>=FIRSTBOMBSPRITE &&
			       sprites[i].tileIndex<FIRSTSPECIALSPRITE);
#if MAP == 2 || MAP == 3
            /* Normal sprites are composited first.  Front-layer thrown bombs
               are deferred until after the aligned foreground post-pass. */
            if((front?1:0)!=sprite_pass)
                continue;
#endif
#endif

			if(bx<(SCREEN_TILES_H*TILE_WIDTH) && sprites[i].y < SCREEN_TILES_V*TILE_HEIGHT){
				//get tile's screen section offsets
					ssx=sprites[i].x;
					ssy=sprites[i].y;

				tx=1;
				ty=1;

				//get the BG tiles that are overlapped by the sprite
				bx=ssx>>3;
				dx=ssx&0x7;
				if(dx>0) tx++;
		
				by=ssy/TILE_HEIGHT;
				dy=ssy%TILE_HEIGHT;
				if(dy>0) ty++;			

				for(y=0;y<ty;y++){

					for(x=0;x<tx;x++){
						wy=by+y;
						wx=bx+x;

						ramPtr=(wy*VRAM_TILES_H)+wx;
						/* No foreground mask unless this exact overlap copied a ROM tile.
						   Keeping the previous overlap's tile ID corrupts unrelated RAM tiles. */
						tile=255;
						bt=vram[ramPtr];
#if SPECIAL_OCCLUSION_START != 255
                        if(
#if MAP == 2 || MAP == 3
                           !front &&
#endif
                           bt >= SPECIAL_OCCLUSION_START+RAM_TILES_COUNT && bt <= SPECIAL_OCCLUSION_END+RAM_TILES_COUNT)
                           continue;
#endif
#if MAP == 5
                        /* Portal backgrounds live in four immutable RAM slots.
                           Never composite sprites directly into those shared
                           tiles: clone a touched portal into dynamic RAM first. */
                        if(bt>=LEVEL_PORTAL_RAM_BASE && bt<RAM_TILES_COUNT &&
                           free_tile_index<sprite_tile_limit){
                            u8 srcTile=bt;
                            u8 dstTile=free_tile_index;
                            ram_tiles_restore[dstTile].addr=ramPtr;
                            ram_tiles_restore[dstTile].tileIndex=srcTile;
                            u8 *rs=ram_tiles+((u16)srcTile<<6);
                            u8 *rd=ram_tiles+((u16)dstTile<<6);
                            for(u8 k=0;k<64;k++)
                                rd[k]=rs[k];
                            vram[ramPtr]=dstTile;
                            bt=dstTile;
                            free_tile_index++;
                        }
                        else
#endif
						if( (bt>=RAM_TILES_COUNT)  && (free_tile_index < sprite_tile_limit)) 
					{
                            //if(sprites[i].flags & 0b00000010)
							  // SetSpritesTileTable(GameSprites);
                            //else
						//	   SetSpritesTileTable(GameSprites);
							//tile is mapped to flash. Copy it to next free RAM tile.
							//if no ram free ignore tile
							ram_tiles_restore[free_tile_index].addr=ramPtr;
							ram_tiles_restore[free_tile_index].tileIndex=bt;
													
							CopyTileToRam(bt,free_tile_index);

							vram[ramPtr]=free_tile_index;
							tile = bt-RAM_TILES_COUNT;//added
							bt=free_tile_index++;
						}
#if MAP == 2 || MAP == 3
						else if(bt<free_tile_index){
							/* Another sprite already ramified this same background tile.
							   Recover its ROM identity for opaque-foreground rejection;
							   MAP1 partial foreground is restored once in the late pass. */
							u8 original=ram_tiles_restore[bt].tileIndex;
							if(original>=RAM_TILES_COUNT)
								tile=original-RAM_TILES_COUNT;
						}
						/* A front-layer thrown bomb may have ramified an opaque igloo
						   tile earlier in this frame. Later ordinary sprites must still
						   respect that tile's original full occlusion. */
						if(!front && tile>=SPECIAL_OCCLUSION_START && tile<=SPECIAL_OCCLUSION_END)
							continue;
#endif
				
						if(bt<RAM_TILES_COUNT){
	
	if((sprites[i].flags & 0b00000010)
#if MAP == 2 || MAP == 3
	   && !front
#endif
	  )
	   SlowBlitSprite(i,bt,(y<<8)+x,(dy<<8)+dx);
	else
	   BlitSprite4bpp(i,bt,(y<<8)+x,(dy<<8)+dx);
#if MAP != 2 && MAP != 3 && MAP != 9
	if(tile >= SPECIAL_FOREGROUND_START && tile <= SPECIAL_FOREGROUND_END)
       MaskRamTile(bt,tile);
#endif
//	BlitSprite(i,bt,x,y,dx,dy);
						}


					}//end for X
				}//end for Y
	
			}//	if(bx<(SCREEN_TILES_H*TILE_WIDTH))		
		}
#if MAP == 2 || MAP == 3
        }
#elif MAP == 9
        /* One aligned keyed restore after every sprite has composited prevents
           foliage from consuming sprite slots and avoids full-tile occlusion. */
        Map8OverlayAlignedForeground();
#elif MAP == 11
        /* Fire on the oil ring is intentionally in front of sprite bombs. */
        Map10OverlayRingFire();
#endif

		//restore BG tiles
		RestoreBackground();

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
		if(!(tick_tracker & 1))//TICK_ENDED))
		   tick_tracker |= 2;//TICK_MISSED;
		ProcessFading();
		/* Bulk SD->SPI loads run only while the DAC is black. When the core
		   render gate is disabled there is no visible frame to composite, so
		   skip the expensive sprite pass as well. */
		if(render_lines_count)
			ProcessSprites();
	}

