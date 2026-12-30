#ifndef FT_RENDER3D_H
#define FT_RENDER3D_H

#include <stdint.h>
#include "../TennisTypes.h"

typedef enum {
    FT_CAM_DYNAMIC   = 0,
    FT_CAM_BROADCAST = 1,
    FT_CAM_CLOSE     = 2,
    FT_CAM_ORBIT     = 3
} FtCameraMode;

typedef struct {
    int16_t x_cm;
    int16_t y_cm;
    int16_t z_cm;
    uint8_t valid;
} FtTrailPt;

typedef struct {
    const TennisPlayer    *players;     /* players[2] */
    const TennisBall      *ball;
    const TennisPlayState *play;
    uint8_t  surface;                   /* 0=Cement, 1=Grass, 2=Clay */
    uint8_t  cam_mode;                  /* FtCameraMode */
    uint8_t  flip_view;                 /* 0=behind P1, 1=behind P2 (online seat 1) */
    uint8_t  cheer_timer;               /* >0 animates stadium crowd wave */
    uint8_t  bounce_timer;              /* >0 draws expanding court bounce ring */
    int16_t  bounce_x_cm;
    int16_t  bounce_z_cm;
    uint16_t frame_num;
    FtTrailPt trail[3];
} FtRenderScene;

void    ft_render3d_reset_cam(void);
uint8_t ft_render3d_frame(const FtRenderScene *sc, uint32_t dst_fb_base);

#endif /* FT_RENDER3D_H */
