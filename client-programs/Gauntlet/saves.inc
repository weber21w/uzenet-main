/* Two independently checked SD sectors per slot. Never program AVR flash.
 * The inactive renderer supplies both sector and payload scratch storage. */
#if GAUNTLET_BL5 && !GAUNTLET_TAS_COMPAT
#include "saves.h"
u8 save_pending;
const u8 save_magic[4] PROGMEM={'G','S','V','1'};
#define save_data (s240_workspace+512)
extern void PlayerViewSwap(void);
#if GAUNTLET_C_REFERENCE || defined(SAVE_STORAGE_ONLY)
static u8 SaveValid(u8 slot){
    return !memcmp_P(s240_lut,save_magic,4)&&s240_lut[4]==slot&&
        *(u16 *)(void *)(s240_lut+510)==BlockCrc(65535,s240_lut,510)&&
        s240_lut[6]<100&&(u8)(s240_lut[7]-1)<2&&
        s240_lut[8]<4&&s240_lut[17]<4;
}
#else
extern u8 SaveValid(u8 slot);
#endif
/* 0 error/corrupt, 1 empty, 2 valid. Writes preserve the newest valid sector. */
#if GAUNTLET_C_REFERENCE || defined(SAVE_STORAGE_ONLY)
u8 SaveAccess(u8 slot,u8 writing){
    if(slot>=3)return 0;
    if(pf_mount(&fs)||BootFsOpen(ASSET_SAVES))return 0;
    u8 valid=0,generation=0,selected=0,empty=255;
    for(u8 copy=0;copy<2;++copy){
        /* Six sectors fit a 16-bit offset. Avoid a widened signed multiply
         * and 32-bit shift loop in AVR's cold save path. */
        if(pf_lseek((u16)((u8)(slot*2+copy)*512U))||BootFsReadSector())return 0;
        if(SaveValid(slot)){
            if(!valid||(s8)(s240_lut[5]-generation)>0){
                valid=1;selected=copy;generation=s240_lut[5];
                Write1((u16)SAVE_STAGING,s240_lut+6,SAVE_BYTES);
            }
        }
        const u8 *p=s240_lut;
        do{empty&=*p++;}while(p!=s240_lut+512);
    }
    if(!writing){
        if(valid)return 2;
        return empty==255;
    }
    if(pf_lseek((u16)((u8)(slot*2+(valid?(selected^1):0))*512U)))return 0;
    memset(s240_lut,0,512);memcpy_P(s240_lut,save_magic,4);
    s240_lut[4]=slot;s240_lut[5]=++generation;
    s240_lut[6]=gauntlet_level;
    /* Host-owned party checkpoint, in canonical player order. */
    s240_lut[7]=player_count;
    SavePlayers(0,s240_lut+8);
    s240_lut[26]=password_key[0];s240_lut[27]=password_key[1];
    *(u16 *)(void *)(s240_lut+510)=BlockCrc(65535,s240_lut,510);
    if(BootFsWriteSector()||BootFsReadSector())return 0;
    return SaveValid(slot)&&s240_lut[5]==generation?2:0;
}
#endif
#ifndef SAVE_STORAGE_ONLY
extern void SaveText(const char *text,u8 x);
#if GAUNTLET_C_REFERENCE
static void __attribute__((noinline)) SaveStageRead(void){
    Read1((u16)SAVE_STAGING,save_data,SAVE_BYTES);
}
u8 SaveMenu(u8 writing){
    u8 slot=0,status,redraw=1;u16 previous=65535;
    ApuSilence();SpeechEnabled=0;s240_enabled=0;s240_busy=0;
    SetRenderingParameters(100,8);FadeIn(0,false);
    for(;;){
        if(redraw){
            status=SaveAccess(slot,0);redraw=0;
            memset(s240_pair_lut,0,256);
            SaveText(writing?PSTR("SAVE"):PSTR("LOAD"),0);
            SaveText(slot==0?PSTR("ONE"):slot==1?PSTR("TWO"):PSTR("THREE"),5);
            SaveText(status==2?PSTR("READY"):status==1?PSTR("EMPTY"):PSTR("ERROR"),11);
            SaveText(writing?PSTR("B BACK"):PSTR("B NEW"),22);s240_enabled=2;
        }
        asm volatile(".global gauntlet_save_menu_ready\ngauntlet_save_menu_ready:" ::: "memory");
        WaitVsync(1);u16 buttons=ReadJoypad(0),pressed=buttons&~previous;previous=buttons;
        if(pressed&BTN_B){s240_enabled=0;return 0;}
        if(pressed&(BTN_UP|BTN_LEFT)){slot=slot?slot-1:2;redraw=1;}
        if(pressed&(BTN_DOWN|BTN_RIGHT)){if(++slot==3)slot=0;redraw=1;}
        if(pressed&(BTN_A|BTN_START)){
            if(writing){
                s240_enabled=0;
                if(!SaveAccess(slot,1)){GameError(4);while(ReadJoypad(0)&(BTN_A|BTN_START))WaitVsync(1);redraw=1;continue;}
            }else if(status!=2)continue;
            else{
                Read1((u16)SAVE_STAGING,save_data,SAVE_BYTES);
                gauntlet_level=save_data[0];player_count=save_data[1];
                player_class=save_data[2];PlayerSetOtherClass(save_data[11]);save_pending=1;
            }
            while(ReadJoypad(0)&(BTN_A|BTN_START))WaitVsync(1);
            s240_enabled=0;return 1;
        }
    }
}
#if GAUNTLET_UZENET
void SaveWait(void){
    /* Before UART bootstrap, its receive bytes are safe scratch; live map rows are not. */
    extern u8 serial[];
    memcpy_P(serial,PSTR("WAIT PLAYER"),11);LinkJoined(serial,11);
}
#endif
void SaveSelect(void){
    SaveStageRead();
    gauntlet_level=save_data[0];player_count=save_data[1];
    player_class=save_data[2];PlayerSetOtherClass(save_data[11]);save_pending=1;
}
void SaveApply(void){
    if(save_pending!=1)return;
    SaveStageRead();
    save_pending=0;
#if GAUNTLET_UZENET
    if(gauntlet_online)save_pending=(player_count-1)*2;
#endif
    password_key[0]=save_data[20];password_key[1]=save_data[21];
    SavePlayers(1,save_data+2);
    if(save_pending==2)player_count=1;
}
#endif
#endif
#endif
