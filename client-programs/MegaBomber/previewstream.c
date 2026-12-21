#include <avr/io.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#include "previewstream.h"
#include "kernel/spiram.h"
#include "bootfs.h"
#include "debug_eeprom.h"

extern u8 ram_tiles[];
extern u8 vram[];
extern const char pallet[] PROGMEM;
extern bool playSong;
#ifdef MEGABOMBER_ADPCM
void MbAdpcmSuspendForSpi(void);
void MbAdpcmResumeAfterSpi(void);
void MbAdpcmWaitVsync(int count);
#endif

static u32 preview_ready_mask;
static u8 trophy_ready;

#ifdef MEGABOMBER_ADPCM
/* Keep every foreground SPI-RAM ownership window shorter than one scanline.
   The inline ADPCM mixer and ordinary SpiRamReadInto() share the hardware SPI
   peripheral.  The preview cache now spans banks 0 and 1, so every burst also
   derives the physical bank from the 24-bit logical address and splits at a
   64K boundary when necessary. */
#define PREVIEW_SPI_AUDIO_CHUNK 32U
static void PreviewSpiRead(u32 addr,void *dst,u16 len){
    u8 *d=(u8 *)dst;
    while(len){
        u8 n=(len>PREVIEW_SPI_AUDIO_CHUNK)?PREVIEW_SPI_AUDIO_CHUNK:(u8)len;
        u16 off=(u16)addr;
        if(off){
            u16 bank_left=(u16)(0x10000UL-(u32)off);
            if(bank_left<n) n=(u8)bank_left;
        }
        MbAdpcmSuspendForSpi();
        SpiRamReadInto((u8)(addr>>16),off,d,n);
        MbAdpcmResumeAfterSpi();
        addr+=(u32)n;
        d+=n;
        len=(u16)(len-n);
    }
}
#else
static void PreviewSpiRead(u32 addr,void *dst,u16 len){
    u8 *d=(u8 *)dst;
    while(len){
        u16 off=(u16)addr;
        u16 n=len;
        if(off && (u32)n>(0x10000UL-(u32)off))
            n=(u16)(0x10000UL-(u32)off);
        SpiRamReadInto((u8)(addr>>16),off,d,n);
        addr+=(u32)n;
        d+=n;
        len=(u16)(len-n);
    }
}
#endif

static u8 FontIndex(char c){
    if(c>='0' && c<='5') return (u8)(c-'0');
    if(c>='A' && c<='Z') return (u8)(6+(c-'A'));
    return 0xff;
}

static u8 PreviewNameGlyphCount(const char *text){
    u8 count=0;
    for(u8 i=0;text[i];i++){
        if(FontIndex(text[i])==0xff) continue;
        u8 j=0;
        while(j<i && text[j]!=text[i]) j++;
        if(j==i) count++;
    }
    return count;
}

/* Font pixels are cached by the title already expanded to the exact 64-byte
   Mode-3 RAM-tile representation.  Child ROMs therefore perform only SPI->RAM
   copies; no font bitmap table or per-pixel unpacker lives in application flash. */
static void FontSpiRead(u32 addr,void *dst,u16 len){
#ifndef MEGABOMBER_ADPCM
    u8 wasPlaying=playSong;
    playSong=false;
#endif
    PreviewSpiRead(addr,dst,len);
#ifndef MEGABOMBER_ADPCM
    playSong=wasPlaying;
#endif
}

void RamifyFont(int startoff,u8 numchars){
    (void)startoff; /* all current users load from glyph zero */
    if(numchars>RAM_TILES_COUNT) numchars=RAM_TILES_COUNT;
    if(numchars>FONT_GLYPHS) numchars=FONT_GLYPHS;
    FontSpiRead(FONT_SPI_BASE,ram_tiles,(u16)numchars*FONT_TILE_BYTES);
}

static void MakeGlyph(u8 dst,char c){
    u8 src=FontIndex(c);
    u16 roff=((u16)dst)<<6;
    if(src==0xff){
        for(u8 i=0;i<FONT_TILE_BYTES;i++) ram_tiles[roff+i]=0;
        return;
    }
    FontSpiRead(FONT_SPI_BASE+((u32)src*FONT_TILE_BYTES),
                ram_tiles+roff,FONT_TILE_BYTES);
}

