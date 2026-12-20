#pragma once
#define VIDEO_MODE 0
#define VIDEO_MODE_PATH videoModeSpyRam13
#define INTRO_LOGO 0
#define SOUND_MIXER MIXER_TYPE_NULL
#define NO_CHANNELS 1
#define ENABLE_MIXER 0
/* SDK null-mixer loops have the same sync-edge and total cycle counts. */
#define NULL_MIXER_COMPACT_WAIT 1
#define UART 0
#define NO_EEPROM_FORMAT 1
#define SNES_MOUSE 0
#define CONTROLLERS_VSYNC_READ 0
#define NO_FADER 1
/* Four bottom padding lines are black without running the pixel pipeline. */
#define SPY_ACTIVE_LINES 192
