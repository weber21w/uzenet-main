/* All menu art is loaded once; two panoramas keep selection changes visible. */
#include "frontend_data.h"
static void FrontPalette(u32 address){
    u8 colors[32];Read(address,colors,32);
    PaletteSpi(GUI_FRONT,colors,1);
    PaletteSpi(GUI_FRONT+256,colors+16,0);
    s240_pair_lut[256]=colors[16];
}
static void __attribute__((noinline)) ScreenFade(u8 in){
#if !GAUNTLET_TAS_COMPAT
    nes_cache_prefix=64;
#endif
    extern volatile bool fadeActive;
    /* Music sequencing pauses during modal fades and SD work. Never leave
     * the mixer sustaining the last note throughout that interval. */
    ApuSilence();
    s240_busy=0;
    /* DDRC=0 is the kernel's immediate FadeOut(0) black level. */
    if(in){DDRC=0;s240_enabled=1;FadeIn(1,false);}
    else FadeOut(1,false);
    /* Advance the kernel fader once per field from this modal screen loop.
     * Keeping it out of the raster ISR preserves the SD loader's stack.
     * Present the final fade step for a complete field before returning;
     * callers may immediately replace the visible tiles after fade-out. */
    for(;;){WaitVsync(1);if(!fadeActive)break;ProcessFading();}
    s240_enabled=in;
    /* A modal caller can arrive late in the field. Present a complete
     * disabled field before it reuses the tile cache or performs SD reads. */
    if(!in)WaitVsync(1);
}
static u8 __attribute__((noinline)) FrontPreload(void){
    u8 *block=s240_workspace+sizeof(FATFS);
    s240_enabled=0;s240_busy=0;SpeechEnabled=0;ApuSilence();
    SetRenderingParameters(36,1);WaitVsync(1);
    if(pf_mount(&fs)!=FR_OK)return 1;
    gauntlet_spi_banks=SpiRamInitGetSize();if(gauntlet_spi_banks<2)return 2;
    if(OpenAsset(ASSET_FRONT,block,"FRNTALL.DAT")!=FR_OK)return 11;
    if(!ReadExact(block,16))return 12;
    if(memcmp_P(block,PSTR("GFA1"),4)||fs.fsize!=FRONT_SIZE)return 13;
    u16 expected=block[8]|((u16)block[9]<<8),crc=0xffff;
    /* The validated disk header is not consumed by any SPI menu reader. */
#if GAUNTLET_TAS_COMPAT || GAUNTLET_C_REFERENCE
    Write(FRONT_ARCHIVE,block,16);
#endif
    if(StreamAsset(FRONT_ARCHIVE+16,FRONT_SIZE-16,&crc))return 12;
    if(crc!=expected)return 13;
    SpiCopy(FRONT_TITLE_MUSIC,FRONT_AUDIO,FRONT_MUSIC_SIZE);
    return GuiLoad(GUI_FRONT);
}
static void FrontWipeRow(u8 y,u8 reveal){
    u8 x=gauntlet_frontend==4?19:5;
    u8 *row=(u8 *)pgm_read_word(s240_map_rows+y)+x;
    if(reveal){
#if !GAUNTLET_TAS_COMPAT
        SpiReadSmall0((u16)FRONT_MAP+(u16)y*31+x,row,6);
#else
        Read(FRONT_MAP+(u16)y*31+x,row,6);
#endif
    }
    else memset(row,96+31*4,6);
}
#if GAUNTLET_TAS_COMPAT || GAUNTLET_C_REFERENCE
static void __attribute__((noinline)) FrontLoad(u8 screen,u8 wipe){
    u16 back=s240_address[1]||s240_address[2]?0:FRONT_BUFFER;
    u32 record=FRONT_ARCHIVE+16+(u32)screen*FRONT_RECORD;
    u8 tile[16],row[31];
    for(u8 ty=0;ty<28;++ty){
        if(s240_enabled){WaitVsync(1);GameAudioTick(1);}
        /* Cover the old portrait while the other panorama is populated. */
        if(wipe&&ty<12)FrontWipeRow(ty+3,0);
        for(u8 tx=0;tx<30;++tx){
            if(tx==15&&s240_enabled){WaitVsync(1);GameAudioTick(1);}
            u16 value;
#if !GAUNTLET_TAS_COMPAT
            /* Exporter guarantees each record's palette/map stays in one
             * SPI bank; cached pixels may cross and retain their wide read. */
            SpiReadSmall(record>>16,(u16)record+32+(u16)ty*60+tx*2,&value,2);
#else
            Read(record+32+(u16)ty*60+tx*2,&value,2);
#endif
            row[tx]=value&0x8000?(u8)(96+(u8)value*4):(u8)(1+(value>>12));
            if(value&0x8000)memset(tile,0,16);
            else {
#if !GAUNTLET_TAS_COMPAT
                SpiReadSmall1((u16)FRONT_TILE_BANK+(value&4095)*16U,tile,16);
#else
                Read(FRONT_TILE_BANK+(u16)(value&4095)*16UL,tile,16);
#endif
            }
            u16 dst=back+(u16)ty*496+tx*2;
            GuiWriteTile(dst,tile);
        }
        row[30]=row[29];
#if !GAUNTLET_TAS_COMPAT
        SpiWriteSmall0((u16)FRONT_MAP+(u16)ty*31,row,31);
#else
        Write(FRONT_MAP+(u16)ty*31,row,31);
#endif
    }
    if(s240_enabled)WaitVsync(1);
    asm volatile(".global gauntlet_front_swap_begin\ngauntlet_front_swap_begin:" ::: "memory");
    FrontPalette(screen?record:FRONT_CYCLES);
    GuiReadTiles(record+1712);
    GuiReadMap(FRONT_MAP);
    if(wipe)for(u8 y=3;y<15;++y)FrontWipeRow(y,0);
    if(screen==1)memset((u8 *)pgm_read_word(s240_map_rows+3)+7,96+24*4,16);
    WrapOff();
    s240_x=s240_y=0;s240_fine=s240_yfine=0;s240_stride_lo=62;s240_stride_hi=0;
    s240_address[0]=0;s240_address[1]=back>>8;s240_address[2]=back;
    sprite_count=0;hud_valid=0;cached_x=cached_y=255;
    GameAudioStart();SpeechEnabled=0;ApuSilence();
    asm volatile(".global gauntlet_front_swap_end\ngauntlet_front_swap_end:" ::: "memory");
    if(wipe)for(u8 y=15;y>3;){WaitVsync(2);FrontWipeRow(--y,1);}
    if(!s240_enabled){
        while(sync_phase!=0);
        SetRenderingParameters(20,224);ClearVsyncFlag();WaitVsync(1);s240_enabled=1;
    }
}
#else
extern void FrontLoad(u8 screen,u8 wipe);
static void FrontPalette(u32) __attribute__((used));
static void FrontWipeRow(u8,u8) __attribute__((used));
asm(".global FrontPalette,FrontWipeRow");
#endif
#if !GAUNTLET_TAS_COMPAT
extern void FrontCursor(u8 held);
extern void FrontTalk(void);
#else
static void FrontCursor(u8 held){
    for(u8 i=0;i<2;++i){
        u8 value;Read(FRONT_MAP+(20+i*2)*31+10,&value,1);
        u8 *row=(u8 *)pgm_read_word(s240_map_rows+20+i*2);
        row[10]=player_count==i+1?96+(held?30:31)*4:value;
    }
}
static void __attribute__((noinline)) FrontTalk(void){
    /* NES types a character every four frames, including silent spaces. */
    u16 frame=game_music_frames;
#if !GAUNTLET_TAS_COMPAT
    /* NES repeats the typewriter/mouth sequence every 376 fields. */
    if(frame==376)game_music_frames=frame=0;
#endif
    if(frame>64)return;
    u8 count=frame>>2;
    u8 *row=(u8 *)pgm_read_word(s240_map_rows+3),blank=96+24*4;
#if !GAUNTLET_TAS_COMPAT
    if(frame&3)return;
    memset(row+7,blank,16);
    if(count)SpiReadSmall0((u16)FRONT_MAP+3*31+7,row+7,count);
#else
    for(u8 x=7;x<23;++x){
        u8 value=blank;
        if(x-7<count)Read(FRONT_MAP+3*31+x,&value,1);
        row[x]=value;
    }
#endif
    if(frame&&!(frame&3)&&count!=4&&count!=9)GameSound(SFX_LETTER);
    if(!(frame&3)){
        u8 pose=frame>=64?0:((frame>>2)%3);
        for(u8 y=0;y<8;++y){
#if !GAUNTLET_TAS_COMPAT
            SpiReadSmall1((u16)FRONT_MOUTHS+(u16)pose*256+y*32,s240_cache+(u16)y*256+64,32);
#else
            Read(FRONT_MOUTHS+(u16)pose*256+y*32,s240_cache+(u16)y*256+64,32);
#endif
        }
        for(u8 y=0;y<2;++y){
            row=(u8 *)pgm_read_word(s240_map_rows+13+y);
            for(u8 x=0;x<4;++x)row[13+x]=96+(16+y*4+x)*4;
        }
    }
}
#endif
/* Temporary test picker: use the independent one-row text raster, so no
 * additional SD assets, atlas upload, or persistent SRAM are needed. */
