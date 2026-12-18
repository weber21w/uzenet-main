#include <avr/pgmspace.h>
#include <stdint.h>
#include <spiram.h>
#include <uzebox.h>
#include "../rcproam_spivram_mode.h"
#include "../videoModeRcProAm/videoMode.h"
#include "title_adpcm4.h"
#include "m18_bootfs.h"
#include "m18_audio_loader.h"

static uint8_t m18_audio_spi_banks;
static const char m18_magic[] PROGMEM="M18AD4L2";
static const char m18_tail[] PROGMEM="M18AD4!2";

/* These are stage markers, not semantic colours.  Pass191 no longer calls a
 * resident bootloader: they now identify the self-contained SD/FAT stages. */
#define M18_LOAD_DIAG_FAT       0x1cu
#define M18_LOAD_DIAG_SPI       0x03u
#define M18_LOAD_DIAG_GETSTATE  0x49u
#define M18_LOAD_DIAG_OPEN      0xfcu
#define M18_LOAD_DIAG_SEEK      0xa8u
#define M18_LOAD_DIAG_COPY_A    0xe3u
#define M18_LOAD_DIAG_COPY_B    0x6du
#define M18_LOAD_DIAG_RETRY     0x92u
#define M18_LOAD_DIAG_VERIFY    0xffu
#define M18_LOAD_DIAG_DONE      0x24u

/* Keep each foreground burst bounded. The tiny FAT reader always uses the
 * conservative F_CPU/8 SD rate; "fast" entry points are aliases only. */
#define M18_LOAD_FAST_SECTORS_PER_STEP 128u
#define M18_LOAD_SAFE_SECTORS_PER_STEP 16u

#define M18_LOAD_PHASE_IDLE    0u
#define M18_LOAD_PHASE_COPY    1u
#define M18_LOAD_PHASE_VERIFY  2u
#define M18_LOAD_PHASE_DONE    3u
#define M18_LOAD_PHASE_ERROR   4u

static M18FsState m18_load_fs;
static uint32_t m18_load_dst;
static uint32_t m18_load_sectors;
static uint32_t m18_load_done;
static uint8_t m18_load_phase;
static uint8_t m18_load_fast;
static uint8_t m18_load_error;
static uint8_t m18_load_colour_phase;

static uint8_t read24(uint32_t a){
    return SpiRamReadU8((uint8_t)(a>>16),(uint16_t)a);
}

static uint8_t verify_audio(void){
    for(uint8_t i=0;i<8u;i++)
        if(read24(M18_AUDIO_SPI_BASE+i)!=(uint8_t)pgm_read_byte(m18_magic+i)) return 0;
    for(uint8_t i=0;i<8u;i++)
        if(read24(M18_AUDIO_SPI_BASE+M18_AUDIO_FILE_BYTES-8u+i)!=(uint8_t)pgm_read_byte(m18_tail+i)) return 0;
    return 1;
}

uint8_t M18AudioDetectedSpiBanks(void){ return m18_audio_spi_banks; }

static uint8_t read_sector(M18FsState *fs,uint8_t fast){
    return fast?M18FSReadSectorFast(fs):M18FSReadSector(fs);
}

static uint8_t next_sector(M18FsState *fs,uint8_t fast){
    return fast?M18FSNextSectorFast(fs):M18FSNextSector(fs);
}

static uint8_t load_fail(uint8_t error){
    m18_load_error=error;
    m18_load_phase=M18_LOAD_PHASE_ERROR;
    return error;
}

/* Reopen this UZE and seek to the directly appended audio image. */
static uint8_t load_restart(void){
    m18_load_dst=0u;
    m18_load_done=0u;
    m18_load_colour_phase=0u;
    m18_load_phase=M18_LOAD_PHASE_IDLE;

    RcProAmVmSetDiagnostic(M18_LOAD_DIAG_GETSTATE);
    if(!M18BootFsGetState(&m18_load_fs))
        return load_fail(M18_AUDIO_LOAD_FS_ERROR);

    RcProAmVmSetDiagnostic(M18_LOAD_DIAG_OPEN);
    if(!M18BootFsOpenSelf(&m18_load_fs))
        return load_fail(M18_AUDIO_LOAD_NO_FILE);

    RcProAmVmSetDiagnostic(M18_LOAD_DIAG_SEEK);
    if(!M18BootFsSkipSectors(&m18_load_fs,M18_AUDIO_UZE_RECORD_SECTORS))
        return load_fail(M18_AUDIO_LOAD_NO_FILE);

    RcProAmVmSetDiagnostic(M18_LOAD_DIAG_COPY_A);
    m18_load_phase=M18_LOAD_PHASE_COPY;
    return M18_AUDIO_LOAD_BUSY;
}

static uint8_t load_problem(uint8_t error){
    return load_fail(error);
}

