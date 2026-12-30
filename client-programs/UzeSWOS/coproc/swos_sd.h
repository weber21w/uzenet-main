#ifndef SWOS_SD_H
#define SWOS_SD_H

#include <stdint.h>

typedef struct __attribute__((packed)) {
    char     magic[8];          /* "SWOSCP02" */
    uint16_t team_count;
    uint16_t reserved;
    uint32_t dir_ofs;
    uint32_t records_ofs;
    uint32_t tactics_ofs;
    uint32_t font_ofs;
    uint32_t font_size;
    uint32_t vm_code_ofs;
    uint32_t vm_code_size;
    uint32_t vm_data_ofs;
    uint32_t vm_data_size;
} SwosCoprocPackHdr;

/* Initialize SD/FAT + locate SWOSCP.DAT (standalone or inside UZESWOS.UZE UZFILES1)
 * and load team directory + 12 tactics into 128 KiB SPI RAM. */
uint8_t swos_sd_init(void);
uint8_t swos_sd_ready(void);
const SwosCoprocPackHdr *swos_sd_hdr(void);

/* Read arbitrary bytes from SWOSCP.DAT into AVR RAM (pre-match / boot only). */
uint8_t swos_sd_read_pack(uint32_t rel_ofs, uint8_t *dst, uint16_t len);

/* Read selected team's short display name (up to 16 chars + NUL). */
void swos_team_get_name(uint8_t team_slot, char *dst, uint8_t max_bytes);

#endif /* SWOS_SD_H */
