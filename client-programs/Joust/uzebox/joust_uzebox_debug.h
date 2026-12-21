#ifndef JOUST_UZEBOX_DEBUG_H
#define JOUST_UZEBOX_DEBUG_H

#include "joust_uzebox_backend.h"

#include <stddef.h>
#include <stdio.h>

#define JOUST_UZEBOX_DEBUG_RGB_SIZE (JOUST_UZEBOX_SCREEN_WIDTH_PIXELS * JOUST_UZEBOX_SCREEN_HEIGHT_PIXELS * 3u)

void JoustUzebox_DebugDumpAscii(const JoustUzeboxFrame *frame, FILE *out);
void JoustUzebox_DebugRenderRgb(const JoustUzeboxFrame *frame, u8 *rgb, size_t rgb_size);
int JoustUzebox_DebugWriteAscii(const JoustUzeboxFrame *frame, const char *path);
int JoustUzebox_DebugWritePpm(const JoustUzeboxFrame *frame, const char *path);

#endif
