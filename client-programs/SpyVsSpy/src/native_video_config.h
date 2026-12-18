#pragma once
#define VIDEO_MODE 0
#if SPY_SPI_VIDEO
#define VIDEO_MODE_PATH videoModeSpyStream
#else
#define VIDEO_MODE_PATH videoModeSpy256
#endif
#define INTRO_LOGO 0
#define SOUND_MIXER MIXER_TYPE_NULL
#define NO_CHANNELS 1
#define ENABLE_MIXER 0
#define UART 0
#define NO_EEPROM_FORMAT 1
#define SNES_MOUSE 0
#define CONTROLLERS_VSYNC_READ 1
#define NO_FADER 1
