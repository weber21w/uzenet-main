/*
 * Oregon Trail for Uzebox - custom 280x192 Apple-II-style video mode.
 *
 * Pass 20 extends the original-style startup/menu flow with native Uzebox
 * keyboard input alongside port-1 joypad controls. The Disk-1 runtime cache
 * remains a packrom dependency attached to OREGON85.UZE. Legacy renderer/stress
 * paths remain build-selectable.
 */
#include <avr/pgmspace.h>
#include <avr/io.h>
#include <uzebox.h>
#include "bootlite.h"
#include <spiram.h>
#include "videoModeApple2/videoMode.h"
#include "startup_flow.h"
#include "hunting_stress.h"
#include "resource_cache.h"
#include "data/generated/sd/runtime_cache.inc"

#ifndef OREGON_BOOT_DIAG
#define OREGON_BOOT_DIAG 0
#endif

#ifndef A2STARTUP_FLOW
#define A2STARTUP_FLOW 1
#endif
#ifndef A2TEXT_TEST
#define A2TEXT_TEST 0
#endif
#ifndef A2SPRITE_STRESS
#define A2SPRITE_STRESS 0
#endif

#if !A2STARTUP_FLOW
#include "data/generated/landmarks/test_scene_progmem.inc"
#endif

#define TEST_FB_BANK 0u
#define TEST_FB_ADDR 0x0000u
#define TEST_BG_BANK 0u
#define TEST_BG_ADDR 0x2000u

/* Bootloader5's SD initialization polling can time out when the active screen
 * is too short.  Present a normal-height 200-line black raster with no SPI
 * traffic only for FS_Init(), then disable active rendering again before any
 * SD <-> SPI-RAM transfers. */
static uint8_t init_filesystem_bootsafe(void){
    ClearVsyncFlag(); WaitVsync(1);
    A2VideoUseBootSafe();
    SetRenderingParameters(A2BOOT_SAFE_FIRST_RENDER_LINE,A2BOOT_SAFE_LINES);
    WaitVsync(1);
    uint8_t e=OregonCacheInitFilesystem();
    SetRenderingParameters(A2HGR_FIRST_RENDER_LINE,0);
    A2VideoUseHgr();
    return e;
}

#if OREGON_BOOT_DIAG
/* Pass 49 one-run persistent startup trace.  ATmega644 EEPROM is 2 KiB; the
 * project does not otherwise use the tail bytes.  NO_EEPROM_FORMAT=1 keeps
 * the kernel from formatting over this diagnostic record. */
#define OTDBG_BASE          0x07E0u
#define OTDBG_MAGIC0        0u
#define OTDBG_MAGIC1        1u
#define OTDBG_VERSION       2u
#define OTDBG_RUN           3u
#define OTDBG_STAGE         4u
#define OTDBG_ERROR         5u
#define OTDBG_BANKS         6u
#define OTDBG_SECTORS       7u
#define OTDBG_CACHE_ERROR   8u
#define OTDBG_FB0           9u
#define OTDBG_FB4096       10u
#define OTDBG_FBLAST       11u
#define OTDBG_FS_RAW       12u
#define OTDBG_BL_SIG0      13u
#define OTDBG_BL_SIG1      14u
#define OTDBG_BL_SIG2      15u
#define OTDBG_BL_SIG3      16u
#define OTDBG_BL_VER_HI    17u
#define OTDBG_BL_VER_LO    18u
#define OTDBG_PORTA        19u
#define OTDBG_DDRA         20u
#define OTDBG_PORTD        21u
#define OTDBG_DDRD         22u
#define OTDBG_SPCR         23u
#define OTDBG_SPSR         24u
#define OTDBG_PORTB        25u
#define OTDBG_DDRB         26u
#define OTDBG_POST_PORTB   27u
#define OTDBG_POST_DDRB    28u
#define OTDBG_POST_SPCR    29u
#define OTDBG_POST_SPSR    30u

static void ot_dbg_put(uint8_t off,uint8_t value){ WriteEeprom((uint16_t)(OTDBG_BASE+off),value); }
static void ot_dbg_stage(uint8_t stage){ ot_dbg_put(OTDBG_STAGE,stage); }
static void ot_dbg_fail(uint8_t stage,uint8_t error){ ot_dbg_put(OTDBG_ERROR,error); ot_dbg_stage(stage); }

