#ifndef CATACOMBS_DEFINES_H
#define CATACOMBS_DEFINES_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include <avr/pgmspace.h>
#include <uzebox.h>

#ifndef DISPLAY_WIDTH
#define DISPLAY_WIDTH 128
#endif
#ifndef DISPLAY_HEIGHT
#define DISPLAY_HEIGHT 64
#endif

#define TARGET_FRAMERATE 30

// Mode 23 repeats each logical row twice. During level generation only the
// upper 32 logical rows (64 physical scanlines) are needed.
#define DISPLAY_FIRST_RENDER_LINE 52U
#define DISPLAY_FULL_SCANLINES 128U
#define DISPLAY_ENTERING_SCANLINES 64U

#ifndef LINK_LOST_TIMEOUT_FRAMES
#define LINK_LOST_TIMEOUT_FRAMES 180
#endif
#if LINK_LOST_TIMEOUT_FRAMES > 255
#error LINK_LOST_TIMEOUT_FRAMES must fit in Game_linkLostFrames
#endif

#ifndef WITH_ATTRACT_DEMOS
#define WITH_ATTRACT_DEMOS 1
#endif



#ifndef ATTRACT_IDLE_FRAMES
#define ATTRACT_IDLE_FRAMES 900
#endif
#if ATTRACT_IDLE_FRAMES > 65535UL
#error ATTRACT_IDLE_FRAMES must fit in Menu.fizzleFade
#endif

#ifndef WITH_MINIMAP
#define WITH_MINIMAP 1
#endif


#ifndef WITH_UZENET
#define WITH_UZENET 0
#endif

#ifndef WITH_SPI_PVS
#define WITH_SPI_PVS 0
#endif

#ifndef WITH_SPI_VIDEO
#define WITH_SPI_VIDEO 0
#endif


#ifndef EXTERNAL_MUSIC
#define EXTERNAL_MUSIC 0
#endif


#ifndef SPISTORE_DETECT_MAX_PAGES
#define SPISTORE_DETECT_MAX_PAGES 16
#endif

#define INPUT_LEFT 1
#define INPUT_RIGHT 2
#define INPUT_UP 4
#define INPUT_DOWN 8
#define INPUT_A 16
#define INPUT_B 32
#define INPUT_STRAFE_LEFT 64
#define INPUT_STRAFE_RIGHT 128

#define COLOUR_WHITE 1
#define COLOUR_BLACK 0

#define FIXED_ANGLE_MAX 256

#define CAMERA_SCALE 1
#define CLIP_PLANE 32
#define CLIP_ANGLE 32
#define NEAR_PLANE_MULTIPLIER 130
#define NEAR_PLANE (DISPLAY_WIDTH * NEAR_PLANE_MULTIPLIER / 256)
#define HORIZON (DISPLAY_HEIGHT / 2)

#define CELL_SIZE 256
#define CELL_FROM_WORLD(v) ((uint8_t)((uint16_t)(v) >> 8))
#define CELL_FROM_WORLD_S8(v) ((int8_t)((int16_t)(v) >> 8))
#define WORLD_FROM_CELL(c) ((int16_t)((uint16_t)(c) << 8))
#define WORLD_CELL_CENTER(c) ((int16_t)(((uint16_t)(c) << 8) + (CELL_SIZE / 2)))

#ifndef PARTICLES_PER_SYSTEM
#define PARTICLES_PER_SYSTEM 6
#endif
#define BASE_SPRITE_SIZE 16
#define MAX_SPRITE_SIZE (DISPLAY_HEIGHT / 2)
#define MIN_TEXTURE_DISTANCE 4

#ifndef MAX_QUEUED_DRAWABLES
#define MAX_QUEUED_DRAWABLES 8
#endif

#ifndef RENDER_CELL_WINDOW_W
#define RENDER_CELL_WINDOW_W 14
#endif

#ifndef RENDER_CELL_WINDOW_H
#define RENDER_CELL_WINDOW_H 14
#endif

#define TURN_SPEED 3

#endif
