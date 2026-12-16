#pragma once
#include <stdint.h>
#include <stddef.h>
typedef struct {uint8_t left,right,top,bottom;} MmOverlayClip;
/* The compositor's clips are rebuilt after admission. During a staged world
   edit, their union with the HUD and16 unused stock-sprite bytes is borrowed
   for verified SPI copying. The eight retained6-byte actors stay untouched.
   Restore the published HUD before clearing busy, including stalls/failures. */
typedef union {
    struct {uint8_t unused_sprites[16];MmOverlayClip clips[8];uint8_t hud[32];} display;
    uint8_t stage[80];
} MmOverlayWork;
extern MmOverlayWork mm_overlay_work;
extern uint8_t mm_overlay_dirty;
#define mm_hud_rows (mm_overlay_work.display.hud)
typedef char mm_overlay_work_size[sizeof(MmOverlayWork)==80?1:-1];
typedef char mm_overlay_hud_offset[offsetof(MmOverlayWork,display.hud)==48?1:-1];
