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
#define CLEAN_IDS 0x2d00
#define TEMPLATE_IDS 0x3000
#define DESIRED_IDS 0x3200
#define PREVIOUS_SPRITES 0x3400
#define TILE_ATLAS 0x4000
#define SPRITE_ATLAS 0x6000UL /* extends into bank 1, below its framebuffer */
#define VS_DATA 0x16000UL
#define FRAMEBUFFER 0x2000 /* bank 1: absolute 0x12000 */

volatile uint8_t live_enabled, live_busy, live_missed, live_error, live_count, live_peak;
volatile uint16_t live_frames, live_updates;
volatile uint8_t live_stack_free;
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
static uint32_t file_base, file_size;
static uint8_t staging[64];
static uint8_t scene_id, new_scene, previous_count, visible, sprite_count, previous_visible;
static uint8_t dirty_rows[3];
static uint8_t overlay_rows[3];
static uint16_t tile_count;
static uint8_t preserve_scene;

/* Exact state snapshots in spare SPI RAM, never probabilistic hashes. */
uint8_t MoleVideoChanged(uint8_t scene,uint8_t offset,const void *state,uint8_t size){
    SpiRamReadInto(0,0x3500+offset,staging,size);
    uint8_t changed=new_scene || scene_id!=scene || memcmp(staging,state,size);
    if(changed)SpiRamWriteFrom(0,0x3500+offset,(void*)state,size);
    return changed;
}
void MoleVideoPreserveScene(void){preserve_scene=1;}
void MoleVideoRestoreRow(uint8_t row){
    uint16_t at=(uint16_t)row*20;
    SpiRamReadInto(0,TEMPLATE_IDS+at,staging,20);
    SpiRamWriteFrom(0,DESIRED_IDS+at,staging,20);
    dirty_rows[row>>3]|=1<<(row&7);
}

