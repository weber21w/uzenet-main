/*
 * Lichess.h
 *
 *  Created on: 10.7.2011
 *      Author: martin
 */

#ifndef LICHESS_UZEBOX_H
#define LICHESS_UZEBOX_H

// piece names
#define PIECE_TYPE_NONE (0)
#define PIECE_TYPE_PAWN (1)
#define PIECE_TYPE_ROOK (2)
#define PIECE_TYPE_KNIGHT (3)
#define PIECE_TYPE_BISHOP (4)
#define PIECE_TYPE_QUEEN (5)
#define PIECE_TYPE_KING (6)

#define PIECE_COLOR_WHITE (0)
#define PIECE_COLOR_BLACK (1)
#define SQUARE_COLOR_WHITE (0)
#define SQUARE_COLOR_BLACK (1)

// Tile maps generated alongside the original flat artwork.
#include "piece_maps.inc"

// blinking piece map
const char blink_piece_map[11] PROGMEM = {3, 3, 173, 173, 173, 173, 173, 173, 173, 173, 173};

// screen layout
#define BOARD_OFFSET_X (3)
#define BOARD_OFFSET_Y (2)
#define BOARD_SQUARE_SIZE_X (3)
#define BOARD_SQUARE_SIZE_Y (3)
#define BOARD_PROMOTION_X (8)
#define BOARD_PROMOTION_Y (12)

// sounds (sound events)
#define SOUND_FX_OFFSET (31)
#define SOUND_MOVE_CURSOR (0 + SOUND_FX_OFFSET)
#define SOUND_CANT_MOVE_CURSOR (1 + SOUND_FX_OFFSET)
#define SOUND_SELECT (2 + SOUND_FX_OFFSET)
#define SOUND_MOVE_ERROR (3 + SOUND_FX_OFFSET)
#define SOUND_CAPTURE (5 + SOUND_FX_OFFSET)
#define SOUND_PROMOTION (6 + SOUND_FX_OFFSET)
#define SOUND_CHECK (7 + SOUND_FX_OFFSET)
#define SOUND_MATE (8 + SOUND_FX_OFFSET)
#define SOUND_DRAW (9 + SOUND_FX_OFFSET)
#define SOUND_REMOTE_MOVE (4 + SOUND_FX_OFFSET)

// settings
#define SETTINGS_SOUND (1<<0)
#define SETTINGS_MUSIC (1<<1)
#define SETTINGS_RATED (1<<2)

// fonts
#define MENU_FONT_START (108)
#define GAME_TEXT_A (201)
#define GAME_TEXT_LEFT (227)
#define GAME_FONT_0 (174)
#define GAME_FONT_A (GAME_FONT_0 + 10)
#define GAME_FONT_QUEEN (GAME_FONT_A + 8)
#define GAME_FONT_KNIGHT (GAME_FONT_QUEEN + 1)
#define GAME_FONT_ROOK (GAME_FONT_QUEEN + 2)
#define GAME_FONT_BISHOP (GAME_FONT_QUEEN + 3)
#define GAME_FONT_CHECK (GAME_FONT_QUEEN + 4)
#define GAME_FONT_HALF (GAME_FONT_QUEEN + 5)
#define GAME_FONT_DASH 197
#define GAME_FONT_COLON 200
#define GAME_FONT_D (GAME_FONT_A + 3)
#define GAME_FONT_E (GAME_FONT_A + 4)
#define GAME_FONT_M (198)
#define GAME_FONT_O (GAME_FONT_M + 1)


// eeprom constants
#define EEPR_BLOCK_ID (129)
#define EEPR_COLOR_POS (0)
#define EEPR_SETTINGS_POS (1)
#define EEPR_TIME_POS (2)
#define EEPR_SIGNATURE_POS (3)
#define EEPR_LEGACY_SIGNATURE (0xC4)
#define EEPR_OPTIONS_SIGNATURE (0xC5)
#define EEPR_SIGNATURE (0xC6)
#define EEPR_OPPONENT_POS 4
#define EEPR_LEVEL_POS 5
#define EEPR_MINUTES_POS 6
#define EEPR_INCREMENT_POS 7
#define EEPR_NAME_LEN_POS 8
#define EEPR_NAME_POS 9

// names for yes/no menu choices
const char yesno[2][4] PROGMEM = {
	"No",
	"Yes"
};

#endif
