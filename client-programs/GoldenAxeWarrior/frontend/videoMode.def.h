/* Front-end-only extension of stock Mode 3: fixed artwork overlay and fine
 * vertical scrolling for the story's text section. Gameplay uses stock Mode 3. */
#include "videoMode3/videoMode3.def.h"
#undef VMODE_ASM_SOURCE
#define VMODE_ASM_SOURCE "default/.build/frontend_video_core.s"
