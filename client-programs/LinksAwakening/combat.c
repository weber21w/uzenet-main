/* Native combat-room proof: SPI graphics/music, collision and representative AI. */
#include "default/combat/options.h"
#include <uzebox.h>
#include <avr/pgmspace.h>
#include <spiram.h>
#include <petitfatfs/pff.h>
#include <petitfatfs/diskio.h>
#include <string.h>
#include <stdlib.h>
#include <keyboard.h>
#include "audio.h"
#include "stream.h"
#include "registers.h"
#include "default/combat/assets.h"
#include "default/combat/intro.h"
#include "default/combat/opening.h"
#include "default/combat/dungeons.h"
#include "default/combat/audio.h"
#include "default/combat/parts.h"
#include "default/combat/cukeman.h"
#include "default/combat/objects.h"
#if CHAIN_IMAGE == 4
#include "default/hideout/assets.h"
#endif
#if CHAIN_IMAGE == 5
#include "default/bowwow/assets.h"
#include "default/forest/assets.h"
#endif
#if CHAIN_IMAGE == 6
#include "default/bottle/assets.h"
#endif
#include "cache.h"
#define WORLD_GAME (CHAIN_IMAGE == 1 || CHAIN_IMAGE == 5 || CHAIN_IMAGE == 6)
#if CHAIN_IMAGE == 5
#define FOREST_CAVE (interior==240+FOREST_MAP)
#else
#define FOREST_CAVE 0
#endif
#define CHAIN_ROOT 0x0f00u
#define FRAMEBUFFER 0x2000
#define MUSIC_BASE 0x5800
#define MUSIC_PREFIX 0xf4c0U
#if OPENING_BYTES > MUSIC_BASE || INTRO_BYTES > MUSIC_BASE || ASSET_ASSET_BYTES > MUSIC_BASE
#error Scene assets overlap the two SPI music slots
#endif
volatile u8 live_enabled,live_busy,live_missed,live_error,live_count,live_peak;
volatile u16 live_frames,live_updates;
volatile u8 combat_pause,combat_stress,attack,invincible,rupees,blocked,anim_phase;
volatile u16 hits,kills,damage,animation_updates;
typedef struct {u8 x,y,dir,hp,stun,frame;} Actor;
Actor actors[7];
#if CHAIN_IMAGE == 5
static Actor bow_actor;
static u8 bow_room=255,bow_ink;
#endif
#ifdef BOSS_ARENA
extern volatile u8 boss_scene;
#endif
#if WORLD_GAME
static u8 world_jump_move;
#endif
#if CHAIN_IMAGE == 2
static u8 tail_side_view,tail_jump_move,tail_bar_active,tail_bar_col,tail_bar_width,tail_bar_frame;
#endif
u8 attributes[360],pixels[CAPACITY][32],sprite[128];
u16 cells[CAPACITY];
extern u8 live_palette[128];
static FATFS fs;
static u8 physics[80],previous_count,hud_health;
static u16 cached_graphic;
static u16 previous_buttons;
#if COMBAT_DIAGNOSTIC
static u8 hud_dirty,reset_pending,hud_rupees;
static u16 game_tick;
#endif
static u32 source_clock,apu_clock;
/* 0 title, 1 player select, 2 name entry, 3 combat test, 4 opening. */
volatile u8 screen,selection,name_cursor,name_length,created;
volatile u8 save_error;
volatile u8 title_mode; /* 0 local, 1/2 cable endpoint, 3 UzeNet; deferred until play */
volatile u8 exploration;
volatile u8 interior;
volatile u16 live_origin=FRAMEBUFFER;
volatile u8 live_stride=80,scroll_state,scroll_step;
u8 names[3][5];
#include "link.h"
#include "controls.h"
#include "chat.h"
static u32 music_bytes,music_start,music_prefetch,music_loop;
static u16 music_end;
static u16 music_cache_base,music_capacity,music_read,music_write,music_cached;
volatile u8 music_track;
volatile u8 music_request; /* one pending main-loop event; never performs I/O in an ISR */
static u8 music_resume;
volatile u16 music_sd_reads;
static u8 music_buffer[128];
static volatile u8 music_head,music_tail,music_running,music_sfx_due;
volatile u16 music_underruns,music_vsyncs;
#include "sfx.h"
#ifndef BOSS_ARENA
#if CUKE_BASE+CUKE_BYTES>0x1000 || SFX_BANK!=0 || SFX_BASE<MUSIC_PREFIX+32UL || SFX_BASE+SFX_BYTES>0x10000UL || 0xf000UL+98*12>MUSIC_PREFIX
#error SPI fairy/effect storage overlaps dungeon or music storage
#endif
#endif
static void Music(void);
static void MusicService(u8 force);
static u8 VisibleOpen(const char *name,u8 music);
#if defined(BOSS_ARENA) && CHAIN_IMAGE != 3
#define SeekAsset(offset) (pf_lseek(offset)==FR_OK)
#else
static u8 SeekAsset(u16 offset);
#endif
static void ScrollWait(u8 music);
extern void BlitRows(const u8*,u8*,u8,u8,u8,u8,u8,u8);
extern void BlitBossRows(const u8*,u8*,u8,u8,u8,u8,u8,u8);
extern void ReadPacked(u8,u16,void*,const u8*);
extern void ReadPackedTile(u8,u16,void*,const u8*);
extern void ReadPackedRows(u8,u16,void*,const u8*,u8);
extern void FlushRun(u16,const u8*,u8,u8);
extern void FlushRows(u16,const u8*,u8);
static u8 ReadMusic(u32 address,void *dst,u16 count){
    if(address>music_bytes || count>music_bytes-address)return 0;
    if(music_running!=1){if(address+count>32)return 0;SpiRamReadInto(0,MUSIC_PREFIX+(u16)address,dst,count);return 1;}
    if(count>((music_head-music_tail)&127))return 0;
    u8 tail=music_tail,n=128-tail;if(n>count)n=count;
    memcpy(dst,music_buffer+tail,n);
    if(count>n)memcpy((u8*)dst+n,music_buffer,count-n);
    music_tail=(tail+count)&127;return 1;
}
/* One transfer path for boot assets, visible transitions and indexed rooms.
   The tile cache is idle during each transfer; visible loads yield per chunk. */