u8 PreviewStreamInit(void){
    preview_ready_mask=0;
    trophy_ready=0;

#if MAP == 0 && !defined(MEGABOMBER_BASE_PARENT) && !defined(MEGABOMBER_ADPCM)
    /* Legacy MAP0-owned loader. */
    if(!BootFsLoadBundleAssets())
        return 0;
#else
    /* Dedicated-BASE releases make every gameplay ROM attach-only. */
    if(!BootFsBundleAssetsReady())
        return 0;
#endif

    preview_ready_mask=((1UL<<PREVIEW_COUNT)-1UL);
    trophy_ready=1;
    return 1;
}

void SetupPrepareVram(void){
#ifndef MEGABOMBER_ADPCM
    u8 wasPlaying=playSong;
    playSong=false;
#endif
    /* Cold GUI operation only: copy the precomputed screen through the same
       short SPI ownership windows used by preview loading so ADPCM scanline
       service never loses the bus for a long transaction. */
    PreviewSpiRead(SETUP_TEMPLATE_SPI_BASE,vram,SETUP_TEMPLATE_BYTES);
#ifndef MEGABOMBER_ADPCM
    playSong=wasPlaying;
#endif
}

u8 ResultPrepareRam(void){
#ifndef MEGABOMBER_ADPCM
    u8 wasPlaying=playSong;
#endif
    if(!trophy_ready) return 0;
#ifndef MEGABOMBER_ADPCM
    playSong=false;
#endif

    /* The result-screen static phase needs only 22 tiles: four 2x2 portraits
       plus the six authored 8x8 tiles of trophy-small.png. The 14 slots above
       RESULT_LABEL_RAM_FIRST remain free until the entrance animation is over. */
    PreviewSpiRead(RESULT_HEAD_SPI_BASE,
                   ram_tiles+((u16)RESULT_HEAD_RAM_FIRST*64U),
                   RESULT_HEAD_TEMPLATE_BYTES);
    PreviewSpiRead(TROPHY_SPI_BASE,
                   ram_tiles+((u16)RESULT_TROPHY_RAM_FIRST*64U),
                   RESULT_TROPHY_RAM_TILES*64U);

    /* The template uses player 0's normal nine direct-color palette entries.
       Recolor it into the other three 2x2 heads in-place. This runs only once
       on entry to the result screen and needs no temporary SRAM buffer. */
    for(u8 p=1;p<RESULT_PLAYER_COUNT;p++){
        u16 dst=(u16)(RESULT_HEAD_RAM_FIRST+(p*RESULT_HEAD_TILES_PER_PLAYER))*64U;
        for(u16 i=0;i<RESULT_HEAD_TEMPLATE_BYTES;i++){
            u8 v=ram_tiles[((u16)RESULT_HEAD_RAM_FIRST*64U)+i];
            if(v){
                for(u8 c=0;c<9;c++){
                    if(v==pgm_read_byte(&pallet[1+c])){
                        v=pgm_read_byte(&pallet[1+(p*9)+c]);
                        break;
                    }
                }
            }
            ram_tiles[dst+i]=v;
        }
    }

#ifndef MEGABOMBER_ADPCM
    playSong=wasPlaying;
#endif
    return 1;
}

void ResultPrepareLabels(u8 draw){
    static const char winner[RESULT_LABEL_RAM_TILES] PROGMEM={'W','I','N','E','R'};
    static const char drawchars[4] PROGMEM={'D','R','A','W'};
    u8 count=draw?4U:RESULT_LABEL_RAM_TILES;
    for(u8 i=0;i<count;i++)
        MakeGlyph((u8)(RESULT_LABEL_RAM_FIRST+i),
                  (char)pgm_read_byte(draw?&drawchars[i]:&winner[i]));
}

