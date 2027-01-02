#ifndef NHL_DRAW_REQUESTS_H
#define NHL_DRAW_REQUESTS_H
#include <stdint.h>
typedef struct {
    uint16_t horizontal, penalty_shot, flags, bench, camera_x, camera_y;
    uint16_t play_mode, pregame_pause, shootout, intermission, period, hattrick;
    uint16_t vcount[2], mark[2], puck_height, shadow_height;
    uint16_t faceoff[3], controller[5], marker[7];
    uint16_t x[17], y[17], frame[16], position[17], jersey[17];
    uint8_t order[16];
} nhl_draw_view;
typedef struct {
    uint16_t bench_base[4], arrow_delta[16], marker_frame[7];
    uint8_t button_char[7];
} nhl_draw_tables;
/* Ordered frame IDs before crowd/hat drawing. Returns 0 for unsupported views
   or exhausted capacity. It neither changes gameplay nor runs its RNG. */
int nhl_draw_requests(const nhl_draw_view *v,const nhl_draw_tables *t,
                      uint16_t *frames,unsigned capacity,unsigned *count);
#endif
