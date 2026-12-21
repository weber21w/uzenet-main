/* The unused tail of SPI RAM preserves video state; the world stays intact. */
#include "pause_data.h"
#if GAUNTLET_FULL_COLOR
extern void FullColorPauseConvert(void);
#endif
#define PAUSE_BACKUP 127300UL
#define PAUSE_STAGING (GAUNTLET_TAS_COMPAT?PAUSE_BACKUP+3390:129306UL)
#define pause_visible ((hud_valid>>7)&1)
#if !GAUNTLET_PASSWORDS
/* Bit zero belongs to this menu only while the pause flag is set. */
_Static_assert(PAUSE_BLANK==128&&PAUSE_CURSOR_RIGHT==248&&PAUSE_CURSOR_LEFT==252,"Assembly pause cursor tiles");
extern u8 PauseMenu(u16 pressed);
#endif
#if GAUNTLET_TAS_COMPAT
static void PauseNumber(u8 x,u8 y,u16 value){
    u8 *row=(u8 *)pgm_read_word(s240_map_rows+y);
    for(u8 i=0;i<4;++i){row[x-i]=i&&!value?PAUSE_BLANK:pgm_read_byte(pause_digits+value%10);value/=10;}
}
#else
asm(".global pause_digits");
_Static_assert(PAUSE_BLANK==128,"Assembly pause blank descriptor");
extern void PauseNumber(u8 x,u8 y,u16 value);
#endif
#if GAUNTLET_TAS_COMPAT
static void __attribute__((noinline)) PauseTransfer(u8 restore){
    /* Protocol fields in the two/one-byte row gaps remain live during pause. */
    if(restore){
        Read(PAUSE_BACKUP,s240_lut,1281);
        for(u8 y=0;y<8;++y){
#if !GAUNTLET_TAS_COMPAT
            SpiReadSmall1((u16)(PAUSE_BACKUP+1281)+(u16)y*256,s240_workspace+(u16)y*256,93);
            SpiReadSmall1((u16)(PAUSE_BACKUP+1376)+(u16)y*256,s240_cache+(u16)y*256,160);
#else
            Read(PAUSE_BACKUP+1281+(u16)y*256,s240_workspace+(u16)y*256,93);
            Read(PAUSE_BACKUP+1376+(u16)y*256,s240_cache+(u16)y*256,160);
#endif
        }
        Read(PAUSE_BACKUP+3328,s240_hud_map,31);
        Read(PAUSE_BACKUP+3359,(void *)pgm_read_word(s240_map_rows+24),31);
    }else {
        Write(PAUSE_BACKUP,s240_lut,3328);
        Write(PAUSE_BACKUP+3328,s240_hud_map,31);
        Write(PAUSE_BACKUP+3359,(void *)pgm_read_word(s240_map_rows+24),31);
    }
}
#endif
#if GAUNTLET_BL5 && !GAUNTLET_TAS_COMPAT && !GAUNTLET_C_REFERENCE
extern u8 PauseLoad(void);
#else
static u8 __attribute__((noinline)) PauseLoad(void){
    /* Keep FAT state in the usual workspace rather than on the stack.
     * Defer its first 93 map bytes into the unused SPI tail until SD reads
     * finish. The HUD is already backed up and serves as a 31-byte buffer. */
    UINT got;u8 *header=s240_pair_lut+240;
    if(pf_mount(&fs)!=FR_OK)return 1;
    if(OpenAsset(ASSET_PAUSE,header,"PAUSE.DAT")!=FR_OK)return 11;
    if(fs.fsize!=(GAUNTLET_TAS_COMPAT?3840:11520)||!ReadExact(header,8)||memcmp_P(header,PSTR("GPS2"),4))return 13;
    /* The first palette sector is the BL5 buffer. Leave it until the final
     * aligned read, after all other SD work has finished. */
    if(!ReadExact(0,504+512))return 12;
    if(!ReadExact(s240_lut+512,769))return 12;
    for(u8 y=0;y<8;++y){
        if(!y){
            for(u8 i=0;i<3;++i){
                if(!ReadExact(s240_hud_map,31))return 12;
                Write(PAUSE_STAGING+(u16)i*31,s240_hud_map,31);
            }
        }else if(!ReadExact(s240_workspace+(u16)y*256,93))return 12;
        if(!ReadExact(0,2))return 12;
        if(!ReadExact(s240_cache+(u16)y*256,160))return 12;
        if(y<7&&pf_read(0,1,&got)!=FR_OK)return 12;
    }
    if(pf_lseek(512)!=FR_OK||!ReadExact(s240_lut,512))return 12;
    Read(PAUSE_STAGING,s240_workspace,93);
    return 0;
}
#endif
static void __attribute__((noinline)) PauseScreen(u8 show){
    ScreenFade(0);
    if(show){
#if GAUNTLET_TAS_COMPAT
        PauseTransfer(0);
#endif
        s240_error=PauseLoad();
        if(s240_error){GameError(s240_error);hud_valid=128;return;}
        PauseNumber(23,2,gauntlet_level+1);
        for(u8 who=0;who<player_count;++who){
            if(who){
                for(u8 y=7;y<=14;++y){
                    u8 *row=(u8 *)pgm_read_word(s240_map_rows+y);memcpy(row+16,row+3,11);
                }
                u8 *row=(u8 *)pgm_read_word(s240_map_rows+7);row[24]=pgm_read_byte(pause_digits+2);
                PlayerSwap();
            }
            u8 x=12+who*13;
            PauseNumber(x,10,player_treasure);PauseNumber(x,11,player_health);
            PauseNumber(x,12,GAUNTLET_TEST_PRESET?9999:HeroHealth(player_class,player_rank));
            PauseNumber(x,13,player_keys);PauseNumber(x,14,player_bombs);
            if(who)PlayerSwap();
        }
        memcpy(s240_hud_map,(void *)pgm_read_word(s240_map_rows),31);
        WrapOff();
        s240_fine=s240_yfine=0;
#if GAUNTLET_FULL_COLOR
        FullColorPauseConvert();
#endif
    }else {
#if GAUNTLET_TAS_COMPAT
        PauseTransfer(1);Prepare();
#else
        /* Reconstruct disposable video state from the intact world. The old
         * backup overlapped animated enemy CHR and the HUD font in SPI RAM. */
        WorldPalette();ResetSpriteCache();
        DrawPlayerView();
#endif
        if(s240_error){
#if GAUNTLET_COLOR_WORDS
            GameError(s240_error);hud_valid=128;return;
#else
            while(sync_phase!=0);
            SetRenderingParameters(36,192);ClearVsyncFlag();s240_error=0;
#endif
        }
    }
    hud_valid=show?128:0;
    ScreenFade(1);
    /* Keep the speech cursor frozen until the world raster (and its SPI
     * refill window) is restored, including both transition fades. */
    SpeechPause(show);
}

