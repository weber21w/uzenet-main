#include "stack_guard.h"
#include "video_sync.h"
#include "spiram.h"
#include "ui_log.h"
#include "input_keyboard.h"
#include "platform_spi.h"
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <stdio.h>

extern u8 __heap_start; /* first byte above .data, .bss and .noinit */
/* Each link defines this with --defsym; its address is the tool number. */
extern const char StackGuardToolId[];
#define RAM_TOP ((u16)RAMEND+1u)

/* Runs after avr-libc sets SP (.init2) and before .data/.bss setup, with
 * nothing on the stack yet, so the whole free area can be painted. */
void stack_guard_paint(void) __attribute__((naked,used,section(".init3")));
void stack_guard_paint(void){
    __asm__ volatile(
        "ldi r30,lo8(__heap_start)\n\t"
        "ldi r31,hi8(__heap_start)\n\t"
        "ldi r24,%0\n\t"
        "1: st Z+,r24\n\t"
        "cpi r30,lo8(%1)\n\t"
        "ldi r25,hi8(%1)\n\t"
        "cpc r31,r25\n\t"
        "brne 1b\n\t"
        ::"M"(STACK_GUARD_PAINT),"i"(RAM_TOP):"r24","r25","r30","r31","memory");
}

static const char names[] PROGMEM=
    "UN_TOOL\0UARTCON\0TERMINAL\0WIFI\0DIAG\0INSTALL\0ENROLL\0SDLOG\0SSLIMP\0";
static PGM_P name_P(u8 tool){
    PGM_P p=names;
    for(;tool;tool--){
        while(pgm_read_byte(p))p++;
        p++;
        if(!pgm_read_byte(p))return PSTR("?");
    }
    return p;
}
static u8 this_tool(void){return (u8)(u16)StackGuardToolId;}
u16 StackGuardSize(void){return RAM_TOP-(u16)&__heap_start;}
u16 StackGuardPeak(void){
    const u8* p=&__heap_start;
    while((u16)p<RAM_TOP && *p==STACK_GUARD_PAINT)p++;
    return RAM_TOP-(u16)p;
}

/* Records are 12 bytes: "SG", kind, tool, size, peak, sp, checksum, ~checksum.
 * STACK_GUARD_ADDR holds a pending overrun; each tool then has its own slot
 * with the highest peak it has recorded since power-on. */
#define SLOT(tool) (STACK_GUARD_ADDR+16u+(u16)(tool)*12u)
static u8 sum10(const u8* r){
    u8 sum=0x5A;for(u8 i=0;i<10;i++)sum=(u8)((sum<<1|sum>>7)^r[i]);
    return sum;
}
static u8 read_record(u16 address,StackRecord* out){
    u8 r[12];
    SpiRamReadInto(STACK_GUARD_BANK,address,r,sizeof(r));
    out->kind=r[2];out->tool=r[3];
    out->size=r[4]|(u16)r[5]<<8;out->peak=r[6]|(u16)r[7]<<8;out->sp=r[8]|(u16)r[9]<<8;
    u8 sum=sum10(r);
    return r[0]=='S'&&r[1]=='G'&&r[10]==sum&&r[11]==(u8)~sum&&r[2]!=STACK_RECORD_NONE;
}
static void write_record(u16 address,const StackRecord* in){
    u8 r[12]={'S','G',in->kind,in->tool,(u8)in->size,(u8)(in->size>>8),
              (u8)in->peak,(u8)(in->peak>>8),(u8)in->sp,(u8)(in->sp>>8)};
    u8 sum=sum10(r);r[10]=sum;r[11]=(u8)~sum;
    SpiRamWriteFrom(STACK_GUARD_BANK,address,r,sizeof(r));
}
void StackGuardSave(void){
    StackRecord r,now={STACK_RECORD_PEAK,this_tool(),StackGuardSize(),StackGuardPeak(),0};
    /* Keep a higher peak or an overrun from earlier runs of the same build. */
    if(read_record(SLOT(now.tool),&r) && r.tool==now.tool && r.size==now.size &&
       (r.kind==STACK_RECORD_OVERRUN || r.peak>=now.peak))return;
    write_record(SLOT(now.tool),&now);
}
u8 StackGuardRecord(u8 tool,StackRecord* r){
    return tool<STACK_GUARD_TOOLS && read_record(SLOT(tool),r) && r->tool==tool;
}
PGM_P StackGuardToolName_P(u8 tool){return name_P(tool);}
u8 StackGuardThisTool(void){return this_tool();}

