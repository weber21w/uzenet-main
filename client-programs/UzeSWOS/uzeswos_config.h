#ifndef UZESWOS_CONFIG_H
#define UZESWOS_CONFIG_H

/* Match simulation stays in compact half-source coordinates (336x440), while
 * Pass 4 renders at 3/8 of the original SWOS linear size.  Relative to match
 * coordinates that is a 3/4 display transform: 336x440 -> 252x330. */
#define SWOS_WORLD_W             336u
#define SWOS_WORLD_H             440u
#define SWOS_RENDER_WORLD_W      252u
#define SWOS_RENDER_WORLD_H      330u
#ifndef SWOS_VIEW_W
#define SWOS_VIEW_W               96u
#endif
#ifndef SWOS_VIEW_H
#define SWOS_VIEW_H               64u
#endif
#define SWOS_PITCH_COLS           42u
#define SWOS_PITCH_ROWS           55u
#define SWOS_METATILE_SIZE         6u
#define SWOS_PITCH_TILE_BYTES     18u
#define SWOS_PLAYER_COUNT         22u
#define SWOS_TEAM_SIZE            11u
#define SWOS_NO_OWNER           0xffu
#define SWOS_SIM_DIV               2u  /* 60 Hz video / 2 = 30 Hz match simulation */
#define UZESWOS_DEPENDENCY_OFFSET 61952UL /* 512-byte .uze header + padded 60 KiB ROM */
#ifndef SWOS_HALF_SECONDS
#define SWOS_HALF_SECONDS         180u  /* compressed 45-minute half: 3 real minutes */
#endif
#define SWOS_MAX_SUBSTITUTIONS      3u
/* Original SWOS pitch types: 0 frozen, 1 muddy, 2 wet, 3 soft,
 * 4 normal, 5 dry, 6 hard. Gameplay defaults to normal. */
#ifndef SWOS_PITCH_TYPE
#define SWOS_PITCH_TYPE              4u
#endif
#ifndef SWOS_KNOCKOUT_MATCH
#define SWOS_KNOCKOUT_MATCH           1u  /* tied 90-minute test matches use ET + shootout */
#endif
#ifndef SWOS_EXTRA_HALF_SECONDS
#define SWOS_EXTRA_HALF_SECONDS ((SWOS_HALF_SECONDS+2u)/3u) /* 15 game minutes */
#endif
#ifndef SWOS_ENABLE_PENALTIES
#define SWOS_ENABLE_PENALTIES          1u
#endif

/* Input bits used by the native AVR match core. */
#define SWIN_LEFT   0x0001u
#define SWIN_RIGHT  0x0002u
#define SWIN_UP     0x0004u
#define SWIN_DOWN   0x0008u
#define SWIN_A      0x0010u
#define SWIN_B      0x0020u
#define SWIN_X      0x0040u
#define SWIN_Y      0x0080u
#define SWIN_L      0x0100u
#define SWIN_R      0x0200u
#define SWIN_START  0x0400u
#define SWIN_SELECT 0x0800u

#endif
