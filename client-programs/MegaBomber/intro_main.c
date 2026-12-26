#include <avr/pgmspace.h>
#include <uzebox.h>
#include <stdint.h>
#include "bootfs.h"
#include "emulator_hints.h"
#ifdef MEGABOMBER_ADPCM
#include "adpcm_audio.h"
#else
#include "musicstream.h"
#include "data/patches.inc"
#endif
#include "data/intro_tiles.inc"
#include "data/title_mode1.inc"
#include "data/loading_mode1.inc"
#include "data/intro_anim.inc"

/* Mode 1 has no RAM-tile store.  BootFs still wants one 512-byte sector
 * staging area while it alternates the shared SPI bus between SD and SRAM. */
u8 ram_tiles[512];

#ifdef MEGABOMBER_COPROC
const char mb_intro_signature[] PROGMEM="MBCPINT";
/* Official 20-byte UzeNet release identity marker (UZROMID1 | MB4CPRC0 | b14). */
const uint8_t mb_uzenet_release_id[20] PROGMEM __attribute__((used)) = {
    'U','Z','R','O','M','I','D','1',
    'M','B','4','C','P','R','C','0',
    14u, 0u, 0u, 0u
};
#elif defined(MEGABOMBER_ADPCM)
const char mb_intro_signature[] PROGMEM="MB4INTRO";
#else
const char mb_intro_signature[] PROGMEM="MBINTRO";
#endif

#define INTRO_BAR_X LOADING_MODE1_X
#define INTRO_BAR_W 12U
#define LOADER_FIRST_RENDER_LINE 131U
#define LOADER_RENDER_LINES 24U
#define LOADER_VISIBLE_FIELDS 15U
#define LOADER_CYCLE_FIELDS 60U
#define LOADER_Y 0U
#define INTRO_BAR_Y 0U
#define INTRO_ANIM_FIRST_RENDER_LINE 103U
#define INTRO_ANIM_RENDER_LINES 80U
#define INTRO_ANIM_X 7U
#define INTRO_ANIM_Y 0U
#define FRONTEND_PHASE_IDLE 0U
#define FRONTEND_PHASE_INTRO 1U
#define FRONTEND_PHASE_LOADING 2U
#ifdef MEGABOMBER_COPROC
#define INTRO_CACHE_ALL (MB_RESUME_CACHE_ASSETS|MB_ADPCM_CACHE_MENU|MB_ADPCM_CACHE_GAME)
#define INTRO_SPI_REQUIRED 2U
#elif defined(MEGABOMBER_ADPCM)
#define INTRO_CACHE_ALL (MB_RESUME_CACHE_ASSETS|MB_ADPCM_CACHE_MENU|MB_ADPCM_CACHE_GAME)
#define INTRO_SPI_REQUIRED MB_ADPCM4_SPI_REQUIRED_BANKS
#else
#define INTRO_CACHE_ALL MB_RESUME_CACHE_ASSETS
#define INTRO_SPI_REQUIRED 2U
#endif

static u8 intro_bar=0xff;
static u8 intro_source_map=0;
static u8 intro_options=0b11011011;
static u8 intro_slots=0x54U;
static u8 intro_teams=0x0cU;
static u8 intro_difficulty=2U;
static volatile u8 frontend_phase;
static volatile u8 intro_anim_frame;
static volatile u8 intro_anim_tick;
static volatile u8 intro_anim_done;
static volatile u8 loader_vsync_phase;
static u8 loader_screen_active;

static void IntroPut(u8 x,u8 y,u16 t){ SetTile((char)x,(char)y,t); }

static void IntroBlank(void){
    for(u8 y=0;y<22U;y++) for(u8 x=0;x<30U;x++) IntroPut(x,y,INTRO_TILE_BLANK);
}

static u8 IntroGlyph(char c){
    if(c>='0' && c<='5') return (u8)(INTRO_TILE_FONT_FIRST+(c-'0'));
    if(c>='A' && c<='Z') return (u8)(INTRO_TILE_FONT_FIRST+6U+(c-'A'));
    return INTRO_TILE_BLANK;
}

static u8 IntroLenP(const char *p){
    u8 n=0; while(pgm_read_byte(p+n) && n<30U) n++; return n;
}

static void IntroPrintP(u8 x,u8 y,const char *p){
    char c;
    while(x<30U && (c=(char)pgm_read_byte(p++))!=0) IntroPut(x++,y,IntroGlyph(c));
}

static void IntroCenterP(u8 y,const char *p){
    u8 n=IntroLenP(p);
    IntroPrintP((u8)((30U-n)>>1),y,p);
}

static void IntroClearRow(u8 y){ for(u8 x=0;x<30U;x++) IntroPut(x,y,INTRO_TILE_BLANK); }