static u8 __attribute__((noinline)) put(u8 sum,u8 b){
    SPDR=b;sum=(u8)((sum<<1|sum>>7)^b);
    while(!(SPSR&_BV(SPIF)));
    return sum;
}
static void __attribute__((noinline,noreturn)) trip(u16 sp){
    u16 size=RAM_TOP-(u16)&__heap_start;
    PORTA|=_BV(PA4);PORTD|=_BV(PD6);           /* end any SPI RAM / SD transfer */
    DDRB|=_BV(PB7)|_BV(PB5);
    SPCR=_BV(SPE)|_BV(MSTR);SPSR=_BV(SPI2X);
    for(u8 i=0;i<32;i++)__asm__ volatile("nop"); /* let an in-flight byte finish */
    (void)SPSR;(void)SPDR;
    PORTA&=~_BV(PA4);
    put(0,0x02);put(0,STACK_GUARD_BANK);put(0,STACK_GUARD_ADDR>>8);put(0,STACK_GUARD_ADDR&255);
    u8 sum=0x5A; /* same record and checksum as pack() */
    sum=put(sum,'S');sum=put(sum,'G');sum=put(sum,STACK_RECORD_OVERRUN);
    sum=put(sum,(u8)(u16)StackGuardToolId);
    sum=put(sum,(u8)size);sum=put(sum,(u8)(size>>8));
    sum=put(sum,(u8)size);sum=put(sum,(u8)(size>>8)); /* peak: all of it */
    sum=put(sum,(u8)sp);sum=put(sum,(u8)(sp>>8));
    put(0,sum);put(0,(u8)~sum);
    PORTA|=_BV(PA4);
    /* Watchdog reset, as the kernel's SoftReset does (16 ms). Interrupts
     * stay enabled so sync continues until the reset. */
    WDTCSR=_BV(WDCE)|_BV(WDE);WDTCSR=_BV(WDE);
    for(;;){}
}
/* Runs from the vsync interrupt, so it can live after the Mode 80 tables:
 * that keeps ENROLL's code ahead of them under a 512-byte boundary. */
static void AFTER_M80_TABLES check(void){
    const u8* p=&__heap_start;
    InputPadFrame(); /* B latch: input_pad.c */
    u16 sp=SP;
    if(sp<(u16)p+STACK_GUARD_BYTES)trip(sp);
    for(u8 i=0;i<STACK_GUARD_BYTES;i++)if(p[i]!=STACK_GUARD_PAINT)trip(sp);
}

static void __attribute__((noinline)) report(const StackRecord* r){
    char line[64];
    VideoSyncSetRendering(20,SCREEN_TILES_V*8);
    UI_LOG_CLEAR("STACK OVERFLOW - TOOL WAS STOPPED");
    snprintf_P(line,sizeof(line),PSTR("%S used all %u B of free RAM (SP %04X)"),name_P(r->tool),r->size,r->sp);
    UiLogAdd(line);
    UI_LOG_ADD("Reset before it could damage settings");
    UI_LOG_ADD("This is a UN_TOOL bug: please report it");
    UiLogWait();
}
void __attribute__((noinline)) StackGuardStart(void){
    StackRecord r;
    if(read_record(STACK_GUARD_ADDR,&r) && r.kind==STACK_RECORD_OVERRUN){
        write_record(SLOT(r.tool),&r);       /* the tool's slot shows it too */
        r.kind=STACK_RECORD_NONE;write_record(STACK_GUARD_ADDR,&r);
        r.kind=STACK_RECORD_OVERRUN;
        report(&r);
    }
    /* Let controller ports settle across 2 frames so a SNES mouse on P1/P2 is
     * detected and locked out before InputPadFrame() arms (b_state is 0). */
    WaitVsync(2);
    (void)InputHeld();
    VideoSyncSetPreCallback(check);
}

/* DIAG's Device Summary: measured peaks for every tool. */
void StackGuardTable(u8 x,u8 y){
    char line[40];StackRecord r;
    UI_PRINT(x,y,"Stack use, measured since power-on");
    for(u8 tool=0;tool<STACK_GUARD_TOOLS;tool++){
        u8 now=tool==this_tool();
        if(now){r.peak=StackGuardPeak();r.size=StackGuardSize();}
        else if(!StackGuardRecord(tool,&r))continue;
        if(!now&&r.kind==STACK_RECORD_OVERRUN)
            snprintf_P(line,sizeof(line),PSTR("%-9S OVERRUN of %u B"),name_P(tool),r.size);
        else snprintf_P(line,sizeof(line),PSTR("%-9S %4u of %4u B%S"),name_P(tool),r.peak,r.size,now?PSTR(" (now)"):PSTR(""));
        UiPrint(x,++y,line);
    }
}
