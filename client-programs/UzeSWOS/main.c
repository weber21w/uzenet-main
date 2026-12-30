#include <uzebox.h>
#include <avr/pgmspace.h>
#include <avr/io.h>
#include "Video.h"
#include "input.h"
#include "swos.h"
#include "render.h"
#include "hud.h"
#include "teamdb.h"
#include "framebuffer.h"

static void selectorHud(u8 away,u16 index){
    char name[18];
    if(!TeamDb_ReadName(index,name,sizeof(name)))name[0]=0;
    HUD_Clear();
    if(away)HUD_Text(0,0,PSTR("AWAY TEAM"));else HUD_Text(0,0,PSTR("HOME TEAM"));
    HUD_TextRam(0,1,name);
    HUD_Text(18,1,PSTR("A SELECT"));
    HUD_Publish();
}

static u8 selectTeams(u16 *home,u16 *away){
    u16 count=TeamDb_Count(),pick=0u;u8 stage=0u;
    if(count<2u)return 0u;
    *home=0u;*away=1u;selectorHud(0u,pick);
    while(stage<2u){
        displayWaitNextVsync();Input_Poll();
        if(swosInput.pressed&SWIN_UP){pick=(pick==0u)?(u16)(count-1u):(u16)(pick-1u);selectorHud(stage,pick);}
        if(swosInput.pressed&SWIN_DOWN){pick=(u16)(pick+1u);if(pick>=count)pick=0u;selectorHud(stage,pick);}
        if(swosInput.pressed&(SWIN_A|SWIN_B|SWIN_START)){
            if(stage==0u){*home=pick;stage=1u;pick=(*home==0u)?1u:0u;selectorHud(1u,pick);}
            else if(pick!=*home){*away=pick;stage=2u;}
        }
        Input_ConsumePressed();
    }
    HUD_Clear();HUD_Text(0,0,PSTR("LOADING MATCH TO SPI RAM"));HUD_Text(0,1,PSTR("NO SD DURING PLAY"));HUD_Publish();
    return 1u;
}


/* Pass 24G: persistent crash breadcrumbs.  This project builds with
 * NO_EEPROM_FORMAT=1 and does not otherwise use EEPROM, so reserve the final
 * EEPROM byte (ATmega644: 0x000-0x7ff) for a one-byte checkpoint.
 * ReadEeprom immediately after WriteEeprom forces the asynchronous EEPROM
 * programming operation to finish before entering the next risky operation. */
#define DBG_EEPROM_MARK_ADDR 0x07ffu

void dbgEepromMark(u8 code){
    WriteEeprom(DBG_EEPROM_MARK_ADDR,code);
    (void)ReadEeprom(DBG_EEPROM_MARK_ADDR);
}

/* 24I also leaves a small one-time RAM-layout snapshot in EEPROM so a dump
 * can distinguish a bad object store from a dangerously small AVR stack.
 * 0x07e0..0x07f3 are diagnostic-only; 0x07ff remains LAST. */
static void dbgEepromByte(u16 addr,u8 value){
    WriteEeprom(addr,value);
    (void)ReadEeprom(addr);
}
static void dbgEepromWord(u16 addr,u16 value){
    dbgEepromByte(addr,(u8)value);
    dbgEepromByte((u16)(addr+1u),(u8)(value>>8));
}

/* Pass 24M: the 24L dump showed SP=0x02F3 at checkpoint 0x40.  That is
 * not a local TeamDb overwrite: the AVR stack has already fallen through most
 * of SRAM.  Probe the free SRAM from the beginning of SWOS_Init(), and trap
 * while there is still enough stack headroom to write a durable report. */
extern u8 __bss_end;
extern u8 __heap_start;

static void dbgEepromLayoutSnapshot(void){
    u16 sp=(u16)SP;
    dbgEepromByte(0x07e0u,0x24u);
    dbgEepromByte(0x07e1u,0x4du); /* 'M' */
    dbgEepromByte(0x07e2u,(u8)sizeof(SwosPlayer));
    dbgEepromWord(0x07e3u,(u16)sizeof(SwosMatch));
    dbgEepromWord(0x07e5u,(u16)(uintptr_t)&swosMatch);
    dbgEepromWord(0x07e7u,(u16)(uintptr_t)&swosMatch.players[0]);
    dbgEepromWord(0x07e9u,(u16)(uintptr_t)&swosMatch.players[SWOS_PLAYER_COUNT-1u]);
    dbgEepromWord(0x07ebu,(u16)((uintptr_t)&swosMatch+sizeof(SwosMatch)));
    dbgEepromWord(0x07edu,sp);
    dbgEepromWord(0x07efu,(u16)(uintptr_t)&__bss_end);
    dbgEepromWord(0x07f1u,(u16)(uintptr_t)&__heap_start);
    dbgEepromWord(0x07f3u,TeamDb_DebugPitchReadyAddr());
    dbgEepromWord(0x07f5u,TeamDb_DebugMatchReadyAddr());
    dbgEepromWord(0x07f7u,TeamDb_DebugPackReadyAddr());
}

