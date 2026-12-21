/* Keep VIDEO_MODE=13 and the shared mode's timing/geometry contract, while
 * selecting KittyBros' local clipped compositor and corrected scanout helpers. */
#ifndef KITTY_MODE13_CONFIG_H
#define KITTY_MODE13_CONFIG_H
#include <defines.h>
#undef VMODE_ASM_SOURCE
#undef VMODE_C_SOURCE
#undef VMODE_C_PROTOTYPES
#define VMODE_ASM_SOURCE "kitty_mode13/core.s"
#define VMODE_C_SOURCE "kitty_mode13/video.c"
#define VMODE_C_PROTOTYPES "kitty_mode13/video.h"
#endif