static void IntroAnimDraw(u8 frame){
    u16 base=(u16)frame*(u16)(INTRO_ANIM_W*INTRO_ANIM_H);
    for(u8 y=0;y<INTRO_ANIM_H;y++){
        for(u8 x=0;x<INTRO_ANIM_W;x++){
            IntroPut((u8)(INTRO_ANIM_X+x),(u8)(INTRO_ANIM_Y+y),
                     pgm_read_byte(&IntroAnimMaps[base+(u16)y*INTRO_ANIM_W+x]));
        }
    }
}

static void IntroAnimStart(void){
    SetTileTable((const char *)IntroAnimTiles);
    for(u8 y=0;y<22U;y++) for(u8 x=0;x<30U;x++) IntroPut(x,y,0U);
    intro_anim_frame=0U;
    intro_anim_tick=0U;
    intro_anim_done=0U;
    frontend_phase=FRONTEND_PHASE_INTRO;
    SetRenderingParameters(INTRO_ANIM_FIRST_RENDER_LINE,INTRO_ANIM_RENDER_LINES);
    IntroAnimDraw(0U);
    FadeIn(1,false);
}

static void LoaderBarPaint(u8 pixels){
    for(u8 i=0;i<INTRO_BAR_W;i++){
        u8 fill=0U;
        u8 start=(u8)(i*8U);
        if(pixels>start){
            fill=(u8)(pixels-start);
            if(fill>8U) fill=8U;
        }
        IntroPut((u8)(INTRO_BAR_X+i),INTRO_BAR_Y,
                 (u16)(LOADING_MODE1_BAR_BASE+fill));
    }
}

static void LoaderDraw(void){
    SetTileTable((const char *)LoadingMode1Tiles);
    for(u8 y=0;y<22U;y++) for(u8 x=0;x<30U;x++) IntroPut(x,y,0U);
    for(u8 y=0;y<LOADING_MODE1_H;y++) for(u8 x=0;x<30U;x++)
        IntroPut(x,(u8)(LOADER_Y+y),pgm_read_word(&LoadingMode1Map[(u16)y*30U+x]));
    /* The new 128x24 artwork intentionally leaves its upper-left
       96 pixels black; draw the 12-tile progress bar directly over it. */
    LoaderBarPaint(intro_bar);
    loader_screen_active=1U;
}

void MbIntroLoadProgress(u16 done,u16 total){
    u8 pixels;
    if(total==0U) total=1U;
    {
        u32 scaled=((u32)done*(u32)(INTRO_BAR_W*8U)+(u32)(total>>1))/((u32)total);
        if(scaled>(u32)(INTRO_BAR_W*8U)) scaled=(u32)(INTRO_BAR_W*8U);
        pixels=(u8)scaled;
    }
    if(intro_bar==pixels) return;
    intro_bar=pixels;
    if(loader_screen_active) LoaderBarPaint(pixels);
}

/* Runs once per actual field. Intro animation therefore remains frame-locked
 * even while the foreground is inside a long SD->SPI transfer. Once the intro
 * is over, the same callback gives the slow cold-loader a low-duty-cycle
 * display: about 1/4 second visible, then 3/4 second blank, once per second. */
static void FrontendVsyncCallback(void){
    if(frontend_phase==FRONTEND_PHASE_INTRO){
        u8 dur=pgm_read_byte(&IntroAnimDuration[intro_anim_frame]);
        intro_anim_tick++;
        if(intro_anim_tick>=dur){
            intro_anim_tick=0U;
            intro_anim_frame++;
            if(intro_anim_frame>=INTRO_ANIM_FRAME_COUNT){
                intro_anim_done=1U;
                frontend_phase=FRONTEND_PHASE_IDLE;
            }else{
                IntroAnimDraw(intro_anim_frame);
            }
        }
    }else if(frontend_phase==FRONTEND_PHASE_LOADING){
        SetRenderingParameters(LOADER_FIRST_RENDER_LINE,
                               (loader_vsync_phase<LOADER_VISIBLE_FIELDS)?LOADER_RENDER_LINES:0U);
        loader_vsync_phase++;
        if(loader_vsync_phase>=LOADER_CYCLE_FIELDS) loader_vsync_phase=0U;
    }
}