static void ot_dbg_init(void){
    uint8_t run=(uint8_t)(ReadEeprom(OTDBG_BASE+OTDBG_RUN)+1u);
    ot_dbg_put(OTDBG_MAGIC0,'O');
    ot_dbg_put(OTDBG_MAGIC1,'T');
    ot_dbg_put(OTDBG_VERSION,3u);
    ot_dbg_put(OTDBG_RUN,run);
    ot_dbg_put(OTDBG_ERROR,0u);
    ot_dbg_put(OTDBG_BANKS,0u);
    ot_dbg_put(OTDBG_SECTORS,0u);
    ot_dbg_put(OTDBG_CACHE_ERROR,0u);
    ot_dbg_put(OTDBG_FB0,0u);
    ot_dbg_put(OTDBG_FB4096,0u);
    ot_dbg_put(OTDBG_FBLAST,0u);
    ot_dbg_put(OTDBG_FS_RAW,0u);
    /* Bootlite_hasloader() recognizes B0 07 10 AD at $F002 followed by
     * bootloader version bytes at $F006/$F007. Preserve them in EEPROM so a
     * failing delegated SD init can be distinguished from local Bootlite. */
    ot_dbg_put(OTDBG_BL_SIG0,pgm_read_byte_near(0xF002u));
    ot_dbg_put(OTDBG_BL_SIG1,pgm_read_byte_near(0xF003u));
    ot_dbg_put(OTDBG_BL_SIG2,pgm_read_byte_near(0xF004u));
    ot_dbg_put(OTDBG_BL_SIG3,pgm_read_byte_near(0xF005u));
    ot_dbg_put(OTDBG_BL_VER_HI,pgm_read_byte_near(0xF006u));
    ot_dbg_put(OTDBG_BL_VER_LO,pgm_read_byte_near(0xF007u));
    ot_dbg_put(OTDBG_PORTA,PORTA);
    ot_dbg_put(OTDBG_DDRA,DDRA);
    ot_dbg_put(OTDBG_PORTD,PORTD);
    ot_dbg_put(OTDBG_DDRD,DDRD);
    ot_dbg_put(OTDBG_SPCR,SPCR);
    ot_dbg_put(OTDBG_SPSR,SPSR);
    ot_dbg_put(OTDBG_PORTB,PORTB);
    ot_dbg_put(OTDBG_DDRB,DDRB);
    ot_dbg_put(OTDBG_POST_PORTB,0u);
    ot_dbg_put(OTDBG_POST_DDRB,0u);
    ot_dbg_put(OTDBG_POST_SPCR,0u);
    ot_dbg_put(OTDBG_POST_SPSR,0u);
    ot_dbg_stage(0x01u);
}

static void ot_dbg_sample_framebuffer(void){
    uint8_t b;
    const uint8_t bank=A2HgrFramebufferBank();
    const uint16_t fb=A2HgrFramebufferAddress();
    SpiRamReadInto(bank,fb,&b,1u); ot_dbg_put(OTDBG_FB0,b);
    SpiRamReadInto(bank,(uint16_t)(fb+4096u),&b,1u); ot_dbg_put(OTDBG_FB4096,b);
    SpiRamReadInto(bank,(uint16_t)(fb+A2HGR_LINEAR_BYTES-1u),&b,1u); ot_dbg_put(OTDBG_FBLAST,b);
}

static void run_boot_diagnostic(void){
    uint8_t err;
    uint8_t banks;

    ot_dbg_init();
    SetRenderingParameters(A2HGR_FIRST_RENDER_LINE,0);
    ot_dbg_stage(0x02u);

    /* The SD card and expansion RAM share the AVR SPI bus.  Initialize the
     * SPI-RAM interface first so its chip-select is explicitly deasserted
     * before Bootlite starts the SD-card command sequence.  This is also the
     * production startup order. */
    banks=SpiRamInitGetSize();
    ot_dbg_put(OTDBG_BANKS,banks);
    ot_dbg_put(OTDBG_POST_PORTB,PORTB);
    ot_dbg_put(OTDBG_POST_DDRB,DDRB);
    ot_dbg_put(OTDBG_POST_SPCR,SPCR);
    ot_dbg_put(OTDBG_POST_SPSR,SPSR);
    if(banks<2u){ ot_dbg_fail(0xE2u,0xE2u); SetLedOn(); for(;;) WaitVsync(1); }
    ot_dbg_stage(0x11u);

    err=init_filesystem_bootsafe();
    ot_dbg_put(OTDBG_FS_RAW,OregonCacheFilesystemDetail());
    if(err!=OREGON_CACHE_OK){ ot_dbg_fail(0xE1u,err); SetLedOn(); for(;;) WaitVsync(1); }
    ot_dbg_stage(0x10u);

    A2HgrSetFramebuffer(TEST_FB_BANK,TEST_FB_ADDR);
    A2VideoUseHgr();
    ot_dbg_stage(0x12u);
    WaitVsync(1);
    ot_dbg_stage(0x13u);

    err=OregonCacheLocatePackedDependency();
    if(err!=OREGON_CACHE_OK){ ot_dbg_fail(0xE3u,err); SetLedOn(); for(;;) WaitVsync(1); }
    ot_dbg_stage(0x20u);

    ot_dbg_stage(0x30u);
    while(!OregonCacheReady()){
        err=OregonCacheLoadNextSector();
        ot_dbg_put(OTDBG_SECTORS,(uint8_t)OregonCacheSectorsLoaded());
        ot_dbg_put(OTDBG_CACHE_ERROR,OregonCacheError());
        if(err!=OREGON_CACHE_OK){ ot_dbg_fail(0xE4u,err); SetLedOn(); for(;;) WaitVsync(1); }
        WaitVsync(1);
    }
    ot_dbg_stage(0x31u);

    err=OregonDependencyLoadToSpi(OTDEP_BOOT_TITLE_HGR_OFFSET,
                                  OTDEP_BOOT_TITLE_HGR_LENGTH,
                                  A2HgrFramebufferBank(),A2HgrFramebufferAddress());
    if(err!=OREGON_CACHE_OK){ ot_dbg_fail(0xE5u,err); SetLedOn(); for(;;) WaitVsync(1); }
    SpiRamWriteU8(A2HgrFramebufferBank(),(uint16_t)(A2HgrFramebufferAddress()+A2HGR_LINEAR_BYTES),0u);
    SpiRamWriteU8(A2HgrFramebufferBank(),(uint16_t)(A2HgrFramebufferAddress()+A2HGR_LINEAR_BYTES+1u),0u);
    ot_dbg_sample_framebuffer();
    ot_dbg_stage(0x41u);

    /* If the renderer itself fails immediately, EEPROM should remain at 0x50.
     * If one rendered field completes it advances to 0x51. */
    ot_dbg_stage(0x50u);
    SetRenderingParameters(A2HGR_FIRST_RENDER_LINE,A2HGR_HEIGHT);
    WaitVsync(1);
    ot_dbg_stage(0x51u);
    WaitVsync(119);
    ot_dbg_stage(0x52u);
    for(;;) WaitVsync(1);
}
#endif

