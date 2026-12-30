#ifndef FT_SD_PACK_H
#define FT_SD_PACK_H

#include <stdint.h>

uint8_t  ft_sd_pack_init(void);
uint8_t  ft_sd_pack_ready(void);
uint8_t  ft_sd_pack_music_count(void);
uint16_t ft_sd_pack_sprite_bytes(void);
uint8_t  ft_sd_pack_load_music(uint8_t track_idx, uint32_t *out_bytes, uint8_t *out_div);

#endif /* FT_SD_PACK_H */
