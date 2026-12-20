# Pass 129 - full-frame register-context preservation

Pass 128 proved the shared SPI startup path: hardware showed the deliberate blue
startup marker and then went black.  That confines the failure to frame takeover
or the renderer.

The pass128 frame driver defined `VM_FRAME_PUSH` and `VM_FRAME_POP` but never
called them.  The private raster deliberately keeps renderer state in r2-r31
across all 224 scanlines, so returning to the stock kernel with those registers
modified corrupts the interrupted kernel/foreground context.

Pass129 saves r2-r31 once before `rcproam_vm_prime_frame_start()` and restores
them once during the blank cleanup line before returning.  The save is 30 PUSH
instructions = 60 clocks, so `RCPROAM_VM_FIRST_ALIGN_WAIT` changes from 1276 to
1216.  The 1820-cycle steady-state scanline loop itself is unchanged.

This is intentionally the first fix after the blue->black result because it can
explain a raster that executes briefly and then loses normal kernel state.
