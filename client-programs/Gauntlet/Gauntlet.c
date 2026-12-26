/* First-level SD -> SPI RAM -> visible descriptor grid bring-up. */
#include <uzebox.h>
#include "spi-small.h"
extern u8 GameBit(u8 bit);
extern u8 PairEncode(u8 pair);
#include "bootfs.h"
#if GAUNTLET_BL5
asm(".global gauntlet_bl5\n.set gauntlet_bl5,1");
#else
asm(".global gauntlet_bl5\n.set gauntlet_bl5,0");
#endif
#include <string.h>
#include <util/crc16.h>
#include "audio/2a03.h"
#include "audio/game_audio.h"
#include "audio/speech.h"
#include "monsters.h"
#include "link.h"
#include "saves.h"
#include "preview.h"
#include "monster-animation.h"
#include "special-art.h"
#if GAUNTLET_COLOR_WORDS
#include "experiments/full-color/word-game.h"
#endif
extern void SpiCopy(u32 source,u32 destination,u16 count);
#include "default/level.h"
#include "player_codec.h"
#include "characters.h"
#include "wall_data.h"
/* Foreground assembly uses bank-zero attributes and the exported tile base. */
typedef char ForegroundSpiLayout[(LEVEL_STRIDE==134 && LEVEL_TILES==32 && LEVEL_ATTR+LEVEL_MAP_W*LEVEL_MAP_H<=65536UL)?1:-1];
typedef char LevelSectorBudget[((LEVEL_PACK_SIZE+511)/512<256)?1:-1];
typedef char MusicCueGap[(LEVEL_PACK_SIZE+NES_MUSIC_SIZE<=119895UL)?1:-1];
typedef char RuntimeSpiBudget[(LEVEL_PACK_SIZE+NES_MUSIC_SIZE<=120000UL && HERO_SPI_END<=131072UL)?1:-1];

extern u8 s240_lut[],s240_workspace[];
extern u8 s240_cache[],s240_pair_lut[],s240_hud_map[];
extern volatile u8 sync_phase;
extern const u16 s240_map_rows[] PROGMEM;
volatile u8 s240_enabled,s240_busy,s240_missed,s240_error,s240_fine,s240_yfine;
volatile u8 s240_yields;
#if !GAUNTLET_TAS_COMPAT
volatile u16 s240_frames;
volatile u16 s240_x __attribute__((nocommon)),s240_y __attribute__((nocommon));
#else
volatile u16 s240_frames,s240_x,s240_y;
#endif
u8 s240_address[3],s240_stride_lo,s240_stride_hi;
#if GAUNTLET_WRAP_RENDERER
u8 w_delta,w_head,w_groups;
/* Wrapped world lines use a table-selected head; HUD always forces fine=0. */
#define w_column s240_fine
u16 w_mixer,w_entry_bg;
extern const u16 w_heads[],w_entries[],w_mixers[] PROGMEM;
#define WrapOff() (w_delta=0)
#else
#define WrapOff() ((void)0)
#endif
volatile u8 gauntlet_ready,gauntlet_spi_banks;
volatile u16 gauntlet_vram_updates;
GAME_STATE u8 gauntlet_level,gauntlet_level_request=255;
GAME_STATE u8 gauntlet_frontend,gauntlet_frontend_skip;
u8 gauntlet_demo;
#if GAUNTLET_UZENET
u8 gauntlet_online;
#endif
#define DEMO_INPUTS 123328UL
static u16 demo_position;
static u8 demo_wait,demo_input;
GAME_STATE u16 gauntlet_asset_crc;
u8 level_marker_tile=248;
static u8 cached_x=255,cached_y=255;
static u8 sprite_count;
static u8 sprite_cells[60];
#if !GAUNTLET_TAS_COMPAT
extern u8 nes_cache_prefix;
extern u8 plate_present;
#endif
/* Level-static palette tables avoid an SPI fetch on every composed frame. */
static u8 hero_colors[16],hero_background[32],hero_maps[16];
static u8 hud_valid,hud_inventory;
/* Cosmetic only: never serialized, counted by rendered gameplay updates. */
static u8 join_notice;
static u16 hud_treasure,hud_health;

/* Mount/file state borrows the inactive renderer workspace during loading. */
#define fs (*(FATFS *)(void *)s240_workspace)

#if GAUNTLET_BL5 && !GAUNTLET_TAS_COMPAT
_Static_assert(sizeof(FATFS)==41&&__builtin_offsetof(FATFS,fsize)==23,"Cold assembly filesystem workspace");
#endif

