/* Isolated graphics-cost feasibility check, never a release program. */
#include <uzebox.h>
#include <spiram.h>
#include "videoModeApple2/videoMode.h"
#include "raft_graphics_work.h"
volatile uint8_t probe_go,probe_status;
OregonRaftState probe_before,probe_after;
uint8_t probe_dpb[48],probe_result_dpb[48];
volatile uint32_t probe_cycles;
volatile uint16_t probe_start,probe_end;
static uint16_t field(void){uint16_t a,b;do{a=GetVsyncCounter();b=GetVsyncCounter();}while(a!=b);return a;}
int main(void){
    SetRenderingParameters(A2HGR_FIRST_RENDER_LINE,0);
    if(SpiRamInitGetSize()<2u){probe_status=255;for(;;)WaitVsync(1);}
    A2VideoUseHgr();A2HgrSetFramebuffer(0,0);A2HgrResumeRendering();probe_status=1;
    for(;;){
        while(!probe_go)WaitVsync(1);
        probe_go=0;probe_status=3;
        OregonRaftGraphicsClockReset();OregonRaftGraphicsClockLoadDpb(probe_dpb);
        A2HgrResumeRendering();WaitVsync(2);probe_start=field();
        probe_cycles=OregonRaftGraphicsClockTick(&probe_before,&probe_after);
        probe_end=field();OregonRaftGraphicsClockDpb(probe_result_dpb);probe_status=2;
    }
}
