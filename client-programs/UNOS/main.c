#if UOS_VIDEO_TEST
#include "videoModeUzeOS/test_main.c"
#elif UOS_COPROC
#include "coproc_desktop.c"
#elif UOS_REMOTE
#include "remote/main.c"
#else
#include <avr/io.h>
#include <stdint.h>
#include <uzebox.h>
#include <spiram.h>
#include "videoModeUzeOS/videoModeUzeOS.h"
#include "uos_audio.h"
#include "desktop.h"
#include "input/uos_input.h"
#include "cursor.h"
#include "uos_spi.h"
#include "uos_vm.h"
#include "window_server.h"

static UosVmTask calculator_task;
static UosVmTask mines_task;
static UosVmTask puzzle2048_task;

static void run_task(UosVmTask *task){
    if(!UosWindowServerBusy() && UosVmRunnable(task)){
        UosVmRunSlice(task);
        UosAudioService();
    }
}

int main(void){
    uint8_t banks;
    UosPointerInput pointer;

    DDRC=0xff;
    PORTC=0;

    banks=SpiRamInitGetSize();
    if(banks<2u){ PORTC=0xff; for(;;){} }
    UosSpiInit();

    SetRenderingParameters(FIRST_RENDER_LINE,0);
    UosDesktopDraw();

    UosVmInstallApps();
    UosVmInit();
    UosVmInitTask(&calculator_task,UOS_APP_CALCULATOR,UOS_VM_APP_BANK,
                  UOS_VM_CALC_ADDR,UosVmCalculatorCodeSize());
    UosVmInitTask(&mines_task,UOS_APP_MINES,UOS_VM_APP_BANK,
                  UOS_VM_MINES_ADDR,UosVmMinesCodeSize());
    UosVmInitTask(&puzzle2048_task,UOS_APP_2048,UOS_VM_APP_BANK,
                  UOS_VM_2048_ADDR,UosVm2048CodeSize());
    UosWindowServerInit(&calculator_task,&mines_task,&puzzle2048_task);

    UosAudioInstallStressMusic();
    UosAudioInit();

    UosInputInit();
    UosCursorInit((int16_t)(UZEOS_SCREEN_W/2),(int16_t)(UZEOS_SCREEN_H/2));
    UosCursorShow();

    SetRenderingParameters(FIRST_RENDER_LINE,FRAME_LINES);

    for(;;){
        uint8_t server_was_busy;
        uint8_t active;

        UosAudioWaitFrame();
        UosAudioService();

        UosInputPoll(&pointer);
        UosAudioService();

        if(pointer.pressed & UOS_POINTER_SYSTEM)
            UosAudioSetEnabled((uint8_t)!UosAudioIsEnabled());

        /* A long compositor job owns the foreground visual budget. The cursor
         * stays hidden/frozen until that job retires, avoiding save-under races. */
        if(!UosWindowServerBusy()) UosCursorService(&pointer);
        UosAudioService();

        server_was_busy=UosWindowServerBusy();
        UosWindowServerService(&pointer);
        UosAudioService();

        /* Critical scheduling rule: if a server job existed at the start of
         * this service call, no VM starts in this frame even if the final row
         * happened to finish. A job newly queued from input/VM also keeps busy
         * asserted. Audio > compositor > VM. */
        if(server_was_busy || UosWindowServerBusy()) continue;

        UosVmSetInput(&pointer);
        active=UosWindowServerActiveApp();
        if(active==UOS_APP_MINES){
            run_task(&mines_task);
            run_task(&calculator_task);
            run_task(&puzzle2048_task);
        }else if(active==UOS_APP_2048){
            run_task(&puzzle2048_task);
            run_task(&calculator_task);
            run_task(&mines_task);
        }else{
            run_task(&calculator_task);
            run_task(&mines_task);
            run_task(&puzzle2048_task);
        }

        UosAudioService();
    }
}

#endif /* UOS_REMOTE */
