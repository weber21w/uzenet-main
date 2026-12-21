/* Completion owns the display only after a final-level exit. World state
 * is no longer needed, so the ending reuses the normal SPI screen loader. */
#include "ending_data.h"
extern void SceneScroll(u16 frame,u16 stride,u16 destination);
static void __attribute__((noinline,used)) SceneBegin(void){
    ScreenFade(0);SpeechEnabled=0;gauntlet_ready=0;player_enabled=0;
    SetRenderingParameters(36,1);WaitVsync(1);
}
static void __attribute__((noinline,used)) SceneShow(void){PresentScreen(20,224);ScreenFade(1);}
static void SceneTiles(void){
#if GAUNTLET_BL5 && !GAUNTLET_TAS_COMPAT
    extern void GuiScene(void);GuiScene();
#else
    Read(16,s240_lut,1024);Read(1040,s240_pair_lut,257);
    GuiReadTiles(2165);GuiReadMap(1297);
    s240_address[0]=0;s240_address[1]=3189>>8;s240_address[2]=3189&255;
    WrapOff();s240_stride_lo=62;s240_stride_hi=0;s240_fine=s240_yfine=0;
#endif
}
#if GAUNTLET_BL5 && !GAUNTLET_TAS_COMPAT && !GAUNTLET_C_REFERENCE
extern u8 SceneLoad(u8 variant);
#else
static u8 __attribute__((noinline)) SceneLoad(u8 variant){
    u8 *block=s240_workspace+sizeof(FATFS);
    if(pf_mount(&fs)!=FR_OK)return 1;
    if(OpenAsset(ASSET_ENDING,block,"ENDING.DAT")!=FR_OK)return 11;
    if(variant!=255){
        if(pf_lseek(HINT_DIRECTORY+(u16)variant*4)||!ReadExact(block,4)||pf_lseek(*(u32 *)(void *)block))return 12;
    }
    if(CompressedAsset(16,variant==255?ENDING_SCREEN_SIZE:HINT_SCREEN_SIZE,0))return 12;
    if(variant==255){
        _Static_assert(ENDING_MUSIC_SIZE<=NES_MUSIC_SIZE,"Ending music allocation");
        if(pf_lseek(ENDING_MUSIC_OFFSET)||CompressedAsset((u16)LEVEL_PACK_SIZE,ENDING_MUSIC_SIZE,1))return 12;
    }
    SceneTiles();return 0;
}
#endif
#if GAUNTLET_BL5 && !GAUNTLET_TAS_COMPAT && !GAUNTLET_C_REFERENCE
extern void HintScreen(void);
asm(".global SceneBegin,SceneShow");
#else
static void HintScreen(void){
    extern u8 dead_players;
    u8 hint=SpiRamReadU8(1,(u16)LEVEL_NES_RAM+0xc5);
    u8 mask=(hint&32)?((player_count==2?3:1)&~dead_players):0;
    SceneBegin();
    s240_error=SceneLoad((player_count==2?2:0)+mask);
    if(s240_error){GameError(s240_error);return;}
    u8 symbol=SpiRamReadU8(0,HINT_SYMBOLS+(hint&7));
    for(u8 who=0;who<player_count;++who)if(mask&GameBit(who)){
        u8 code=(symbol^password_key[who])&31;
        SpiReadSmall0(HINT_FONT+(u16)code*16,s240_hud_map,16);
        GuiWriteTile(3189+120*62+2+(u16)who*40+(hint&7)*2,s240_hud_map);
    }
    SceneShow();
}
#endif
static void EndingScreen(void){
    SceneBegin();
    s240_error=SceneLoad(255);if(s240_error){GameError(s240_error);return;}
    SceneShow();
    gauntlet_frontend=0;GameAudioStart();
    asm volatile(".global gauntlet_ending_ready\ngauntlet_ending_ready:" ::: "memory");
    u8 previous=BTN_START;u16 scroll=0;
    for(;;){
        u8 buttons=RouteTick(2);GameAudioTick(0);
        if((buttons&BTN_START)&&!(previous&BTN_START))break;
        previous=buttons;
        SceneScroll(scroll,ENDING_SCROLL_STRIDE,3189+192*62+2);
        if(++scroll==ENDING_SCROLL_FRAMES)scroll=0;
    }
    /* The caller uses the same fade/session reset as Quit and attract exit. */
}