static u8 TransferFile(u8 bank,u16 base,u16 size,u8 visible,u8 music){
    UINT got;
    for(u16 at=0;at<size;){
        u16 n=size-at>sizeof(pixels)?sizeof(pixels):size-at;
        if(pf_read(pixels,n,&got)!=FR_OK || got!=n)return 0;
        SpiRamWriteFrom(bank,base+at,pixels,n);at+=n;
        if(visible)ScrollWait(music);else Music();
    }
    return 1;
}
static u8 LoadFileRam(const char *name,u8 bank,u16 base,u16 size){
    /* Streamed records may follow the resident prefix. */
    if(!VisibleOpen(name,1) || fs.fsize<size)return 0;
    return TransferFile(bank,base,size,0,1);
}
static u8 LoadFile(const char *name,u8 bank,u16 base,u16 size){
    strcpy_P((char*)sprite+96,name);
    return LoadFileRam((char*)sprite+96,bank,base,size);
}
#if CHAIN_IMAGE == 4
extern volatile u8 world_room;
#endif
#ifdef BOSS_ARENA
extern void Fetch(u8 slot,u16 cell);
#else
static void Fetch(u8 slot,u16 cell){
#if CHAIN_IMAGE == 4
    if(cell<320 && !(attributes[cell]&64)){
        u8 tile=pgm_read_byte(hideout_bg_tiles+(u16)world_room*320+cell);
        u8 palette=pgm_read_byte(hideout_bg_palettes+pgm_read_word(hideout_bg_offsets+world_room)+tile);
        u16 source=pgm_read_word(hideout_bg_bases+world_room)+(u16)tile*16;
        ReadPackedTile(0,source,pixels[slot],hideout_bg_expand[palette]);return;
    }
#endif
#if CHAIN_IMAGE == 2
    if(tail_bar_active){
        /* Cells are below 360. Reducing by 240 keeps this exact reciprocal
           multiply inside 16 bits and avoids the software divide by 20. */
        u8 lower=cell>=240?cell-240:cell;
        u8 row=((u16)lower*205)>>12;
        u8 column=lower-row*20;
        if(cell>=240)row+=12;
        if(row>=2 && row<14 && column>=tail_bar_col && column<tail_bar_col+tail_bar_width){
            u16 source=TAIL_BAR_BASE+(u16)tail_bar_frame*192+(row&1)*96+(column-tail_bar_col)*32;
            SpiRamReadInto(1,source,pixels[slot],32);
            return;
        }
    }
#endif
#if COMBAT_DIAGNOSTIC
    u8 index=screen!=4 && cell<320?pgm_read_byte(animated_index+cell):255;
    u16 address=index==255?cell*32:ASSET_ANIM_DATA+((u16)anim_phase*ASSET_ANIM_COUNT+index)*32;
    SpiRamReadInto(0,address,pixels[slot],32);
#else
    SpiRamReadInto(0,cell*32,pixels[slot],32);
#endif
}
#endif
#ifdef BOSS_ARENA
extern u8 Cache(u16 cell);
#else
#if CHAIN_IMAGE == 4 || CHAIN_IMAGE == 5 || CHAIN_IMAGE == 6
static u8 CacheMiss(u16 cell){
    u8 slot=live_count;
#else
static u8 Cache(u16 cell){
    u8 slot=vram[cell];
    if(slot!=255){slot&=127;vram[cell]=slot;return slot;}
    slot=live_count;
#endif
    if(slot==CAPACITY){
        /* A restored old footprint is clean BG, not a current sprite.
           Commit it early and recycle its slot rather than overflowing on
           the union of consecutive footprints. */
        for(slot=0;slot<CAPACITY;++slot)if(vram[cells[slot]]&128)break;
        if(slot==CAPACITY){live_error=5;return 255;}
        u16 old=cells[slot],at=FRAMEBUFFER+(old/20)*640+(old%20)*4;
        FlushRows(at,vram+old,1);
        vram[old]=255;
    }else ++live_count;
    cells[slot]=cell;vram[cell]=slot;Fetch(slot,cell);return slot;
}
#if CHAIN_IMAGE == 4 || CHAIN_IMAGE == 5 || CHAIN_IMAGE == 6
static inline __attribute__((always_inline)) u8 Cache(u16 cell){
    u8 slot=vram[cell];
    if(slot>=253)return CacheMiss(cell);
    slot&=127;vram[cell]=slot;return slot;
}
#endif
#endif
#if CHAIN_IMAGE == 4
extern volatile u8 world_room;
static void HideoutFetch(const u8 *meta,u16 source,u8 row,u8 height){
    if(source&0x8000){SpiRamReadInto(0,(source&0x7fff)+(u16)row*8,sprite+(u16)row*8,(u16)height*8);return;}
    u8 palette=pgm_read_byte(meta+20);
    ReadPackedRows(0,source+(u16)row*4,sprite+(u16)row*8,hideout_expand[palette],height);
}
#endif
#if CHAIN_IMAGE == 6
extern volatile u8 world_room;
#endif
static void Draw(u8 sx,u8 sy,u8 graphic){
    /* 128..159 remain remote Link poses. 160..255 name native frames
       128..223; their cache tags must not alias the flat/partition bit. */
#if CHAIN_IMAGE == 4
    u8 hideout=graphic>=192;
    const u8 *hide_meta=hideout_meta+pgm_read_word(hideout_meta_offsets+world_room);
    if(hideout){graphic-=192;hide_meta+=(u16)graphic*28;}
#endif
#if CHAIN_IMAGE == 5
    u8 companion=graphic>=192 && !interior,companion_frame=graphic-192;
#endif
    u8 remote=graphic>=128 && graphic<160;
    if(remote)graphic&=31;else if(graphic>=160)graphic-=32;
    if(screen!=4 && graphic>=8 && graphic<14)graphic+=95;
    else if(screen==4 && interior>=240 && graphic>=67 && graphic<=68)graphic+=42;
    u8 bank=graphic>=POWDER_FIRST;
    u16 record=bank?POWDER_BASE+(u16)(graphic-POWDER_FIRST)*150:PARTS_BASE+(u16)graphic*150;
#ifdef BOSS_ARENA
    if(graphic>=152)record=graphic>=188?BOSS_FALL_ATLAS+(u16)(graphic-188)*150:BOSS_ATLAS+(u16)(graphic-152)*150;
#else
    if(graphic>=CUKE_FIRST)record=CUKE_BASE+(u16)(graphic-CUKE_FIRST)*150;
    if(graphic>=FAIRY_FIRST)record=FAIRY_BASE+(u16)(graphic-FAIRY_FIRST)*150;
    if(graphic>=OWL_FIRST)record=OWL_BASE+(u16)(graphic-OWL_FIRST)*150;
#endif
#if CHAIN_IMAGE == 2
    if(graphic>=192 && graphic<=223){
        bank=0;
        if(graphic<200)record=TAIL_CARD_ATLAS+(u16)(graphic-192)*150;
        else if(graphic==200)record=TAIL_OWL_ATLAS;
        else if(graphic<203)record=TAIL_HARDHAT_ATLAS+(u16)(graphic-201)*150;
        else if(graphic<209)record=TAIL_CARD_ATLAS+(u16)(graphic-(graphic<207?203:207))*150;
        else if(graphic<221)record=TAIL_CARD_ATLAS+(u16)(graphic-209)*150;
        else record=TAIL_PORTAL_ATLAS+(u16)(graphic==222)*150;
    }
#endif
#if CHAIN_IMAGE == 6
    if(interior==241 && graphic>=192){bank=0;record=BOTTLE_SPARK_ATLAS+(u16)(graphic-192)*150;
        if(world_room==BOTTLE_SPIKED_ROOM)record=BOTTLE_SPIKED_ATLAS+(u16)(graphic-192)*150;
        if(world_room==BOTTLE_BUTTON_ROOM)record=BOTTLE_BUTTON_ATLAS+(u16)(graphic-192)*150;
        if(world_room==BOTTLE_SOUTH_ROOM){u8 index=graphic-192;record=index<BOTTLE_SOUTH_FIRST?BOTTLE_SOUTH_ATLAS+(u16)index*150:BOTTLE_SOUTH_EXTRA+(u16)(index-BOTTLE_SOUTH_FIRST)*150;}
    }
#endif
#if CHAIN_IMAGE == 4
    if(hideout){bank=0;record=HIDEOUT_ATLAS+(u16)graphic*28;}
#endif
#ifdef BOSS_ARENA
    const u8 *meta=arena_meta[graphic<29?graphic:graphic<95?graphic-40:graphic-97];
    u8 flat=!(pgm_read_byte(meta+4+(sy&7))&(1<<(sx&7))),stride=flat?8:4;
#else
    u8 mask;
#if CHAIN_IMAGE == 4
    if(hideout)mask=pgm_read_byte(hide_meta+4+(sy&7));else
#endif
#if CHAIN_IMAGE == 5
    if(companion)mask=0;else
#endif
    mask=SpiRamReadU8(bank,record+4+(sy&7));
    u8 flat=!(mask&(1<<(sx&7))),stride=flat?8:4;
#endif
#if CHAIN_IMAGE == 2 || CHAIN_IMAGE == 4 || CHAIN_IMAGE == 5 || CHAIN_IMAGE == 6
    u32 flat_info=0;
    if(flat){
#if CHAIN_IMAGE == 4
        if(hideout)flat_info=pgm_read_dword(hide_meta);else
#endif
#if CHAIN_IMAGE == 5
        if(companion)flat_info=pgm_read_dword(bow_bounds+companion_frame);else
#endif
        flat_info=SpiRamReadU32(bank,record);
    }
#endif
    u16 tag=graphic|(flat?256:0)
#if CHAIN_IMAGE == 4
        |(hideout?512:0)
#endif
#if CHAIN_IMAGE == 5
        |(companion?512:0)
#endif
        ;
    if(tag!=cached_graphic){
#ifdef BOSS_ARENA
        u16 art=flat?pgm_read_word(meta+20):record+20;
#else
        u16 art;
#if CHAIN_IMAGE == 4
        if(hideout)art=pgm_read_word(hide_meta+(flat?26:24));else
#endif
#if CHAIN_IMAGE == 5
        if(companion){bank=0;art=BOW_BASE+(u16)companion_frame*64;}else
#endif
        art=flat?SpiRamReadU16(bank,record+148):record+20;
#endif
#ifdef BOSS_ARENA
        const u8 *expand=graphic>=152?(graphic>=188 && graphic!=191 && graphic!=193?link_expand:boss_expand):graphic<29 || (graphic<93 && (graphic&1))?link_expand:blade_expand;
        if(flat){
            u8 row=pgm_read_byte(meta+1),height=pgm_read_byte(meta+3);
            if(!height)return;
            if(row>=16 || height>16-row){live_error=9;return;}
            ReadPackedRows(bank,art+(u16)row*4,sprite+(u16)row*8,expand,height);
        }else ReadPacked(bank,art,sprite,expand);
#else
#if CHAIN_IMAGE == 5
        if(companion)ReadPackedRows(0,art+(u16)(u8)(flat_info>>8)*4,sprite+(u16)(u8)(flat_info>>8)*8,bow_expand[bow_ink],flat_info>>24);else
#endif
#if CHAIN_IMAGE == 4
        if(hideout)HideoutFetch(hide_meta,art,flat?flat_info>>8:0,flat?flat_info>>24:16);else
#endif
#if CHAIN_IMAGE == 2 || CHAIN_IMAGE == 4 || CHAIN_IMAGE == 5 || CHAIN_IMAGE == 6
        if(flat){
            u8 row=(flat_info>>8),height=flat_info>>24;
            if(row>=16 || height>16-row){live_error=9;return;}
            SpiRamReadInto(bank,art+(u16)row*8,sprite+(u16)row*8,(u16)height*8);
        }else
#endif
        SpiRamReadInto(bank,art,sprite,128);
#endif
        cached_graphic=tag;
    }
    u16 next_part=0;
    for(u8 q=0;q<(flat?1:4);++q){
    u32 info;
#ifdef BOSS_ARENA
    if(flat)info=pgm_read_dword(meta);
    else if(q&1)info=next_part;
    else{info=pgm_read_dword(meta+12+q*2);next_part=info>>16;}
#else
    if(flat){
#if CHAIN_IMAGE == 2 || CHAIN_IMAGE == 4 || CHAIN_IMAGE == 5 || CHAIN_IMAGE == 6
        info=flat_info;
#else
#if CHAIN_IMAGE == 4
        if(hideout)info=pgm_read_dword(hide_meta);else
#endif
        info=SpiRamReadU32(bank,record);
#endif
    }
    else if(q&1)info=next_part;
    else{
#if CHAIN_IMAGE == 4
        if(hideout)info=pgm_read_dword(hide_meta+12+q*2);else
#endif
        info=SpiRamReadU32(bank,record+12+q*2);next_part=info>>16;
    }
    #endif
    u8 bx=info,by=info>>8,w=flat?info>>16:bx>>4,h=flat?info>>24:by>>4;if(!w || !h)continue;
    u8 x0,y0,px,py;
    if(flat){x0=sx+bx;y0=sy+by;px=bx;py=by;}
    else{x0=sx+(q&1)*8+(bx&15);y0=sy+(q>>1)*8+(by&15);px=q&1?8-w:0;py=q&2?8-h:0;}
#if WORLD_GAME
    /* A ledge can reveal Link through the top edge of the lower room. */
    if(y0>=240){u8 skip=-y0;if(skip>=h)continue;py+=skip;h-=skip;y0=0;}
#endif
#if CHAIN_IMAGE == 6
    if(x0>=240){u8 skip=-x0;if(skip>=w)continue;px+=skip;w-=skip;x0=0;}
    if(x0>=160 || y0>=128)continue;
    if(w>160-x0)w=160-x0;if(h>128-y0)h=128-y0;
#endif
    /* Walk destination spans directly. Each sprite piece is already bounded;
       avoid recomputing four clipped edges and the cell multiply per span. */
    u16 rowcell=(u16)(y0>>3)*20+(x0>>3);
    u8 dy=y0&7,remaining=h;
    const u8 *row=sprite+q*32+py*stride;
    while(remaining){
        u8 rows=8-dy;if(rows>remaining)rows=remaining;
        u8 dx=x0&7,start=px,width=w;u16 cell=rowcell;
        while(width){
            u8 count=8-dx;if(count>width)count=width;
            u8 slot=Cache(cell);if(slot==255)return;
            u8 flags=(attributes[cell]&128)|(remote?64:0);
            u8 *dst=pixels[slot]+dy*4;
#if defined(BOSS_ARENA) || CHAIN_IMAGE == 2 || CHAIN_IMAGE == 4 || CHAIN_IMAGE == 5 || CHAIN_IMAGE == 6
            if(!flags)BlitBossRows(row,dst,start,dx,count,flags,rows,stride);
            else
#endif
            BlitRows(row,dst,start,dx,count,flags,rows,stride);
            start+=count;width-=count;dx=0;++cell;
        }
        remaining-=rows;row+=rows*stride;dy=0;rowcell+=20;
    }
    }
}
/* Cosmetic effects yield cache space to gameplay sprites and restoration. */
static void DrawEffect(u8 x,u8 y,u8 graphic){
    if(live_count>40)return;
    /* The atlas already stores these bounds. Keep one copy in SPI RAM. */
    u32 b=SpiRamReadU32(0,PARTS_BASE+(u16)graphic*150);
    x+=(u8)b;y+=(u8)(b>>8);u8 needed=0;
    for(u8 ty=y/8;ty<=(y+(u8)(b>>24)-1)/8;++ty)
        for(u8 tx=x/8;tx<=(x+(u8)(b>>16)-1)/8;++tx)
            if(vram[(u16)ty*20+tx]==255)++needed;
    if(live_count+needed<=40)Draw(x-(u8)b,y-(u8)(b>>8),graphic);
}
static void Flush(void){
#if CHAIN_IMAGE == 4 || CHAIN_IMAGE == 5 || CHAIN_IMAGE == 6
    u8 *map=vram;u16 address=FRAMEBUFFER;
    for(u8 row=0;row<18;++row,map+=20,address+=640){
        u8 *at=map,*end=map+20;
        while(at<end){
            while(at<end && *at>=253)++at;
            if(at==end)break;
            u8 *first=at;
            while(at<end && *at<253)++at;
            FlushRows(address+(first-map)*4,first,at-first);
        }
    }
#else
    for(u8 ty=0;ty<18;++ty){
        u16 base=(u16)ty*20;
#ifdef BOSS_ARENA
        u8 bounds=arena_bounds[ty],end=(bounds&15)*2;
        for(u8 x=(bounds>>4)*2;x<end;){
#else
        for(u8 x=0;x<20;){
#endif
#ifdef BOSS_ARENA
            if(vram[base+x]>=253){++x;continue;}
            u8 first=x;while(x<end && vram[base+x]<253)++x;
#else
#if CHAIN_IMAGE == 4
            if(vram[base+x]>=253){++x;continue;}
            u8 first=x;while(x<20 && vram[base+x]<253)++x;
#else
            if(vram[base+x]==255){++x;continue;}
            u8 first=x;while(x<20 && vram[base+x]!=255)++x;
#endif
#endif
            FlushRows(FRAMEBUFFER+(u16)ty*640+first*4,vram+base+first,x-first);
        }
    }
#endif
}
#if CHAIN_IMAGE == 4 || CHAIN_IMAGE == 5 || CHAIN_IMAGE == 6
/* Alternate 253/254 tags for old and current committed sprites, so
   restoration needs no separate list or full-directory tag rewrite. */
static void HideoutFlushBatch(u8 tag){
    Flush();
    for(u8 i=0;i<live_count;++i)vram[cells[i]]=tag;
    live_count=0;
}
static u8 hideout_epoch=254;
static void HideoutFinish(void){
    previous_count=live_count;
    HideoutFlushBatch(hideout_epoch);
    asm volatile(".global hideout_new_committed\nhideout_new_committed:" ::: "memory");
    u8 old=hideout_epoch^3;
    for(u16 cell=0;cell<320;++cell)if(vram[cell]==old){
        Cache(cell);
        if(live_count==CAPACITY)HideoutFlushBatch(255);
    }
    HideoutFlushBatch(255);
    asm volatile(".global hideout_restored\nhideout_restored:" ::: "memory");
    hideout_epoch^=3;
}
#endif
static void UpdateTile(u16 cell,u16 source){
#if CHAIN_IMAGE == 4
    attributes[cell]|=64; /* Door patches use the updated raw BG copy. */
#endif
    u8 slot=Cache(cell);if(slot==255)return;
    SpiRamReadInto(0,source,pixels[slot],32);SpiRamWriteFrom(0,cell*32,pixels[slot],32);
    /* Keep an in-progress patch resident until its whole row is committed.
       A later patch tile must not recycle this slot before FlushRows. */
    vram[cell]=slot;
}
#if COMBAT_DIAGNOSTIC
static void Animate(void){
    if(combat_pause || (game_tick&15))return;
    /* Sprite/restoration cells already fetched this phase. Uncovered water
       tiles need no resident sprite-cache slot after the composited flush. */
    for(u8 i=0;i<ASSET_ANIM_COUNT;++i){
        u16 cell=SpiRamReadU16(0,ASSET_ANIM_CELLS+i*2);
        if(vram[cell]!=255)continue;
        Fetch(0,cell);u8 slot=0;
        u16 address=FRAMEBUFFER+(cell/20)*640+(cell%20)*4;
        for(u8 y=0;y<8;++y)FlushRun(address+(u16)y*80,&slot,1,y*4);
    }
    ++animation_updates;
}
static void Hud(void){
    if(!hud_dirty)return;
    for(u8 i=0;i<3;++i){
        u8 type=actors[0].hp>=i*2+2?0:actors[0].hp==i*2+1?1:2;
        u8 old=hud_health>=i*2+2?0:hud_health==i*2+1?1:2;
        if(type!=old || hud_health==255)UpdateTile(333+i,ASSET_HEARTS+type*32);
    }
    if(rupees/100!=hud_rupees/100)UpdateTile(350,ASSET_DIGITS+(rupees/100)*32);
    if((rupees/10)%10!=(hud_rupees/10)%10)UpdateTile(351,ASSET_DIGITS+((rupees/10)%10)*32);
    if(rupees%10!=hud_rupees%10)UpdateTile(352,ASSET_DIGITS+(rupees%10)*32);
    hud_health=actors[0].hp;hud_rupees=rupees;hud_dirty=0;
}
#endif
static u8 Walkable(u8 x,u8 y){
    u8 f=physics[(y>>4)*10+(x>>4)];
#if WORLD_GAME
    if(world_jump_move && (f==0x50 || f==7 || (f==0x52 && world_jump_move==1)))return 1;
#endif
#if CHAIN_IMAGE == 3
    /* The boss room handles ground contact and falling after movement. */
    if(f==0x51)return 1;
#endif
#if CHAIN_IMAGE == 2
    if((tail_side_view && f==0xb1) || (tail_jump_move && f==0x50))return 1;
#endif
#if CHAIN_IMAGE == 2 || CHAIN_IMAGE == 4 || CHAIN_IMAGE == 5 || CHAIN_IMAGE == 6
    /* Match the native doorway clearance for both orientations. The player
       footprint uses the full stair approach instead of Game Boy quadrants. */
    if(interior>=240){
        if(f==0x7e || f==0x7f)return 1;
        if(f>=0x80 && f<0x8e){
            u8 quadrant=((y&8)>>2)|((x&8)>>3);
            return !(pgm_read_byte(dungeon_fine_collision+f-0x80)&(1<<quadrant));
        }
    }
#endif
    return f==0 || f==5 || f==6 || f==9 || (screen==4 && (f==2 || f==3 || f==10 || (interior && (f==8 || f==0x7c || f==0x7d))));}
static u8 CanStand(s16 x,s16 y){
    if(exploration && screen==4 && (!interior || interior>=240))return x>=0 && x<=144 && y>=0 && y<=112;
    return x>=0 && x<=144 && y>=0 && y<=112 && Walkable(x+3,y+8) && Walkable(x+12,y+8) && Walkable(x+3,y+15) && Walkable(x+12,y+15);
}
static void HurtTerrain(s16 x,s16 y);
static u8 Move(Actor *a,s8 dx,s8 dy){
    s16 x=(s16)a->x+dx,y=(s16)a->y+dy;
    if(CanStand(x,y)){a->x+=dx;a->y+=dy;return 1;}
    if(a==actors && screen==4)HurtTerrain(x,y);
    return 0;
}
static s8 Dx(u8 d){return d==2?-1:d==3?1:0;}
static s8 Dy(u8 d){return d==0?1:d==1?-1:0;}
static u8 Near(u8 ax,u8 ay,u8 bx,u8 by,u8 distance){return abs((s16)ax-bx)<distance && abs((s16)ay-by)<distance;}
static void Sword(u8 *x,u8 *y){
    s16 sx=actors[0].x+Dx(actors[0].dir)*12,sy=actors[0].y+Dy(actors[0].dir)*12;
    *x=sx<0?0:sx>144?144:sx;*y=sy<0?0:sy>112?112:sy;
}
#if COMBAT_DIAGNOSTIC
static void Reset(void){
    static const u8 spawn[10] PROGMEM={104,80,80,32,96,56,120,96,16,48};
    for(u8 i=0;i<5;++i){actors[i]=(Actor){pgm_read_byte(spawn+i*2),pgm_read_byte(spawn+i*2+1),i&3,i?2:6,0,0};}
    attack=invincible=rupees=0;hud_dirty=1;reset_pending=1;hud_health=hud_rupees=255;
}
static void Game(u16 keys){
    u16 pressed=keys&~previous_buttons;previous_buttons=keys;
    if(pressed&BTN_START)Reset();
    if(combat_pause)return;
    ++game_tick;blocked=0;
    if(invincible)--invincible;
    if(attack)--attack;
    Actor *link=actors;
    if(link->hp){
        if((pressed&BTN_B) && !attack){attack=14;Sfx(SFX_SWORD);}
        if(!attack){
            s8 dx=((keys&BTN_RIGHT)!=0)-((keys&BTN_LEFT)!=0),dy=((keys&BTN_DOWN)!=0)-((keys&BTN_UP)!=0);
            if(dx){link->dir=dx>0?3:2;if(!Move(link,dx,0))blocked=1;}
            if(dy){link->dir=dy>0?0:1;if(!Move(link,0,dy))blocked=1;}
            link->frame=(dx||dy)?((game_tick>>3)&1):0;
        }
    }
    u8 sword_x,sword_y;Sword(&sword_x,&sword_y);
    for(u8 i=1;i<5;++i){
        Actor *e=actors+i;if(!e->hp)continue;
        if(e->stun){--e->stun;continue;}
        if(!(game_tick&1)){
            if((game_tick+i*7)%64==0)e->dir=((game_tick>>6)+i)&3;
            if(!Move(e,Dx(e->dir),Dy(e->dir)))e->dir=(e->dir+1)&3;
        }
        e->frame=(game_tick>>3)&1;
        if(attack && Near(sword_x,sword_y,e->x,e->y,13)){
            e->stun=18;hits++;Sfx(SFX_HIT);if(!combat_stress && !--e->hp){kills++;rupees++;hud_dirty=1;}
        }else if(!combat_stress && link->hp && !invincible && Near(link->x,link->y,e->x,e->y,11)){
            invincible=60;damage++;Sfx(SFX_HURT);if(!combat_stress){--link->hp;hud_dirty=1;}
        }
    }
}
#endif
#ifdef BOSS_ARENA
static u16 ArenaMusicBase(void){
    return music_track==0x19?0xc000U:music_track==0x25?0x7800U:music_track==0x18?0x8800U:music_track==0x1b?0x9200U:music_track==0x20?0xa000U:0xdb00U;
}
#endif
static void Music(void){
    u8 busy=live_busy;live_busy=1;
    /* Single producer; publish only bytes whose SPI read has completed.
       Vsync consumes SRAM only and can interrupt either SD or SPI safely.
       Allow both a ring wrap and a song loop within a complete refill. */
    for(u8 i=0;music_bytes && i<5;++i){
        u8 head=music_head,n=(music_tail-head-1)&127;if(!n)break;
        if(n>64)n=64;if(n>128-head)n=128-head;
#ifdef BOSS_ARENA
        if(music_read==music_bytes)music_read=music_loop;
        if(n>music_bytes-music_read)n=music_bytes-music_read;
        SpiRamReadInto(1,ArenaMusicBase()+music_read,music_buffer+head,n);
        music_read+=n;music_head=(head+n)&127;
#else
        if(n>music_cached)n=music_cached;if(!n)break;
        if(n>music_capacity-music_read)n=music_capacity-music_read;
        SpiRamReadInto(0,music_cache_base+music_read,music_buffer+head,n);
        music_read+=n;if(music_read==music_capacity)music_read=0;
        music_cached-=n;music_head=(head+n)&127;
#endif
    }
    if(music_sfx_due){music_sfx_due=0;SfxFrame();}
    live_busy=busy;
}
#if LA_FIXED_VSYNC
void MusicVsync(void){
#else
static void MusicVsync(void){
#endif
#if CHAIN_IMAGE != 3 && CHAIN_IMAGE != 4 && CHAIN_IMAGE != 5
    ChatPoll();
#endif
    if(music_running==2)return; /* atomic track commit/reset, never SD I/O */
    if(music_running){
    ++music_vsyncs;
    source_clock+=59727501UL;
    if(source_clock>=60054682UL){
        source_clock-=60054682UL;
        u8 available=(music_head-music_tail)&127;
        if(available && available>=1+(u16)music_buffer[music_tail]*2){
            if(!GbStreamFrame())live_error=7;
        }else ++music_underruns;
        music_sfx_due=1;
    }
    }else music_sfx_due=1;
    apu_clock+=244142080UL;
    while(apu_clock>=28636360UL){apu_clock-=28636360UL;GbRegistersTick512();}
    SfxCommit();
}
/* Yield only with both SPI devices deselected. The displayed framebuffer is
   immutable while SD sectors are staged through the unused tile cache. */
static void ScrollWait(u8 music){
    u8 busy=live_busy;
#if CHAIN_IMAGE != 3 && CHAIN_IMAGE != 4 && CHAIN_IMAGE != 5
    LinkFrame();
#endif
    (void)music;Music();
    live_busy=0;ClearVsyncFlag();WaitVsync(1);live_busy=busy;
    if(music_bytes && music_cached<1024){
        MusicService(1);Music();
        live_busy=0;ClearVsyncFlag();WaitVsync(1);live_busy=busy;
    }
}
static u32 DiskWord(const u8 *p){return (u32)p[0]|(u32)p[1]<<8|(u32)p[2]<<16|(u32)p[3]<<24;}
static u32 ClusterSector(u32 cluster){return fs.database+(cluster-2)*fs.csize;}
/* FAT16 and FAT32 share the same chain walk for all indexed assets. */
static u32 NextCluster(u32 cluster){
    if(fs.fs_type==3){
        if(disk_readp(pixels[0],fs.fatbase+(cluster>>7),((u8)cluster&127)*4,4)!=RES_OK)return 0;
        cluster=DiskWord(pixels[0])&0x0fffffff;
    }else{
        if(disk_readp(pixels[0],fs.fatbase+(cluster>>8),(u16)(u8)cluster*2,2)!=RES_OK)return 0;
        cluster=(u16)pixels[0][0]|(u16)pixels[0][1]<<8;
    }
    return cluster>=2 && cluster<fs.n_fatent?cluster:0;
}
#if defined(BOSS_ARENA) && CHAIN_IMAGE != 3
/* Petit FatFs searches with a separate partial-sector read per directory
   entry. Scan complete root sectors instead, yielding between transactions. */
static u8 VisibleOpen(const char *name,u8 music){
    u8 *shortname=sprite+80;memset(shortname,' ',11);
    for(u8 i=0,j=0;name[i] && j<11;++i){if(name[i]=='.')j=8;else shortname[j++]=name[i];}
    u32 cluster=fs.dirbase,sector=fs.fs_type==3?ClusterSector(cluster):fs.dirbase;
    u16 entries=0;u8 in_cluster=0;fs.flag=0;
    for(;;){
        ScrollWait(music);
        if(disk_readp((u8*)pixels,sector,0,512)!=RES_OK)return 0;
        for(u16 at=0;at<512;at+=32){
            u8 *entry=(u8*)pixels+at;
            if(!entry[0])return 0;
            if(entry[0]!=0xe5 && !(entry[11]&0x18) && !memcmp(entry,shortname,11)){
                fs.org_clust=(u16)entry[26]|(u16)entry[27]<<8;
                if(fs.fs_type==3)fs.org_clust|=(u32)entry[20]<<16|(u32)entry[21]<<24;
                fs.fsize=DiskWord(entry+28);fs.fptr=0;fs.flag=FA_OPENED;return 1;
            }
        }
        ++sector;entries+=16;
        if(fs.fs_type!=3){if(entries>=fs.n_rootdir)return 0;}
        else if(++in_cluster==fs.csize){
            ScrollWait(music);
            cluster=NextCluster(cluster);if(!cluster)return 0;
            sector=ClusterSector(cluster);in_cluster=0;
        }
    }
}
#else
/* The dependency directory lives directly after packrom's padded image.
   Payloads begin on 64 KiB boundaries so each can be read as a FAT file
   starting at a real cluster, including on fragmented cards. */
#define ARCHIVE_INDEX 0x0a00
#if CHAIN_IMAGE
#define ARCHIVE_LIMIT 104
#define ARCHIVE_SLOT 12
#else
#define ARCHIVE_LIMIT 64
#define ARCHIVE_SLOT 20
#endif
_Static_assert(ARCHIVE_LIMIT*16+32<=sizeof pixels,"Archive directory exceeds boot scratch space");
static u8 archive_count;

static u8 SeekAsset(u16 offset){
    u32 cluster=fs.org_clust;
    u8 sector=offset?(offset-1)>>9:0;
    while(sector>=fs.csize){
        sector-=fs.csize;
        cluster=NextCluster(cluster);
        if(!cluster)return 0;
    }
    fs.curr_clust=cluster;
    fs.fptr=offset;
    fs.dsect=ClusterSector(cluster)+sector;
    return 1;
}
static u8 OpenArchive(void){
    u32 cluster=fs.dirbase,sector=fs.fs_type==3?ClusterSector(cluster):fs.dirbase;
    u16 entries=0;u8 in_cluster=0;
    for(;;){
        if(disk_readp((u8*)pixels,sector,0,512)!=RES_OK)return 0;
        for(u16 at=0;at<512;at+=32){
            u8 *entry=(u8*)pixels+at;
            if(!entry[0])return 0;
            if(!(entry[11]&0x18) && !memcmp_P(entry,PSTR("LINKAWAKUZE"),11)){
                fs.org_clust=(u16)entry[26]|(u16)entry[27]<<8;
                if(fs.fs_type==3)fs.org_clust|=(u32)entry[20]<<16|(u32)entry[21]<<24;
                fs.fsize=DiskWord(entry+28);fs.flag=FA_OPENED;
                return fs.fsize>65536UL;
            }
        }
        ++sector;entries+=16;
        if(fs.fs_type!=3){if(entries>=fs.n_rootdir)return 0;}
        else if(++in_cluster==fs.csize){
            cluster=NextCluster(cluster);if(!cluster)return 0;
            sector=ClusterSector(cluster);in_cluster=0;
        }
    }
}
/* The UZE directory retains full names. Its resident lookup needs only a
   collision-checked 32-bit name key, size and first FAT cluster. */
static u32 AssetKey(const char *name){
    u32 key=5381;
    for(u8 i=0;i<12 && name[i];++i)key=(key*33)^(u8)name[i];
    return key;
}
static u8 ArchiveIndex(void){
    if(!OpenArchive() || !SeekAsset(61952))return 0;
    u8 *entry=(u8*)pixels+32;
    UINT got;
    if(pf_read(entry,12,&got)!=FR_OK || got!=12 || memcmp_P(entry,PSTR("UZFILES2"),8) ||
       !entry[8] || entry[8]>ARCHIVE_LIMIT || (entry[9]|entry[10]|entry[11]))return 0;
    u8 count=entry[8];
    if(pf_read(entry,(u16)count*16,&got)!=FR_OK || got!=(u16)count*16)return 0;
#if CHAIN_IMAGE
    SpiRamWriteU32(1,CHAIN_ROOT,fs.org_clust);
#endif
    u32 cluster=fs.org_clust;
    u16 block=0,end=1;
    u16 stride=128/fs.csize;
    for(u8 i=0;i<count;++i,entry+=16){
        u32 size=DiskWord(entry+12);
        if(!size || end>(fs.fsize>>16) || size>fs.fsize-((u32)end<<16))return 0;
        while(block<end){
            for(u16 j=0;j<stride;++j){cluster=NextCluster(cluster);if(!cluster)return 0;}
            ++block;
        }
        u16 at=ARCHIVE_INDEX+(u16)i*ARCHIVE_SLOT;
#if CHAIN_IMAGE
        SpiRamWriteU32(1,at,AssetKey((char*)entry));
        SpiRamWriteFrom(1,at+4,entry+12,4);
        SpiRamWriteU32(1,at+8,cluster);
#else
        SpiRamWriteFrom(1,at,entry,16);SpiRamWriteU32(1,at+16,cluster);
#endif
        end+=1+((size-1)>>16);
    }
    archive_count=count;
    return 1;
}
static u8 VisibleOpen(const char *name,u8 music){
    (void)music;
    u8 *entry=pixels[0];
#if CHAIN_IMAGE
    u32 key=AssetKey(name);
#endif
    for(u8 i=0;i<archive_count;++i){
        SpiRamReadInto(1,ARCHIVE_INDEX+(u16)i*ARCHIVE_SLOT,entry,ARCHIVE_SLOT);
#if CHAIN_IMAGE
        if(DiskWord(entry)==key){
            fs.org_clust=DiskWord(entry+8);fs.fsize=DiskWord(entry+4);
#else
        u8 n=0;while(n<12 && name[n]==entry[n] && name[n])++n;
        if(n==12 || name[n]==entry[n]){
            fs.org_clust=DiskWord(entry+16);fs.fsize=DiskWord(entry+12);
#endif
            fs.fptr=0;
            fs.flag=FA_OPENED;
            return 1;
        }
    }
    return 0;
}
#endif
static u8 VisibleLoad(const char *name,u16 base,u16 size,u8 music){
    ScrollWait(music);
    if((name && !VisibleOpen(name,music)) || fs.fsize!=size)return 0;
    ScrollWait(music);
    return TransferFile(0,base,size,1,music);
}
/* Cache each record's starting FAT cluster and in-cluster byte offset in SPI.
   Later loads seek within one cluster, even when WORLD.DAT is fragmented. */
static u16 WorldIndexBase(u8 dungeon){
#if CHAIN_IMAGE == 5
    if(dungeon==FOREST_MAP)return FOREST_INDEX;
#endif
#if CHAIN_IMAGE == 4
    (void)dungeon;return 0x1000;
#else
    return dungeon<10?0x1000+pgm_read_word(dungeon_offsets+dungeon):0x5800;
#endif
}
static u8 WorldIndex(u8 dungeon){
    char *name=(char*)sprite+96;
    u16 count=256,index_base=WorldIndexBase(dungeon);
#if CHAIN_IMAGE == 4
    strcpy_P(name,PSTR("HIDEOUT.DAT"));count=HIDEOUT_ROOMS;
#else
#if CHAIN_IMAGE == 6
    strcpy_P(name,PSTR("BOTTLE.DAT"));count=BOTTLE_ROOMS;
#else
#if CHAIN_IMAGE == 5
    if(dungeon==FOREST_MAP){strcpy_P(name,PSTR("FOREST.DAT"));count=FOREST_ROOMS;}else
#endif
    if(dungeon<10){strcpy_P(name,PSTR("D00.DAT"));name[2]='0'+dungeon;count=pgm_read_byte(dungeon_counts+dungeon);}
    else strcpy_P(name,PSTR("WORLD.DAT"));
#endif
#endif
    if(!VisibleOpen(name,1) || fs.fsize!=(u32)OPENING_BYTES*count)return 0;
    u32 cluster=fs.org_clust,base=0,cluster_bytes=(u32)fs.csize*512;
    u8 yielded=0;
    for(u16 room=0;room<count;++room){
        u32 offset=(u32)room*OPENING_BYTES;
        while(offset-base>=cluster_bytes){
            cluster=NextCluster(cluster);if(!cluster)return 0;
            base+=cluster_bytes;
            if(++yielded==8){yielded=0;ScrollWait(1);}
        }
        u16 within=offset-base;
        SpiRamWriteFrom(1,index_base+room*6,&cluster,4);
        SpiRamWriteFrom(1,index_base+4+room*6,&within,2);
    }
    return 1;
}
static u8 WorldLoad(u8 room){
    u16 at=WorldIndexBase(interior>=240?interior-240:255)+(u16)room*6;
    fs.org_clust=SpiRamReadU32(1,at);
    u16 offset=SpiRamReadU16(1,at+4);
    fs.fsize=(u32)offset+OPENING_BYTES;fs.fptr=0;fs.flag=FA_OPENED;
    if(!SeekAsset(offset))return 0;
    return TransferFile(0,0,OPENING_BYTES,1,1);
}
/* Physical cluster-sector map keeps music I/O independent of Petit FatFs'
   active scene file, including while a fragmented room is being streamed. */
static u32 MusicLba(u32 at){u32 page=at>>9;return SpiRamReadU32(0,MUSIC_BASE+(u16)(page/fs.csize)*4)+page%fs.csize;}
static u8 MusicIndex(void){
    strcpy_P((char*)sprite+96,PSTR("MUSIC.DAT"));
    if(!VisibleOpen((char*)sprite+96,0) || fs.fsize!=MUSIC_FILE_BYTES)return 0;
    UINT got;if(pf_read(pixels,16,&got)!=FR_OK || got!=16 || memcmp(pixels,"MUS1",4))return 0;
    for(u16 at=0;at<98*12;){
        u16 n=98*12-at;if(n>512)n=512;
        if(pf_read(pixels,n,&got)!=FR_OK || got!=n)return 0;
        SpiRamWriteFrom(0,0xf000+at,pixels,n);at+=n;
    }
    u32 cluster=fs.org_clust,span=(u32)fs.csize*512;
    u16 count=(fs.fsize+span-1)/span;
    music_cache_base=(MUSIC_BASE+count*4+511)&0xfe00;
    if(music_cache_base>PARTS_BASE-4096)return 0;
    music_capacity=PARTS_BASE-music_cache_base;
    for(u16 i=0;i<count;++i){
        SpiRamWriteU32(0,MUSIC_BASE+i*4,ClusterSector(cluster));
        if(i+1<count){
            cluster=NextCluster(cluster);if(!cluster)return 0;
            if(!(i&7))ScrollWait(0);
        }
    }
    return 1;
}
extern volatile u8 sync_phase,sync_pulse,sync_flags;
static void MusicService(u8 force){
#ifdef BOSS_ARENA
    (void)force;return; /* Both arena tracks are entirely resident in SPI RAM. */
#endif
    if(!music_bytes || music_capacity-music_cached<512)return;
    /* This function borrows the now-idle tile cache. Defer SD transactions
       on crowded frames; their SRAM/Vsync queue and SPI read-ahead keep playing. */
    /* sync_pulse counts DOWN. The post-video window continues through Vsync
       and the beginning of the next field; excluding its low counter values
       can starve rooms whose preparation always ends there. Defer only in
       the late pre-video window, where a sector read could miss scanout. */
    if(!force && ((sync_phase==1 && sync_pulse>110 && sync_pulse<240) || (sync_flags&SYNC_FLAG_VSYNC)))return;
    u8 busy=live_busy;live_busy=1;
    if(music_prefetch==music_bytes)music_prefetch=music_loop;
    u32 at=music_start+music_prefetch;
    u16 n=512-(at&511);
    if(n>music_bytes-music_prefetch)n=music_bytes-music_prefetch;
    if(n>music_capacity-music_write)n=music_capacity-music_write;
    if(disk_readp((u8*)pixels,MusicLba(at),at&511,n)!=RES_OK){live_error=6;live_busy=busy;return;}
    SpiRamWriteFrom(0,music_cache_base+music_write,pixels,n);
    music_write+=n;if(music_write==music_capacity)music_write=0;
    music_cached+=n;music_prefetch+=n;++music_sd_reads;live_busy=busy;
}
static u8 TrackId(u8 id){
    if(id==255){music_running=2;music_bytes=0;music_track=255;music_resume=0;GbRegistersReset();music_running=0;return 1;}
    if(!id || id>97)return 0;
    u8 busy=live_busy;live_busy=1;ScrollWait(1);
    u32 start=SpiRamReadU32(0,0xf000+(u16)id*12),size=SpiRamReadU32(0,0xf004+(u16)id*12);
    if(size<33 || start+size>MUSIC_FILE_BYTES || (start&511)){live_busy=busy;return 0;}
    u16 n=size>512?512:size;
#ifdef BOSS_ARENA
    SpiRamReadInto(1,id==0x19?0xc000U:id==0x25?0x7800U:id==0x18?0x8800U:id==0x1b?0x9200U:id==0x20?0xa000U:0xdb00U,pixels,n);
#else
    if(disk_readp((u8*)pixels,MusicLba(start),0,n)!=RES_OK){live_busy=busy;return 0;}
#endif
    if(memcmp(pixels,"GBR1",4) || DiskWord((u8*)pixels+4)!=size){live_busy=busy;return 0;}
    /* Commit only after the new prefix is ready. Old music plays through the
       SD read; no decoder, SD access, or SPI transaction runs in Vsync. */
    music_running=2;SfxStop();music_start=start;music_bytes=size;music_track=id;music_resume=0;
    music_loop=DiskWord((u8*)pixels+16);music_end=SpiRamReadU32(0,0xf008+(u16)id*12);
    SpiRamWriteFrom(0,MUSIC_PREFIX,pixels,32);
    SpiRamWriteFrom(0,music_cache_base,(u8*)pixels+32,n-32);
    music_read=0;music_write=music_cached=n-32;music_prefetch=n;
    music_head=music_tail=0;source_clock=apu_clock=0;
    if(!GbStreamStart(ReadMusic)){live_busy=busy;return 0;}
#ifdef BOSS_ARENA
    music_read=32;
#endif
    music_sfx_due=1;Music();music_running=1;live_busy=busy;return 1;
}
static void MusicEvent(u8 id){
    music_request=id;
}
static void MusicHold(u8 id){music_request=id|128;}
static void MusicEvents(void){
    if(music_request==255){music_request=0;TrackId(255);return;}
    if(music_request){u8 request=music_request,id=request&127,resume=request&128?0:music_resume?music_resume:music_track==0x31?5:music_track;music_request=0;
        if(!TrackId(id))live_error=6;else music_resume=resume;}
    else if(music_resume && music_end && GbStreamFrameIndex>=music_end){u8 next=music_resume;if(!TrackId(next))live_error=6;}
}
static u8 WorldIndices(void){
#if CHAIN_IMAGE == 4
    return WorldIndex(HIDEOUT_MAP);
#elif CHAIN_IMAGE == 2
    return WorldIndex(0);
#elif CHAIN_IMAGE == 6
    return WorldIndex(BOTTLE_MAP);
#else
#if CHAIN_IMAGE == 5
    if(!WorldIndex(FOREST_MAP))return 0;
#endif
    if(!WorldIndex(255))return 0;
    for(u8 i=0;i<DUNGEON_COUNT;++i)if(!WorldIndex(i))return 0;
    return 1;
#endif
}
#if COMBAT_DIAGNOSTIC
static u8 LoadGame(void){
    if(!LoadFile(PSTR("COMBAT.DAT"),0,0,ASSET_ASSET_BYTES))return 3;
    SpiRamReadInto(0,ASSET_ATTRIBUTES,attributes,360);SpiRamReadInto(0,ASSET_PHYSICS,physics,80);
    u8 palette[32];SpiRamReadInto(0,ASSET_PALETTES,palette,32);
    for(u8 p=0;p<8;++p)for(u8 c=0;c<16;++c)
        live_palette[p*16+c]=c>=12?pgm_read_byte(actor_palettes+4+(c&3)):c>=4&&c<8?pgm_read_byte(actor_palettes+(c&3)):palette[p*4+(c&3)];
    memset(vram,255,360);
    for(u8 ty=0;ty<18;++ty){live_count=0;for(u8 x=0;x<20;++x)Cache((u16)ty*20+x);Flush();memset(vram,255,360);}
    live_count=previous_count=0;Reset();return TrackId(5)?0:6;
}
#endif
static void ChangeScreen(u8 next);
#include "opening.h"
#include "coop.h"
#if CHAIN_IMAGE
#include "chain.h"
#else
#include "intro.h"
#endif
#include "network.h"
#if COMBAT_DIAGNOSTIC || CHAIN_IMAGE
static void SaveLoad(void){}
static void SaveFrame(void){}
#else
#include "save.h"
#endif
#if CHAIN_IMAGE == 4 || CHAIN_IMAGE == 5 || CHAIN_IMAGE == 6
#define LinkFrame() ((void)0)
#define CoopApply() ((void)0)
#define NetFrame() ((void)0)
#endif
int main(void){
    memset(banner_attributes,7,sizeof(banner_attributes));
#if LA_FIXED_VSYNC
    extern volatile u8 game_vsync_enabled;
    game_vsync_enabled=1;
#else
    SetUserPostVsyncCallback(MusicVsync);
#endif
    if(pf_mount(&fs)!=FR_OK)live_error=1;
    else if(SpiRamInitGetSize()<2)live_error=2;
    #ifndef BOSS_ARENA
    else if(!ArchiveIndex())live_error=3;
#endif
    else if(!LoadFile(PSTR("NAV.DAT"),1,0x7800,1280)
#if WORLD_GAME
            || !TransferFile(1,NAV_FLY_BASE,NAV_BYTES-1280,0,1)
#endif
             || !LoadFile(PSTR("FONT.DAT"),1,0x5000,FONT_BYTES) || !LoadFile(PSTR("TEXTFONT.DAT"),1,0x6000,TEXTFONT_BYTES) || !LoadFile(PSTR("DIALOG.DAT"),1,0x8000,DIALOG_BOOT_BYTES) || !LoadFile(PSTR("SFX.DAT"),SFX_BANK,SFX_BASE,SFX_BYTES))live_error=3;
#if CHAIN_IMAGE == 5
    else if(!LoadFile(PSTR("BOWWOW.DAT"),0,BOW_BASE,BOW_BYTES))live_error=3;
#endif
    else if(!WorldIndices() || !MusicIndex() || !LoadFile(PSTR("SPRITES.DAT"),0,PARTS_BASE,PARTS_BYTES) || !LoadFile(PSTR("POWDER.DAT"),1,POWDER_BASE,POWDER_BYTES) || !LoadFile(PSTR("CUKEMAN.DAT"),1,CUKE_BASE,CUKE_BYTES) || !LoadFile(PSTR("TERRAIN.DAT"),1,0x7d00,TERRAIN_BYTES))live_error=3;
    else{
        memset(names,52,sizeof(names));SaveLoad();
#if CHAIN_IMAGE
        ChainStart();
#else
        ChangeScreen(0);
#endif
    }
    if(live_error)for(;;)WaitVsync(1);
    for(;;){
        WaitVsync(1);
        u16 keys=Gamepad(0);
        if(screen==4){
            asm volatile(".global opening_prepare_begin\nopening_prepare_begin:" ::: "memory");
            LinkFrame();ChatFrame();CoopApply();Opening(keys);Music();MusicEvents();MusicService(0);
            if(link_role==3)NetFrame();
            SaveFrame();
            asm volatile(".global opening_prepare_end\nopening_prepare_end:" ::: "memory");
            continue;
        }
#if COMBAT_DIAGNOSTIC
        if(screen!=3)
#endif
        {LinkFrame();ChatFrame();Menu(keys);Music();MusicEvents();MusicService(0);if(screen==5 && link_role==3)NetFrame();SaveFrame();continue;}
#if COMBAT_DIAGNOSTIC
        if((keys&BTN_SELECT) && !(previous_buttons&BTN_SELECT)){
            ChangeScreen(1);previous_buttons=keys;continue;
        }
        live_busy=1;
        asm volatile(".global combat_prepare_begin\ncombat_prepare_begin:" ::: "memory");
        Game(keys);Music();
        if(!combat_pause && !(game_tick&15))anim_phase=(game_tick>>4)&3;
        memcpy(sprite,cells,previous_count*2);live_count=0;
        if(reset_pending){
            live_enabled=0;
            for(u8 i=0;i<previous_count;++i)Cache(((u16*)sprite)[i]);
            Flush();memset(vram,255,360);live_count=previous_count=reset_pending=0;
        }
        Hud();
        for(u8 i=0;i<previous_count;++i){u8 slot=Cache(((u16*)sprite)[i]);if(slot!=255)vram[cells[slot]]=slot|128;}
        cached_graphic=255;
        for(u8 i=1;i<5;++i)if(actors[i].hp)Draw(actors[i].x,actors[i].y,8+actors[i].frame);
        if(actors[0].hp && !(invincible&4))Draw(actors[0].x,actors[0].y,actors[0].dir*2+actors[0].frame);
        if(attack){u8 x,y;Sword(&x,&y);Draw(x,y,10+actors[0].dir);}
        if(live_count>live_peak)live_peak=live_count;
        Flush();
        Animate();
        previous_count=0;
        for(u8 i=0;i<live_count;++i){u16 cell=cells[i];if(!(vram[cell]&128))cells[previous_count++]=cell;vram[cell]=255;}
        ++live_updates;
        asm volatile(".global combat_prepare_end\ncombat_prepare_end:" ::: "memory");
        live_busy=0;live_enabled=1;MusicEvents();MusicService(0);
#endif
    }
}



