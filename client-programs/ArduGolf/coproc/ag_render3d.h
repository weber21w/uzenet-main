/*
 * ag_render3d.h - 160x88 16-Color 4bpp Painter-Sorted 3D Renderer for ArduGolf.
 */
#ifndef AG_RENDER3D_H
#define AG_RENDER3D_H

#include <stdint.h>
#include "ag_config.h"

typedef struct {
    int16_t x, y, z;
    uint8_t flags; /* bit 0 = wall bounce diamond */
} AgGuidePoint;

typedef struct {
    int16_t cam_x, cam_y, cam_z;
    uint16_t yaw;
    int16_t pitch;
    int16_t ball_x, ball_y, ball_z;
    int16_t flag_x, flag_y, flag_z;
    uint8_t ball_in_hole;
    uint8_t course_id;      /* 0 = Classic Sunny, 1+ = Serene Golden Twilight */
    uint8_t frame_num;
    uint8_t hole_celebrate; /* >0 frames since ball sank for confetti burst */
    uint8_t num_verts;
    uint8_t num_faces;
    uint8_t pat_faces[5];
    const int8_t  *vy;      /* num_verts */
    const int8_t  *vxz;     /* num_verts * 2 */
    const uint8_t *faces;   /* optional SRAM faces; if NULL, reads from SPIRAM_HOLE_BASE + faces_spi_off */
    const uint8_t *face_cols; /* optional precomputed face colors (bit 7 = cup/pat 0); NULL computes per-frame */
    uint16_t faces_spi_off;
    const AgGuidePoint *guide_pts;
    uint8_t guide_count;
} AgRenderScene;

/* Precompute static directional-lit face colors once per hole load (bit 7 = pat 0 cup). */
void ag_render3d_precompute_colors(uint8_t num_verts, uint8_t num_faces,
                                   const uint8_t pat_faces[5],
                                   const int8_t *vy, const int8_t *vxz,
                                   const uint8_t *faces, uint8_t *out_cols);

/* Render the complete 160x88 16-color 4bpp 3D scene on the ESP8266 coprocessor
 * and stream stateless RLE scanlines into dst_fb_base. Returns 1 on success. */
uint8_t ag_render3d_frame(const AgRenderScene *sc, uint32_t dst_fb_base);

#endif