static void IntroErrorText(u8 diag){
    if(MB_BOOTFS_DIAG_IS_FS_ERR(diag)){
        IntroCenterP(13,PSTR("SD FAT ERROR"));
    }else switch(diag){
        case MB_BOOTFS_DIAG_NO_LOADER:      IntroCenterP(13,PSTR("BOOTLOADER 5 REQUIRED")); break;
        case MB_BOOTFS_DIAG_SPIRAM:         IntroCenterP(13,PSTR("SPI RAM NOT FOUND")); break;
        case MB_BOOTFS_DIAG_ADPCM_CAPACITY: IntroCenterP(13,PSTR("4 MB SPI RAM REQUIRED")); break;
        case MB_BOOTFS_DIAG_ASSET_LOAD:     IntroCenterP(13,PSTR("ASSET READ FAILED")); break;
        case MB_BOOTFS_DIAG_ASSET_VERIFY:   IntroCenterP(13,PSTR("ASSET CHECK FAILED")); break;
        case MB_BOOTFS_DIAG_ADPCM_LOAD:     IntroCenterP(13,PSTR("AUDIO READ FAILED")); break;
        case MB_BOOTFS_DIAG_ADPCM_VERIFY:   IntroCenterP(13,PSTR("AUDIO CHECK FAILED")); break;
        default:                            IntroCenterP(13,PSTR("SD CARD ERROR")); break;
    }
}

static void IntroFatal(u8 diag){
    EmulatorHint(EMU_HINT_SPEED,0);
    frontend_phase=FRONTEND_PHASE_IDLE;
    SetUserPostVsyncCallback((VsyncCallBackFunc)0);
    loader_screen_active=0U;
    SetRenderingParameters(FIRST_RENDER_LINE,FRAME_LINES);
    SetTileTable((const char *)IntroTiles);
    IntroBlank();
    IntroCenterP(10,PSTR("STARTUP ERROR"));
    IntroErrorText(diag);
    IntroCenterP(16,PSTR("CHECK SD AND HARDWARE"));
    FadeIn(1,false);
    for(;;) WaitVsync(1);
}

static void TitleDraw(void){
    SetTileTable((const char *)TitleMode1Tiles);
    for(u8 y=0;y<22U;y++) for(u8 x=0;x<30U;x++)
        IntroPut(x,y,pgm_read_word(&TitleMode1Map[(u16)y*30U+x]));
}

static void TitleCursor(u8 choice){
    u8 dst=(choice?TITLE_CURSOR_UZENET_Y:TITLE_CURSOR_LOCAL_Y);
    for(u8 yy=0;yy<2U;yy++) for(u8 xx=0;xx<2U;xx++){
        IntroPut((u8)(TITLE_CURSOR_X+xx),(u8)(TITLE_CURSOR_LOCAL_Y+yy),TITLE_MODE1_BLANK_TILE);
        IntroPut((u8)(TITLE_CURSOR_X+xx),(u8)(TITLE_CURSOR_UZENET_Y+yy),TITLE_MODE1_BLANK_TILE);
    }
    for(u8 yy=0;yy<2U;yy++) for(u8 xx=0;xx<2U;xx++)
        IntroPut((u8)(TITLE_CURSOR_X+xx),(u8)(dst+yy),
                 pgm_read_word(&TitleMode1Cursor[(u8)(yy*2U+xx)]));
}

/* A return from gameplay carries a one-shot same-bundle handoff. Consume it
 * here so RELOAD BASE ROM / soft-reset can reach the title immediately instead
 * of copying 3.55 MB again. Cold power-on has no VALID target byte. */
static u8 IntroAdoptWarmCache(void){
    u8 cache=0,net=0,lmask=0,seed=1;
    u8 r=BootFsResumeRead(0,&intro_options,&intro_slots,&intro_teams,&intro_difficulty,
                          &cache,&intro_source_map,&net,&lmask,&seed);
    if(r!=MB_RESUME_FRONTEND) return 0;
    /* Semantic state check only: this is not a cache signature/hash. */
    if((cache&INTRO_CACHE_ALL)!=INTRO_CACHE_ALL) return 0;
    BootFsAdoptResumeCache(INTRO_CACHE_ALL);
    return 1;
}

#ifdef MEGABOMBER_ADPCM
static void IntroTitleAudioStart(void){
    MbAdpcmInit(INTRO_CACHE_ALL,0U);
    if(!MbAdpcmReady()) IntroFatal(MB_BOOTFS_DIAG_ADPCM_VERIFY);
    SetMasterVolume(255U);
    MbAdpcmPrepareMenu();
    StartSong(TITLE_SONG_OFFSET);
}
#else
static void IntroTitleAudioStart(void){
    if(!MusicStreamInit()) IntroFatal(MB_BOOTFS_DIAG_ASSET_LOAD);
    InitMusicPlayer(patches);
    SetMasterVolume(128U);
    StartSong(TITLE_SONG_OFFSET);
}
#endif

