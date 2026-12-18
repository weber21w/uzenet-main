#ifndef UZENET_BOOT_HANDOFF_H
#define UZENET_BOOT_HANDOFF_H

#include <stdint.h>
#include <string.h>

#define UZ_BOOT_HANDOFF_SIZE       32u
#define UZ_BOOT_HANDOFF_VERSION     1u
#define UZ_BOOT_HANDOFF_AUTO_RETURN 0x01u
#define UZ_BOOT_HANDOFF_TARGET_LEN 11u
#define UZ_BOOT_HANDOFF_CHECKSUM_AT 24u

#define UZ_BOOT_REASON_MANUAL       0u
#define UZ_BOOT_REASON_NO_ESP       1u
#define UZ_BOOT_REASON_NO_WIFI      2u
#define UZ_BOOT_REASON_NO_LINK      3u /* Wi-Fi works; no saved UzeNet link */

/* Where a ROM leaves the record for UN_TOOL: SPI RAM bank 1, just above
 * UN_TOOL's stack-guard records (0xD100-0xD17B) and below its serial
 * capture state (0xD200). SPI RAM keeps it across the bootloader's load;
 * the checksum rejects power-on contents. UN_TOOL offers "Back to" the
 * 8.3 file named in the record and clears it when it loads that file. */
#define UZ_BOOT_HANDOFF_BANK        1u
#define UZ_BOOT_HANDOFF_ADDR        0xD1C0u

static __attribute__((unused)) uint16_t uz_boot_handoff_checksum(const uint8_t *bytes)
{
    uint16_t value = 0x6d35u;
    for(uint8_t i = 0u; i < UZ_BOOT_HANDOFF_CHECKSUM_AT; ++i)
        value = (uint16_t)((value << 5) | (value >> 11)) ^ bytes[i];
    return value;
}

static __attribute__((unused)) void uz_boot_handoff_build(uint8_t *bytes, uint8_t reason,
                                  const uint8_t target[UZ_BOOT_HANDOFF_TARGET_LEN])
{
    memset(bytes, 0, UZ_BOOT_HANDOFF_SIZE);
    bytes[0] = 'U'; bytes[1] = 'Z'; bytes[2] = 'B'; bytes[3] = 'O';
    bytes[4] = 'O'; bytes[5] = 'T'; bytes[6] = '1'; bytes[7] = 0u;
    bytes[8] = UZ_BOOT_HANDOFF_VERSION;
    bytes[9] = UZ_BOOT_HANDOFF_AUTO_RETURN;
    bytes[10] = reason;
    memcpy(bytes + 12u, target, UZ_BOOT_HANDOFF_TARGET_LEN);
    const uint16_t sum = uz_boot_handoff_checksum(bytes);
    bytes[UZ_BOOT_HANDOFF_CHECKSUM_AT] = (uint8_t)sum;
    bytes[UZ_BOOT_HANDOFF_CHECKSUM_AT + 1u] = (uint8_t)(sum >> 8);
}

static __attribute__((unused)) uint8_t uz_boot_handoff_valid(const uint8_t *bytes)
{
    if(bytes[0] != 'U' || bytes[1] != 'Z' || bytes[2] != 'B' ||
       bytes[3] != 'O' || bytes[4] != 'O' || bytes[5] != 'T' ||
       bytes[6] != '1' || bytes[7] != 0u ||
       bytes[8] != UZ_BOOT_HANDOFF_VERSION ||
       !(bytes[9] & UZ_BOOT_HANDOFF_AUTO_RETURN))
        return 0u;
    const uint16_t stored = (uint16_t)bytes[UZ_BOOT_HANDOFF_CHECKSUM_AT] |
                            ((uint16_t)bytes[UZ_BOOT_HANDOFF_CHECKSUM_AT + 1u] << 8);
    return stored == uz_boot_handoff_checksum(bytes);
}

#endif
