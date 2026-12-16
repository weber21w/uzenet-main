#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PROGMEM
#define SHORTENED_AUDIO_GRAPHIC 1

typedef uint8_t u8;
typedef int8_t s8;
typedef uint16_t u16;
typedef int16_t s16;
typedef struct __attribute__((packed)) { s16 x, y, z; } dvec3;
typedef struct __attribute__((packed)) { u8 x, y, z; } uvec3;
typedef struct __attribute__((packed)) { s8 x, y, z; } vec3;

typedef struct __attribute__((packed)) {
    uvec3 size;
    vec3 pos;
    u8 yaw;
    s8 pitch;
} phys_box;

typedef struct __attribute__((packed)) {
    u8 num_verts;
    u8 pat_faces[5];
    u8 num_faces;
    u8 num_boxes;
    dvec3 ball_pos;
    dvec3 flag_pos;
    u8 par;
} level_info_ext;

typedef struct {
    const s8 *verts;
    const u8 *faces;
    const phys_box *boxes;
    level_info_ext ext;
} level_info;

#include "ArduGolf_course_source.inc"

#define MAX_VERTS 100u
#define MAX_FACES 100u
#define MAX_BOXES 32u
#define PACK_HEADER_SIZE 32u
#define COURSE_HEADER_SIZE 256u
#define HOLE_SLOT_SIZE 1024u
#define HOLE_COUNT 18u
#define COURSE_OFFSET PACK_HEADER_SIZE
#define PACK_TOTAL_SIZE (PACK_HEADER_SIZE + COURSE_HEADER_SIZE + HOLE_COUNT * HOLE_SLOT_SIZE)

struct __attribute__((packed)) fx_level_info_wire {
    s8 vy[MAX_VERTS];
    u8 vdist_start[8u * 2u];
    s8 vxz[MAX_VERTS * 2u];
    u8 fdist_start[4u * 2u];
    u8 faces[MAX_FACES * 3u];
    phys_box boxes[MAX_BOXES];
    level_info_ext ext;
};

_Static_assert(sizeof(phys_box) == 8u, "phys_box wire size");
_Static_assert(sizeof(level_info_ext) == 21u, "level_info_ext wire size");
_Static_assert(sizeof(struct fx_level_info_wire) == 901u, "hole wire size");
_Static_assert(sizeof(struct fx_level_info_wire) <= HOLE_SLOT_SIZE, "hole slot overflow");

static void put16(u8 *p, u16 v) {
    p[0] = (u8)v;
    p[1] = (u8)(v >> 8);
}

static u16 crc16_ccitt(const u8 *p, size_t n) {
    u16 crc = 0xffffu;
    while (n--) {
        crc ^= (u16)(*p++) << 8;
        for (u8 i = 0; i < 8u; ++i)
            if (crc & 0x8000u)
                crc = (u16)((u16)(crc << 1) ^ (u16)0x1021u);
            else
                crc = (u16)(crc << 1);
    }
    return crc;
}

static int build_pack(const char *out_path) {
    u8 *pack = calloc(1u, PACK_TOTAL_SIZE);
    if (!pack) {
        fprintf(stderr, "allocation failed\n");
        return 1;
    }

    memcpy(pack, "AGPK", 4u);
    pack[4] = 2u;                    /* format version */
    pack[5] = 1u;                    /* course count */
    put16(pack + 6, PACK_HEADER_SIZE);
    put16(pack + 8, (u16)PACK_TOTAL_SIZE);
    put16(pack + 12, COURSE_OFFSET); /* course directory entry 0 */

    u8 *course = pack + COURSE_OFFSET;
    course[0] = HOLE_COUNT;
    memcpy(course + 20, "ArduGolf Classic", 16u);
    memcpy(course + 52, "tiberiusbrown", 14u);
    {
        static const char desc[] =
            "Original 18-hole ArduGolf course. Geometry is streamed from SPI RAM.";
        memcpy(course + 84, desc, sizeof(desc));
    }

    size_t raw_geometry = 0u;
    size_t streamed_geometry = 0u;
    for (u8 h = 0; h < HOLE_COUNT; ++h) {
        const level_info *src = &LEVELS_DEFAULT[h];
        const level_info_ext *ext = &src->ext;
        if (ext->num_verts > MAX_VERTS || ext->num_faces > MAX_FACES ||
            ext->num_boxes > MAX_BOXES) {
            fprintf(stderr, "hole %u exceeds fixed limits\n", h + 1u);
            free(pack);
            return 1;
        }

        course[1u + h] = ext->par;
        struct fx_level_info_wire *dst =
            (struct fx_level_info_wire *)(course + COURSE_HEADER_SIZE +
                                          (size_t)h * HOLE_SLOT_SIZE);
        const s8 *v = src->verts;
        for (u8 i = 0; i < ext->num_verts; ++i) {
            dst->vxz[i * 2u + 0u] = *v++;
            dst->vy[i] = *v++;
            dst->vxz[i * 2u + 1u] = *v++;
        }
        memcpy(dst->faces, src->faces, (size_t)ext->num_faces * 3u);
        memcpy(dst->boxes, src->boxes, (size_t)ext->num_boxes * sizeof(phys_box));
        memcpy(&dst->ext, ext, sizeof(*ext));

        raw_geometry += (size_t)ext->num_verts * 3u +
                        (size_t)ext->num_faces * 3u +
                        (size_t)ext->num_boxes * sizeof(phys_box) +
                        sizeof(*ext);
        streamed_geometry += (size_t)ext->num_verts * 3u +
                             (size_t)ext->num_faces * 3u +
                             (size_t)ext->num_boxes * sizeof(phys_box) +
                             sizeof(*ext);
    }

    put16(pack + 10, crc16_ccitt(pack, PACK_TOTAL_SIZE));

    FILE *f = fopen(out_path, "wb");
    if (!f) {
        perror(out_path);
        free(pack);
        return 1;
    }
    if (fwrite(pack, 1u, PACK_TOTAL_SIZE, f) != PACK_TOTAL_SIZE) {
        fprintf(stderr, "short write: %s\n", out_path);
        fclose(f);
        free(pack);
        return 1;
    }
    fclose(f);

    printf("Wrote %u-byte ArduGolf SPI course pack\n", (unsigned)PACK_TOTAL_SIZE);
    printf("Course geometry payload: %u bytes across %u holes\n",
           (unsigned)raw_geometry, HOLE_COUNT);
    printf("Maximum current-size courses in immutable bank 0: %u\n",
           (unsigned)((65536u - PACK_HEADER_SIZE) /
                      (COURSE_HEADER_SIZE + HOLE_COUNT * HOLE_SLOT_SIZE)));
    printf("SPI RAM bank 1 is reserved for the active-hole sequential cache\n");
    printf("CRC16-CCITT: 0x%02X%02X\n", pack[11], pack[10]);
    (void)streamed_geometry;
    free(pack);
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s OUTPUT.dat\n", argv[0]);
        return 2;
    }
    return build_pack(argv[1]);
}
