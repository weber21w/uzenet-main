#ifndef FREETENNIS_CONFIG_H
#define FREETENNIS_CONFIG_H

/* One configuration header is force-included into every C and assembler
 * translation unit by the Makefile.  This prevents the game and kernel from
 * silently being built with different Mode 3 / mixer memory settings. */
#define FT_BUILD_PASS 14

#define VIDEO_MODE 3
#define INTRO_LOGO 0
#define NO_EEPROM_FORMAT 1

#define SCROLLING 0
#define SPRITES_AUTO_PROCESS 1
#define SPRITES_VSYNC_PROCESS 1
#define RAM_TILES_COUNT 34
#define MAX_SPRITES 14

/* MIXER_TYPE_INLINE is 1 in kernel/defines.h.  Use the numeric value here so
 * this header is valid even though it is force-included before defines.h. */
#define SOUND_MIXER 1
#define SOUND_CHANNEL_5_ENABLE 0

#endif
