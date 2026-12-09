#ifndef UZENET_ROMS_PROTOCOL_H
#define UZENET_ROMS_PROTOCOL_H

#include <stddef.h>
#include <stdint.h>

/* Must match uzenet-room's TUNNEL_UPDATER. */
#define UZENET_ROMS_TUNNEL_ID          5u
#define UZENET_ROMS_PADDED_UZE_SIZE    61952u
#define UZENET_ROMS_UZE_HEADER_SIZE    512u
#define UZENET_ROMS_MAX_PROGRAM        61440u
#define UZENET_ROMS_DEPENDENCY_OFFSET  0x195u
#define UZENET_ROMS_MAX_TRANSFER       2147483647u
#define UZENET_ROMS_CHUNK_BYTES        64u
#define UZENET_ROMS_ID_BYTES           8u
#define UZENET_ROMS_FILENAME_MAX       12u
#define UZENET_ROMS_LABEL_MAX          32u
#define UZENET_ROMS_MAX_ENTRIES        512u

/* Compact binary query used by running ROMs. Payload is:
 * [CMD_CHECK][room_rom_id:8][local_build_le32]. */
#define UZENET_ROMS_CMD_CHECK       0x01u
#define UZENET_ROMS_CMD_CATALOG     0x02u
#define UZENET_ROMS_CMD_GET         0x03u
#define UZENET_ROMS_MAX_RATE        40000u
#define UZENET_ROMS_MIN_RATE        1000u
#define UZENET_ROMS_DEFAULT_RATE    6000u
#define UZENET_ROMS_GET_BYTES       25u
/* GET: opcode, id[8], build LE32, offset LE32, length LE32,
 * ROM payload bytes/sec LE32. Length must be 1..65536.
 * Rate zero selects DEFAULT_RATE. This is the same format at every speed. */
static inline void uzenet_roms_put32(uint8_t *p, uint32_t n){
    for(uint8_t i=0; i<4; ++i){ p[i]=(uint8_t)n; n>>=8; }
}
/* Caller supplies a 25-byte buffer and exactly eight ID bytes. A small client
 * can request one 64-byte window at rate 0; a downloader can grant 65536 bytes
 * at any supported rate. Returns encoded length, or zero for invalid input. */
static inline uint8_t uzenet_roms_encode_get(uint8_t *out, const char *id,
        uint32_t build, uint32_t offset, uint32_t window, uint32_t rate){
    if(!out || !id || !build || !window || window>65536UL ||
       (rate && (rate<UZENET_ROMS_MIN_RATE || rate>UZENET_ROMS_MAX_RATE))) return 0;
    out[0]=UZENET_ROMS_CMD_GET;
    for(uint8_t i=0; i<8; ++i) out[1+i]=(uint8_t)id[i];
    uzenet_roms_put32(out+9,build);
    uzenet_roms_put32(out+13,offset);
    uzenet_roms_put32(out+17,window);
    uzenet_roms_put32(out+21,rate);
    return UZENET_ROMS_GET_BYTES;
}

#define UZENET_ROMS_MSG_ENTRY       ((uint8_t)'E')
#define UZENET_ROMS_MSG_LIST_END    ((uint8_t)'L')
#define UZENET_ROMS_MSG_DATA        ((uint8_t)'D')
#define UZENET_ROMS_MSG_DONE        ((uint8_t)'Z')
#define UZENET_ROMS_MSG_STATUS      ((uint8_t)'S')
#define UZENET_ROMS_MSG_CHECK       ((uint8_t)'C')

#define UZENET_ROMS_STATUS_INFO     0u
#define UZENET_ROMS_STATUS_ERROR    1u
#define UZENET_ROMS_FLAG_RAW        0x04u
#define UZENET_ROMS_FLAG_PUBLIC     0x01u
#define UZENET_ROMS_FLAG_DEPENDENCY 0x02u

#define UZENET_ROMS_CHECK_MISSING      0u
#define UZENET_ROMS_CHECK_CURRENT      1u
#define UZENET_ROMS_CHECK_UPDATE       2u
#define UZENET_ROMS_CHECK_LOCAL_NEWER  3u

/* CHECK response: ['C'][status][latest_build_le32]. */
#define UZENET_ROMS_CHECK_RESPONSE_LEN 6u

/* V2 updater wire uses 32-bit transfer sizes and offsets so fixed-size UZE
 * dependencies (including UNTool's ~8.12 MiB image) remain one file. */
typedef struct {
    char id[UZENET_ROMS_ID_BYTES + 1u];
    uint32_t build;
    uint32_t crc32;
    uint32_t size; /* exact updater transfer size */
    uint8_t flags;
    char filename[UZENET_ROMS_FILENAME_MAX + 1u];
    char label[UZENET_ROMS_LABEL_MAX + 1u];
    char image[128]; /* stored_name in /var/lib/uzenet/roms */
} uzenet_rom_entry_t;

uint32_t uzenet_roms_crc32_begin(void);
uint32_t uzenet_roms_crc32_update(uint32_t state, const uint8_t *data, size_t len);
uint32_t uzenet_roms_crc32_end(uint32_t state);

int uzenet_roms_load_catalog(const char *database_path, const char *rom_dir,
                             uzenet_rom_entry_t *entries, size_t cap,
                             size_t *count, char *error, size_t error_cap);

/* Normal short UZE files transfer as deterministic 61,952-byte images. A UZE
 * declaring dependencyLen at header offset 0x195 must already contain the full
 * 60 KiB program slot followed by exactly that dependency and transfers at its
 * exact size. CRC covers the exact transfer representation. */
int uzenet_roms_inspect_image(const char *path, uint32_t *transfer_crc,
                              uint32_t *transfer_size,
                              char *error, size_t error_cap);
int uzenet_roms_validate_image(const char *path, uint32_t expected_crc,
                               uint32_t expected_size,
                               char *error, size_t error_cap);

#endif
