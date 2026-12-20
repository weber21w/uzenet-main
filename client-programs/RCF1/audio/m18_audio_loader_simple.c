#include <avr/pgmspace.h>
#include <stdint.h>
#include <string.h>
#include <spiram.h>
#include "../rcproam_spivram_mode.h"
#include "../videoModeRcProAm/videoMode.h"
#include "title_adpcm4.h"
#include "../assets/gui_bank.h"
#include "../assets/track_catalog.h"
#include "../assets/results_assets.h"
#include "m18_bootfs.h"
#include "m18_adpcm_audio.h"

#define M18_UZE_RECORD_SECTORS 121u
#define M18_LOAD_SECTORS_PER_STEP 32u

enum {
    M18_LOAD_PHASE_IDLE=0,
    M18_LOAD_PHASE_COPY=1,
    M18_LOAD_PHASE_VERIFY=2,
    M18_LOAD_PHASE_DONE=3,
    M18_LOAD_PHASE_ERROR=4
};

static const uint8_t audio_magic[8] PROGMEM={'M','1','8','A','D','4','L','3'};
static const uint8_t audio_tail[8]  PROGMEM={'M','1','8','A','D','4','!','3'};

/* Pass225: the loader's state only lives while the game boots, so it sits in
 * the RAM-tile area (above the 512-byte sector buffer at its start) instead
 * of permanent .bss: 42 bytes back for the game's stack. Nothing draws RAM
 * tiles while the bulk loader owns this scratch area. */
typedef struct {
    M18FsState fs;
    uint32_t dst;
    uint16_t sector, sector_count, map_sum;
    uint8_t phase, error, progress;
} M18LoadState;
#define M18_LS (*(M18LoadState*)(rcproam_vm_ram_tiles+1024u))
#define load_fs           M18_LS.fs
#define load_dst          M18_LS.dst
#define load_sector       M18_LS.sector
#define load_sector_count M18_LS.sector_count
#define load_phase        M18_LS.phase
#define load_error        M18_LS.error
#define load_progress M18_LS.progress
#define load_map_sum      M18_LS.map_sum

/* The trailer contains audio, GUI art, track catalog, then car/results graphics. */
#define M18_AUDIO_SECTORS ((uint16_t)(M18_ADPCM_FILE_BYTES>>9))

static uint8_t read_spi_u8(uint32_t a){
    return SpiRamReadU8((uint8_t)(a>>16),(uint16_t)a);
}

static uint8_t verify_audio(void){
    for(uint8_t i=0;i<8u;i++)
        if(read_spi_u8(M18_AUDIO_SPI_BASE+i)!=pgm_read_byte(audio_magic+i)) return 0u;
    for(uint8_t i=0;i<8u;i++)
        if(read_spi_u8(M18_AUDIO_SPI_BASE+M18_ADPCM_FILE_BYTES-8u+i)!=pgm_read_byte(audio_tail+i)) return 0u;
    return 1u;
}

static uint8_t fail(uint8_t e){
    load_error=e;
    load_phase=M18_LOAD_PHASE_ERROR;
    return e;
}

uint8_t M18AudioLoadBegin(void){
    uint8_t banks;

    load_dst=M18_AUDIO_SPI_BASE;
    load_sector=0u;
    load_sector_count=(uint16_t)(M18_AUDIO_SECTORS+RCP_GUI_SECTORS+RCP_TRACK_SECTORS+RCP_RESULTS_SECTORS);
    load_map_sum=0u;
    load_progress=0u;

    /* Mount at the BL5-compatible full height, then select the SRAM-only
     * progress line. Neither raster path touches foreground SD/SPI traffic;
     * the copying loop does not need to wait for a visible frame. */
    /* Pass210: proven Uzebox diskio transport + tiny local FAT parser. */
    RcProAmVmSetDiagnostic(0x18u); /* green: SD init + FAT mount */
    if(!M18BootFsMount(&load_fs)) return fail(M18_AUDIO_LOAD_FS);
    RcProAmVmSetDiagnostic(0x1fu); /* yellow: FAT mounted */
    /* The sector buffer is 0..511, this line is 512..735, and loader state
     * starts at 1024. Publish a white baseline before enabling its raster. */
    memset(rcproam_vm_ram_tiles+512u,255u,224u);
    SetRenderingParameters(120u,1u);

    RcProAmVmSetDiagnostic(0xc0u); /* blue: 4 MiB SPI RAM probe */
    M18BootFsSharedSpiIdle();
    M18BootFsSpiRamEarlySetup();
    banks=SpiRamInitGetSize();
    if(banks<M18_AUDIO_REQUIRED_BANKS) return fail(M18_AUDIO_LOAD_SPI);

    RcProAmVmSetDiagnostic(0xfcu); /* locate root RCPROAM.UZE */
    if(!M18BootFsOpenSelf(&load_fs)) return fail(M18_AUDIO_LOAD_FILE);

    RcProAmVmSetDiagnostic(0xa8u); /* skip 512-byte header + padded 60 KiB */
    if(!M18BootFsSkipSectors(&load_fs,M18_UZE_RECORD_SECTORS))
        return fail(M18_AUDIO_LOAD_READ);

    load_phase=M18_LOAD_PHASE_COPY;
    return M18_AUDIO_LOAD_BUSY;
}