static void TitleRun(void){
    u8 choice=0;
    u16 old;
    /* Pass 322: loading already runs in the final 30x22 raster, so title entry
       is just a VRAM/tile-table swap.  Do not blank the DAC between the full
       progress bar and title; this makes the handoff directly observable. */
    TitleDraw();
    TitleCursor(0);
    FadeIn(0,false);
    IntroTitleAudioStart();
    WaitVsync(1);
    ReadControllers();
    old=ReadJoypad(0);
    for(;;){
        u16 now,pressed;
        ReadControllers();
        now=ReadJoypad(0); pressed=(u16)(now&~old); old=now;
        if(pressed&(BTN_UP|BTN_DOWN)){
            choice^=1U;
            TitleCursor(choice);
#ifdef MEGABOMBER_ADPCM
            MbAdpcmTriggerSfx(MB_SFX_CURSOR,255U,true);
#endif
        }else if(pressed&(BTN_A|BTN_START)){
            u8 net_request=choice?MB_RESUME_NET_CONNECT:0U;
#ifdef MEGABOMBER_ADPCM
            MbAdpcmTriggerSfx(MB_SFX_SELECT,255U,true);
            /* Let the confirm chirp play audibly before the title fades/boots. */
            while(MbAdpcmSfxBusy()) WaitVsync(1);
#else
            WaitVsync(1);
#endif
            FadeOut(1,true);
#ifndef MEGABOMBER_ADPCM
            /* The sequencer reads SPI RAM from VSync. Stop it before the
               handoff mailbox and bootloader take ownership of the SPI bus. */
            StopSong();
#endif
            /* A warm title return deferred SD re-init until the player commits.
               BootFsBootBundle() restores/rebuilds the FAT geometry as needed. */
#ifdef MEGABOMBER_COPROC
            MbAdpcmSuspendForSpi();
            MbCoprocSaveState();
            MbAdpcmResumeAfterSpi();
#endif
            BootFsResumeWrite((u8)(MB_RESUME_TARGET_FRONTEND|MB_RESUME_TARGET_SETUP|intro_source_map),
                              intro_options,intro_slots,intro_teams,intro_difficulty,
                              INTRO_CACHE_ALL,net_request,0U,1U);
            if(BootFsBootBundle(0)) return; /* success never returns */
            BootFsResumeClear();
            IntroFatal(MB_BOOTFS_DIAG_ASSET_LOAD);
        }
        WaitVsync(1);
    }
}

int main(void){
#ifdef MEGABOMBER_COPROC
    asm volatile("" :: "r"(pgm_read_byte(&mb_uzenet_release_id[0])));
#endif
    EmulatorHint(EMU_HINT_SPEED,0);
    u8 warm=IntroAdoptWarmCache();

    if(!warm){
        EmulatorHint(EMU_HINT_SPEED,1);
        u8 load_done=0U;
        loader_screen_active=0U;
        intro_bar=0U;

        /* The intro is the first loading phase. Its animation is advanced from
           VSync while the foreground performs BootFS initialization and fast
           SD->SPI bursts. If loading finishes first, the intro still completes;
           if the intro finishes first, the normal progress screen takes over. */
        IntroAnimStart();
        SetUserPostVsyncCallback(FrontendVsyncCallback);
        WaitVsync(1);

        if(!BootFsInit()) IntroFatal(BootFsDiag());
        if(BootFsSpiRamBanks()<INTRO_SPI_REQUIRED){
#ifdef MEGABOMBER_ADPCM
            IntroFatal(MB_BOOTFS_DIAG_ADPCM_CAPACITY);
#else
            IntroFatal(MB_BOOTFS_DIAG_SPIRAM);
#endif
        }
        if(!BootFsIntroLoadBegin()) IntroFatal(BootFsDiag());

        for(;;){
            if(!load_done){
                u8 load=BootFsIntroLoadStep();
                if(load==MB_INTRO_LOAD_ERROR) IntroFatal(BootFsDiag());
                if(load==MB_INTRO_LOAD_DONE) load_done=1U;
            }

            if(intro_anim_done){
                if(load_done) break;
                if(!loader_screen_active){
                    frontend_phase=FRONTEND_PHASE_IDLE;
                    SetRenderingParameters(LOADER_FIRST_RENDER_LINE,LOADER_RENDER_LINES);
                    LoaderDraw();
                    FadeIn(0,false);
                    loader_vsync_phase=0U;
                    frontend_phase=FRONTEND_PHASE_LOADING;
                }
            }else if(load_done){
                /* Loading beat the ~2.85 s intro. Yield until its explosion
                   transition completes, then skip the progress screen. */
                WaitVsync(1);
            }
        }

        frontend_phase=FRONTEND_PHASE_IDLE;
        SetUserPostVsyncCallback((VsyncCallBackFunc)0);
        if(loader_screen_active){
            SetRenderingParameters(LOADER_FIRST_RENDER_LINE,LOADER_RENDER_LINES);
            MbIntroLoadProgress(1U,1U);
            WaitVsync(2);
        }
    }

    EmulatorHint(EMU_HINT_SPEED,0);
    SetRenderingParameters(FIRST_RENDER_LINE,FRAME_LINES);
    WaitVsync(1);
    TitleRun();
    return 0;
}
