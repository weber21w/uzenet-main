/* Native SPI compositor, derived from SpiRamTiles/combat.c (GPL-3.0).
 * The game owns object state; this module owns only visible pixels and caches.
 */
#include <uzebox.h>
#include <avr/pgmspace.h>
#include <spiram.h>
#include <petitfatfs/pff.h>
#include <string.h>
#include "mole_video.h"
#include "../data/spi_graphics.inc"

#define CACHE_TILES 48
/* Most cells a visible VS field may change before its deadline is at risk. The
 * busiest moments need up to 30; the rest then follow in the next field, which
 * is nearly idle because the game steps every other field. */
#define VS_FIELD_CELLS 20
/* SPI RAM. Both layers of a VS arena stay ready, each with its own picture, so
 * that digging only swaps them instead of loading one from the SD card.
 * Bank 0: sprites, then one scene at SCENE. Bank 1: both pictures and the VS
 * data, then a second scene at the same addresses. */
#define SPRITE_ATLAS 0
#define SCENE 0xb000
#define CLEAN_PIXELS SCENE
#define CLEAN_IDS (SCENE+0x2d00)
#define SCENE_STATE (CLEAN_IDS+360) /* follows CLEAN_IDS: cleared with it */
#define TEMPLATE_IDS (SCENE+0x2f40)
#define DESIRED_IDS (SCENE+0x30c0)
#define PREVIOUS_SPRITES (SCENE+0x3240)
#define SCENE_PALETTE (SCENE+0x32c0)
#define TILE_ATLAS (SCENE+0x3340)
#define VS_DATA 0x6000
#define FRAMEBUFFER 0x2000 /* of scenes in bank 0: absolute 0x12000 */
#define FRAMEBUFFER_1 0x7000 /* of scenes in bank 1 */

volatile uint8_t live_enabled, live_busy, live_missed, live_error, live_count, live_peak;
volatile uint16_t live_frames, live_updates;
volatile uint8_t live_stack_free;
uint8_t live_framebuffer=FRAMEBUFFER>>8;
#ifdef __AVR__
extern uint8_t __bss_end;
static uint8_t guard_bytes;
static void GuardInit(void) {
    volatile uint8_t *p=&__bss_end;
    uint16_t end=SP-40;
    uint16_t count=end>(uintptr_t)p?end-(uintptr_t)p:0;
    guard_bytes=count>255?255:count;
    for (uint8_t i=0;i<guard_bytes;++i) p[i]=165;
    live_stack_free=guard_bytes;
}
static void GuardCheck(void) {
    volatile uint8_t *p=&__bss_end;
    uint8_t count=0;
    while (count<guard_bytes && p[count]==165) ++count;
    if (count<live_stack_free) live_stack_free=count;
}
#else
static void GuardInit(void) { live_stack_free=255; }
static void GuardCheck(void) {}
#endif
struct MoleSprite mole_sprites[32];
uint8_t attributes[360], pixels[CACHE_TILES][32];
uint16_t cells[CACHE_TILES];
extern uint8_t vram[], live_palette[128];
extern void MoleBlitRow(const uint8_t*,uint8_t*,uint8_t,uint8_t,uint8_t);
extern void FlushRun(uint16_t,const uint8_t*,uint8_t,uint8_t);
static FATFS fs;
static uint16_t file_base; /* 0, or where a UZE file carries the pack */
static uint32_t file_size;
static uint8_t staging[64];
static uint8_t scene_id, new_scene, previous_count, visible, previous_visible;
static uint8_t dirty_rows[3];
static uint8_t overlay_rows[3];
static __attribute__((noinline)) uint8_t Bit(uint8_t row) { return 1<<(row&7); }
static uint8_t tile_count, other_tiles;
static uint8_t preserve_scene, postponed;
static uint8_t bank, resident[2]; /* the scene held by each bank */

