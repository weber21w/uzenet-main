#ifndef SFA2_SELECT_LAYOUT_H
#define SFA2_SELECT_LAYOUT_H
/* One pivot per retained fighter, shared by every original idle frame.
 * Derived from the complete idle loop's opaque extent, not the current crop.
 * Zero slots are the intentionally omitted roster identities.
 * Registry order: Ryu, Ken, Sagat, Charlie, Chun-Li, omitted, Guy, Dan,
 * Bison, Birdie, Akuma, Zangief, Dhalsim, Adon, omitted, Sakura, omitted x2.
 * With each descriptor's original draw_x and even-pixel alignment, these
 * pivots keep all opaque columns within x=100..159 across the whole loop.
 */
#define SFA2_SELECT_PREVIEW_ANCHOR_BYTES \
    145,145,142,138,140,0,144,145,134,135,145,127,131,138,0,140,0,0
#define SFA2_SELECT_PREVIEW_ANCHORS {SFA2_SELECT_PREVIEW_ANCHOR_BYTES}
#endif
