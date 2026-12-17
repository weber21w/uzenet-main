/* Travel executable, loaded from the same padded OREGON85.UZE as the menus. */
#include <uzebox.h>
#include <spiram.h>
#include "videoModeApple2/videoMode.h"
#include "resource_cache.h"
#include "startup_flow.h"

static void fail(uint8_t error){
    SetLedOn(); *debug_port2=error;
    for(;;) WaitVsync(1);
}

int main(void){
    SetRenderingParameters(A2HGR_FIRST_RENDER_LINE,0);
    if(SpiRamInitGetSize()<2u) fail(0xe2u);
    ClearVsyncFlag(); WaitVsync(1);
    A2VideoUseBootSafe();
    SetRenderingParameters(A2BOOT_SAFE_FIRST_RENDER_LINE,A2BOOT_SAFE_LINES);
    WaitVsync(1);
    uint8_t error=OregonCacheInitFilesystem();
    SetRenderingParameters(A2HGR_FIRST_RENDER_LINE,0); A2VideoUseHgr();
    if(error) fail(error);
    A2HgrSetFramebuffer(0,0);
    OregonJourneyRun();
    fail(0xe6u);
}