/* Exact state snapshots in spare SPI RAM, never probabilistic hashes. */
uint8_t MoleVideoChanged(uint8_t scene,uint8_t offset,const void *state,uint8_t size){
    SpiRamReadInto(bank,SCENE_STATE+offset,staging,size);
    uint8_t changed=new_scene || scene_id!=scene?2:memcmp(staging,state,size)!=0;
    if(changed)SpiRamWriteFrom(bank,SCENE_STATE+offset,(void*)state,size);
    return changed;
}
uint8_t *MoleVideoScratch(void){return (uint8_t*)pixels;}
void MoleVideoPreserveScene(void){preserve_scene=1;}
uint8_t MoleVideoPending(void){return postponed;}
void MoleVideoRestoreRow(uint8_t row){
    uint16_t at=(uint16_t)row*20;
    SpiRamReadInto(bank,TEMPLATE_IDS+at,staging,20);
    SpiRamWriteFrom(bank,DESIRED_IDS+at,staging,20);
    dirty_rows[row>>3]|=Bit(row);
}

/* Retain unchanged actor cells in dense Quest rooms and animated VS scenes. */
static uint8_t Incremental(void){return scene_id>=MOLE_SPI_VS_SCENE_FIRST || scene_id==(uint8_t)(uintptr_t)room15_map || scene_id==(uint8_t)(uintptr_t)boss_map;}
/* The file is little endian, like the AVR and the host. */
static uint16_t U16(const uint8_t *p) { uint16_t v; memcpy(&v,p,2); return v; }
static uint32_t U32(const uint8_t *p) { uint32_t v; memcpy(&v,p,4); return v; }
static void Fail(uint8_t code) { if (!live_error) live_error=code; live_enabled=0; }
static uint8_t Read(uint32_t at, void *dst, uint16_t size) {
    UINT got;
    if (at>file_size || size>file_size-at || pf_lseek(file_base+at)!=FR_OK ||
            pf_read(dst,size,&got)!=FR_OK || got!=size) { Fail(4); return 0; }
    return 1;
}
/* Goes through the tile cache, which is idle during every load: each request
 * reads whole SD sectors, so small pieces take eight times as long. */
static uint8_t Load(uint32_t at, uint8_t to, uint16_t address, uint16_t size) {
    while (size) {
        uint16_t count=size>sizeof(pixels)?sizeof(pixels):size;
        if (!Read(at,pixels,count)) return 0;
        SpiRamWriteFrom(to,address,pixels,count);
        at+=count; address+=count; size-=count;
    }
    return 1;
}
uint8_t MoleVideoData(uint16_t offset) { return SpiRamReadU8(1,VS_DATA+offset); }
void MoleVideoDataRead(uint16_t offset,void *target,uint8_t size) { SpiRamReadInto(1,VS_DATA+offset,target,size); }
static void SpriteRead(const struct MoleSprite *s,uint8_t offset,uint8_t size) {
    uint16_t address=SPRITE_ATLAS+((uint16_t)(s->flags&3)*MOLE_SPI_SPRITE_COUNT+s->tileIndex)*MOLE_SPI_SPRITE_BYTES+offset;
    SpiRamReadInto(0,address,staging,size);
}
static __attribute__((noinline)) void EmptyCache(void) { memset(vram,255,360); live_count=0; }
static __attribute__((noinline)) uint16_t Clean(uint16_t cell) { return CLEAN_PIXELS+cell*32; }
static uint8_t Claim(uint16_t cell, uint8_t load) {
    uint8_t slot=live_count;
    if (slot==CACHE_TILES) {
        /* Restore-only cells contain no sprite pixels. Commit one early and
         * reuse its slot; a later sprite can reload its clean background. */
        for(slot=0;slot<CACHE_TILES;++slot)if(vram[cells[slot]]&128)break;
        if(slot==CACHE_TILES){Fail(6);return 255;}
        uint16_t old=cells[slot];
        for(uint8_t y=0;y<8;++y)
            FlushRun(((uint16_t)live_framebuffer<<8)+(old/20*8+y)*80+(old%20)*4,vram+old,1,y*4);
        vram[old]=255;
    } else ++live_count;
    cells[slot]=cell; vram[cell]=slot|128;
    if (load) SpiRamReadInto(bank,Clean(cell),pixels[slot],32);
    return slot;
}
/* Most requests are for a cell this field already holds: answer those without
 * the cost of entering Claim(). */