void ResultPrepareMatchCelebration(void){
    static const char matchchars[RESULT_MATCH_LABEL_RAM_TILES] PROGMEM=
        {'M','A','T','C','H','W','I','N'};
    for(u8 i=0;i<RESULT_MATCH_LABEL_RAM_TILES;i++)
        MakeGlyph((u8)(RESULT_LABEL_RAM_FIRST+i),
                  (char)pgm_read_byte(&matchchars[i]));
}



/* With gameplay VRAM now exactly 30x22 there is no invisible 23rd row to
   borrow for preview metadata.  Keep the 16-byte stage name in a tiny fixed
   scratch buffer instead.  Removing the old extra VRAM row saves 30 bytes,
   so this still reduces SRAM by 14 bytes overall. */
#if defined(MB_RESIDENT_MIDI) && !defined(MB_DISABLE_AI)
extern u8 *MbPhaseScratch(void);
char *PreviewStageName(void){ return (char *)MbPhaseScratch(); }
#else
static char preview_stage_name[PREVIEW_STAGE_META_BYTES];
char *PreviewStageName(void){ return preview_stage_name; }
#endif

u8 PreviewLoad(u8 index,u8 x,u8 y){
    MbDbgWrite(8,0x80);
    MbDbgWrite(9,index);
    u8 hdr[8];
#ifndef MEGABOMBER_ADPCM
    u8 wasPlaying=playSong;
#endif
    u8 count;
    u8 glyphs;
    u32 base;
    char *name;

    if(index>=PREVIEW_COUNT || !(preview_ready_mask & (1UL<<index)))
        return 0;

#ifdef MEGABOMBER_ADPCM
    /* Begin immediately after the visible frame, then give SPI ownership back
       to the mixer after every short burst. */
    MbAdpcmWaitVsync(1);
    MbDbgWrite(10,0x81);
#else
    playSong=false;
#endif
    base=PREVIEW_SPI_BASE + ((u32)index*PREVIEW_SPI_SLOT_SIZE);
    MbDbgWrite(11,(u8)base); MbDbgWrite(12,(u8)(base>>8));

    PreviewSpiRead(base,hdr,8u);
    MbDbgWrite(13,0x82);
    MbDbgWrite(16,hdr[0]); MbDbgWrite(17,hdr[1]); MbDbgWrite(18,hdr[2]); MbDbgWrite(19,hdr[3]);
    MbDbgWrite(20,hdr[4]); MbDbgWrite(21,hdr[5]); MbDbgWrite(22,hdr[6]); MbDbgWrite(23,hdr[7]);
    /* MBPV + dimensions are enough. The cache handoff is intentionally not
       tied to a preview/cache version number. */
    if(hdr[0]!='M' || hdr[1]!='B' || hdr[2]!='P' || hdr[3]!='V' ||
       hdr[5]!=PREVIEW_W || hdr[6]!=PREVIEW_H) goto fail;

    /* Read the stage-name metadata before accepting the art count.  The text
       renderer allocates only distinct glyphs after the art tiles, so the
       real constraint is art + this stage's unique glyphs <= 36.  This keeps
       the normal 26-art guarantee while allowing SANDMAN's exact 30-tile
       hand-authored preview (30 art + 5 glyphs = 35). */
    name=PreviewStageName();
    PreviewSpiRead(base+PREVIEW_STAGE_META_OFFSET,name,(u16)PREVIEW_STAGE_META_BYTES);
    name[PREVIEW_STAGE_META_BYTES-1U]=0;

    MbDbgWrite(14,0x83);
    count=hdr[7];
    glyphs=PreviewNameGlyphCount(name);
    if(!count || count>RAM_TILES_COUNT ||
       (u16)count+(u16)glyphs>RAM_TILES_COUNT) goto fail;

    PreviewSpiRead(base+8UL,ram_tiles,(u16)count*64U);
    MbDbgWrite(15,0x84);

    /* Stream each tilemap row directly into its final VRAM destination.
       The old loader borrowed the unused tail of ram_tiles[] as a 196-byte
       map scratch buffer, which imposed an unnecessary art-tile ceiling. */
    {
        u32 map=base+8UL+((u32)count*64UL);
        for(u8 yy=0;yy<PREVIEW_H;yy++){
            PreviewSpiRead(map+((u32)yy*PREVIEW_W),
                           vram+((u16)(y+yy)*VRAM_TILES_H)+x,
                           PREVIEW_W);
            MbDbgWrite(24,yy);
        }
    }
#ifndef MEGABOMBER_ADPCM
    playSong=wasPlaying;
#endif
    MbDbgWrite(26,0x86);
    MbDbgWrite(25,0x85);
    return count;

fail:
#ifndef MEGABOMBER_ADPCM
    playSong=wasPlaying;
#endif
    return 0;
}

