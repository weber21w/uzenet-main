# Pass 126 - frame takeover / Timer1 return fix

Hardware symptom from pass125: a brief patch of random colored squares in the
lower part of the screen followed by black video.

Two stock-kernel integration bugs were responsible:

1. `rcproam_vm_ready` could become true halfway through a visible field. Since
   the kernel calls VMODE_FUNC on every candidate render line until a full-frame
   mode takes over, pass125 could start its 224-line private raster from an
   arbitrary late scanline. Pass126 adds `rcproam_vm_takeover_pending`, armed
   only by `VideoModeVsync()`, so takeover can begin only on the first VMODE
   call of a new field.

2. The kernel has already generated the takeover line HSync before calling
   VMODE_FUNC at about TCNT1=0x234. Pass125 immediately generated another CBI,
   hundreds of clocks too early. Pass126 uses the takeover line for frame-state
   priming and a fixed 1276-cycle alignment wait, placing the first private CBI
   at the next line's normal TCNT1=0x68 HSync point.

The steady private raster is still 224 lines at 1820 clocks/line. After the last
rendered line, the one-cycle-short final BRNE is balanced with NOP and a blank
tail HSync is generated at the exact next line boundary. This creates cleanup
space. `sync_pulse` is bulk-decremented by 225 (224 rendered + 1 tail; the outer
kernel already counted the takeover line), and stale Timer1 compare/overflow
flags are cleared before returning so RETI cannot immediately re-enter COMPA at
an arbitrary horizontal phase.

The redundant VM_FRAME_PUSH/POP is no longer used: the stock kernel has already
saved r1-r29 and the ISR prologue has saved r30/r31 before VMODE_FUNC.

Smoke-test diagnostics were also added:
- solid red: SpiRamInit() failed
- solid green: map geometry setup failed
- otherwise the SPI-VRAM test raster should take over on the next VSYNC.