static inline __attribute__((always_inline)) uint8_t Cache(uint16_t cell) {
    uint8_t slot=vram[cell];
    return slot!=255?slot&127:Claim(cell,1);
}
static void Flush(void) {
    const uint8_t *p=vram;
    uint16_t at=(uint16_t)live_framebuffer<<8;
    /* live_count is the number of cells in use: stop after the last one. */
    for (uint8_t todo=live_count;todo;at+=640-80) {
        uint8_t left=20;
        do {
            if (*p==255) { ++p; at+=4; --left; continue; }
            uint8_t count=1;
            while (count<left && p[count]!=255) ++count;
            for (uint8_t y=0;y<8;++y) FlushRun(at+y*80,p,count,y*4);
            p+=count; at+=count*4; left-=count; todo-=count;
        } while (left);
    }
}
static void Background(uint16_t cell, uint8_t tile) {
    if (tile>=tile_count) { Fail(7); return; }
    uint16_t address=TILE_ATLAS+(uint16_t)tile*33;
    uint8_t palette=SpiRamReadU8(bank,address);
    if (palette>=8) { Fail(5); return; }
    if (vram[cell]==255 && live_count==CACHE_TILES) {
        /* A bulk background edit is a loading transition, not actor loss. */
        live_enabled=0;
        Flush();
        EmptyCache();
    }
    uint8_t slot=vram[cell];
    slot=slot!=255?slot&127:Claim(cell,0); /* every pixel is replaced below */
    if (slot==255) return;
    SpiRamReadInto(bank,address+1,pixels[slot],32);
    SpiRamWriteFrom(bank,Clean(cell),pixels[slot],32);
    SpiRamWriteU8(bank,CLEAN_IDS+cell,tile);
    attributes[cell]=(attributes[cell]&0x70)|palette|(!new_scene && Incremental()?128:0);
    vram[cell]=slot|128;
}
/* A busy VS field stops here; what is left follows in the next one. */
static uint8_t Full(void) {
    return live_count>=VS_FIELD_CELLS && live_enabled && scene_id>=MOLE_SPI_VS_SCENE_FIRST && (postponed=1);
}
static void ChangedBackground(void) {
    for (uint8_t row=0;row<18;++row) {
        if (!(dirty_rows[row>>3] & Bit(row))) continue;
        uint16_t base=(uint16_t)row*20;
        SpiRamReadInto(bank,DESIRED_IDS+base,staging,20);
        SpiRamReadInto(bank,CLEAN_IDS+base,staging+20,20);
        for (uint8_t x=0;x<20;++x)
            if (staging[x]!=staging[20+x]) {
                if (Full()) return;
                Background(base+x,staging[x]);
            }
        dirty_rows[row>>3]&=~Bit(row);
        if (new_scene) {
            Flush();
            EmptyCache();
        }
    }
}
/* Scanout masks palette indices to three bits. Bit 7 tracks changed cells; bits
 * 4 to 6 keep the palette index of the same cell in the other bank. */
