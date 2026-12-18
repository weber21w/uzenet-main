#ifndef _FIREFIGHTER_H
#define _FIREFIGHTER_H

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <uzebox.h>

#include "data/shapes.h"	//shape ids, generated to match the object tiles

/* The room: 20x11 objects, each 2x2 tiles(12x16 pixels), filling all 40 columns */
#define LEVEL_W		20
#define LEVEL_H		11
#define LEVEL_SPAN	(LEVEL_W*LEVEL_H)
#define LEVEL_TOP	2	//first tile row of the room

#define HUD_ROW		1	//level, score, bonus, lost
#define INFO_ROW	24	//workers, messages, ax
#define MSG_ROW		INFO_ROW
#define MSG_X		12	//messages are centered in columns MSG_X..MSG_X+MSG_W-1
#define MSG_W		25

/* The screen is 26 tile rows(see KERNEL_OPTIONS in the Makefile): the 16 lines
	 not drawn give the game more CPU time each frame */

#define TICK_FRAMES	6	//frames between game steps: raise to slow the whole game down

#define EXIT_CNT	3	//level exit countdown(when pushing into door/exit after all workers rescued/perished)
#define MAX_DEATHS	3
#define CIVILIAN_GRACE_PERIOD	32

#define SCORE_AX_COLLECT		15
#define SCORE_CRATE_BREAK_DEDUCTION	1
#define SCORE_PIPE_BREAK_DEDUCTION	5
#define SCORE_CIVILIAN_RESCUE		100
#define SCORE_NO_FIRE_BONUS		1000

/* flammable() results that are not shapes */
#define FIRE_INFLAM	0xFF	//does not burn
#define FIRE_XLG	0xFE	//explodes

/* Reasons that civilian count goes down */
#define CIVILIAN_SAVED	0
#define CIVILIAN_DIED	1

#define CHAR_ZERO	16	//font tile of '0'

#define min(a, b)	((a) < (b) ? (a):(b))
#define max(a, b)	((a) > (b) ? (a):(b))

#define PAD_FIRE	(BTN_A|BTN_B|BTN_X|BTN_Y)
#define PAD_DIRS	(BTN_UP|BTN_DOWN|BTN_LEFT|BTN_RIGHT)

/* High scores: fits exactly in the 30 bytes of a kernel EEPROM block */
#define EEPROM_ID	0x4646
#define NUM_SCORES	5
typedef struct{
	u8 name[3];
	u8 score[3];//little endian, 24 bit
}HighScore;

/* Sound patches(see data/patches.inc) */
#define SFX_PUSH	0
#define SFX_CHOP	1
#define SFX_VALVE	2
#define SFX_AX		3
#define SFX_RESCUE	4
#define SFX_DIE		5
#define SFX_PIPE	6
#define SFX_STEP	7
#define SFX_TALLY	8
#define SFX_MENU	9
#define SFX_EXPLODE	10
#define SFX_SPRAY	11
#define SFX_CRACKLE	12	//4 of them: snap, pop, thud, roar
#define SFX_HUSH	16	//silences the noise channel
#define SFX_BOOM	17	//low end of the explosion

#endif //_FIREFIGHTER_H
