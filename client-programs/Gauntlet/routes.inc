/* Between-room maps reuse SPI video storage after the old world is finished. */
#include "ending_data.h"
#if GAUNTLET_BL5 && !GAUNTLET_TAS_COMPAT && !GAUNTLET_C_REFERENCE
extern void HintScreen(void);
#else
static void HintScreen(void);
#endif
extern void SceneScroll(u16 frame,u16 stride,u16 destination);
#if GAUNTLET_BL5 && !GAUNTLET_TAS_COMPAT
extern u8 RouteLoad(u8 next);
#else
static u8 __attribute__((noinline)) RouteLoad(u8 next){
    u8 *block=s240_workspace+sizeof(FATFS);
    if(pf_mount(&fs)!=FR_OK)return 1;
#if GAUNTLET_BL5 && !GAUNTLET_TAS_COMPAT
    strcpy_P((char *)block,PSTR("ROUTCMP.DAT"));
#define ROUTE_MAGIC "GRA2"
#else
    strcpy_P((char *)block,PSTR("ROUTES.DAT"));
#define ROUTE_MAGIC "GRA1"
#endif
    if(pf_open((char *)block)!=FR_OK)return 18;
    if(!ReadExact(block,16))return 19;
    if(memcmp_P(block,PSTR(ROUTE_MAGIC),4)||*(u32 *)(void *)(block+4)!=fs.fsize)return 20;
    u16 entries=block[8]|((u16)block[9]<<8);u8 edge=255,group=255;
    if(pf_lseek(46)!=FR_OK)return 19;
    while(entries--){
        if(!ReadExact(block,4))return 19;
        if(block[0]==gauntlet_level&&block[1]==next){edge=block[2];group=block[3];break;}
    }
    if(group>=5)return 20;
    if(pf_lseek(16+group*6)!=FR_OK||!ReadExact(block,6))return 19;
    u32 offset=*(u32 *)(void *)block;u16 size=block[4]|((u16)block[5]<<8);
#if GAUNTLET_BL5 && !GAUNTLET_TAS_COMPAT
    if(size<17079||size>=32768||offset+4>fs.fsize)return 20;
    if(pf_lseek(offset)!=FR_OK||CompressedAsset(16,size-16,0))return 19;
#else
    if(size<17079||size>=32768||offset+size>fs.fsize)return 20;
    if(pf_lseek(offset)!=FR_OK||!ReadExact(block,16))return 19;
    if(memcmp_P(block,PSTR("GRT2"),4))return 20;
    u16 expected=block[8]|((u16)block[9]<<8),crc=0xffff;
    if(StreamAsset(16,size-16,&crc))return 19;
    if(crc!=expected)return 20;
#endif
    if(edge<128){
        u8 bits;Read(120240UL+(edge>>3),&bits,1);bits|=GameBit(edge&7);Write(120240UL+(edge>>3),&bits,1);
    }
    /* Select precomputed tile variants for all paths visited in this game.
     * History lives in the existing serialized SPI state, not AVR SRAM. */
    u16 count,address=17079;Read(17077,&count,2);
    while(count--){
        if(address+3>size)return 20;
        Read(address,block,3);u16 cell=block[0]|((u16)block[1]<<8);u8 n=block[2],choice=0;
        address+=3;if(n>4||cell>=840)return 20;
        for(u8 i=0;i<n;++i){
            u8 id,bits;Read(address++,&id,1);if(id>=128)return 20;
            Read(120240UL+(id>>3),&bits,1);if(bits&(GameBit(id&7)))choice|=GameBit(i);
        }
        if(address+(17U<<n)>size)return 20;
        Read(address+(u16)choice*17,block,17);address+=17U<<n;
        u8 y=cell/30,x=cell%30;Write(1297+(u16)y*31+x,block,1);
        GuiWriteTile(3189+(u16)y*496+x*2,block+1);
    }
    Read(16,s240_lut,1024);Read(1040,s240_pair_lut,257);
    GuiReadTiles(2165);
    GuiReadMap(1297);
    s240_address[0]=0;s240_address[1]=3189>>8;s240_address[2]=3189&255;
    WrapOff();
    s240_stride_lo=62;s240_stride_hi=0;s240_fine=s240_yfine=0;
    return 0;
}
#undef ROUTE_MAGIC
#endif
/* Only accepted shared frames advance screen clocks; SD and UART waits do not.
 * $05 is the low byte of the NES results countdown, or the route NMI phase. */