static void Mark(uint16_t cell) {
    attributes[cell]|=128;
    if (vram[cell]==255 && !Full()) Claim(cell,1);
}
static uint8_t SpriteCells(const struct MoleSprite *s,uint8_t mark) {
    int16_t x=s->x,y=s->y;
    if(x>248)x-=256;if(y>248)y-=256;
    if(x>=160||y>=144||x<=-8||y<=-8)return 0;
    if(mark) {
        if(mark==1) {
            SpriteRead(s,34,8);
        }
        uint8_t col=x<0?0:x/8,scale=x<0?1:1<<(x&7);
        uint8_t row=y<0?-y:0;
        while(row<8 && y+row<144) {
            uint8_t dy=y+row,end=row+8-(dy&7),mask=0;
            if(end>8)end=8;if(y+end>144)end=144-y;
            do{mask|=staging[row++];}while(row<end);
            if(x<0)mask>>=-x;
            uint16_t cell=(uint16_t)(dy/8)*20+col,wide=(uint16_t)mask*scale;
            /* Cache() leaves the sprite masks in the staging buffer intact. */
            if((uint8_t)wide)Mark(cell);
            if(col<19 && (wide>>8))Mark(cell+1);
        }
        return 1;
    }
    uint8_t px=x<0?0:x,py=y<0?0:y;
    uint8_t left=px/8,right=x>152?19:(uint8_t)(x+7)/8;
    uint8_t top=py/8,bottom=y>136?17:(uint8_t)(y+7)/8,dirty=0;
    const uint8_t *a=attributes+(uint16_t)top*20+left;
    right-=left; /* an 8x8 piece covers one or two columns and rows */
    do{dirty|=a[0]|a[right];a+=20;}while(++top<=bottom);
    return dirty&128;
}
static void ChangedSprites(uint8_t fresh) {
    struct MoleSprite old[8];
    for(uint8_t base=0;base<32;base+=8) {
        uint8_t changed=0;
        SpiRamReadInto(bank,PREVIOUS_SPRITES+base*4,old,sizeof(old));
        if(!fresh && visible==previous_visible && !memcmp(old,mole_sprites+base,sizeof(old)))continue;
        for(uint8_t i=0;i<sizeof(old)/sizeof(old[0]);++i) {
            struct MoleSprite *s=mole_sprites+base+i,*p=old+i;
            if(fresh || visible!=previous_visible || memcmp(p,s,4)) {
                uint8_t reuse=0;
                if(!fresh && previous_visible) {
                    reuse=SpriteCells(p,1) && p->tileIndex==s->tileIndex && p->flags==s->flags;
                }
                if(visible)SpriteCells(s,reuse?2:1);
                changed=1;
            }
        }
        if(changed)SpiRamWriteFrom(bank,PREVIOUS_SPRITES+base*4,mole_sprites+base,sizeof(old));
    }
    previous_visible=visible;
}
static void DrawSprite(const struct MoleSprite *s) {
    if(s->x>=160 && s->x<=248)return; /* most slots are parked off screen */
    if(Incremental() && !SpriteCells(s,0))return;
    int16_t sx=s->x, sy=s->y;
    if (sx>248) sx-=256;
    if (sy>248) sy-=256;
    if (sx>=160 || sy>=144 || sx<=-8 || sy<=-8) return;
    if (s->tileIndex>=MOLE_SPI_SPRITE_COUNT) { Fail(8); return; }
    SpriteRead(s,0,MOLE_SPI_SPRITE_BYTES);
    if (!staging[32]) return; /* An empty piece never allocates a cache tile. */
    int16_t l=sx+(staging[32]&15), r=sx+(staging[32]>>4);
    int16_t t=sy+(staging[33]&15), b=sy+(staging[33]>>4);
    if (r<=0 || b<=0 || l>=160 || t>=144) return;
    uint8_t left=l<0?0:l, right=r>160?160:r;
    uint8_t top=t<0?0:t, bottom=b>144?144:b;
    uint8_t all=!Incremental();
    /* One pass per cell the piece touches. The pointers step along with the
     * rows: working out each row's addresses costs as much as drawing it. */
    for (uint8_t y=top,yend;y<bottom;y=yend) {
        uint16_t cell=(uint16_t)(y/8)*20+left/8;
        yend=(y&248)+8; if (yend>bottom) yend=bottom;
        for (uint8_t x=left,end;x<right;x=end,++cell) {
            end=(x&248)+8; if (end>right) end=right;
            if(!all && (!(attributes[cell]&128) || (postponed && vram[cell]==255)))continue;
            uint8_t from=x-sx, count=end-x, row=y;
            uint8_t mask=(uint8_t)((255u>>(8-count))<<from);
            const uint8_t *rows=staging+34+(uint8_t)(y-sy);
            /* Stop at the first visible row instead of scanning every row
             * twice. Cache() leaves the shared source staging buffer intact. */
            while (!(*rows&mask) && ++row<yend) ++rows;
            if (row==yend) continue;
            uint8_t slot=Cache(cell);
            if (slot==255) return;
            vram[cell]=slot;
            const uint8_t *source=staging+(uint8_t)(row-sy)*4;
            uint8_t *target=pixels[slot]+(row&7)*4;
            do {
                if (*rows++&mask) MoleBlitRow(source,target,from,x&7,count);
                source+=4; target+=4;
            } while (++row<yend);
        }
    }
}

