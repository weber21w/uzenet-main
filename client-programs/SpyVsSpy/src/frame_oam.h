#pragma once
/* Logical CPU $0200/$0300 retain their original byte views. These two SPI
 * pages alternate physical roles. Only known complete record bursts may skip
 * materialization; arbitrary scalar writes first make the staging view flat. */
.extern spy_oam_swap,spy_oam_stage_virtual,spy_oam_stage_prefix
.extern spy_oam_swap_publish,spy_oam_stage_write,spy_oam_read_u8,spy_oam_write_u8