#if !A2STARTUP_FLOW
static void load_test_scene_to_spiram(uint8_t bank, uint16_t base){
    uint8_t row[A2HGR_BYTES_PER_ROW];
    uint16_t off=0;
    for(uint8_t y=0;y<A2HGR_HEIGHT;y++){
        for(uint8_t x=0;x<A2HGR_BYTES_PER_ROW;x++) row[x]=pgm_read_byte(&test_scene_hgr[off+x]);
        SpiRamWriteFrom(bank,(uint16_t)(base+off),row,A2HGR_BYTES_PER_ROW);
        off += A2HGR_BYTES_PER_ROW;
    }
    SpiRamWriteU8(bank,(uint16_t)(base+A2HGR_LINEAR_BYTES+0),0);
    SpiRamWriteU8(bank,(uint16_t)(base+A2HGR_LINEAR_BYTES+1),0);
}

static uint8_t verify_test_scene(uint8_t bank, uint16_t base){
    uint8_t row[A2HGR_BYTES_PER_ROW];
    uint16_t off=0;
    for(uint8_t y=0;y<A2HGR_HEIGHT;y++){
        SpiRamReadInto(bank,(uint16_t)(base+off),row,A2HGR_BYTES_PER_ROW);
        for(uint8_t x=0;x<A2HGR_BYTES_PER_ROW;x++) if(row[x]!=pgm_read_byte(&test_scene_hgr[off+x])) return 0;
        off += A2HGR_BYTES_PER_ROW;
    }
    return 1;
}
#endif

int main(void){
#if OREGON_BOOT_DIAG
    run_boot_diagnostic();
    return 0;
#else
    /* Start with normal HGR rendering disabled. FS_Init() below temporarily
     * switches to a 200-line no-SPI black raster for Bootloader5's init timing,
     * then returns here with active rendering disabled for SD/SPI-RAM loading. */
    SetRenderingParameters(A2HGR_FIRST_RENDER_LINE,0);
    /* SD and SPI RAM share the hardware SPI peripheral.  Bring the RAM
     * interface to a known deselected state before Bootloader5 begins its card initialization. FS_Init() establishes the
     * SD SPI state through the bootloader and Bootlite restores F_CPU/2 on return. */
    uint8_t banks=SpiRamInitGetSize();
#if A2STARTUP_FLOW
    if(banks<2u){
#else
    if(banks<1u){
#endif
        SetLedOn();
        *debug_port2=0xE2u;
        for(;;) WaitVsync(1);
    }
    if(init_filesystem_bootsafe()!=OREGON_CACHE_OK){
        SetLedOn();
        *debug_port2=OregonCacheError();
        for(;;) WaitVsync(1);
    }

    A2HgrSetFramebuffer(TEST_FB_BANK,TEST_FB_ADDR);

#if A2STARTUP_FLOW
    OregonStartupRun();
#else
    load_test_scene_to_spiram(TEST_FB_BANK,TEST_FB_ADDR);
#if A2SPRITE_STRESS
    load_test_scene_to_spiram(TEST_BG_BANK,TEST_BG_ADDR);
    if(!verify_test_scene(TEST_FB_BANK,TEST_FB_ADDR) || !verify_test_scene(TEST_BG_BANK,TEST_BG_ADDR)){
        for(;;) WaitVsync(1);
    }
    A2VideoUseHgr();
    HuntingStressInit();
#else
    if(!verify_test_scene(TEST_FB_BANK,TEST_FB_ADDR)) for(;;) WaitVsync(1);
    A2VideoUseHgr();
#endif
    SetRenderingParameters(A2HGR_FIRST_RENDER_LINE,A2HGR_HEIGHT);
    for(;;){
        WaitVsync(1);
#if A2SPRITE_STRESS
        HuntingStressFrame();
#endif
    }
#endif
#endif /* OREGON_BOOT_DIAG */
}