/* Fill almost all of the free SRAM, but leave the upper 63 bytes untouched.
 * Normal foreground execution and the video interrupt overwrite the canary
 * from the top down.  The untouched byte count therefore captures transient
 * interrupt/call-stack high-water use even after the call has returned. */
#define DBG_STACK_CANARY_TOP 0x10c0u
#define DBG_STACK_CANARY 0xa5u
#define DBG_STACK_GAP_TRAP 96u

static void dbgStackCanaryFill(void){
    volatile u8 *p=(volatile u8 *)(uintptr_t)&__heap_start;
    while((u16)(uintptr_t)p<DBG_STACK_CANARY_TOP){*p=DBG_STACK_CANARY;p++;}
}
static u16 dbgStackCanaryGap(void){
    volatile u8 *p=(volatile u8 *)(uintptr_t)&__heap_start;
    u16 n=0u;
    while((u16)(uintptr_t)p<DBG_STACK_CANARY_TOP && *p==DBG_STACK_CANARY){p++;n++;}
    return n;
}

/* displayBuffer is not yet visible while SWOS_Init runs, so its first five
 * bytes are safe diagnostic scratch.  This avoids consuming any more BSS. */
static void dbgRememberSafeCheckpoint(u8 where,u16 sp,u16 gap){
    displayBuffer[0]=where;
    displayBuffer[1]=(u8)sp;
    displayBuffer[2]=(u8)(sp>>8);
    displayBuffer[3]=(u8)gap;
    displayBuffer[4]=(u8)(gap>>8);
}

static void dbgStackPanic(u8 where,u8 reason,u16 sp,u16 gap){
    u8 prev=displayBuffer[0];
    u16 prevSp=(u16)displayBuffer[1]|((u16)displayBuffer[2]<<8);
    u16 prevGap=(u16)displayBuffer[3]|((u16)displayBuffer[4]<<8);

    dbgEepromByte(0x07c0u,where);
    dbgEepromByte(0x07c1u,reason); /* bit0 TeamDb, bit1 canary, bit2 live SP */
    dbgEepromWord(0x07c2u,sp);
    dbgEepromWord(0x07c4u,gap);
    dbgEepromByte(0x07c6u,prev);
    dbgEepromWord(0x07c7u,prevSp);
    dbgEepromWord(0x07c9u,prevGap);
    dbgEepromByte(0x07cbu,TeamDb_DebugPackReadyRaw());
    dbgEepromByte(0x07ccu,TeamDb_DebugMatchReadyRaw());
    dbgEepromByte(0x07cdu,TeamDb_DebugPitchReadyRaw());
    dbgEepromWord(0x07ceu,(u16)(uintptr_t)&__heap_start);
    dbgEepromWord(0x07d0u,(u16)(uintptr_t)&displayBuffer[0]);
    dbgEepromWord(0x07d2u,(u16)(uintptr_t)&hudVram[0][0]);
    dbgEepromWord(0x07d4u,(u16)(uintptr_t)&swosInput);
    dbgEepromMark(where);
    for(;;){}
}

/* This is intentionally the only normal-path init probe.  Unlike 24L it does
 * not write EEPROM at every checkpoint. */
__attribute__((noinline)) void dbgInitCheckpoint(u8 where){
#if UZESWOS_ASSET_STAGE == 1
    u16 sp=(u16)SP;
    u16 gap=dbgStackCanaryGap();
    u8 reason=0u;
    u8 state=TeamDb_DebugState();
    if(state)reason|=1u;
    if(gap<DBG_STACK_GAP_TRAP)reason|=2u;
    if(sp<(u16)((uintptr_t)&__heap_start+DBG_STACK_GAP_TRAP))reason|=4u;
    if(reason)dbgStackPanic(where,reason,sp,gap);
    dbgRememberSafeCheckpoint(where,sp,gap);
#else
    (void)where;
#endif
}

/* Existing main/render probes now share the same low-stack detector. */
__attribute__((noinline)) void dbgTrapIfTeamDbChanged(u8 where){
#if UZESWOS_ASSET_STAGE == 1
    dbgInitCheckpoint(where);
#else
    (void)where;
#endif
}

static void dbgStoreTickProbe(void){
    u16 gap=dbgStackCanaryGap();
    dbgEepromByte(0x07d8u,TeamDb_DebugState());
    dbgEepromWord(0x07d9u,gap);
    dbgEepromWord(0x07dbu,(u16)SP);
}

static char dbgHexDigit(u8 v){
    v&=0x0fu;
    return (char)((v<10u)?('0'+v):('A'+v-10u));
}

static void dbgEepromHoldScreen(void){
    char code[3];
    u8 v=ReadEeprom(DBG_EEPROM_MARK_ADDR);
    code[0]=dbgHexDigit((u8)(v>>4));
    code[1]=dbgHexDigit(v);
    code[2]=0;
    FB_Clear(0u);
    HUD_Clear();
    HUD_Text(0,0,PSTR("24I POST-TACTIC BREADCRUMB"));
    HUD_Text(0,1,PSTR("LAST "));
    HUD_TextRam(5,1,code);
    HUD_Text(9,1,PSTR("POWER RESET TO RETRY"));
    updateDisplay();
    waitDisplayBufferAvailable();
    for(;;)displayWaitNextVsync();
}

