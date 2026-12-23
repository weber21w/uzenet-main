#ifndef AG_SD_PACK_H
#define AG_SD_PACK_H

#include <stdint.h>

extern uint8_t g_shared_scratch[];

/* Initialize SD/FAT, locate ARDUGOLF.DAT (or bundled UZFILES1 in ARDUGOLF.UZE),
 * load ArduGolfCourses.dat into SPIRAM_COURSES_BASE, and cache music directory.
 * Returns 1 on success, 0 on error. */
uint8_t ag_sd_pack_init(void);

/* Load music track index (0=Title, 1=Classic, 2=Serene) into SPIRAM_MUSIC_BASE.
 * Returns 1 on success with byte length & sample divider. */
uint8_t ag_sd_pack_load_music(uint8_t track_idx, uint32_t *out_bytes, uint8_t *out_div);

/* Read a chunk of a 32x32 RGB332 texture (slot 0..4) from ARDUGOLF.DAT. */
uint8_t ag_sd_pack_read_tex_chunk(uint8_t slot_id, uint16_t byte_ofs, uint8_t *dst, uint16_t len);

uint8_t ag_sd_pack_music_count(void);

#endif
