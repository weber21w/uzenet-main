/* Audio interrupts only read SRAM: graphics retain exclusive SPI ownership. */
#include <uzebox.h>
#include <spiram.h>
#include "bus.h"
#include "assets.h"
extern volatile u8 walk_busy;
extern void WalkSpiBlit(u8,u16,u8*,u8);
volatile u16 audio_bus_waits;
#if !SFA2_ASM_BUS
extern volatile u8 walk_ready,sync_phase,sync_pulse;
extern volatile u8 render_lines_count,first_render_line;
/* A combat batch can cross blanking after its initial scheduler check.
 * Reserve whole scanlines for each bounded transfer, then let the video ISR
 * run with SPI idle. The ISR still reads only the compressed audio rings. */
void AudioBusWait(u16 n){
    u8 margin=2+(n>>6);
    if(walk_ready&&sync_phase&&sync_pulse>=(252-first_render_line-render_lines_count)&&sync_pulse<=(252-first_render_line+margin)){
        audio_bus_waits++;
        while(sync_phase&&sync_pulse>=(252-first_render_line-render_lines_count)&&sync_pulse<=(252-first_render_line+margin));
    }
}
void AudioRead(u32 a,void *p,u16 n){AudioBusWait(n);walk_busy=1;SpiRamReadInto(a>>16,a,p,n);walk_busy=0;}
void AudioWrite(u8 b,u16 a,const void *p,u16 n){AudioBusWait(n);walk_busy=1;SpiRamWriteFrom(b,a,p,n);walk_busy=0;}
void AudioBlit(u32 a,u8 *p,u8 n){AudioBusWait(n);walk_busy=1;WalkSpiBlit(a>>16,a,p,n);walk_busy=0;}
#endif