#if GAUNTLET_TAS_COMPAT || GAUNTLET_C_REFERENCE
static u16 __attribute__((noinline)) RouteTick(u8 countdown){
    u16 first;
    do {
        WaitVsync(1);first=ReadJoypad(0);player2_buttons=ReadJoypad(1);
    }while(link_state==3&&!LinkTick(&first,&player2_buttons));
    if(countdown==1){if(room_frames)--room_frames;game_frame=room_frames;}
    else if(countdown==3){if(game_frame)--game_frame;}
    else if(!countdown)++game_frame;
    return first|player2_buttons;
}
#else
extern u16 RouteTick(u8 countdown);
#endif

void RankScreen(u16 previous_limit){
    /* NES $8773: show the increased maximum, without healing the player.
     * The screen owns $05/$06; world and health clocks remain suspended. */
    PauseScreen(1);LinkResume();game_frame=1800;
#if !GAUNTLET_TAS_COMPAT
    extern u16 HealthLimit(void);
    u16 limit=HealthLimit(),buttons;
#else
    u16 limit=HeroHealth(player_class,player_rank),buttons;
#endif
    buttons=RouteTick(2);
    while(buttons&BTN_START)buttons=RouteTick(3);
    do {
        buttons=RouteTick(3);
        if(previous_limit<limit)++previous_limit;
        PauseNumber(12,12,previous_limit);
    }while((previous_limit<limit||game_frame)&&!(buttons&BTN_START));
    for(u8 i=0;i<32;++i)RouteTick(3);
    ScreenFade(0);
    while(RouteTick(2)&BTN_START);
    PauseScreen(0);LinkResume();s240_busy=1;
}
static void __attribute__((noinline,optimize("Os","no-guess-branch-probability"))) RouteScreen(void){
    if(gauntlet_level>=99)return;
    u8 room=SpiRamReadU8(1,(u16)LEVEL_NES_RAM+0xc4);
    if(room&0x80){
        /* NES $c591/$8e1e: preserve the hint's input/clock boundary while
         * presenting the original portrait, clue panels and scrolling taunt. */
        HintScreen();LinkResume();
        asm volatile(".global gauntlet_hint_ready\ngauntlet_hint_ready:" ::: "memory");
        RouteTick(0);
        u16 scroll=0;
        while(!(RouteTick(0)&BTN_START)){
            SceneScroll(scroll,HINT_SCROLL_STRIDE,3189+200*62+2);
            if(++scroll==HINT_SCROLL_FRAMES)scroll=0;
        }
        while(RouteTick(2)&BTN_START);
    }else if(room&0x10){
        /* Reuse the stats view until the original results artwork is ported. */
        PauseScreen(1);LinkResume();room_frames=1800;game_frame=1800;
        u8 pending=3;u16 buttons;
        /* NES $86bb: release an already held Start before count-up.
         * The first poll precedes the first countdown NMI. */
        buttons=RouteTick(2);
        while(buttons&BTN_START)buttons=RouteTick(1);
        do{buttons=RouteTick(1);pending=PlayerResults(pending);}
        while(pending&&!(buttons&BTN_START));
        for(u8 i=0;i<32;++i)RouteTick(1);
    }
    ScreenFade(0);
    /* Fade and release wait do not run the NES results countdown. */
    if((room&0x90)==0x10){
        while(RouteTick(2)&BTN_START);
        PlayerResults(0);
        /* Normal exits already credit this boundary frame in HealthTick;
         * the results reset discards it, so restore it after the countdown. */
        ++game_frame;
    }
    player_enabled=0;gauntlet_ready=0;
    ApuSilence();SpeechEnabled=0;SetRenderingParameters(36,1);WaitVsync(1);
    while((s240_error=RouteLoad(gauntlet_level_request))){
        GameError(s240_error);
        while(!(ReadJoypad(0)&BTN_START))WaitVsync(1);
        s240_enabled=0;SetRenderingParameters(36,1);WaitVsync(1);
    }
    PresentScreen(20,224);
    ScreenFade(1);
    LinkResume();
    u8 pressed=0;
    asm volatile(".global gauntlet_route_ready\ngauntlet_route_ready:" ::: "memory");
    for(;;){
        u16 buttons=RouteTick(0)&(BTN_A|BTN_B|BTN_SELECT|BTN_START);
        if(buttons)pressed=1;
        else if(pressed)break;
    }
    ScreenFade(0);player_enabled=1;
}