uint8_t M18AudioLoadStep(void){
    if(load_phase==M18_LOAD_PHASE_DONE) return M18_AUDIO_LOAD_OK;
    if(load_phase==M18_LOAD_PHASE_ERROR) return load_error;
    if(load_phase==M18_LOAD_PHASE_IDLE) return M18_AUDIO_LOAD_FS;

    if(load_phase==M18_LOAD_PHASE_VERIFY){
        M18BootFsSharedSpiIdle();
        M18BootFsSpiRamEarlySetup();
        RcProAmVmSetDiagnostic(0xffu);
        if(!verify_audio()) return fail(M18_AUDIO_LOAD_VERIFY);
        if(load_map_sum!=(uint16_t)(RCP_GUI_SUM16+RCP_TRACK_SUM16+RCP_RESULTS_SUM16)) return fail(M18_AUDIO_LOAD_VERIFY);
        RcProAmVmSetDiagnostic(0x24u);
        load_phase=M18_LOAD_PHASE_DONE;
        return M18_AUDIO_LOAD_OK;
    }

    RcProAmVmSetDiagnostic(0x6du);

    for(uint8_t n=0u;n<M18_LOAD_SECTORS_PER_STEP && load_sector<load_sector_count;n++){
        if(M18FSReadSector(&load_fs)) return fail(M18_AUDIO_LOAD_READ);

        if(load_sector==M18_AUDIO_SECTORS) load_dst=RCP_GUI_SPI;
        if(load_sector==M18_AUDIO_SECTORS+RCP_GUI_SECTORS)
            load_dst=RCP_TRACK_SPI;                        /* All selectable tracks */
        if(load_sector==M18_AUDIO_SECTORS+RCP_GUI_SECTORS+RCP_TRACK_SECTORS) load_dst=RCP_RESULTS_SPI;
        if(load_sector>=M18_AUDIO_SECTORS){
            const uint8_t *b=rcproam_vm_ram_tiles;
            for(uint16_t i=0;i<512u;i++) load_map_sum=(uint16_t)(load_map_sum+b[i]);
        }
        M18BootFsSharedSpiIdle();
        M18BootFsSpiRamEarlySetup();
        SpiRamWriteFrom((uint8_t)(load_dst>>16),(uint16_t)load_dst,
                        rcproam_vm_ram_tiles,512u);
        load_dst+=512u;
        load_sector++;

        if(load_sector<load_sector_count && M18FSNextSector(&load_fs))
            return fail(M18_AUDIO_LOAD_READ);
    }

    uint8_t pixels=(uint8_t)((uint32_t)load_sector*224u/load_sector_count);
    memset(rcproam_vm_ram_tiles+512u+load_progress,7u,(uint8_t)(pixels-load_progress));
    load_progress=pixels;
    if(load_sector>=load_sector_count) load_phase=M18_LOAD_PHASE_VERIFY;
    return M18_AUDIO_LOAD_BUSY;
}

uint8_t M18AudioLoadFromSelf(void){
    uint8_t r=M18AudioLoadBegin();
    while(r==M18_AUDIO_LOAD_BUSY) r=M18AudioLoadStep();
    return r;
}