u8 PreviewDrawText(u8 x,u8 y,const char *text,u8 textBase,u8 nextTile){
    /* Stage names need at most PREVIEW_UI_TILES distinct glyphs. Track only
       their compact font IDs instead of comparing 64 rendered pixels against
       a PROGMEM bitmap for every repeated letter. */
    u8 glyph_src[PREVIEW_UI_TILES];
    u8 glyph_count=0;
    char c;
    (void)textBase;
    while((c=*text++)!=0){
        if(c==' '){
            vram[((u16)y*VRAM_TILES_H)+x++]=RAM_TILES_COUNT;
            continue;
        }

        u8 src=FontIndex(c);
        if(src==0xff){
            vram[((u16)y*VRAM_TILES_H)+x++]=RAM_TILES_COUNT;
            continue;
        }

        u8 g=0;
        while(g<glyph_count && glyph_src[g]!=src) g++;
        u8 tile;
        if(g<glyph_count){
            tile=(u8)(nextTile-glyph_count+g);
        }else{
            if(nextTile>=RAM_TILES_COUNT || glyph_count>=PREVIEW_UI_TILES)
                return nextTile;
            glyph_src[glyph_count++]=src;
            MakeGlyph(nextTile,c);
            tile=nextTile++;
        }
        vram[((u16)y*VRAM_TILES_H)+x++]=tile;
    }
    return nextTile;
}

#if MAP == 0 && !defined(MEGABOMBER_BASE_PARENT) && !defined(MEGABOMBER_ADPCM)
static const char TitleChars[9] PROGMEM={'A','C','E','L','N','O','T','U','Z'};
static u8 TitleGlyphSlot(char c){
    for(u8 i=0;i<TITLE_FONT_RAM_TILES;i++)
        if(c==(char)pgm_read_byte(&TitleChars[i])) return i;
    return 0xff;
}

u8 TitlePrepareRam(void){
#ifndef MEGABOMBER_ADPCM
    u8 wasPlaying=playSong;
#endif

    for(u8 i=0;i<TITLE_FONT_RAM_TILES;i++)
        MakeGlyph(i,(char)pgm_read_byte(&TitleChars[i]));

    if(!trophy_ready)
        return 0;

    /* Fill the remaining title RAM tiles using the same short SPI ownership
       windows as previews so title music never acquires a foreground-load gap. */
#ifndef MEGABOMBER_ADPCM
    playSong=false;
#endif
    PreviewSpiRead(TITLE_LOGO_SPI_BASE,ram_tiles+((u16)TITLE_LOGO_RAM_FIRST*64U),TITLE_LOGO_BYTES);
#ifndef MEGABOMBER_ADPCM
    playSong=wasPlaying;
#endif
    return 1;
}

void TitleDrawLogo(u8 x,u8 y){
    u8 t=TITLE_LOGO_RAM_FIRST;
    for(u8 yy=0;yy<TITLE_LOGO_H;yy++)
        for(u8 xx=0;xx<TITLE_LOGO_W;xx++)
            vram[((u16)(y+yy)*VRAM_TILES_H)+x+xx]=t++;
}

void TitleDrawText(u8 x,u8 y,const char *text){
    char c;
    while((c=pgm_read_byte(text++))!=0){
        if(c==' '){
            vram[((u16)y*VRAM_TILES_H)+x++]=RAM_TILES_COUNT;
            continue;
        }
        u8 t=TitleGlyphSlot(c);
        if(t!=0xff) vram[((u16)y*VRAM_TILES_H)+x]=t;
        x++;
    }
}
#endif /* legacy MAP0 Mode-3 title helpers */