uint8_t MoleVideoInit(void) {
    GuardInit();
    live_enabled=0; live_busy=1;
    memset(vram,255,360);
    for (uint8_t i=0;i<32;++i) mole_sprites[i].x=mole_sprites[i].y=160;
    if (pf_mount(&fs)!=FR_OK) { Fail(1); return 0; }
    if (SpiRamInitGetSize()<2) { Fail(2); return 0; }
    if (pf_open("MOLE.DAT")!=FR_OK) {
        if (pf_open("MOLEMANI.UZE")!=FR_OK) { Fail(3); return 0; }
        file_size=fs.fsize;
        if (!Read(61952,staging,28) || memcmp(staging,"UZFILES1\1\0\0\0MOLE.DAT\0\0\0\0",24)) {
            Fail(3); return 0;
        }
        file_base=61980; file_size=U32(staging+24);
        if (file_size>fs.fsize-file_base) { Fail(3); return 0; }
    } else file_size=fs.fsize;
    if (!Read(0,staging,32) || memcmp(staging,"MMSPI01",8) || U16(staging+8)!=MOLE_SPI_ASSET_VERSION ||
            U16(staging+10)!=MOLE_SPI_SCENE_COUNT || U16(staging+14)!=4 ||
            U32(staging+24)!=file_size || U16(staging+12)!=MOLE_SPI_SPRITE_COUNT) {
        Fail(3); return 0;
    }
    uint32_t sprite_offset=U32(staging+16);
    uint32_t sprite_bytes=U32(staging+20);
    uint32_t expected_crc=U32(staging+28), crc=0xffffffffUL;
    for (uint32_t at=32;at<file_size;) {
        uint16_t count=file_size-at>sizeof(pixels)?sizeof(pixels):file_size-at;
        if (!Read(at,pixels,count)) return 0;
        for (uint16_t i=0;i<count;++i) {
            crc^=((uint8_t*)pixels)[i];
            for (uint8_t bit=0;bit<8;++bit) crc=(crc>>1)^((crc&1)?0xedb88320UL:0);
        }
        at+=count;
    }
    if ((crc^0xffffffffUL)!=expected_crc) { Fail(9); return 0; }
    if (sprite_bytes!=(uint32_t)MOLE_SPI_SPRITE_COUNT*4*MOLE_SPI_SPRITE_BYTES ||
            sprite_bytes>42840UL || !Load(sprite_offset,0,SPRITE_ATLAS,sprite_bytes) ||
            !Load(sprite_offset+sprite_bytes,1,VS_DATA,MOLE_SPI_DATA_SIZE)) {
        Fail(3); return 0;
    }
    return 1;
}
void MoleVideoBegin(void) {
    live_busy=1; live_count=0;
    if (live_error) return;
    if(!Incremental())for(uint8_t i=0;i<previous_count;++i)Cache(cells[i]);
}
/* Rows that differ from the unchanged scene template return to it. */
static void RestoreRows(void) {
    for (uint8_t row=0;row<18;++row)
        if (new_scene || overlay_rows[row>>3]&Bit(row)) MoleVideoRestoreRow(row);
    memset(overlay_rows,0,sizeof(overlay_rows));
}
/* Draw into, and show, the bank that holds or will hold this scene. */
static void Select(uint8_t scene) {
    uint8_t to=scene-MOLE_SPI_VS_SCENE_FIRST;
    if (to<32) to&=1;
    /* Any other scene takes the place of the surface. The tunnels go with it:
     * they still show the end of their last round. */
    else to=resident[1]=0;
    if (to!=bank) {
        bank=to;
        live_framebuffer^=(FRAMEBUFFER^FRAMEBUFFER_1)>>8;
        uint8_t count=tile_count; tile_count=other_tiles; other_tiles=count;
        for (uint16_t cell=0;cell<360;++cell) {
            uint8_t both=attributes[cell]&0x77;
            attributes[cell]=both>>4|both<<4;
        }
        SpiRamReadInto(to,SCENE_PALETTE,live_palette,128);
    }
    scene_id=scene;
    if (resident[to]==scene) return;
    resident[to]=0;
    MoleVideoTransition();
    if (!scene || scene>MOLE_SPI_SCENE_COUNT || !Read(32+(uint16_t)(scene-1)*16,staging,16)) { Fail(3); return; }
    uint32_t at=U32(staging), size=U32(staging+8);
    uint16_t tiles=U16(staging+4);
    if (tiles>220 || U16(staging+6)!=33 || size!=488+(uint32_t)tiles*33 ||
            !Read(at,live_palette,128) || !Load(at+128,to,TEMPLATE_IDS,360) ||
            !Load(at+488,to,TILE_ATLAS,tiles*33)) { Fail(3); return; }
    SpiRamWriteFrom(to,SCENE_PALETTE,live_palette,128);
    tile_count=tiles; resident[to]=scene;
}
void MoleVideoScene(uint8_t scene) {
    if (live_error) return;
    if (scene!=scene_id) {
        /* In an arena, load and paint the other layer first if it is absent. */
        uint8_t arena=scene-MOLE_SPI_VS_SCENE_FIRST, next=scene;
        if (arena<32) next=MOLE_SPI_VS_SCENE_FIRST+(arena^1);
        for (;;) {
            Select(next);
            if (live_error) return;
            if (next==scene) break;
            if (new_scene) { RestoreRows(); ChangedBackground(); new_scene=0; }
            next=scene;
        }
    }
    if (!preserve_scene || new_scene) RestoreRows();
    preserve_scene=0;
}
void MoleVideoTransition(void) {
    if (live_error) return;
    live_enabled=0; new_scene=1; previous_count=0;
    EmptyCache(); memset(staging,255,20);
    /* No cell drawn yet, and no remembered state of this scene is valid. */
    for (uint16_t at=0;at<520;at+=20) SpiRamWriteFrom(bank,CLEAN_IDS+at,staging,20);
}
static __attribute__((noinline)) void Stamped(uint8_t row) {
    uint8_t bit=Bit(row);
    row>>=3;
    dirty_rows[row]|=bit; overlay_rows[row]|=bit;
}
void MoleVideoSetTile(uint8_t x, uint8_t y, uint8_t tile) {
    if (live_error) return;
    if (x>=20 || y>=18 || tile>=tile_count) { Fail(7); return; }
    SpiRamWriteU8(bank,DESIRED_IDS+(uint16_t)y*20+x,tile);
    Stamped(y);
}
void MoleVideoFieldRow(uint8_t y,const uint8_t *kinds,const uint8_t *stamps) {
    if(live_error)return;
    uint16_t at=(uint16_t)y*20;
    SpiRamReadInto(bank,TEMPLATE_IDS+at,staging,40);
    for(uint8_t x=0;x<9;++x)if(kinds[x]!=255){
        const uint8_t *p=stamps+kinds[x]*4;
        staging[1+x*2]=pgm_read_byte(p);staging[2+x*2]=pgm_read_byte(p+1);
        staging[21+x*2]=pgm_read_byte(p+2);staging[22+x*2]=pgm_read_byte(p+3);
    }
    SpiRamWriteFrom(bank,DESIRED_IDS+at,staging,40);
    Stamped(y);Stamped(y+1);
}
uint8_t MoleVideoGetTile(uint8_t x, uint8_t y) {
    if (x>=20 || y>=18) return 255;
    return SpiRamReadU8(bank,DESIRED_IDS+(uint16_t)y*20+x);
}
void MoleVideoMoveSprite(uint8_t start, uint8_t x, uint8_t y, uint8_t w, uint8_t h) {
    if (start+w*h>32) { Fail(8); return; }
    for (uint8_t yy=0;yy<h;++yy) for (uint8_t xx=0;xx<w;++xx) {
        mole_sprites[start].x=x+xx*8;
        mole_sprites[start++].y=y+yy*8;
    }
}
void MoleVideoSprites(bool on) { visible=on; }
/* Separate from the background pass, so that the two never share the stack. */
static __attribute__((noinline)) void DrawChanges(uint8_t again) {
    if(!new_scene && again) /* their marks are still set; a new scene redraws all */
        for(uint16_t cell=0;cell<360;++cell)if(attributes[cell]&128)Mark(cell);
    if(Incremental())ChangedSprites(new_scene);
    new_scene=0;
    if (visible) for (uint8_t i=0;i<32;++i) DrawSprite(mole_sprites+i);
    if (live_count>live_peak) live_peak=live_count;
    Flush();
    previous_count=0;
    /* Every cell used or marked this field is listed here. */
    for(uint8_t i=0;i<live_count;++i) {
        uint16_t cell=cells[i];
        if(!(vram[cell]&128))cells[previous_count++]=cell;
        vram[cell]=255;attributes[cell]&=127;
    }
    ++live_updates;
}
/* Kept out of main: merged into it, these locals would also sit on the stack
 * during SD loads and network calls. */
__attribute__((noinline)) void MoleVideoPresent(void) {
    if (!live_error) {
        uint8_t again=postponed;
        postponed=0;
        ChangedBackground();
        DrawChanges(again);
    }
    live_busy=0;
    GuardCheck();
    if (!live_error) live_enabled=1;
}
