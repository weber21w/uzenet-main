#include <uzebox.h>
#include "TennisTypes.h"
#include "TennisInput.h"
#include "TennisPhysics.h"
#include "TennisRender.h"
#include "TennisPlay.h"
#include "TennisAI.h"

/* If this file is ever compiled without the shared kernel configuration, fail
 * immediately instead of producing a plausible-looking build with the stock
 * 32 RAM tiles / 32 sprites. */
#if FT_BUILD_PASS != 14
#error FreeTennisConfig.h was not force-included (expected pass 14)
#endif
#if VIDEO_MODE != 3
#error Free Tennis pass 14 requires video mode 3
#endif
#if RAM_TILES_COUNT != 34
#error Free Tennis pass 14 requires RAM_TILES_COUNT=34
#endif
#if MAX_SPRITES != 14
#error Free Tennis pass 14 requires MAX_SPRITES=14
#endif
#if SOUND_MIXER != MIXER_TYPE_INLINE
#error Free Tennis pass 14 requires the inline mixer
#endif
#if SOUND_CHANNEL_5_ENABLE != 0
#error Free Tennis pass 14 requires inline channel 5 disabled
#endif

/* Persistent state is static so avr-size includes it in .bss. This makes the
 * reported Data figure a much more honest SRAM baseline than pass 1-3, where
 * the same state lived invisibly on main()'s stack. */
static TennisPlayer players[2];
static TennisBall ball;
static TennisPlayState play;
static TennisAIState aiP1;
static TennisAIState aiP2;

int main(void){
    u16 oldPad0=0,oldPad1=0;

    TennisRender_Init();
    TennisPhysics_Init();
    TennisAI_Init(&aiP1);
    TennisAI_Init(&aiP2);
    TennisPlay_Init(&ball,&play,players);

    while(1){
        u16 raw0,raw1,rawPressed0,rawPressed1;
        u16 pads[2],pressed[2];
        u16 aiPressed0=0,aiPressed1=0;
        u8 advanceBall;

        WaitVsync(1);
        raw0=ReadJoypad(0);
        raw1=ReadJoypad(1);
        rawPressed0=(u16)(raw0&~oldPad0);
        rawPressed1=(u16)(raw1&~oldPad1);
        oldPad0=raw0;
        oldPad1=raw1;

        if(rawPressed0&BTN_SELECT){
            if(raw0&BTN_SL) TennisPlay_CyclePlayer(&ball,&play,players,0);
            else if(raw0&BTN_SR) TennisPlay_CyclePlayer(&ball,&play,players,1);
            else TennisPlay_CycleSurfaceAndRestart(&ball,&play,players);
            TennisAI_Init(&aiP1);
            TennisAI_Init(&aiP2);
        }
        if(rawPressed1&BTN_SELECT){
            TennisPlay_ToggleCpuP2(&play);
            TennisAI_Init(&aiP1);
            TennisAI_Init(&aiP2);
        }
        if(rawPressed0&BTN_START){
            if(raw0&BTN_X){
                TennisPlay_ToggleCpuP1(&play);
                TennisAI_Init(&aiP1);
            }else{
                TennisPlay_RestartMatch(&ball,&play,players);
                TennisAI_Init(&aiP1);
                TennisAI_Init(&aiP2);
            }
        }

        if(play.cpu_p1){
            pads[0]=TennisAI_UpdateP1(&aiP1,&ball,&play,players,&aiPressed0);
            pressed[0]=aiPressed0;
        }else{
            pads[0]=raw0;
            pressed[0]=rawPressed0;
        }
        if(play.cpu_p2){
            pads[1]=TennisAI_UpdateP2(&aiP2,&ball,&play,players,&aiPressed1);
            pressed[1]=aiPressed1;
        }else{
            pads[1]=raw1;
            pressed[1]=rawPressed1;
        }

        if(TennisPlay_IsMovementEnabled(&play,0))
            TennisInput_UpdatePlayer(&players[0],pads[0]);
        else
            TennisInput_StopPlayer(&players[0]);
        if(TennisPlay_IsMovementEnabled(&play,1))
            TennisInput_UpdatePlayer(&players[1],pads[1]);
        else
            TennisInput_StopPlayer(&players[1]);

        advanceBall=TennisPlay_BeforePhysics(&ball,&play,players,pads,pressed);
        if(advanceBall){
            TennisPhysics_UpdateBall(&ball);
            TennisPlay_AfterPhysics(&ball,&play,players);
        }
        TennisRender_Frame(players,&ball,&play);
    }
    return 0;
}
