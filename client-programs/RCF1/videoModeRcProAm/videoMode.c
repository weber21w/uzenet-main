#include <avr/io.h>
#include <avr/interrupt.h>
#include <uzebox.h>
#include <spiram.h>
#include "../rcproam_spivram_mode.h"
#include "videoMode.h"

volatile uint8_t rcproam_vm_ready;
volatile uint8_t rcproam_vm_takeover_pending;
volatile uint8_t rcproam_vm_diag_color;
static uint8_t font_tile_index;

#ifndef RCPROAM_ADPCM4
#define RCPROAM_ADPCM4 0
#endif

#if RCPROAM_ADPCM4
/* Fused ADPCM state is supplied by audio/m18_adpcm_audio.c. */
extern volatile uint8_t spiram_adpcm_music_accumulator;
extern volatile uint8_t spiram_adpcm_sfx_accumulator;
extern volatile uint8_t spiram_adpcm_music_volume;
extern volatile uint8_t spiram_adpcm_sfx_volume;
extern volatile uint8_t spiram_adpcm_spi_enabled;
extern volatile uint8_t spiram_adpcm_spi_transaction_open;
extern volatile uint8_t spiram_adpcm_spi_fetch_valid;
#endif

void InitializeVideoMode(void){
    /* BL5 SD initialization uses the standard full-height sync window. The
     * game selects its shorter window after the boot assets have loaded. */
    SetRenderingParameters(20u,224u);
    rcproam_vm_ready=0;
    rcproam_vm_takeover_pending=0;
    rcproam_vm_diag_color=0;
    font_tile_index=0;

    /* SPI RAM (PA4) and SD (PD6) share MISO/MOSI/SCK.  Establish both
     * chip-select outputs HIGH before interrupts or foreground SPI activity can
     * begin.  This removes dependence on whether the ROM arrived through the
     * bootloader (.uze) or a programmer (.hex). */
    PORTA |= _BV(PA4);
    PORTD |= _BV(PD6);
    DDRA  |= _BV(DDA4);
    DDRD  |= _BV(DDD6);

    /* Configure the bus exactly as kernel/spiram.s expects: master, F_CPU/2. */
    SPCR=(1<<SPE)|(1<<MSTR);
    SPSR=(1<<SPI2X);
    DDRB |= _BV(DDB7)|_BV(DDB5);
    RcProAmVmResetRamTiles();

#if RCPROAM_ADPCM4
    /* MegaBomber's mixer phase is hardware state, not .bss.  Its production
     * initializer explicitly clears all three GPIOR registers and split-SPI
     * bookkeeping before scanline service starts.  Do the same here so a HEX
     * programmer and the UZE bootloader cannot start in different phases. */
    GPIOR0=0;
    GPIOR1=0;
    GPIOR2=0;
    spiram_adpcm_spi_transaction_open=0;
    spiram_adpcm_spi_fetch_valid=0;
    PORTA |= _BV(PA4);

    spiram_adpcm_music_accumulator=128;
    spiram_adpcm_sfx_accumulator=128;
    spiram_adpcm_music_volume=0;
    spiram_adpcm_sfx_volume=0;
    spiram_adpcm_spi_enabled=0;
#endif
}

void VideoModeVsync(void){
    /* Pass131 uses the conventional full-frame custom-mode shell.  No separate
     * takeover latch is needed; keep the legacy byte cleared for compatibility. */
    rcproam_vm_takeover_pending=0;
}

void DisplayLogo(void){
    /* INTRO_LOGO=0; retained because uzeboxCore.c expects the callback. */
}

void WaitVsync(int count){
    while(count-- > 0){
        while(!GetVsyncFlag()){}
        ClearVsyncFlag();
    }
}

void RcProAmVmSetReady(uint8_t ready){
    rcproam_vm_ready=(ready!=0);
    if(!ready) rcproam_vm_takeover_pending=0;
}

void RcProAmVmSetDiagnostic(uint8_t color){
    rcproam_vm_diag_color=color;
    if(color){
        rcproam_vm_ready=0;
        rcproam_vm_takeover_pending=0;
    }
}

#if defined(__AVR__) && RCP_VM_ASM_BUILDERS
#define rcproam_vm_publish_frame RcProAmVmPublishFrame
#else
static void rcproam_vm_publish_frame(void){
    /* Publish only the scalar camera state. RAM tiles, stream and hot rows are
     * one VBlank-owned scratch set; there is no stale bank to swap or restore. */
    uint16_t stream_base=(uint16_t)(rcproam_vm_row_addr[0]+1u);
    uint8_t sreg=SREG;
    cli();
    rcproam_vm_test_camera_base=stream_base;
    rcproam_vm_test_fine_x=rcproam_vm.fine_x;
    rcproam_vm_test_fine_y=rcproam_vm.fine_y;
    SREG=sreg;
}
#endif

void RcProAmVmCommit(void){
    RcProAmVmBuildRowAddresses();
    RcProAmVmRefreshRowHeads();
    RcProAmVmBuildRamTileStream();
    RcProAmVmBuildHotRows();
    RcProAmVmBuildEdgePixels();
    rcproam_vm_publish_frame();
}

void RcProAmVmCommitPreparedHeads(void){
    RcProAmVmBuildRowAddresses();
    RcProAmVmBuildRamTileStream();
    RcProAmVmBuildHotRows();
    RcProAmVmBuildEdgePixels();
    rcproam_vm_publish_frame();
}

void RcProAmVmCommitPreparedHeadsFast(void){
    RcProAmVmBuildRamTileStreamSorted();
    RcProAmVmBuildHotRows();
    RcProAmVmBuildEdgePixels();
    rcproam_vm_publish_frame();
}

void SetTileTable(const char *data){
    RcProAmVmSetFlashTilesBase((uint16_t)(uintptr_t)data);
}

void SetFontTable(const char *data){ SetTileTable(data); }
void SetFontTilesIndex(unsigned char index){ font_tile_index=index; }

void SetTile(char x,char y,unsigned int tileId){
    if(x<0 || y<0) return;
    if((uint16_t)(uint8_t)x>=rcproam_vm.width || (uint16_t)(uint8_t)y>=rcproam_vm.height) return;
    uint32_t a=rcproam_vm.spi_base+(uint32_t)(uint8_t)y*rcproam_vm.width+(uint8_t)x;
    SpiRamWriteU8((uint8_t)(a>>16),(uint16_t)a,(uint8_t)tileId);
}

void SetFont(char x,char y,unsigned char tileId){
    SetTile(x,y,(unsigned int)(font_tile_index+tileId));
}

unsigned char GetTile(unsigned char x,unsigned char y){
    if((uint16_t)x>=rcproam_vm.width || (uint16_t)y>=rcproam_vm.height) return 0;
    uint32_t a=rcproam_vm.spi_base+(uint32_t)y*rcproam_vm.width+x;
    return SpiRamReadU8((uint8_t)(a>>16),(uint16_t)a);
}

void ClearVram(void){
    uint32_t cells=(uint32_t)rcproam_vm.width*rcproam_vm.height;
    if(cells==0) return;
    SpiRamSeqWriteStart((uint8_t)(rcproam_vm.spi_base>>16),(uint16_t)rcproam_vm.spi_base);
    while(cells--) SpiRamSeqWriteU8(0);
    SpiRamSeqWriteEnd();
}
