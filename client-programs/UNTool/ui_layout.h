#ifndef UNTOOL_UI_LAYOUT_H
#define UNTOOL_UI_LAYOUT_H
/* Extra character columns reserved at the left for TV overscan. */
#ifndef UI_TEXT_SHIFT
#define UI_TEXT_SHIFT 3
#endif
#if UI_TEXT_SHIFT < 0 || UI_TEXT_SHIFT > 6
#error UI_TEXT_SHIFT must be between 0 and 6
#endif
#define UI_ORIGIN_X (1+UI_TEXT_SHIFT)
#define UI_TEXT_WIDTH (SCREEN_TILES_H-2-UI_TEXT_SHIFT)
#define UI_PROGRESS_MODE_X (UI_TEXT_WIDTH-14)
#endif