/* Independent of SD, SPI RAM, level palettes and sprite assets. */
#if GAUNTLET_BL5 && !GAUNTLET_TAS_COMPAT
static const u8 error_font[26][5] PROGMEM={
{126,9,9,9,126},
{127,73,73,73,54},
{62,65,65,65,34},
{127,65,65,65,62},
{127,73,73,73,65},
{127,9,9,9,1},
{62,65,73,73,122},
{127,8,8,8,127},
{0,65,127,65,0},
{48,64,65,63,1},
{127,8,20,34,65},
{127,64,64,64,64},
{127,2,12,2,127},
{127,2,4,8,127},
{62,65,65,65,62},
{127,9,9,9,6},
{62,65,81,33,94},
{127,9,25,41,70},
{70,73,73,73,49},
{1,1,127,1,1},
{63,64,64,64,63},
{31,32,64,32,31},
{63,64,56,64,63},
{99,20,8,20,99},
{3,4,120,4,3},
{97,81,73,69,67}};
#else
static const u8 error_font[26][7] PROGMEM={
{14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},
{30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
{14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
{7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
{17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},
{30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
{17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
{17,17,10,4,4,4,4},{31,1,2,4,8,16,31}};
#endif
#if GAUNTLET_BL5 && !GAUNTLET_TAS_COMPAT
extern void GameError(u8 code);
#else
void GameError(u8 code){
    FadeIn(0,false);
    s240_enabled=0;s240_busy=0;ApuSilence();SpeechEnabled=0;
    /* Repeated error words share flash, including when SD is unavailable. */
    static const char words[] PROGMEM=
        "LINK \0"
        "SD \0"
        "SPI \0"
        "LEVEL \0"
        "MUSIC \0"
        "MENU \0"
        "HERO \0"
        "MAP \0"
        "SPEECH \0"
        "GUI \0"
        "RETRY\0"
        "INIT\0"
        "RAM\0"
        "FILE\0"
        "READ\0"
        "DATA\0"
        "INDEX\0"
        "ASSETS\0"
        "COLORS\0"
        ;
    static const u8 word_offsets[] PROGMEM={0,6,10,15,22,29,35,41,46,54,59,65,70,74,79,84,89,95,102};
    static const u8 messages[] PROGMEM={0,17,34,51,52,53,54,67,68,7,0,83,84,85,99,100,101,104,115,116,117,131,132,147,148};
#if GAUNTLET_BL5
    if(code==1&&!BootFsAvailable())code=25;
    if(code>25)code=0;
    u8 message=pgm_read_byte(messages+(code==25?0:code));
    const char *prefix=code==25?PSTR("BOOTLOADER "):words+pgm_read_byte(word_offsets+(message>>4));
    const char *suffix=code==25?PSTR("REQUIRED"):words+pgm_read_byte(word_offsets+10+(message&15));
#else
    if(code>24)code=0;
    u8 message=pgm_read_byte(messages+code);
    const char *prefix=words+pgm_read_byte(word_offsets+(message>>4));
    const char *suffix=words+pgm_read_byte(word_offsets+10+(message&15));
#endif
    u8 split=strlen_P(prefix)+4,length=split+strlen_P(suffix),left=(32-length)/2;
    memset(s240_pair_lut,0,256);
    for(u8 x=0;x<length;++x){
        u8 c=pgm_read_byte(x<4?PSTR("ERR ")+x:x<split?prefix+x-4:suffix+x-split);
        if(c>='A'&&c<='Z')for(u8 y=0;y<7;++y)
            s240_pair_lut[y*32+left+x]=pgm_read_byte(&error_font[c-'A'][y])<<3;
    }
    SetRenderingParameters(100,8);s240_enabled=2;
    asm volatile(".global gauntlet_error_ready\ngauntlet_error_ready:" ::: "memory");
}

#endif

extern u16 GameCrc16(u16 crc,u8 value);

/* Share cold SD checks and CRC loops across world and menu loaders. */
u8 __attribute__((noinline)) ReadExact(void *buffer,u16 count){
    UINT got;
    return pf_read(buffer,count,&got)==FR_OK&&got==count;
}
extern u16 BlockCrc(u16 crc,const u8 *buffer,u16 count);

static inline __attribute__((always_inline)) void ReadBulk(u32 address,void *dst,u16 count){
    SpiRamReadInto(address>>16,(u16)address,dst,count);
}
#define Read(a,p,n) do {if(__builtin_constant_p(n)&&(n)==1){u32 spi_read_address=(a);*(u8 *)(p)=SpiRamReadU8(spi_read_address>>16,(u16)spi_read_address);}else ReadBulk(a,p,n);} while(0)
#define Write(a,p,n) do {if(__builtin_constant_p(n)&&(n)==1){u32 spi_write_address=(a);SpiRamWriteU8(spi_write_address>>16,(u16)spi_write_address,*(u8 *)(p));}else WriteBulk(a,p,n);} while(0)
/* These bounded arrays never cross banks. Keep their offsets 16-bit. */
#define Read0(a,p,n) do{if(__builtin_constant_p(n)&&(n)==1)*(u8 *)(p)=SpiRamReadU8(0,(a));else SpiRamReadInto(0,(a),(p),(n));}while(0)
#define Write0(a,p,n) do{if(__builtin_constant_p(n)&&(n)==1)SpiRamWriteU8(0,(a),*(u8 *)(p));else SpiRamWriteFrom(0,(a),(p),(n));}while(0)
#define Read1(a,p,n) do{if(__builtin_constant_p(n)&&(n)==1)*(u8 *)(p)=SpiRamReadU8(1,(a));else SpiRamReadInto(1,(a),(p),(n));}while(0)
#define Write1(a,p,n) do{if(__builtin_constant_p(n)&&(n)==1)SpiRamWriteU8(1,(a),*(u8 *)(p));else SpiRamWriteFrom(1,(a),(p),(n));}while(0)
static inline __attribute__((always_inline)) void WriteBulk(u32 address,void *src,u16 count){
    SpiRamWriteFrom(address>>16,(u16)address,src,count);
}
/* Sequential assets share a bounded sector buffer in the inactive renderer. */
static u8 __attribute__((noinline)) StreamAsset(u32 address,u32 remaining,u16 *crc){
    u8 *block=s240_workspace+sizeof(FATFS);
    while(remaining){
        u16 n=remaining>512?512:remaining;
        if(!ReadExact(block,n))return 1;
        if(crc)*crc=BlockCrc(*crc,block,n);
        if(address!=0xffffffffUL){Write(address,block,n);address+=n;}
        remaining-=n;
    }
    return 0;
}
extern u8 PackedAsset(void *input,u16 address,u16 size,u8 bank);
/* Validate compressed bytes before opening the output SPI transaction. The
 * existing streaming CRC needs no permanent SRAM or second decoder. */
u8 __attribute__((noinline)) CompressedAsset(u16 address,u16 size,u8 bank){
    u8 *block=s240_workspace+sizeof(FATFS);
    if(!ReadExact(block,4))return 1;
    u16 bytes=*(u16 *)(void *)block,expected=*(u16 *)(void *)(block+2),crc=65535;
    u32 start=fs.fptr;
    if(!bytes||StreamAsset(0xffffffffUL,bytes,&crc)||crc!=expected||pf_lseek(start)!=FR_OK)return 1;
    return PackedAsset(block,address,size,bank);
}
extern void Descriptor(u8 x,u8 y,u8 palette);
/* Burst four adjacent pixels per scanline for a 16x16 update. The foreground
 * renderer is excluded by s240_busy until both metadata and pixels are ready. */
extern void ReadTile(u8 ref,void *dst,const u8 *lut,u8 phase);
extern void StampRows(u32 address,const u8 *tiles,u8 bytes,u8 mirror_bytes);
extern void Stamp(u8 x,u8 y,const u8 *refs,const u8 *pal,u8 mask);
_Static_assert(LEVEL_MAP==4128UL && LEVEL_ATTR==7968UL &&
    LEVEL_PANORAMA==16384UL && LEVEL_STRIDE==134UL,"Assembly stamp SPI layout");
extern void LevelRestorePart(u8 x,u8 y,u8 mask);
_Static_assert(LEVEL_MAP_W==64 && LEVEL_BASE_MAP==80704UL &&
    LEVEL_BASE_ATTR==84544UL,"Assembly terrain-restore layout");
void LevelRestore(u8 x,u8 y){LevelRestorePart(x,y,15);}
#define WALL_QUEUE 120236UL
extern u8 WallPresent(u8 x,u8 y);
_Static_assert(LEVEL_NES_RAM==97088UL && LEVEL_INTERACTION==11840UL &&
    LEVEL_OBJECT_KIND==15808UL,"Assembly wall-neighbor SPI layout");
extern void LevelWallRemoved(u8 x,u8 y);
asm(".global wall_dx, wall_dy, wall_shape, wall_shape_rows, Stamp, bg_encode");
_Static_assert(sizeof(wall_dx)==8 && sizeof(wall_dy)==8 &&
    sizeof(wall_shape_rows)==32 && sizeof(wall_shape)==104 &&
    WALL_QUEUE==120236UL && LEVEL_WALL_ART==107804UL &&
    LEVEL_BASE_MAP==80704UL && LEVEL_BASE_ATTR==84544UL,"Assembly wall redraw layout");
extern u8 LevelWallTick(void);
/* Mode 2 shares backing-map writes, then performs the ordinary full restore. */
/* LevelObject uses the shared assembly entry below. */
extern u8 FloorVisibleMask(u16 cell);
_Static_assert(LEVEL_BASE_MAP==80704UL && LEVEL_MAP==4128UL &&
    LEVEL_BASE_ATTR==84544UL && LEVEL_ATTR==7968UL,"Assembly floor mask layout");
/* LevelFloorFlash and its mode-two LevelObject entry are in foreground.S. */
extern void MonsterArt(u8 kind,u8 direction,u8 *art);
_Static_assert(LEVEL_OBJECT_ART==107424UL && LEVEL_TELEPORTER_ART==11821UL &&
    LEVEL_DRAGON_TAIL_ART==97408UL && LEVEL_SLIME_ART==108180UL &&
    LEVEL_SORCERER_ART==107384UL && LEVEL_ENEMY_ART==16192UL,
    "Assembly monster art bank layout");
/* LevelMonster art/palette setup is implemented in foreground.S. */
/* Restore descriptors before world edits/camera refresh. Sprite pixels only
 * touch the existing SRAM tile cache, never the SPI map or panorama. */
extern void RestoreSpriteCells(const u8 *cells,u8 count);
/* PlayerSpritesRestore is implemented in foreground.S. */
asm(".global sprite_count, sprite_cells");
extern void SpriteCell(u8 x,u8 y,u8 palette,u8 slot);
/* Decode a world tile for either a hero or projectile sprite cell. */
extern void ExpandSpriteTile(const u8 *raw,const u8 *palette,u8 *dst);
extern void CopySpriteTile(const u8 *src,u8 *dst);
asm(".global cached_x, cached_y, hero_background, hero_colors");
typedef char SpriteBackgroundLayout[LEVEL_TILES==32&&LEVEL_MAP==4128?1:-1];
extern u8 SpriteBackground(u8 x,u8 y,u8 pal);
/* H=health / K=keys / T=treasure. Fourteen fixed cache tiles supply the
 * dedicated top raster row; they never participate in world descriptors. */

#define GUI_WORLD (LEVEL_PLAYER_FRAMES+16)
#define GUI_FRONT 117700UL
_Static_assert(GUI_WORLD>=65536UL&&GUI_WORLD+513<=131072UL&&
               GUI_FRONT>=65536UL&&GUI_FRONT+513<=131072UL,"Cold GUI bank-one bounds");
#define HUD_FONT_SPI 130690UL
_Static_assert(MONSTER_ANIMATION_TILES>=HERO_SPI_END&&
    MONSTER_ANIMATION_TILES+MONSTER_ANIMATION_SIZE<=HUD_FONT_SPI,
    "Monster animation must fit the 128K SPI gap");
typedef char HudSpiBudget[(HUD_FONT_SPI+378<=131072UL)?1:-1];
static u8 __attribute__((noinline)) HudByte(u8 c,u8 y){
    return SpiRamReadU8(1,(u16)HUD_FONT_SPI+(u16)c*8+y);
}
#if GAUNTLET_TAS_COMPAT
static const u8 hud_pair[4] PROGMEM={0,9,10,135};
#else
/* Fill existing codec alignment padding with live constants. */
static const u8 hud_pair[4] __attribute__((section(".progmem.data.bg_encode")))={0,9,10,135};
#endif
static const u8 timer_pair[4] PROGMEM __attribute__((used))={0,5,80,85};
extern void MonoTile(const u8 *bits,u8 *dst,u16 stride,const u8 *pairs);
extern void HudDraw(u8 length);
/* Shared by normal inventory and join progress. Read the entire glyph in one
 * SPI transaction; scratch 48..55 is outside text and the 14-entry glyph list. */
extern void HudGlyph(u8 c,u8 slot);
asm(".global error_font, hud_pair");
void __attribute__((noinline,optimize("tree-ter"))) FireballArt(void){
    u8 *art=s240_pair_lut,*bg=art+128;
    art[153]=0;
    /* Preserve both NES bitplanes: bright core and red edge. */
    Read(LEVEL_PLAYER_FRAMES,bg,16);
    extern void FireballPixels(const u8 *bg,u8 *art);
    FireballPixels(bg,art);
}
/* The pair sequence is triangular: i, then (i,j) for every j>i.
 * Reconstructing it from 16 colors avoids reading 257 SPI bytes per frame. */
extern void PairLut(u8 *dst,const u8 *pool);
static void __attribute__((noinline)) RestorePairLut(void){
#if !GAUNTLET_COLOR_WORDS
    /* The level palette survives the borrowed composition scratch. */
    PairLut(s240_pair_lut,hero_colors);
#endif
}
#if GAUNTLET_DEADLINE_YIELD
extern u8 RenderDeadline(u8 reserve_lines);
/* Only complete render batches may publish: no live LUT scratch or SPI
 * operation may cross this call. Preserve descriptor-window ownership mode.
 * A published partial frame still counts as a deadline miss. */
static u8 __attribute__((used,noinline)) RenderCheckpoint(u8 reserve_lines){
#if GAUNTLET_COLOR_WORDS
    (void)reserve_lines;return 0; /* Publish only after the word frame owns no scratch/SPI. */
#else
    if(!RenderDeadline(reserve_lines))return 0;
    u8 busy=s240_busy;
    RestorePairLut();
    u16 frames=s240_frames;
    ClearVsyncFlag();s240_busy=0;
    asm volatile(".global gauntlet_partial_ready\ngauntlet_partial_ready:" ::: "memory");
    WaitVsync(1);
    s240_busy=busy;
    /* A late fallback blank may have set the flag before publication.
     * Count only a partial frame that actually reached active scanout;
     * the raster already counted any fallback blank itself. */
    if(s240_frames!=frames){++s240_missed;++s240_yields;}
    return 1;
#endif
}
/* LUT publication overwrites composition scratch, including the background
 * decode palettes. Each resumed batch reloads this small immutable block. */
static void __attribute__((used,noinline)) RenderResume(void){
    Read1((u16)HERO_PALETTES+32,s240_pair_lut+160,32);
    s240_pair_lut[153]=s240_pair_lut[155]=0;
}
#endif
/* Export codec symbols for the foreground-only row compositor. */
asm(".global pair_decode");
#if !GAUNTLET_TAS_COMPAT
/* Keep the existing codec table for the default assembly compositor. */
static const u8 pair_encode[256] PROGMEM __attribute__((used));
asm(".global pair_encode");
#endif
extern void ComposeHeroRow(const u8 *source,const u8 *slots,u8 *row,u8 fx,u8 flash,u8 pairs);
#if !GAUNTLET_TAS_COMPAT
extern void ComposeHeroRows(const u8 *source,const u8 *slots,u8 fx,u8 fy,u8 flash,u8 height);
#endif
extern u8 ProjectileRowMask(const u8 *source,u8 fx);
extern void ProjectileSlots(u8 left,s16 top,u8 *slots);
extern void ComposeProjectile(s16 px,s16 py);
extern void DrawShots(u8 budget);
_Static_assert(ENEMY_SHOT_COUNT==10 && HERO_ARROWS==129536UL && sizeof(Shot)==6,
               "Assembly shot drawing layout");
extern void HeroSlots(u16 px,u16 py,u8 height,u8 *slots);
extern void Decimal(u8 *end,u16 value,u8 count);
extern void DecimalAscii(u8 *end,u16 value,u8 count);
extern void HudInventoryText(u16 health,u16 treasure);
extern void PlayerRenderSwap(void);
#include "special-draw.inc"
#if GAUNTLET_TAS_COMPAT || GAUNTLET_C_REFERENCE
void __attribute__((optimize("tree-ter"))) PlayerSpritesDraw(void){
    if(!player_enabled)return;
    if(dragon_scene){SpecialDraw();return;}
    /* LUT is borrowed only while scanout is locked. Avoid another SRAM buffer. */
    u8 *art=s240_pair_lut,*slots=art+144;
    art[153]=art[155]=0;
    Read1((u16)HERO_PALETTES+32,art+160,32);
    u8 players=player_count,total=players+(room_frames!=0);
    for(u8 who=0;who<total;++who){
    u8 timer=who==players,second=who==1&&!timer,height=timer?8:16;
    if(second)PlayerRenderSwap();
    u16 px=timer?s240_x+112:player_px,py=timer?s240_y+24:player_py;
#if GAUNTLET_LOCAL_PREVIEW
    HeroPreview preview={px,py,player_pose};
    if(!who)PreviewLocal(&preview);
    px=preview.x;py=preview.y;
#endif
    /* Extend coordinates around the cached window, then mask only map reads. */
    u16 relative=(px-cached_x*8+16)&511;
    px=(cached_x+64)*8+relative-16;
    if((!timer&&(!player_health||player_pose==255||(player_exit&&player_transition==1)))||relative>=264||
       py+height-1<(cached_y+1)*8U||py>=(cached_y+25)*8U){
        if(second)PlayerRenderSwap();continue;
    }
#if GAUNTLET_DEADLINE_YIELD
    if(RenderCheckpoint(5))RenderResume();
    /* Background copies form a complete, displayable batch. Load hero art
     * afterward so publication need not preserve a 128-byte scratch image.
     * Rebuilding the tiny slot list reuses the already allocated cells. */
    HeroSlots(px,py,height,slots);
    /* Aligned wizard/elf batches reserve seven/six lines, including hurt
     * colours and publication. Other paths retain eight lines. All 24
     * poses were measured; see DEADLINE_OPTIMIZATION.md. */
    if(RenderCheckpoint(((px|py)&7)||player_class<2?8:9-player_class)){
        RenderResume();HeroSlots(px,py,height,slots);
    }
#endif
    if(timer){
        u8 seconds=(room_frames+59)/60;
        for(u8 digit=0;digit<2;++digit){
            u8 number=digit?seconds%10:seconds/10;
            SpiReadSmall1((u16)HUD_FONT_SPI+(u8)(number<<3),art+192,8);
            MonoTile(art+192,art+digit*4,8,timer_pair);
        }
    }else Read1((u16)HERO_FRAMES+(u16)(who^view_player)*3072+(u16)
#if GAUNTLET_LOCAL_PREVIEW
        preview.pose
#else
        player_pose
#endif
        *128,art,128);
#if !GAUNTLET_DEADLINE_YIELD
    HeroSlots(px,py,height,slots);
#endif
    /* Background copies are safe only before any pixels are composited. */
    art[155]=0;
    u8 fx=px&7,fy=py&7,hurt=!timer&&PlayerHurt()&&(monster_tick&4);
#if !GAUNTLET_TAS_COMPAT
    u8 flash=hero_colors[16];if(who^view_player)flash>>=4;flash&=15;
#else
    u8 flash=(hero_colors[16]>>((who^view_player)?4:0))&15;
#endif
#if !GAUNTLET_TAS_COMPAT
    ComposeHeroRows(art,slots,fx,fy,hurt?(flash|128):0,height);
#else
    for(u8 y=0;y<height;++y){
        u8 yy=y+fy;
        ComposeHeroRow(art+(u16)y*8,slots+(yy>>3)*3,
            s240_cache+(u16)(yy&7)*256,fx,hurt?(flash|128):0,8);
    }
#endif
    if(second)PlayerRenderSwap();
    }
    SpecialDraw();
    asm volatile(".global gauntlet_draw_shots\ngauntlet_draw_shots:" ::: "memory");
#if GAUNTLET_DEADLINE_YIELD
    extern u8 ShotReserve(void);
    if(RenderCheckpoint(ShotReserve()))RenderResume();
#endif
    /* Character projectiles, centered on the swept point collision core. */
    /* Share the remaining composition budget among fireballs and lobbed shots.
     * Rotate the starting slot, then wrap; advance priority across both
     * parity groups instead of repeatedly reversing the same order. */
#if GAUNTLET_DEADLINE_YIELD
    DrawShots(!render_enemy_shots||!hud_valid||s240_busy==2?0:player_count==2?1:2);
#else
    DrawShots(!hud_valid||s240_busy==2?0:player_count==2?1:2);
#endif
    asm volatile(".global gauntlet_draw_hud\ngauntlet_draw_hud:" ::: "memory");
    /* Cached name pixels need no transfer or composition while play resumes.
     * Loading/menu transitions invalidate the cache and cancel the notice. */
#if !GAUNTLET_TAS_COMPAT
    extern void HudUpdate(void);
    HudUpdate();
#else
    if(!hud_valid)join_notice=0;
    if(join_notice && !--join_notice)hud_valid=0;
    /* Cache raw values. Decimal already emits only the requested low digits,
     * so unchanged HUD frames need neither modulo division nor font work. */
    u16 treasure=player_treasure,health=player_health;
    if(!join_notice && (!hud_valid||hud_inventory!=((player_keys<<4)|player_bombs)||hud_treasure!=treasure||hud_health!=health)){
#if GAUNTLET_DEADLINE_YIELD
        RenderCheckpoint(14);
#endif
        /* Deduplicate glyphs in LUT scratch: 18 columns still use <=14 tiles. */
        HudInventoryText(health,treasure);
        HudDraw(18);
        hud_inventory=(player_keys<<4)|player_bombs;hud_treasure=treasure;hud_health=health;hud_valid=1;
    }
    RestorePairLut();
#endif
}
#else
extern void PlayerSpritesDraw(void);
asm(".global timer_pair");
_Static_assert(HERO_FRAMES==120256UL && HERO_PALETTES==126912UL && HUD_FONT_SPI==130690UL,"Assembly hero draw asset addresses");
#endif
#if !GAUNTLET_TAS_COMPAT
asm(".global join_notice, hud_valid, hud_inventory, hud_health, hud_treasure, RestorePairLut");
#if GAUNTLET_DEADLINE_YIELD
asm(".global RenderCheckpoint,RenderResume");
#endif
#endif
/* Paused-world Uzenet UI. The transfer must leave live render storage intact.
 * 100 means the complete join (including rebuild/barrier), not just reception.
 * The next normal sprite draw restores inventory because hud_valid is cleared. */
void LinkJoinProgress(u8 percent){
    if(percent>100)percent=100;
    ClearVsyncFlag();WaitVsync(1);s240_busy=1;
    static const u8 message[] PROGMEM={29,34,28,33,12,38,44,33,22,12,0,0,0,46};
    memcpy_P(s240_pair_lut,message,sizeof(message));
    Decimal(s240_pair_lut+13,percent,3);
    if(percent<100)s240_pair_lut[10]=12;
    if(percent<10)s240_pair_lut[11]=12;
    HudDraw(sizeof(message));RestorePairLut();hud_valid=0;s240_busy=0;
}
/* Accept a bounded DISPLAY_NAME payload, not a NUL-terminated string. The
 * caller fetches it outside input exchanges and calls after shared readiness.
 * Thirteen name glyphs plus blank fit the existing fourteen HUD tiles. */
void LinkJoined(const u8 *name,u8 length){
    ClearVsyncFlag();WaitVsync(1);s240_busy=1;
    if(length>13)length=13;
    u8 visible=0;
    for(u8 i=0;i<13;++i){
        u8 c=i<length?name[i]:' ';
        /* DISPLAY_NAME is already uppercase/replaced by firmware. */
        c=c>='A'&&c<='Z'?c-'A'+20:c>='0'&&c<='9'?c-'0':12;
        s240_pair_lut[i]=c;visible|=c!=12;
    }
    if(!visible){
        static const u8 fallback[] PROGMEM={35,31,20,44,24,37}; /* PLAYER */
        memcpy_P(s240_pair_lut,fallback,sizeof(fallback));
    }
    HudDraw(13);RestorePairLut();hud_valid=1;join_notice=240;s240_busy=0;
}
void LevelMarker(u8 x,u8 y,u8 show){
    u16 cell=(u16)y*64+x;
    u8 ref=level_marker_tile,pal=0,old,tile[16];Read0((u16)LEVEL_MAP+cell,&old,1);
    if(!show){
        Read1((u16)LEVEL_BASE_MAP+cell,&ref,1);Read1((u16)LEVEL_BASE_ATTR+cell,&pal,1);
        u8 owner;Read1((u16)LEVEL_OCCUPANCY+cell,&owner,1);
        if(owner){
            Monster m;Read1((u16)LEVEL_ACTORS+(u16)(owner-1)*8,&m,8);
            if((m.flags&1)&&(m.kind>=0x12&&m.kind<=0x14)){
                u8 art[5];Read(LEVEL_ENEMY_ART+(m.kind-0x12)*40+m.direction*5,art,5);
                ref=art[(y-m.y)*2+x-m.x];pal=art[4];
            }
        }
    }
    if(old==ref)return;
    Read(LEVEL_TILES+(u16)ref*16,tile,16);
    for(u8 i=0;i<16;++i)tile[i]=pgm_read_byte(bg_encode+tile[i]);
    Write0((u16)LEVEL_MAP+cell,&ref,1);Write0((u16)LEVEL_ATTR+cell,&pal,1);Descriptor(x,y,pal);
    for(u8 r=0;r<8;++r){
        Write(LEVEL_PANORAMA+((u16)y*8+r)*LEVEL_STRIDE+(u16)x*2,tile+r*2,2);
        if(x<3)Write(LEVEL_PANORAMA+((u16)y*8+r)*LEVEL_STRIDE+128+(u16)x*2,tile+r*2,2);
    }
    GAME_METRIC(++monster_tiles);
}

/* Shared cold GUI transfers: panoramas use 62-byte rows, descriptors use
 * the fixed row table, and cached sprite rows are 256 bytes apart. */
#if GAUNTLET_TAS_COMPAT
static void __attribute__((noinline)) GuiWriteTile(u16 address,const u8 *tile){
    for(u8 y=0;y<8;++y){SpiWriteSmall0(address,(void *)tile,2);address+=62;tile+=2;}
}
static void __attribute__((noinline)) GuiReadTiles(u32 address){
    for(u8 y=0;y<8;++y){Read(address,s240_cache+(u16)y*256,128);address+=128;}
}
static void __attribute__((noinline)) GuiReadMap(u16 address){
    for(u8 y=0;y<28;++y){SpiReadSmall0(address,(void *)pgm_read_word(s240_map_rows+y),31);address+=31;}
}
#else
extern void GuiWriteTile(u16 address,const u8 *tile);
extern void GuiReadTiles(u32 address);
extern void GuiReadMap(u16 address);
#endif
#include "heroes.inc"

/* These tables are used only when a screen/palette changes. Keep hot pixel
 * encoders and the SD-independent error font in flash. */
#if GAUNTLET_BL5 && !GAUNTLET_TAS_COMPAT
extern u8 GuiLoad(u32 address);
#else
static u8 __attribute__((noinline)) GuiLoad(u32 address){
    u8 *block=s240_workspace+sizeof(FATFS);
    strcpy_P((char *)block,PSTR("GUI.DAT"));
#if !GAUNTLET_TAS_COMPAT
    if(pf_open((char *)block)!=FR_OK)return 23;
#else
    if(pf_open((char *)block)!=FR_OK||fs.fsize!=991)return 23;
#endif
    for(u16 offset=0;offset<513;){
        u16 n=513-offset>256?256:513-offset;
        if(!ReadExact(block,n))return 24;
        /* World sprites expand through PairLut; retain only its background table. */
#if !GAUNTLET_TAS_COMPAT
        if((u16)address!=(u16)GUI_WORLD||!offset)
            SpiRamWriteFrom(1,(u16)address+offset,block,n);
#else
        if(address!=GUI_WORLD||!offset)Write(address+offset,block,n);
#endif
        offset+=n;
    }
    if(!ReadExact(block,478))return 24;
    Write(HUD_FONT_SPI,block,378);
    /* Key and teleport cues fit between world music and serialized state. */
    if(address==GUI_WORLD)Write(119895UL,block+378,100);
    return 0;
}
#endif
extern void PaletteSpi(u32 sequence,const u8 *colors,u8 background);
static void WorldPalette(void){
#if GAUNTLET_COLOR_WORDS
    FullColorWordWorldRestore();
#else
    u8 *colors=s240_pair_lut;Read(16,colors,16);
    PaletteSpi(GUI_WORLD,colors,1);
#endif
}

#ifndef GAUNTLET_PACKED_LEVELS
#define GAUNTLET_PACKED_LEVELS GAUNTLET_BL5
#endif
#if GAUNTLET_PACKED_LEVELS
#if GAUNTLET_COLOR_WORDS
extern void NativeRebuildWorld(void);
#endif
#if GAUNTLET_UZENET
u8 join_baseline;
#endif
#include "packed-level.inc"
#endif

#if !GAUNTLET_BL5 || !GAUNTLET_PACKED_LEVELS || GAUNTLET_TAS_COMPAT || GAUNTLET_C_REFERENCE
static u8 __attribute__((noinline,optimize("tree-ter"))) LoadWorld(u16 requested_crc){
    u8 *block=s240_workspace+sizeof(FATFS);
    
    if(pf_mount(&fs)!=FR_OK)return 1;
    gauntlet_spi_banks=SpiRamInitGetSize();
    if(gauntlet_spi_banks<2)return 2;
    /* NES $08 is a retained menu countdown, not a room-local value. */
    u8 menu_clock=SpiRamReadU8(1,(u16)LEVEL_NES_RAM+8);
#if GAUNTLET_PACKED_LEVELS
    if(player_transition)Read1((u16)LEVEL_NES_RAM+0x600,block+800,128);
    u8 error=PackedLoad(requested_crc,menu_clock);if(error)return error;
#else
    char *filename=(char *)block;strcpy_P(filename,PSTR("LVL000.DAT"));
    DecimalAscii(block+6,gauntlet_level,3);
    if(pf_open(filename)!=FR_OK)return 3;
    if(fs.fsize!=LEVEL_PACK_SIZE){
        /* SD variants preserve original loader-selected exits. The phase
         * directory follows $83bd; a joining peer selects by asset CRC. */
        if(!ReadExact(block,512))return 3;
        u8 seed=block[506],address=0xa8+gauntlet_level*2;
#if GAUNTLET_PASSWORDS
        if(address>=0xc8&&address<0xd8)seed=player_transition?SpiRamReadU8(1,(u16)PASSWORD_SPI+address-0xc8):0;
        else
#endif
        if(address==8&&player_transition)seed=menu_clock;
        /* $83c3 uses zero-page indexed addressing. Wrapped effect-timer
         * sources belong to the departing game's RAM, not the extraction
         * fixture's unrelated $01xx actor-column heads. */
        else if(address>=0x13&&address<=0x1c)seed=player_transition?SpiRamReadU8(1,(u16)LEVEL_NES_RAM+address):0;
        else if(address==0xae)seed=player_keys;
        else if(address==0xb6)seed=player_treasure;
        u8 choice=block[(u8)(((u8)(game_frame-1)^seed)+1)],count=block[511];
        if(requested_crc){
            for(choice=0;choice<count;++choice)
                if(*(u16 *)(void *)(block+256+(u16)choice*2)==requested_crc)break;
        }
        if(!count||count>127||choice>=count||pf_lseek(512UL+(u32)choice*LEVEL_PACK_SIZE)!=FR_OK)return 3;
    }
#endif
#if GAUNTLET_PACKED_LEVELS
    u16 crc=0xffff;
    for(u8 sector=0;sector<(LEVEL_PACK_SIZE+511)/512;++sector){
        u16 n=sector==LEVEL_PACK_SIZE/512?LEVEL_PACK_SIZE%512:512;
        SpiRamReadInto(sector>>7,(u16)sector<<9,block,n);
        crc=BlockCrc(crc,block,n);
        u8 animation=sector-MONSTER_ANIMATION_SOURCE/512;
        if(animation<MONSTER_ANIMATION_SIZE/512)
            SpiRamWriteFrom(1,(u16)MONSTER_ANIMATION_TILES+((u16)animation<<9),block,512);
    }
    gauntlet_asset_crc=crc;
    if(player_transition)Write1((u16)LEVEL_NES_RAM+0x600,block+800,128);
#else
    gauntlet_asset_crc=0xffff;
    /* Level packs fit in fewer than 256 sectors. Count sectors instead of
     * keeping a four-byte cursor and remaining-length subtraction live. */
    for(u8 sector=0;sector<(LEVEL_PACK_SIZE+511)/512;++sector){
        u32 offset=(u32)sector*512;
        u16 n=sector==LEVEL_PACK_SIZE/512?LEVEL_PACK_SIZE%512:512;
        if(!ReadExact(block,n))return 4;
        gauntlet_asset_crc=BlockCrc(gauntlet_asset_crc,block,n);
        if(sector>=MONSTER_ANIMATION_SOURCE/512&&sector<(MONSTER_ANIMATION_SOURCE+MONSTER_ANIMATION_SIZE)/512)
            Write(MONSTER_ANIMATION_TILES+offset-MONSTER_ANIMATION_SOURCE,block,512);
        /* NES room decoding preserves $0600..$067f from the departing
         * room. These slot cooldowns can delay newly loaded generators. */
        if(player_transition&&offset==((LEVEL_NES_RAM+0x600)&~511UL))
            Read1((u16)LEVEL_NES_RAM+0x600,block+((LEVEL_NES_RAM+0x600)&511),128);
        SpiRamWriteFrom(offset>>16,(u16)offset,block,n);
    }
#endif
    if(player_transition)SpiRamWriteU8(1,(u16)LEVEL_NES_RAM+8,menu_clock);
#if GAUNTLET_PACKED_LEVELS
    if(gauntlet_asset_crc!=*(u16 *)(void *)(block+928))return 5;
#else
    Read(0,block,32);
    if(memcmp_P(block,PSTR("GAU1"),4)||block[4]!=0||block[5]!=2||
       block[6]!=224||block[7]!=1)return 5;
#endif
    Read(LEVEL_INFO,block,13);

#if !GAUNTLET_PACKED_LEVELS
    if(memcmp_P(block,PSTR("LEV2"),4)||block[4]!=gauntlet_level||block[5]>62||block[6]>58)return 6;
#endif
    player_x=block[5];player_y=block[6];level_marker_tile=block[8];
    /* Native hero frames come from HEROES.DAT. Preserve the only NES CHR
     * tile still used, then reuse that obsolete 8 KB dump for streamed voice. */
    if(player_class>3)return 16;
    Read1((u16)SPECIAL_PALETTES,block,102);
    Write(HERO_PALETTES,block,96);
    for(u8 i=0;i<6;++i){block[108+i*2]=block[96+i]>>4;block[109+i*2]=block[96+i]&15;}
    Write(SPECIAL_MAPS,block+108,12);
    Read(LEVEL_NES_CHR+0x5b0,block,16);Write(LEVEL_PLAYER_FRAMES,block,16);
    SpiCopy(SPECIAL_SOURCE,SPECIAL_BANK,SPECIAL_SIZE);
    strcpy_P((char *)block,PSTR("SPEECH.DAT"));
#if !GAUNTLET_TAS_COMPAT
    if(pf_open((char *)block)!=FR_OK)return 21;
#else
    if(pf_open((char *)block)!=FR_OK||fs.fsize!=7700)return 21;
#endif
    if(StreamAsset(LEVEL_NES_CHR,7700,0))return 22;
    /* Shared music lives after the selected level, still inside 128K SPI RAM. */
    if(LEVEL_PACK_SIZE+NES_MUSIC_SIZE>131072UL)return 7;
    /* NES $c463: special-room scores, otherwise frame-selected 4..7,
     * advancing one slot if that would repeat the preceding score. */
    u8 flags=SpiRamReadU8(1,(u16)LEVEL_NES_RAM+0xc4);
    u8 track=flags&128?9:flags&16?10:4+(game_frame&3);
    if(track<8&&track==game_music_track)track=4+((track-3)&3);
    game_music_track=track;
#if GAUNTLET_BL5 && !GAUNTLET_TAS_COMPAT
    strcpy_P((char *)block,PSTR("MUSCMP.DAT"));
    if(pf_open((char *)block)!=FR_OK||pf_lseek((u8)(track-4)*4U)!=FR_OK||!ReadExact(block,4)||
       pf_lseek(*(u32 *)(void *)block)!=FR_OK)return 7;
    if(CompressedAsset((u16)LEVEL_PACK_SIZE,NES_MUSIC_SIZE,1))return 8;
#else
    strcpy_P((char *)block,PSTR("MUS00.DAT"));
    DecimalAscii(block+5,track,2);
#if !GAUNTLET_TAS_COMPAT
    if(pf_open((char *)block)!=FR_OK)return 7;
#else
    if(pf_open((char *)block)!=FR_OK||fs.fsize!=NES_MUSIC_SIZE)return 7;
#endif
    if(StreamAsset(LEVEL_PACK_SIZE,NES_MUSIC_SIZE,0))return 8;
#endif
    s240_stride_lo=LEVEL_STRIDE&255;s240_stride_hi=LEVEL_STRIDE>>8;
    return 0;
}
#else
extern u8 LoadWorld(u16 requested_crc);
static u8 PackedLoad(u16,u8) __attribute__((used));
static u8 StreamAsset(u32,u32,u16 *) __attribute__((used));
asm(".global PackedLoad,StreamAsset,level_marker_tile");
_Static_assert(LEVEL_PACK_SIZE==108225UL && LEVEL_NES_RAM==97088UL &&
 LEVEL_NES_CHR==99136UL && LEVEL_INFO==11808UL && LEVEL_PLAYER_FRAMES==106836UL &&
 SPECIAL_SOURCE==103424UL && SPECIAL_BANK==117746UL && SPECIAL_SIZE==2137 &&
 SPECIAL_MAPS==119883UL && SPECIAL_PALETTES==105568UL && HERO_PALETTES==126912UL &&
 MONSTER_ANIMATION_SOURCE==101376UL && MONSTER_ANIMATION_SIZE==2048 &&
 MONSTER_ANIMATION_TILES==127258UL && NES_MUSIC_SIZE==9520UL && sizeof(FATFS)==41,
 "World loader assembly asset layout");
#endif
/* Keep world and character file readers on separate stack frames. UART menu
 * joins already have the snapshot and frontend callers below this loader. */
static u8 LoadLevel(u16 requested_crc){
    u8 error=LoadWorld(requested_crc);
    if(error)return error;
#if GAUNTLET_PACKED_LEVELS && !GAUNTLET_TAS_COMPAT
    *(u16 *)(void *)(s240_pair_lut+254)=65535;
#endif
    error=GuiLoad(GUI_WORLD);if(error)return error;
#if GAUNTLET_PACKED_LEVELS && !GAUNTLET_TAS_COMPAT
    /* HeroesLoad remounts with a temporary full-height blank for BL5's
     * card-init timing. End the one-row raster before changing that height. */
    s240_enabled=0;
#endif
    error=HeroesLoad(1);if(error)return error;
    if(gauntlet_demo){
        if(OpenAsset(ASSET_DEMO,s240_workspace+sizeof(FATFS),"DEMO.DAT")!=FR_OK||fs.fsize>3072)return 11;
        if(StreamAsset(DEMO_INPUTS,fs.fsize,0))return 12;
        demo_position=0;demo_wait=0;
    }
    /* BL5 borrows the first palette sector for SD reads. Rebuild it only
     * after character and optional attract-mode file loading are finished. */
#if GAUNTLET_COLOR_WORDS
    error=FullColorWordGameLoad(gauntlet_level,gauntlet_asset_crc);if(error)return error;
#endif
    WorldPalette();
#if GAUNTLET_COLOR_WORDS
    return s240_error;
#else
    return 0;
#endif
}

extern void ReadDescriptors(u16 address,void *dst,u8 count);
extern void MoveDescriptors(void *dst,const void *src,u8 count);
extern void DescriptorWindow(u8 tx,u8 ty);
_Static_assert(LEVEL_MAP_W==64 && LEVEL_MAP_H==60 && LEVEL_ATTR==7968,
               "Assembly descriptor window layout");
#if GAUNTLET_TAS_COMPAT || GAUNTLET_C_REFERENCE
static void __attribute__((optimize("tree-ter"))) Prepare(void){
    u8 tx=s240_x>>3,ty=s240_y>>3;
    if(tx!=cached_x||ty!=cached_y){
#if GAUNTLET_DEADLINE_YIELD
        RenderCheckpoint(cached_x==255?16:8);
#endif
        DescriptorWindow(tx,ty);
    }
    u16 column=s240_x>>2;
#if GAUNTLET_WRAP_RENDERER
    w_delta=0;
    if(s240_x>272){
        column&=~1U;
        u8 tile=s240_x>>3,rem=63-tile,q=rem/3,r=rem%3;
        u8 phase=r?3-r:0;
        w_delta=column-6;w_column=65-tile;
        w_groups=rem?128-q:0;
        w_mixer=pgm_read_word(w_mixers+phase);
        w_head=phase*16+(s240_x&7)*2;
        u8 entry=rem?r:3;
        w_entry_bg=pgm_read_word(w_entries+entry);
    }
    u16 stride=LEVEL_STRIDE+w_delta;
    s240_stride_lo=stride;s240_stride_hi=stride>>8;
#endif
    u32 a=LEVEL_PANORAMA+s240_y*LEVEL_STRIDE+column;
    s240_address[0]=a>>16;s240_address[1]=a>>8;s240_address[2]=a;
#if GAUNTLET_WRAP_RENDERER
    if(!w_delta)
#endif
    s240_fine=s240_x&7;s240_yfine=s240_y&7;
}

#else
extern void Prepare(void);
#endif

#if GAUNTLET_TAS_COMPAT
#define DrawPlayerView() do { if(view_player)PlayerSwap(); Prepare();PlayerSpritesDraw();if(view_player)PlayerSwap(); } while(0)
#define ResetSpriteCache() do { sprite_count=0;hud_valid=0;cached_x=cached_y=255; } while(0)
#define PresentScreen(first,lines) do { while(sync_phase!=0);SetRenderingParameters(first,lines);ClearVsyncFlag();WaitVsync(1);s240_enabled=1; } while(0)
#else
extern void DrawPlayerView(void);
extern void ResetSpriteCache(void);
extern void PresentScreen(u8 first,u8 lines);
#if GAUNTLET_C_REFERENCE
static void Prepare(void) __attribute__((used));
#endif
asm(".global Prepare");
#endif
#if GAUNTLET_UZENET
u8 LinkBaseline(void){
    if(pf_mount(&fs)!=FR_OK)return 0;
    join_baseline=1;
    u8 error=PackedLoad(gauntlet_asset_crc,0);
    join_baseline=0;
    return !error;
}
void LinkJoinScreen(void){
    WorldPalette();hud_valid=0;gauntlet_frontend=0;
    SetRenderingParameters(36,8);
    LinkJoinProgress(0);s240_enabled=1;
}
#endif
u8 LinkLoadLevel(u8 level,u16 crc){
    gauntlet_level=level;
    s240_error=LoadLevel(crc);
    return !s240_error&&gauntlet_asset_crc==crc;
}
#if GAUNTLET_COLOR_WORDS
void LinkRebuildWorld(void){
    FullColorWordRebuildGrid();cached_x=cached_y=255;
}
void NativeRebuildWorld(void){
    extern void LegacyStamp(u8,u8,const u8 *,const u8 *,u8);
#else
void LinkRebuildWorld(void){
#endif
    cached_x=cached_y=255;
    for(u8 y=0;y<60;y+=2){for(u8 x=0;x<64;x+=2){
        /* Stamp borrows bytes 0..63; its input can use the next eight bytes
         * while video is disabled, keeping title-join stack use bounded. */
        u8 *refs=s240_pair_lut+64,*pal=refs+4;
        for(u8 r=0;r<2;++r){u16 cell=(u16)(y+r)*64+x;
            Read0((u16)LEVEL_MAP+cell,refs+r*2,2);Read0((u16)LEVEL_ATTR+cell,pal+r*2,2);}
#if GAUNTLET_COLOR_WORDS
        LegacyStamp(x,y,refs,pal,15);
#else
        Stamp(x,y,refs,pal,15);
#endif
    }
#if GAUNTLET_PACKED_LEVELS && !GAUNTLET_TAS_COMPAT
        /* The LUT is already borrowed by Stamp and restored by the caller.
         * These bytes are safe for the SRAM-only loading raster as well. */
        s240_pair_lut[224+(y>>1)]=255;
#endif
    }
}

u8 LinkVideoRestore(void){
    s240_error=HeroesLoad(0);if(s240_error){GameError(s240_error);return 0;}
    gauntlet_frontend=0;
    WorldPalette();

#if GAUNTLET_COLOR_WORDS
    if(s240_error){GameError(s240_error);return 0;}
#endif
    ResetSpriteCache();
#if GAUNTLET_DEADLINE_YIELD
    /* A freshly received snapshot may already contain live enemy shots. */
    render_enemy_shots=1;
#endif
#if !GAUNTLET_TAS_COMPAT
    plate_present=1; /* Received snapshots may contain triggered-wall plates. */
#endif
    GameAudioStart();
    DrawPlayerView();
#if GAUNTLET_COLOR_WORDS
    if(s240_error){GameError(s240_error);return 0;}
#endif
    /* A short blank sets its flag near the top of the frame. Expanding the
     * render window there could invoke the raster twice in the same frame.
     * Change its height during vertical equalization, then finish a full blank. */
    PresentScreen(36,192);gauntlet_ready=1;
    return 1;
}

#include "frontend.inc"
#include "saves.inc"
#include "pause.inc"
#include "routes.inc"

/* This entry point never returns to a caller. OS_task avoids saving incoming
 * registers forever, while preserving interrupt-safe local-frame setup. */
#include "ending.inc"
int main(void) __attribute__((OS_task));
int main(void){
    SetRenderingParameters(36,1);
    ApuReset();LinkInit();
    u16 previous=0;
    asm volatile(".global gauntlet_boot_ready\ngauntlet_boot_ready:" ::: "memory");
title:
#if GAUNTLET_LINK_CABLE
    if(FrontendRun())goto play_game;
#else
    FrontendRun(); /* Online matchmaking starts after entering gameplay. */
#endif
    memset(s240_lut,0,16);Write(120240UL,s240_lut,16);
    LinkInit();
load_level:
    sprite_count=0;hud_valid=0;
    s240_enabled=0;SetRenderingParameters(36,1);s240_busy=0;gauntlet_ready=0;SpeechEnabled=0;ApuSilence();
    WaitVsync(1);
    s240_x=0;s240_y=0;cached_x=255;cached_y=255;
    s240_error=LoadLevel(0);
    if(s240_error){
#if GAUNTLET_COLOR_WORDS
word_video_error:
#endif
        GameError(s240_error);
        while(!(ReadJoypad(0)&BTN_START))WaitVsync(1);
        goto load_level;
    }
    asm volatile(".global gauntlet_level_loaded\ngauntlet_level_loaded:" ::: "memory");
    MonstersInit();
#if GAUNTLET_BL5 && !GAUNTLET_TAS_COMPAT
    SaveApply();
#endif
    GameAudioStart();
    if(gauntlet_demo){player_health=820;player_bombs=0;game_frame=1;}
    DrawPlayerView();
#if GAUNTLET_COLOR_WORDS
    if(s240_error)goto word_video_error;
#endif
    PresentScreen(36,192);gauntlet_ready=1;
#if GAUNTLET_BL5 && GAUNTLET_UZENET && !GAUNTLET_TAS_COMPAT
    if(save_pending==2)SaveWait();
#endif
#if GAUNTLET_LINK_CABLE
play_game:
#endif
    ScreenFade(1);
    LinkResume();
    for(;;){
#if GAUNTLET_UZENET
        LinkService();
#endif
        u16 buttons=ReadJoypad(0);
#if GAUNTLET_LOCAL_PREVIEW
        preview_pad=buttons;
        u8 confirmed=1;
#endif
        player2_buttons=ReadJoypad(1);
        if(gauntlet_demo){
            if(buttons||player2_buttons)goto demo_done;
            if(!demo_wait){
                u8 pair[2];Read1((u16)DEMO_INPUTS+demo_position,pair,2);demo_position+=2;
                demo_wait=pair[0];demo_input=pair[1];
                if(!demo_wait)goto demo_done;
            }
            --demo_wait;
            buttons=((demo_input&1)?BTN_RIGHT:0)|((demo_input&2)?BTN_LEFT:0)|
                ((demo_input&4)?BTN_DOWN:0)|((demo_input&8)?BTN_UP:0)|
                ((demo_input&128)?BTN_A:0)|((demo_input&64)?BTN_B:0);
        }else if(!LinkTick(&buttons,&player2_buttons)){
#if GAUNTLET_LOCAL_PREVIEW
            if(link_state==3&&!pause_visible)confirmed=0;
            else
#endif
            {
#if GAUNTLET_UZENET
                if((link_state==4||SAVE_WAITING)&&(buttons&BTN_START))goto demo_done;
                if(link_state!=2)
#endif
                WaitVsync(1);continue;
            }
        }
#if GAUNTLET_LOCAL_PREVIEW
        if(confirmed)preview_confirm=GetVsyncCounter();
#endif
#if GAUNTLET_COLOR_WORDS
        /* A fast blank still supplies ordinary modal/network field flags.
         * Gameplay must wait for the prepared picture to be admitted, or
         * it can repeatedly start the next update before its first line. */
        extern volatile u8 sync_flags;
        extern void ClearColorPictureFlag(void);
        ClearVsyncFlag();
        if(pause_visible)WaitVsync(1);
        else while(!(sync_flags&4));
        s240_busy=1;ClearColorPictureFlag();
#else
        ClearVsyncFlag();WaitVsync(1);s240_busy=1;
#endif
        asm volatile(".global gauntlet_update_begin\ngauntlet_update_begin:" ::: "memory");
        if(!pause_visible)PlayerSpritesRestore();
#if GAUNTLET_LOCAL_PREVIEW
        /* A missing remote input may refresh presentation, never game time. */
        if(!confirmed)goto display_world;
#endif
        if(link_state==3&&link_frame==1)previous=buttons;
        /* Select + D-pad browses levels without relying on unfinished exits. */
        u16 browse=buttons&(BTN_SELECT|BTN_LEFT|BTN_RIGHT|BTN_UP|BTN_DOWN|BTN_START);
#if GAUNTLET_TEST_PRESET
        if((buttons&BTN_SELECT)&&browse!=(previous&(BTN_SELECT|BTN_LEFT|BTN_RIGHT|BTN_UP|BTN_DOWN|BTN_START))){
            s16 next=gauntlet_level;
            if(buttons&BTN_RIGHT)++next;else if(buttons&BTN_LEFT)--next;
            else if(buttons&BTN_UP)next+=10;else if(buttons&BTN_DOWN)next-=10;
            if(next<0)next+=(s16)LEVEL_COUNT;if(next>=(s16)LEVEL_COUNT)next-=(s16)LEVEL_COUNT;
            if(next!=gauntlet_level||(buttons&BTN_START)){player_transition=0;gauntlet_level_request=next;}
        }
#endif
        if(gauntlet_level_request==254){EndingScreen();goto demo_done;}
        if(gauntlet_level_request<LEVEL_COUNT){
            if(player_transition)RouteScreen();
            gauntlet_level=gauntlet_level_request;gauntlet_level_request=255;
            previous=browse;goto load_level;
        }
        if(GAUNTLET_STRESS_TEST&&!player_enabled){
          if(buttons&BTN_START){s240_x=0;s240_y=0;}
          else {
            if((buttons&BTN_LEFT)&&s240_x)--s240_x;
            if((buttons&BTN_RIGHT)&&s240_x<LEVEL_WIDTH-240)++s240_x;
            if((buttons&BTN_UP)&&s240_y)--s240_y;
            if((buttons&BTN_DOWN)&&s240_y<LEVEL_HEIGHT-192)++s240_y;
          }
        }
        /* Restore the world behind a full black frame before the resume
         * update borrows the stats tile cache. Held Start is not a new edge. */
#if !GAUNTLET_PASSWORDS
        if(pause_visible){
#if GAUNTLET_BL5 && !GAUNTLET_TAS_COMPAT
            if((buttons&~previous&BTN_SELECT)&&!view_player){
                SaveMenu(1);PauseScreen(1);LinkResume();
                previous=ReadJoypad(0);s240_busy=0;continue;
            }
#endif
            u8 action=PauseMenu(buttons&~previous);
            if(action==2)goto demo_done;
            if(action==1)buttons|=BTN_START;
        }
#endif
        if(pause_visible&&(buttons&~previous&BTN_START)){
            PauseScreen(0);LinkResume();s240_busy=1;
#if !GAUNTLET_TAS_COMPAT
            /* Resume redraw owns sprite cells just like any published frame.
             * Restore those descriptors before actors borrow the same cache. */
            PlayerSpritesRestore();
#endif
        }
        previous=buttons;
        asm volatile(".global gauntlet_monsters_begin\ngauntlet_monsters_begin:" ::: "memory");
        if(player_count==1&&(player2_buttons&BTN_START))PlayerJoin();
        MonstersTick(buttons);GameAudioTick(monster_paused||pause_visible);
        asm volatile(".global gauntlet_monsters_end\ngauntlet_monsters_end:" ::: "memory");
        u8 paused=monster_paused==1;
        if(paused!=pause_visible){PauseScreen(paused);LinkResume();}
#if GAUNTLET_COLOR_WORDS
        if(s240_error)goto word_video_error;
#endif
#if GAUNTLET_LOCAL_PREVIEW
display_world:
#endif
        if(!pause_visible){
            DrawPlayerView();
#if GAUNTLET_COLOR_WORDS
            if(s240_error)goto word_video_error;
#endif
        }
#if GAUNTLET_COLOR_WORDS
        /* Modal fades may have displayed another picture during this update.
         * Only publication of the picture just composed can pace the next. */
        ClearColorPictureFlag();
#endif
        s240_busy=0;
        asm volatile(".global gauntlet_frame_ready\ngauntlet_frame_ready:" ::: "memory");
    }
demo_done:
    ScreenFade(0);
#if GAUNTLET_BL5 && !GAUNTLET_TAS_COMPAT
    save_pending=0;
#endif
    gauntlet_demo=0;gauntlet_level=0;gauntlet_level_request=255;
    player_transition=0;previous=0;LinkInit();goto title;
}


