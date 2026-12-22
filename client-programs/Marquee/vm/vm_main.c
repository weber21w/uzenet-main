/* VM entry point: one frame per VM_STEP sequence.
 *
 * The 644 writes `gin` with VM_STEP in_offset/in_bytes, steps until the VM
 * yields, and reads `rstats` back with out_offset. In solo play (play.c)
 * the 644 writes `pad_in` instead and the VM moves the viewer itself. The frame itself is then
 * in the coprocessor framebuffer, ready for FB_READ_LINES.
 */
#include "vmcc.h"
#include "render.h"

extern int pad_in;
void play_tick(void);

int frame_no;                              /* frames finished: lets the 644 resync */

int main(void)
{
    for (;;) {
        if (pad_in & 0x8000)               /* PAD_SOLO: the 644 is playing */
            play_tick();
        render_frame();
        frame_no++;
        __yield();
    }
}
