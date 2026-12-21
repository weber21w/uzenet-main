#include <avr/pgmspace.h>
#include <uzebox.h>
#include <stdint.h>
#include "bootfs.h"
#ifdef MEGABOMBER_ADPCM
#include "adpcm_cache_ids.h"
#include "data/adpcm4_music.inc"
#endif
#include "data/intro_tiles.inc"

u8 ram_tiles[512];
#ifdef MEGABOMBER_ADPCM
const char mb_loader_signature[] PROGMEM="MB4LOADER";
#else
const char mb_loader_signature[] PROGMEM="MBLOADER";
#endif

#define LOAD_BAR_X 3U
#define LOAD_BAR_W 24U
#define LOAD_BAR_Y 2U
#ifdef MEGABOMBER_ADPCM
#define LOADER_CACHE_ALL (MB_RESUME_CACHE_ASSETS|MB_ADPCM_CACHE_MENU|MB_ADPCM_CACHE_GAME)
#define LOADER_SPI_REQUIRED MB_ADPCM4_SPI_REQUIRED_BANKS
#else
#define LOADER_CACHE_ALL MB_RESUME_CACHE_ASSETS
#define LOADER_SPI_REQUIRED 2U
#endif

static u8 load_bar=0xff;
static void Put(u8 x,u8 y,u16 t){ SetTile((char)x,(char)y,t); }
static u8 Glyph(char c){
    if(c>='0' && c<='5') return (u8)(INTRO_TILE_FONT_FIRST+(c-'0'));
    if(c>='A' && c<='Z') return (u8)(INTRO_TILE_FONT_FIRST+6U+(c-'A'));
    return INTRO_TILE_BLANK;
}
static void Print(u8 x,u8 y,const char *s){ while(*s && x<30U) Put(x++,y,Glyph(*s++)); }
static void Blank(void){ for(u8 y=0;y<3U;y++) for(u8 x=0;x<30U;x++) Put(x,y,INTRO_TILE_BLANK); }

void MbIntroLoadProgress(u16 done,u16 total){
    u8 filled;
    if(!total) return;
    filled=(u8)(((u32)done*LOAD_BAR_W)/total);
    if(filled>LOAD_BAR_W) filled=LOAD_BAR_W;
    if(filled==load_bar) return;
    load_bar=filled;
    for(u8 x=0;x<LOAD_BAR_W;x++)
        Put((u8)(LOAD_BAR_X+x),LOAD_BAR_Y,x<filled?INTRO_TILE_BAR_FULL:INTRO_TILE_BAR_EMPTY);
}

static void Fatal(void){
    Blank();
    Print(12,0,"ERROR");
    for(;;) WaitVsync(1);
}

int main(void){
    SetTileTable((const char *)IntroTiles);
    Blank();
    Print(11,0,"LOADING");
    MbIntroLoadProgress(0,1);
    FadeIn(0,false);
    WaitVsync(1);

    if(!BootFsInit()) Fatal();
    if(BootFsSpiRamBanks()<LOADER_SPI_REQUIRED) Fatal();
    if(!BootFsIntroLoadBegin()) Fatal();
    for(;;){
        u8 r=BootFsIntroLoadStep();
        if(r==MB_INTRO_LOAD_DONE) break;
        if(r==MB_INTRO_LOAD_ERROR) Fatal();
        WaitVsync(1);
    }
    MbIntroLoadProgress(1,1);
    WaitVsync(2);

    /* Seed the title ROM with the freshly loaded cache and default setup state. */
    BootFsResumeWrite(MB_RESUME_TARGET_FRONTEND,0b11011011,0x54U,0x0cU,2U,
                      LOADER_CACHE_ALL,0U,0U,1U);
    if(BootFsBootBase()) return 0; /* success never returns: BASE == title record */
    Fatal();
    return 0;
}
