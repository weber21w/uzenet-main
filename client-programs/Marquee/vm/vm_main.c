/* VM entry point: one frame per VM_STEP sequence.
 *
 * The 644 writes `gin` with VM_STEP in_offset/in_bytes, steps until the VM
 * yields, and reads `rstats` back with out_offset. The frame itself is then
 * in the coprocessor framebuffer, ready for FB_READ_LINES.
 */
#include "vmcc.h"
#include "render.h"

int main(void)
{
    for (;;) {
        render_frame();
        __yield();
    }
}
