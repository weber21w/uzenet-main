#ifndef AG_RASTER_H
#define AG_RASTER_H
#include <stdint.h>

/* Byte layout consumed by ArduGolfRaster.S. No persistent working storage. */
typedef struct __attribute__((packed)) {
    int16_t dx, dy0, dy1, e0, e1, y0, y1;
    uint8_t x, end;
    int8_t sy0, sy1;
    uint8_t even, odd;
} ag_raster_run;
_Static_assert(sizeof(ag_raster_run) == 20, "AVR raster ABI changed");
void ag_draw_columns(const ag_raster_run *run);
#endif
