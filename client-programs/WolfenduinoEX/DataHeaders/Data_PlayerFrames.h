#ifndef DATA_PLAYER_FRAMES_H_
#define DATA_PLAYER_FRAMES_H_

#include "SpriteFrame.h"

/* Temporary multiplayer player frames.  These match the packed player
 * sprite sheet currently sourced from Data_Guard.h by make_wolfpak.py.
 * Replace this table alongside the PAK player sprite resource when unique
 * player graphics are added.
 */
const SpriteFrame Data_playerSprite_frames[] PROGMEM = {
	{ 0, 9, 23, 12 },
	{ 207, 11, 24, 11 },
	{ 471, 9, 23, 12 },
	{ 678, 12, 23, 10 },
	{ 954, 12, 23, 10 },
	{ 1230, 12, 23, 11 },
	{ 1506, 17, 26, 12 },
	{ 1948, 19, 22, 13 },
	{ 2366, 19, 18, 13 },
	{ 2708, 24, 7, 8 },
	{ 2876, 12, 24, 10 },
	{ 3164, 11, 24, 10 },
	{ 3428, 13, 23, 10 },
	{ 3727, 11, 23, 12 },
	{ 3980, 11, 24, 12 },
	{ 4244, 13, 23, 11 },
};

#endif
