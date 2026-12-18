#include <avr/io.h>
#include <uzebox.h>
#include <spiram.h>
#include "../kernel/bootlib_min.h"
#include "../videoModeUzeOS/videoModeUzeOS.h"
#include "../uos_audio.h"
#include "../uos_spi.h"
#include "../input/uos_input.h"
#include "../cursor.h"
#include "../gfx/uos_gfx.h"
#include "memory.h"
#include "terminal.h"
#include "link.h"
#include "release.h"
#include "desktop.h"
#include "stream.h"
#include "shell.h"
#include "radio.h"

static void boot_error(const char *message){
    UosGfxBegin();UosGfxClear(0);UosGfxDrawString(8,32,message,1);UosGfxEnd();
    SetRenderingParameters(FIRST_RENDER_LINE,FRAME_LINES);
    for(;;){}
}
static void init_sd(void){
    /* Bootloader5 initializes SD before SPI RAM starts using the shared bus.
     * The sector workspace is startup-only and returns to the stack pool. */
    uint8_t sector[512];
    mb_sdc_t sd={0};
    sd.bufp=sector;
    (void)MBFS_Init(&sd);
    MBSD_Release();
}
int main(void){
    uint8_t banks,loader;
    UosPointerInput input;
    asm volatile("" : : "z"(unos_release_identity));
    DDRC=0xff;PORTC=0;
    SetRenderingParameters(FIRST_RENDER_LINE,0);
    /* Release SD before SPI-RAM init. Bootloader5 owns FAT traversal. */
    loader=MBFS_HasLoader();
    if(loader)init_sd();
    else{PORTD|=_BV(PD6);DDRD|=_BV(PD6);}
    banks=SpiRamInitGetSize();UosSpiInit();
    if(!UosMemoryInit(banks))boot_error("UNOS REQUIRES 128K SPI RAM");
    if(!loader)boot_error("BOOTLOADER 5.0.06 OR NEWER REQUIRED");
    UosGfxBegin();UosGfxClear(0);UosGfxEnd();
    UosAudioInit();UosInputInit();
    UosCursorInit(UZEOS_SCREEN_W/2,UZEOS_SCREEN_H/2);
    UosTerminalInit();UosLinkInit();
#if UOS_GUI
    UosDesktopInit();
    if(!UosStreamInit())boot_error("STREAM QUEUE ALLOCATION FAILED");
    if(!UosRadioInit())boot_error("RADIO BUFFER ALLOCATION FAILED");
    UosShellInit();
#endif
    SetRenderingParameters(FIRST_RENDER_LINE,FRAME_LINES);
#if UOS_GUI
    {
    uint8_t seen=uos_audio_frame_counter;
    for(;;){
        /* Drain reception throughout blanking, not just once per frame. The
         * active-video interrupt still owns scanout and both UART RX slots. */
        UosLinkPump();
        if(seen!=uos_audio_frame_counter){
            seen=uos_audio_frame_counter;UosAudioService();UosInputPoll(&input);
            if(!UosShellBusy())UosCursorService(&input);
            if(!UosShellInput(&input))UosDesktopInput(&input);
            UosLinkService(0);
            UosShellNetwork(UosLinkStatus());
        }
        if(!UosShellBusy() && UosLinkOnline())UosStreamService();
        UosShellService();
        UosAudioService();
    }
    }
#else
    for(;;){
        UosAudioWaitFrame();UosAudioService();
        UosInputPoll(&input);
        UosCursorService(&input);
#if UOS_GUI
        UosDesktopInput(&input);
#endif
        UosLinkService(UosTerminalTakeKey());
        UosAudioService();
        if(!UOS_GUI || !UosLinkOnline())UosTerminalService(&input);
        UosAudioService();
    }
#endif
}
