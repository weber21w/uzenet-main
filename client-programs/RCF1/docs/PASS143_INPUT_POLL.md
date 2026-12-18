# Pass143: explicit controller poll

Hardware result from Pass142: stable patterned SPI/flash raster, but D-pad camera scrolling did not respond.

The raster already dereferences `rcproam_vm_row_addr[]` every scanline, and `RcProAmVmSetCamera()` rebuilds that table, so no renderer change is required. Pass143 changes only input ownership:

- compile with `CONTROLLERS_VSYNC_READ=0`;
- after each `WaitVsync(1)`, call `InputDeviceHandler()`;
- then read `ReadJoypad(0)`.

This matches other Uzebox projects that explicitly poll input and avoids depending on a kernel VSYNC hook while a custom full-frame mode owns presentation. No scanline assembly timing changed.