uint8_t M18AudioLoadBegin(void){
#if M18_LOADING_RASTER
    /* Keep a normal-length SPI-free loading raster while the in-ROM SD driver
     * initializes the card, mounts FAT and size-probes SPI RAM. */
    SetRenderingParameters(FIRST_RENDER_LINE,FRAME_LINES);
    m18_loading_lines=RCPROAM_VM_VISIBLE_H_PX;
    m18_loading_raster=1u;

    /* Publish at least one complete long field before entering Bootlib.  Clear
     * a stale flag first so WaitVsync cannot return on an older idle-frame
     * event. */
    ClearVsyncFlag();
    WaitVsync(1);
#endif
    m18_load_phase=M18_LOAD_PHASE_IDLE;
    m18_load_error=M18_AUDIO_LOAD_FS_ERROR;
    m18_load_sectors=(M18_AUDIO_FILE_BYTES+511UL)>>9;

    RcProAmVmSetDiagnostic(M18_LOAD_DIAG_FAT);
    if(!M18BootFsInit()){
        uint8_t d=M18BootFsDiag();
        if(d==M18_BOOTFS_DIAG_SPIRAM) return load_fail(M18_AUDIO_LOAD_SPI_SIZE);
        return load_fail(M18_AUDIO_LOAD_FS_ERROR);
    }

    /* M18BootFsInit() mounts FAT and probes SPI RAM without resident services. */
    RcProAmVmSetDiagnostic(M18_LOAD_DIAG_SPI);
    m18_audio_spi_banks=M18BootFsSpiRamBanks();
    if(m18_audio_spi_banks<M18_AUDIO_REQUIRED_BANKS)
        return load_fail(M18_AUDIO_LOAD_SPI_SIZE);

#if M18_LOADING_RASTER
    /* Pass194 deliberately keeps the loader on the normal 192-line kernel
     * geometry for its entire lifetime.  The loading raster performs no SPI
     * accesses, so the SD transfer can safely be interrupted by video while
     * retaining the exact field/window contract of the already proven Mode-18
     * gameplay path.  Do NOT shorten render_lines_count here: changing an
     * active VIDEO_MODE=0 render window at runtime remained the one major
     * structural difference between the working pre-loader build and the
     * post-load crash. */
    m18_loading_lines=RCPROAM_VM_VISIBLE_H_PX;
#endif

    m18_load_fast=0u;
    return load_restart();
}

uint8_t M18AudioLoadStep(void){
    uint8_t budget;

    if(m18_load_phase==M18_LOAD_PHASE_DONE) return M18_AUDIO_LOAD_OK;
    if(m18_load_phase==M18_LOAD_PHASE_ERROR) return m18_load_error;
    if(m18_load_phase==M18_LOAD_PHASE_IDLE) return M18_AUDIO_LOAD_FS_ERROR;

    if(m18_load_phase==M18_LOAD_PHASE_VERIFY){
        RcProAmVmSetDiagnostic(M18_LOAD_DIAG_VERIFY);
        if(!verify_audio()) return load_problem(M18_AUDIO_LOAD_VERIFY);
        RcProAmVmSetDiagnostic(M18_LOAD_DIAG_DONE);
        m18_load_phase=M18_LOAD_PHASE_DONE;
        return M18_AUDIO_LOAD_OK;
    }

    budget=m18_load_fast?M18_LOAD_FAST_SECTORS_PER_STEP:M18_LOAD_SAFE_SECTORS_PER_STEP;
    m18_load_colour_phase^=1u;
    RcProAmVmSetDiagnostic(m18_load_colour_phase?M18_LOAD_DIAG_COPY_A:M18_LOAD_DIAG_COPY_B);

    while(budget-- && m18_load_done<m18_load_sectors){
        uint32_t a;
        if(read_sector(&m18_load_fs,m18_load_fast))
            return load_problem(M18_AUDIO_LOAD_READ_ERROR);

        a=M18_AUDIO_SPI_BASE+m18_load_dst;
        SpiRamWriteFrom((uint8_t)(a>>16),(uint16_t)a,rcproam_vm_ram_tiles,512u);
        m18_load_dst+=512u;
        m18_load_done++;

        if(m18_load_done<m18_load_sectors && next_sector(&m18_load_fs,m18_load_fast))
            return load_problem(M18_AUDIO_LOAD_READ_ERROR);
    }

    if(m18_load_done>=m18_load_sectors)
        m18_load_phase=M18_LOAD_PHASE_VERIFY;

    return M18_AUDIO_LOAD_BUSY;
}

uint8_t M18AudioLoadFromUze(void){
    uint8_t result=M18AudioLoadBegin();
    while(result==M18_AUDIO_LOAD_BUSY)
        result=M18AudioLoadStep();
    return result;
}