/* Retain unchanged actor cells in dense Quest rooms and animated VS scenes. */
static uint8_t Incremental(void){return scene_id>=MOLE_SPI_VS_SCENE_FIRST || scene_id==(uint8_t)(uintptr_t)room15_map || scene_id==(uint8_t)(uintptr_t)boss_map;}
static uint16_t U16(const uint8_t *p) { return p[0] | (uint16_t)p[1]<<8; }
static uint32_t U32(const uint8_t *p) { return U16(p) | (uint32_t)U16(p+2)<<16; }
static void Fail(uint8_t code) { if (!live_error) live_error=code; live_enabled=0; }
static uint8_t Read(uint32_t at, void *dst, uint16_t size) {
    UINT got;
    if (at>file_size || size>file_size-at || pf_lseek(file_base+at)!=FR_OK ||
            pf_read(dst,size,&got)!=FR_OK || got!=size) { Fail(4); return 0; }
    return 1;
}
static uint8_t Load(uint32_t at, uint32_t address, uint16_t size) {
    while (size) {
        uint8_t count=size>sizeof(staging)?sizeof(staging):size;
        if (!Read(at,staging,count)) return 0;
        SpiRamWriteFrom(address>>16,address,staging,count);
        at+=count; address+=count; size-=count;
    }
    return 1;
}
uint8_t MoleVideoData(uint16_t offset) { return SpiRamReadU8(1,0x6000+offset); }
void MoleVideoDataRead(uint16_t offset,void *target,uint8_t size) { SpiRamReadInto(1,0x6000+offset,target,size); }
static void SpriteRead(const struct MoleSprite *s,uint8_t offset,uint8_t size) {
    uint32_t address=SPRITE_ATLAS+((uint16_t)(s->flags&3)*sprite_count+s->tileIndex)*MOLE_SPI_SPRITE_BYTES+offset;
    SpiRamReadInto(address>>16,address,staging,size);
}
static void CopyIds(uint16_t source, uint16_t target) {
    for (uint16_t at=0;at<360;at+=20) {
        SpiRamReadInto(0,source+at,staging,20);
        SpiRamWriteFrom(0,target+at,staging,20);
    }
}
static uint8_t Cache(uint16_t cell) {
    uint8_t slot=vram[cell];
    if (slot!=255) return slot&127;
    slot=live_count;
    if (slot==CACHE_TILES) {
        /* Restore-only cells contain no sprite pixels. Commit one early and
         * reuse its slot; a later sprite can reload its clean background. */
        for(slot=0;slot<CACHE_TILES;++slot)if(vram[cells[slot]]&128)break;
        if(slot==CACHE_TILES){Fail(6);return 255;}
        uint16_t old=cells[slot];
        for(uint8_t y=0;y<8;++y)
            FlushRun(FRAMEBUFFER+(old/20*8+y)*80+(old%20)*4,vram+old,1,y*4);
        vram[old]=255;
    } else ++live_count;
    cells[slot]=cell; vram[cell]=slot|128;
    SpiRamReadInto(0,cell*32,pixels[slot],32);
    return slot;
}
static void Flush(void) {
    for (uint8_t row=0;row<18;++row) {
        uint16_t base=(uint16_t)row*20;
        for (uint8_t x=0;x<20;) {
            if (vram[base+x]==255) { ++x; continue; }
            uint8_t first=x;
            while (x<20 && vram[base+x]!=255) ++x;
            for (uint8_t y=0;y<8;++y)
                FlushRun(FRAMEBUFFER+((uint16_t)row*8+y)*80+first*4,
                         vram+base+first,x-first,y*4);
        }
    }
}
static void Background(uint16_t cell, uint8_t tile) {
    if (tile>=tile_count) { Fail(7); return; }
    uint16_t address=TILE_ATLAS+(uint16_t)tile*33;
    uint8_t palette=SpiRamReadU8(0,address);
    if (palette>=8) { Fail(5); return; }
    if (vram[cell]==255 && live_count==CACHE_TILES) {
        /* A bulk background edit is a loading transition, not actor loss. */
        live_enabled=0;
        Flush();
        memset(vram,255,360); live_count=0;
    }
    uint8_t slot=Cache(cell);
    if (slot==255) return;
    SpiRamReadInto(0,address+1,pixels[slot],32);
    SpiRamWriteFrom(0,cell*32,pixels[slot],32);
    SpiRamWriteU8(0,CLEAN_IDS+cell,tile);
    attributes[cell]=palette|(!new_scene && Incremental()?128:0);
    vram[cell]=slot|128;
}
static void ChangedBackground(void) {
    for (uint8_t row=0;row<18;++row) {
        if (!(dirty_rows[row>>3] & (1<<(row&7)))) continue;
        uint16_t base=(uint16_t)row*20;
        SpiRamReadInto(0,DESIRED_IDS+base,staging,20);
        SpiRamReadInto(0,CLEAN_IDS+base,staging+20,20);
        for (uint8_t x=0;x<20;++x)
            if (staging[x]!=staging[20+x]) Background(base+x,staging[x]);
        if (new_scene) {
            Flush();
            memset(vram,255,360); live_count=0;
        }
    }
    memset(dirty_rows,0,sizeof(dirty_rows));
}
/* Scanout masks palette indices to three bits. Bit 7 tracks changed cells. */
static uint8_t SpriteCells(const struct MoleSprite *s,uint8_t mark) {
    int16_t x=s->x,y=s->y;
    if(x>248)x-=256;if(y>248)y-=256;
    if(x>=160||y>=144||x<=-8||y<=-8)return 0;
    if(mark) {
        if(mark==1) {
            SpriteRead(s,34,8);
        }
        uint8_t col=x<0?0:x/8,shift=x<0?0:x&7;
        uint8_t row=y<0?-y:0;
        while(row<8 && y+row<144) {
            uint8_t dy=y+row,end=row+8-(dy&7),mask=0;
            if(end>8)end=8;if(y+end>144)end=144-y;
            do{mask|=staging[row++];}while(row<end);
            if(x<0)mask>>=-x;
            uint16_t cell=(uint16_t)(dy/8)*20+col;
            if((uint8_t)(mask<<shift))attributes[cell]|=128;
            if(col<19 && (mask>>(8-shift)))attributes[cell+1]|=128;
        }
        return 1;
    }
    uint8_t left=x<0?0:x/8,right=x>152?19:(x+7)/8;
    uint8_t top=y<0?0:y/8,bottom=y>136?17:(y+7)/8,dirty=0;
    for(uint8_t row=top;row<=bottom;++row)for(uint8_t col=left;col<=right;++col) {
        uint16_t cell=(uint16_t)row*20+col;
        dirty|=attributes[cell]&128;
    }
    return dirty;
}
static void ChangedSprites(uint8_t fresh) {
    struct MoleSprite old[8];
    for(uint8_t base=0;base<32;base+=8) {
        uint8_t changed=0;
        SpiRamReadInto(0,PREVIOUS_SPRITES+base*4,old,sizeof(old));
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
        if(changed)SpiRamWriteFrom(0,PREVIOUS_SPRITES+base*4,mole_sprites+base,sizeof(old));
    }
    previous_visible=visible;
    for(uint16_t cell=0;cell<360;++cell)
        if(attributes[cell]&128)Cache(cell);
}
static void DrawSprite(const struct MoleSprite *s) {
    if(Incremental() && !SpriteCells(s,0))return;
    int16_t sx=s->x, sy=s->y;
    if (sx>248) sx-=256;
    if (sy>248) sy-=256;
    if (sx>=160 || sy>=144 || sx<=-8 || sy<=-8) return;
    if (s->tileIndex>=sprite_count) { Fail(8); return; }
    SpriteRead(s,0,MOLE_SPI_SPRITE_BYTES);
    if (!staging[32]) return; /* An empty piece never allocates a cache tile. */
    int16_t l=sx+(staging[32]&15), r=sx+(staging[32]>>4);
    int16_t t=sy+(staging[33]&15), b=sy+(staging[33]>>4);
    if (r<=0 || b<=0 || l>=160 || t>=144) return;
    uint8_t left=l<0?0:l, right=r>160?160:r;
    uint8_t top=t<0?0:t, bottom=b>144?144:b;
    for (uint8_t ty=top/8;ty<=(bottom-1)/8;++ty) {
        for (uint8_t tx=left/8;tx<=(right-1)/8;++tx) {
            uint8_t x=left>tx*8?left:tx*8;
            uint8_t end=right<(tx+1)*8?right:(tx+1)*8;
            uint8_t y=top>ty*8?top:ty*8;
            uint8_t yend=bottom<(ty+1)*8?bottom:(ty+1)*8;
            uint8_t mask=(uint8_t)((255u>>(8-(end-x)))<<(x-sx));
            /* Stop at the first visible row instead of scanning every row
             * twice. Cache() leaves the shared source staging buffer intact. */
            while (y<yend && !(staging[34+y-sy]&mask)) ++y;
            if (y==yend) continue;
            uint16_t cell=(uint16_t)ty*20+tx;
            if(Incremental() && !(attributes[cell]&128))continue;
            uint8_t slot=Cache(cell);
            if (slot==255) return;
            vram[cell]=slot;
            for (;y<yend;++y)
                if (staging[34+y-sy]&mask)
                    MoleBlitRow(staging+(y-sy)*4,pixels[slot]+(y&7)*4,x-sx,x&7,end-x);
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
    sprite_count=U16(staging+12);
    uint32_t sprite_offset=U32(staging+16);
    uint32_t sprite_bytes=U32(staging+20);
    uint32_t expected_crc=U32(staging+28), crc=0xffffffffUL;
    for (uint32_t at=32;at<file_size;) {
        uint8_t count=file_size-at>sizeof(staging)?sizeof(staging):file_size-at;
        if (!Read(at,staging,count)) return 0;
        for (uint8_t i=0;i<count;++i) {
            crc^=staging[i];
            for (uint8_t bit=0;bit<8;++bit) crc=(crc>>1)^((crc&1)?0xedb88320UL:0);
        }
        at+=count;
    }
    if ((crc^0xffffffffUL)!=expected_crc) { Fail(9); return 0; }
    if (!sprite_count || sprite_bytes!=(uint32_t)sprite_count*4*MOLE_SPI_SPRITE_BYTES ||
            sprite_bytes>42840UL || !Load(sprite_offset,SPRITE_ATLAS,sprite_bytes) ||
            !Load(sprite_offset+sprite_bytes,VS_DATA,MOLE_SPI_DATA_SIZE)) {
        Fail(3); return 0;
    }
    return 1;
}
void MoleVideoBegin(void) {
    live_busy=1; live_count=0;
    if (live_error) return;
    if(!Incremental())for(uint8_t i=0;i<previous_count;++i)Cache(cells[i]);
}
void MoleVideoScene(uint8_t scene) {
    if (live_error) return;
    if(preserve_scene && scene==scene_id && !new_scene){preserve_scene=0;return;}
    preserve_scene=0;
    if (scene!=scene_id) {
        live_enabled=0;
        if (!scene || scene>MOLE_SPI_SCENE_COUNT || !Read(32+(uint16_t)(scene-1)*16,staging,16)) { Fail(3); return; }
        uint32_t at=U32(staging), size=U32(staging+8);
        tile_count=U16(staging+4);
        if (tile_count>220 || U16(staging+6)!=33 || size!=488+(uint32_t)tile_count*33 ||
                !Read(at,live_palette,128) || !Load(at+128,TEMPLATE_IDS,360) ||
                !Load(at+488,TILE_ATLAS,tile_count*33)) { Fail(3); return; }
        scene_id=scene; new_scene=1; previous_count=live_count=0;
        memset(vram,255,360);
        memset(staging,255,20);
        for (uint16_t cell=0;cell<360;cell+=20) SpiRamWriteFrom(0,CLEAN_IDS+cell,staging,20);
    }
    if (new_scene) {
        CopyIds(TEMPLATE_IDS,DESIRED_IDS);
        memset(dirty_rows,255,sizeof(dirty_rows));
    } else {
        /* Only stamped rows can differ from the unchanged scene template. */
        for (uint8_t row=0;row<18;++row) {
            uint8_t mask=1<<(row&7);
            if (!(overlay_rows[row>>3]&mask)) continue;
            uint16_t at=(uint16_t)row*20;
            SpiRamReadInto(0,TEMPLATE_IDS+at,staging,20);
            SpiRamWriteFrom(0,DESIRED_IDS+at,staging,20);
            dirty_rows[row>>3]|=mask;
        }
    }
    memset(overlay_rows,0,sizeof(overlay_rows));
}
void MoleVideoTransition(void) {
    if (live_error) return;
    live_enabled=0; new_scene=1; previous_count=live_count=0;
    memset(vram,255,360); memset(staging,255,20);
    for (uint16_t cell=0;cell<360;cell+=20) SpiRamWriteFrom(0,CLEAN_IDS+cell,staging,20);
}
void MoleVideoSetTile(uint8_t x, uint8_t y, uint8_t tile) {
    if (live_error) return;
    if (x>=20 || y>=18 || tile>=tile_count) { Fail(7); return; }
    SpiRamWriteU8(0,DESIRED_IDS+(uint16_t)y*20+x,tile);
    dirty_rows[y>>3] |= 1<<(y&7);
    overlay_rows[y>>3] |= 1<<(y&7);
}
void MoleVideoFieldRow(uint8_t y,const uint8_t *kinds,const uint8_t *stamps) {
    if(live_error)return;
    uint16_t at=(uint16_t)y*20;
    SpiRamReadInto(0,TEMPLATE_IDS+at,staging,40);
    for(uint8_t x=0;x<9;++x)if(kinds[x]!=255){
        const uint8_t *p=stamps+kinds[x]*4;
        staging[1+x*2]=pgm_read_byte(p);staging[2+x*2]=pgm_read_byte(p+1);
        staging[21+x*2]=pgm_read_byte(p+2);staging[22+x*2]=pgm_read_byte(p+3);
    }
    for(uint8_t row=0;row<2;++row){
        SpiRamReadInto(0,DESIRED_IDS+at,staging+40,20);
        if(memcmp(staging+row*20,staging+40,20)){
            SpiRamWriteFrom(0,DESIRED_IDS+at,staging+row*20,20);
            dirty_rows[y>>3]|=1<<(y&7);overlay_rows[y>>3]|=1<<(y&7);
        }
        ++y;at+=20;
    }
}
uint8_t MoleVideoGetTile(uint8_t x, uint8_t y) {
    if (x>=20 || y>=18) return 255;
    return SpiRamReadU8(0,DESIRED_IDS+(uint16_t)y*20+x);
}
void MoleVideoMoveSprite(uint8_t start, uint8_t x, uint8_t y, uint8_t w, uint8_t h) {
    if (start+w*h>32) { Fail(8); return; }
    for (uint8_t yy=0;yy<h;++yy) for (uint8_t xx=0;xx<w;++xx) {
        mole_sprites[start].x=x+xx*8;
        mole_sprites[start++].y=y+yy*8;
    }
}
void MoleVideoSprites(bool on) { visible=on; }
void MoleVideoPresent(void) {
    if (!live_error) {
        ChangedBackground();
        if(Incremental())ChangedSprites(new_scene);
        new_scene=0;
        if (visible) for (uint8_t i=0;i<32;++i) DrawSprite(mole_sprites+i);
        if (live_count>live_peak) live_peak=live_count;
        Flush();
        previous_count=0;
        if(Incremental()) {
            for(uint16_t cell=0;cell<360;++cell){vram[cell]=255;attributes[cell]&=127;}
        } else for(uint8_t i=0;i<live_count;++i) {
            uint16_t cell=cells[i];
            if(!(vram[cell]&128))cells[previous_count++]=cell;
            vram[cell]=255;
        }
        ++live_updates;
    }
    live_busy=0;
    GuardCheck();
    if (!live_error) live_enabled=1;
}
