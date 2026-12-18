# Pass 142 - coarse camera scrolling

Hardware baseline: pass141 displayed the full 240x224 SPI/flash tile raster stably.

This pass changes only the SPI row start address.  The active renderer now loads
`rcproam_vm_row_addr[source_row]` and `rcproam_vm_row_bank[source_row]`, which are
rebuilt by `RcProAmVmSetCamera()` outside active video.  D-pad movement is limited
to whole 8-pixel tile steps for this isolation pass; START resets the camera.

The row-table lookup costs twelve more cycles than the old fixed `row*64` setup.
Those twelve cycles are removed from the existing pre-pixel pad (`WAIT 20 -> 8`),
so first-pixel phase and HSync-to-HSync cadence stay unchanged.

Fine X/Y scrolling and RAM-tile overrides remain disabled until coarse camera
addressing is hardware-proven.