static void dbgCheckSelectForDump(void){
    /* initializeDisplay/Input_Init are known-good from Pass 24F Stage 0.
     * Check for the dump request before writing any new breadcrumb so the
     * previous failing run is preserved. */
    displayWaitNextVsync();
    Input_Poll();
    if(swosInput.held&SWIN_SELECT)dbgEepromHoldScreen();
    Input_ConsumePressed();
}

#ifndef UZESWOS_ASSET_STAGE
#define UZESWOS_ASSET_STAGE 2
#endif

int main(void){
#if UZESWOS_ASSET_STAGE == 0
    /* Pass 24F control A: absolutely no foreground SPI activity and no SWOS
     * state. This exercises only kernel/video startup plus the video mode's
     * established SRAM->SPI backing-store presentation. If this resets, the
     * asset moves and Petit FatFs are not the cause. */
    initializeDisplay();Input_Init();
    FB_Clear(4u);
    HUD_Clear();
    HUD_Text(0,0,PSTR("24F ZERO SPI CONTROL"));
    HUD_Text(0,1,PSTR("STATIC VIDEO ONLY"));
    updateDisplay();
    waitDisplayBufferAvailable();
    for(;;)displayWaitNextVsync();

#elif UZESWOS_ASSET_STAGE == 1
    /* Pass 24G control B + persistent breadcrumbs. No SD/TeamDb/foreground
     * SPI is used. Hold SELECT during boot to display the previous run's last
     * completed checkpoint without modifying it. */
    u16 lastVsync;u8 div=0u,dbgFirstTick=1u;
    initializeDisplay();Input_Init();
    dbgCheckSelectForDump();
    dbgEepromLayoutSnapshot();
    dbgEepromByte(0x07d6u,TeamDb_DebugState());
    dbgStackCanaryFill();
    dbgRememberSafeCheckpoint(0x0fu,(u16)SP,dbgStackCanaryGap());

    dbgInitCheckpoint(0x10u);          /* immediately before SWOS_Init */
    SWOS_Init();
    dbgInitCheckpoint(0x11u);          /* SWOS_Init returned */
    SWOS_Draw();
    dbgInitCheckpoint(0x12u);          /* initial SWOS_Draw returned */
    updateDisplay();
    dbgInitCheckpoint(0x13u);          /* initial updateDisplay returned */
    waitDisplayBufferAvailable();
    dbgInitCheckpoint(0x14u);          /* initial framebuffer became available */
    lastVsync=GetVsyncCounter();

    for(;;){
        u16 now;do{now=GetVsyncCounter();}while(now==lastVsync);lastVsync=now;
        if(dbgFirstTick)dbgInitCheckpoint(0x20u); /* first post-startup VSYNC observed */
        Input_Poll();
        if(dbgFirstTick)dbgInitCheckpoint(0x21u); /* first Input_Poll returned */
        if(++div>=2u){
            div=0u;
            if(dbgFirstTick)dbgInitCheckpoint(0x22u); /* before framebuffer wait */
            waitDisplayBufferAvailable();
            if(dbgFirstTick)dbgInitCheckpoint(0x23u); /* framebuffer available */
            SWOS_Tick30(swosInput.held,swosInput.pressed);
            if(dbgFirstTick){dbgInitCheckpoint(0x24u);dbgStoreTickProbe();}
            SWOS_Draw();
            if(dbgFirstTick)dbgInitCheckpoint(0x25u); /* first loop SWOS_Draw returned */
            updateDisplay();
            if(dbgFirstTick){dbgInitCheckpoint(0x26u);dbgFirstTick=0u;} /* first frame published */
            Input_ConsumePressed();
        }
    }

#else
    /* Stage 2 is the full Pass-24E SPI asset path. */
    u16 lastVsync,home=0u,away=1u;
    u8 buildPhase=0u,db=0u;
    initializeDisplay();Input_Init();

    SWOS_Init();SWOS_Draw();updateDisplay();
    waitDisplayBufferAvailable();

    displayReserveSpi();
    if(TeamDb_InitPreMatch() && selectTeams(&home,&away))db=TeamDb_LoadSelected(home,away);
    TeamDb_EndPreMatch();

    SWOS_Init();
    displayReleaseSpi();
    lastVsync=GetVsyncCounter();

    for(;;){
        u16 now;
        do{now=GetVsyncCounter();}while(now==lastVsync);
        lastVsync=now;Input_Poll();

        waitDisplayBufferAvailable();
        displayFrameStartSpiBegin();

        if(buildPhase==0u){
            if(db)TeamDb_PrepareLogicCache();
            SWOS_Tick30(swosInput.held,swosInput.pressed);
            SWOS_DrawBackgroundRows(0u,16u);
            Input_ConsumePressed();
            buildPhase=1u;
            displayFrameStartSpiEnd();
        }else{
            SWOS_DrawBackgroundRows(16u,48u);
            SWOS_DrawForeground();
            buildPhase=0u;
            displayFrameStartSpiEnd();
            updateDisplay();
        }
    }
#endif
}