static void __attribute__((noinline)) FrontLevel(void){
    ApuSilence();
    SetRenderingParameters(100,8);
    u16 previous=0;
    for(;;){
        memset(s240_pair_lut,0,256);
        for(u8 y=0;y<7;++y){
            for(u8 x=0;x<5;++x)s240_pair_lut[y*32+11+x]=HudByte(pgm_read_byte(PSTR("\x0f\x10\x11\x10\x0f")+x),y);
            u8 value=gauntlet_level+1;
            for(u8 x=0;x<3;++x){s240_pair_lut[y*32+19-x]=HudByte(value%10,y);value/=10;}
        }
        s240_enabled=2;FadeIn(0,false);
        asm volatile(".global gauntlet_level_select_ready\ngauntlet_level_select_ready:" ::: "memory");
        WaitVsync(1);
        u16 buttons=ReadJoypad(0),pressed=buttons&~previous;previous=buttons;
        if(pressed&(BTN_A|BTN_START))break;
        s8 level=gauntlet_level;
        if(pressed&BTN_RIGHT)++level;if(pressed&BTN_LEFT)--level;
        if(pressed&BTN_UP)level+=10;if(pressed&BTN_DOWN)level-=10;
        if(level<0)level+=100;if(level>=100)level-=100;gauntlet_level=level;
    }
    while(ReadJoypad(0)&(BTN_A|BTN_START))WaitVsync(1);
    s240_enabled=0;FadeOut(0,false);
}
/* Return true only when a UART snapshot has taken over the display/world. */
#if GAUNTLET_TAS_COMPAT || GAUNTLET_C_REFERENCE || GAUNTLET_PASSWORDS
static u8 __attribute__((noinline)) FrontendRun(void){
    player_enabled=0;gauntlet_frontend=1;player_count=1;player_class=3;PlayerSetOtherClass(3);
#if GAUNTLET_UZENET
    gauntlet_online=0;
#endif
    u8 shown=255,selected=0,confirm=0;u16 previous=0,idle=0;
    while(!gauntlet_frontend_skip){
        s240_error=FrontPreload();
        if(!s240_error)break;
        GameError(s240_error);
        while(!gauntlet_frontend_skip&&!(ReadJoypad(0)&BTN_START))WaitVsync(1);
        while(ReadJoypad(0)&BTN_START)WaitVsync(1);
    }
    while(!gauntlet_frontend_skip){
        u8 screen=gauntlet_frontend==1?0:gauntlet_frontend==2?1:!selected?22:
            player_count==1||!(selected&2)?2+player_class:6+player_class*4+PlayerOtherClass();
        if(screen!=shown){
            u8 fade=shown==255||screen<2||shown<2;
            if(fade&&s240_enabled)ScreenFade(0);
            FrontLoad(screen,!fade);
            if(fade)ScreenFade(1);
            shown=screen;previous=ReadJoypad(0)|(gauntlet_frontend==4?ReadJoypad(1):0);
            if(gauntlet_frontend==2)FrontCursor(0);
        }
        asm volatile(".global gauntlet_frontend_ready\ngauntlet_frontend_ready:" ::: "memory");
        WaitVsync(1);
#if GAUNTLET_LINK_CABLE
        if(LinkMenuTick()){gauntlet_frontend=0;return 1;}
#endif
        GameAudioTick(0);
        if(gauntlet_frontend==2)FrontTalk();
        if(gauntlet_frontend==1&&!(game_music_frames&3))FrontPalette(FRONT_CYCLES+((game_music_frames>>2)&31)*32UL);
        u16 buttons=ReadJoypad(0)|(gauntlet_frontend==4?ReadJoypad(1):0),pressed=buttons&~previous;previous=buttons;
        if(link_state==2)continue;
        if(gauntlet_frontend==1&&!buttons){
            if(++idle==2400){gauntlet_demo=1;gauntlet_level=100;break;}
        }else idle=0;
        if(confirm){
            FrontCursor(!!(buttons&(BTN_START|BTN_A)));
            if(confirm>1)--confirm;
            if(confirm==1&&!(buttons&(BTN_START|BTN_A))){confirm=0;selected=0;++gauntlet_frontend;}
            continue;
        }
        if(pressed&BTN_B){
            if(gauntlet_frontend>1)--gauntlet_frontend;
        }else if(pressed&(BTN_START|BTN_A)){
            if(gauntlet_frontend==2){
#if !GAUNTLET_TAS_COMPAT
                GameSound(0x26);
#endif
                confirm=GAUNTLET_TAS_COMPAT?1:24;FrontCursor(1);continue;
            }
            if(gauntlet_frontend>=3&&!(selected&(GameBit(gauntlet_frontend-3))))continue;
            if(gauntlet_frontend>=3)password_key[gauntlet_frontend-3]=GetVsyncCounter()&31;
            if(gauntlet_frontend==4||(gauntlet_frontend==3&&player_count==1)){
                while((ReadJoypad(0)|ReadJoypad(1))&(BTN_START|BTN_A)) {WaitVsync(1);GameAudioTick(0);}
                break;
            }
            ++gauntlet_frontend;
        }else if(gauntlet_frontend==2&&(pressed&(BTN_UP|BTN_DOWN|BTN_LEFT|BTN_RIGHT|BTN_SELECT))){
#if GAUNTLET_UZENET
            u8 choice=gauntlet_online?3:player_count;
            if(pressed&(BTN_UP|BTN_LEFT))choice=choice==1?3:choice-1;
            else choice=choice==3?1:choice+1;
            gauntlet_online=choice==3;player_count=choice==2?2:1;
            FrontCursor(0);GameSound(SFX_KEY);
#else
            player_count=3-player_count;FrontCursor(0);GameSound(SFX_KEY);
#endif
        }else if(gauntlet_frontend>=3&&(pressed&(BTN_UP|BTN_LEFT|BTN_DOWN|BTN_RIGHT))){
            u8 hero=(pressed&BTN_UP)?0:(pressed&BTN_LEFT)?1:(pressed&BTN_DOWN)?2:3;
            if(gauntlet_frontend==3)player_class=hero;else PlayerSetOtherClass(hero);
            selected|=GameBit(gauntlet_frontend-3);
        }
    }
    if(s240_enabled)ScreenFade(0);
    if(GAUNTLET_TEST_PRESET&&!gauntlet_frontend_skip&&!gauntlet_demo)FrontLevel();
    gauntlet_frontend=0;player_enabled=1;s240_enabled=0;ApuSilence();
    return 0;
}
#else
extern u8 FrontendRun(void);
static u8 FrontPreload(void) __attribute__((used));
static void ScreenFade(u8) __attribute__((used));
static void FrontLevel(void) __attribute__((used));
asm(".global FrontPreload,ScreenFade,FrontLevel");
#endif

