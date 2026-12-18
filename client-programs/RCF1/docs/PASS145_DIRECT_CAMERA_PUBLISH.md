# Pass 145 - Direct coarse-camera publication

Pass144 proved controller input is active: pressing RIGHT causes the camera-update
SRAM write sweep, but the visible map did not move.

Pass145 leaves the hardware-proven pass141 raster, pass139 SPI cadence and stock
VSYNC mixer unchanged.  Only the foreground camera publication changes.

For the 64x64 test map, `publish_test_coarse_camera()` writes the exact 29
`rcproam_vm_row_addr[]` / `rcproam_vm_row_bank[]` entries consumed by the
assembly renderer:

    address[r] = (tile_y + r) * 64 + tile_x

This bypasses `RcProAmVmSetCamera()`'s persistent state and clamping entirely.
The 16-bit address table and bank table are published with interrupts masked so
the renderer cannot observe a half-written address.

Controls remain D-pad = one tile, START = 0,0.
