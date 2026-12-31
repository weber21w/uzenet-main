#ifndef NHL94_PAYLOAD_H
#define NHL94_PAYLOAD_H
#include <stdint.h>

/* Byte offsets in the single padded .uze; do not deploy a second SD data file.
 * Read fields explicitly as little endian. Do not cast a disk buffer to a
 * native struct: AVR/host alignment and integer sizes may differ. */
#define NHL94_UZE_DEPENDENCY_OFFSET 61952UL
#define NHL94_PAYLOAD_HEADER_BYTES 512UL
#define NHL94_UZE_ROM_OFFSET 62464UL
#define NHL94_ROM_BYTES 1048576UL
#define NHL94_PAYLOAD_MAGIC "NH94DATA"
#define NHL94_PAYLOAD_VERSION 1u

/* Header: magic[8], version:u16, header_bytes:u16, rom_bytes:u32,
 * rom_offset_within_payload:u32, rom_crc32:u32, map_mode:u8, reserved:u8,
 * reset_vector:u16, rom_sha256[32], zero fill through byte 511. */
static inline uint16_t nhl94_read_le16(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}
static inline uint32_t nhl94_read_le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
/* Only call after checking addr <= 0xFFFFFF, addr low word >= 0x8000,
 * and bank != 0x7E/0x7F. This is the ROM upper window, not a SNES bus. */
static inline uint32_t nhl94_lorom_upper_offset(uint32_t addr) {
    return ((((addr >> 16) & 0x7FUL) << 15) | (addr & 0x7FFFUL)) & 0xFFFFFUL;
}
#endif
