#include <uzebox.h>
#include "Video.h"
#include "input.h"
#include "world.h"
#include "game.h"
#include "levels.h"
#include "audio.h"

static void initializeGame(void) __attribute__((noinline));
static void initializeGame(void){
    initializeDisplay();
    Audio_Init();
    Input_reset();
    /* Mount/open the self-contained dependency while scanout is explicitly off
     * the shared SD/SPI-RAM bus. */
    displayReserveSpi();
    Levels_Init();
    displayReleaseSpi();
    Game_Init();
    Game_Draw();
    updateDisplay();
}

static void loadWorld(void) __attribute__((noinline));
static void loadWorld(void){
    Audio_StopMusic();
    displayReserveSpi();
    if(!Levels_GetPalette(Game_LevelIndex(),displayPalette)){
        Game_ReportLoadError(GAME_LOAD_ERROR_PALETTE);
    }else if(!World_LoadLevelBuffered(Game_LevelIndex(),Game_LevelWidth(),Game_LevelHeight(),Game_LevelWrap(),
                                      Game_LoadScratch(),Game_LoadScratchBytes())){
        Game_ReportLoadError(GAME_LOAD_ERROR_WORLD);
    }else if(Game_SolutionRequested() && !Levels_LoadSolution(Game_LevelIndex())){
        Game_ReportLoadError(GAME_LOAD_ERROR_SOLUTION);
    }else{
        Game_AcknowledgeWorldLoad();
        if(!Audio_PreloadPendingSong()) Audio_StopMusic();
    }
    displayReleaseSpi();
}

int main(void){
    u16 lastVsync;
    initializeGame();

    lastVsync=GetVsyncCounter();
    for(;;){
        u16 now;
        do{ now=GetVsyncCounter(); }while(now==lastVsync);
        Game_DisplayFieldsElapsed((u16)(now-lastVsync));
        lastVsync=now;
        waitDisplayBufferAvailable();
        /* Do input/draw immediately after the field boundary. Menu/title music
         * can require SD I/O; doing that here used to delay drawing enough for
         * hardware to enter the active-video SPI repeat path. Refill audio only
         * after the new SRAM frame has been published below. */
        Input_update();
        Game_HandleInput();

        Game_Draw();
        updateDisplay();

        /* Game_AfterPublish() may perform substantial SPI-RAM work: lemming
         * state traffic, collision/trigger reads, terrain edits, and Pair14
         * history access. A normal published frame is scanned from immutable
         * SRAM on the next field, but if post-publish work overruns that field
         * the following repeat renderer would otherwise fall back to SPI and
         * contend with foreground. Hold the no-SPI reservation for the complete
         * post-publish phase so an overrun repeats the same clean SRAM image
         * instead of corrupting one or more scanlines. */
        displayFrameStartSpiBegin();
        /* Any SD-backed menu refill now happens while the just-published SRAM
         * frame is immutable and scanout is forced off SPI. If it spans a
         * field, hardware repeats that clean SRAM frame rather than invoking
         * the SPI-RAM repeat renderer. Gameplay audio is already SPI-resident. */
        Audio_FrameStart();
        Game_AfterPublish();
        displayFrameStartSpiEnd();

        if(Game_SelectorLoadPending()){
            /* The selector borrows the disposable gameplay regions of SPI RAM
             * but never the 3 KiB video repeat buffer. Host builds may stage the
             * compact selector directory here; AVR uses direct short reads. */
            Audio_StopMusic();
            displayReserveSpi();
            (void)Game_LoadSelectorCache();
            displayReleaseSpi();
        }

        if(Game_WorldLoadPending()){
            /* All world planes and the entire current song are reconstructed
             * under this one loading-screen reservation. Once it is released,
             * gameplay performs zero SD reads/seeks regardless of scrolling. */
            /* Load the level palette before World_LoadLevel invalidates the selector
             * SPI cache. The 16 bytes go directly into the aligned scanout table;
             * the loading screen uses only globally fixed palette indices. */
            loadWorld();
        }
        Input_consumePressed();
    }
}
