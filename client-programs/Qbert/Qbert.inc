#ifndef QBERT_INC
#define QBERT_INC

/*
 * Qbert.inc
 *
 * Level data and Pico-8 sprite/sfx/music identifiers used by Qbert.c.
 * The sprite IDs intentionally match the source Pico-8 cartridge. The actual
 * Uzebox 8x8 bitmap art is still a platform/video-mode task: build a tile table
 * with matching indices, or remap these IDs in the platform sprite hook.
 */

#if defined(__AVR__)
#include <avr/pgmspace.h>
#else
#ifndef PROGMEM
#define PROGMEM
#endif
#ifndef pgm_read_byte
#define pgm_read_byte(p) (*(const u8 *)(p))
#endif
#ifndef pgm_read_word
#define pgm_read_word(p) (*(const u16 *)(p))
#endif
#ifndef memcpy_P
#define memcpy_P(dst, src, n) memcpy((dst), (src), (n))
#endif
#endif

enum {
	QBERT_SPR_TILE_NORMAL = 128,
	QBERT_SPR_TILE_UGG_TARGET = 130,
	QBERT_SPR_TILE_WRONGWAY_TARGET = 132,
	QBERT_SPR_THING_TARGET_A = 134,
	QBERT_SPR_THING_TARGET_B = 135,
	QBERT_SPR_LIFE = 137,
	QBERT_SPR_SCORE_TILE = 139,
	QBERT_SPR_SWEAR_A = 140,
	QBERT_SPR_SWEAR_B = 156,
	QBERT_SPR_TILE_TRANSITION = 160,
	QBERT_SPR_DISC = 168,
	QBERT_SPR_LOGO = 192,
	QBERT_SPR_MODE_CLASSIC = 201,
	QBERT_SPR_MODE_ADVENTURE = 204,
	QBERT_SPR_LEVEL_INTRO = 224
};

enum {
	QBERT_SFX_DING1 = 0,
	QBERT_SFX_JUMP = 1,
	QBERT_SFX_JUMP2 = 2,
	QBERT_SFX_DISCRIDE = 3,
	QBERT_SFX_DISCEXPLODE = 6,
	QBERT_SFX_BONUSLIFE = 7,
	QBERT_SFX_KILLGREEN = 8,
	QBERT_SFX_FALLENTODEATH = 10,
	QBERT_SFX_TIMER = 11
};

enum {
	QBERT_MUSIC_TITLES = 40,
	QBERT_MUSIC_LEVELCOMPLETE = 24,
	QBERT_MUSIC_LEVELINTRO = 25,
	QBERT_MUSIC_SWEAR = 63,
	QBERT_MUSIC_GAMEOVER = 56
};

typedef struct QbertLevelDiscDef {
	s8 tilex;
	s8 tiley;
	s8 height;
	s8 desttilex;
	s8 desttiley;
	s8 destheight;
} QbertLevelDiscDef;

typedef struct QbertDropinDef {
	s8 tilex;
	s8 tiley;
} QbertDropinDef;

typedef struct QbertStartupEnemyDef {
	u8 type;
	s8 tilex;
	s8 tiley;
} QbertStartupEnemyDef;

typedef struct QbertLevelDef {
	const char *name;
	/* Packed flash heights: even columns use the high nibble; zero is void. */
	const u8 (*heights)[QBERT_ARENA_W / 2];
	const char *enemies;
	s8 startx;
	s8 starty;
	u8 dropin_count;
	u8 disc_count;
	u8 startup_count;
	QbertDropinDef dropins[3];
	QbertLevelDiscDef discs[4];
	QbertStartupEnemyDef startup[2];
} QbertLevelDef;

static const char qbert_empty_str[] PROGMEM = "";
static const char qbert_level_intro_name[] PROGMEM = "";
static const u8 qbert_level_intro_heights[QBERT_ARENA_H][QBERT_ARENA_W / 2] PROGMEM = {
	{ 0x76, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 76 */
	{ 0x65, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 65 */
};
static const char qbert_level_arcade_name[] PROGMEM = "";
static const u8 qbert_level_arcade_heights[QBERT_ARENA_H][QBERT_ARENA_W / 2] PROGMEM = {
	{ 0x76, 0x54, 0x32, 0x10, 0x00, 0x00, 0x00, 0x00 }, /* 7654321 */
	{ 0x65, 0x43, 0x21, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 654321 */
	{ 0x54, 0x32, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 54321 */
	{ 0x43, 0x21, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 4321 */
	{ 0x32, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 321 */
	{ 0x21, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 21 */
	{ 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 1 */
};
static const char qbert_level_hollow_name[] PROGMEM = "cubed avocado";
static const u8 qbert_level_hollow_heights[QBERT_ARENA_H][QBERT_ARENA_W / 2] PROGMEM = {
	{ 0x76, 0x54, 0x32, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 765432 */
	{ 0x65, 0x43, 0x21, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 654321 */
	{ 0x54, 0x02, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 54021 */
	{ 0x43, 0x21, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 4321 */
	{ 0x32, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 321 */
	{ 0x21, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 21 */
};
static const char qbert_level_hollow_enemies[] PROGMEM = "11342";
static const char qbert_level_rectangle_name[] PROGMEM = "slinky's abandoned castle";
static const u8 qbert_level_rectangle_heights[QBERT_ARENA_H][QBERT_ARENA_W / 2] PROGMEM = {
	{ 0x00, 0x00, 0x00, 0x70, 0x00, 0x00, 0x00, 0x00 }, /* 0000007000 */
	{ 0x00, 0x00, 0x07, 0x65, 0x00, 0x00, 0x00, 0x00 }, /* 0000076500 */
	{ 0x00, 0x00, 0x76, 0x54, 0x30, 0x00, 0x00, 0x00 }, /* 0000765430 */
	{ 0x00, 0x07, 0x65, 0x43, 0x21, 0x00, 0x00, 0x00 }, /* 0007654321 */
	{ 0x00, 0x76, 0x54, 0x32, 0x10, 0x00, 0x00, 0x00 }, /* 0076543210 */
	{ 0x07, 0x65, 0x43, 0x21, 0x00, 0x00, 0x00, 0x00 }, /* 0765432100 */
	{ 0x76, 0x54, 0x32, 0x10, 0x00, 0x00, 0x00, 0x00 }, /* 7654321000 */
	{ 0x05, 0x43, 0x21, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 054321 */
	{ 0x00, 0x32, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 00321 */
	{ 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 0001 */
};
static const char qbert_level_rectangle_enemies[] PROGMEM = "131152";
static const char qbert_level_inverted_name[] PROGMEM = "the upside down";
static const u8 qbert_level_inverted_heights[QBERT_ARENA_H][QBERT_ARENA_W / 2] PROGMEM = {
	{ 0x00, 0x00, 0x00, 0x70, 0x00, 0x00, 0x00, 0x00 }, /* 0000007000000000 */
	{ 0x00, 0x00, 0x07, 0x60, 0x00, 0x00, 0x00, 0x00 }, /* 0000076000000000 */
	{ 0x00, 0x00, 0x76, 0x50, 0x00, 0x00, 0x00, 0x00 }, /* 0000765000000000 */
	{ 0x00, 0x07, 0x65, 0x40, 0x00, 0x00, 0x00, 0x00 }, /* 0007654000000000 */
	{ 0x00, 0x76, 0x54, 0x30, 0x00, 0x00, 0x00, 0x00 }, /* 0076543000000000 */
	{ 0x07, 0x65, 0x43, 0x20, 0x00, 0x00, 0x00, 0x00 }, /* 0765432000000000 */
	{ 0x76, 0x54, 0x32, 0x10, 0x00, 0x00, 0x00, 0x00 }, /* 7654321000000000 */
};
static const char qbert_level_inverted_enemies[] PROGMEM = "3111";
static const char qbert_level_thing_name[] PROGMEM = "beware the thing on a spring!";
static const u8 qbert_level_thing_heights[QBERT_ARENA_H][QBERT_ARENA_W / 2] PROGMEM = {
	{ 0x00, 0x00, 0x05, 0x43, 0x21, 0x00, 0x00, 0x00 }, /* 0000054321000000 */
	{ 0x00, 0x00, 0x04, 0x32, 0x10, 0x00, 0x00, 0x00 }, /* 0000043210000000 */
	{ 0x00, 0x00, 0x03, 0x21, 0x00, 0x00, 0x00, 0x00 }, /* 0000032100000000 */
	{ 0x00, 0x54, 0x32, 0x10, 0x00, 0x00, 0x00, 0x00 }, /* 0054321000000000 */
	{ 0x00, 0x43, 0x21, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 0043210000000000 */
	{ 0x00, 0x32, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 0032100000000000 */
	{ 0x00, 0x21, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 0021000000000000 */
	{ 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 0010000000000000 */
};
static const char qbert_level_thing_enemies[] PROGMEM = "4311";
static const char qbert_level_hex_name[] PROGMEM = "watch out for disc thieves!";
static const u8 qbert_level_hex_heights[QBERT_ARENA_H][QBERT_ARENA_W / 2] PROGMEM = {
	{ 0x00, 0x00, 0x76, 0x54, 0x00, 0x00, 0x00, 0x00 }, /* 0000765400000000 */
	{ 0x00, 0x07, 0x65, 0x43, 0x00, 0x00, 0x00, 0x00 }, /* 0007654300000000 */
	{ 0x00, 0x76, 0x54, 0x32, 0x00, 0x00, 0x00, 0x00 }, /* 0076543200000000 */
	{ 0x00, 0x65, 0x43, 0x21, 0x00, 0x00, 0x00, 0x00 }, /* 0065432100000000 */
	{ 0x00, 0x54, 0x32, 0x10, 0x00, 0x00, 0x00, 0x00 }, /* 0054321000000000 */
	{ 0x00, 0x43, 0x21, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 0043210000000000 */
};
static const char qbert_level_hex_enemies[] PROGMEM = "3145";
static const char qbert_level_two_pyramids_name[] PROGMEM = "no way back!";
static const u8 qbert_level_two_pyramids_heights[QBERT_ARENA_H][QBERT_ARENA_W / 2] PROGMEM = {
	{ 0x00, 0x00, 0x00, 0x65, 0x43, 0x21, 0x00, 0x00 }, /* 0000006543210000 */
	{ 0x00, 0x00, 0x00, 0x54, 0x32, 0x10, 0x00, 0x00 }, /* 0000005432100000 */
	{ 0x00, 0x00, 0x00, 0x43, 0x21, 0x00, 0x00, 0x00 }, /* 0000004321000000 */
	{ 0x00, 0x00, 0x00, 0x32, 0x10, 0x00, 0x00, 0x00 }, /* 0000003210000000 */
	{ 0x00, 0x00, 0x00, 0x21, 0x00, 0x00, 0x00, 0x00 }, /* 0000002100000000 */
	{ 0xcb, 0xa9, 0x87, 0x10, 0x00, 0x00, 0x00, 0x00 }, /* cba9871000000000 */
	{ 0xba, 0x98, 0x70, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* ba98700000000000 */
	{ 0xa9, 0x87, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* a987000000000000 */
	{ 0x98, 0x70, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 9870000000000000 */
	{ 0x87, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 8700000000000000 */
	{ 0x70, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 7000000000000000 */
};
static const char qbert_level_two_pyramids_enemies[] PROGMEM = "1111";
static const char qbert_level_bow_name[] PROGMEM = "board a disc at your risk!";
static const u8 qbert_level_bow_heights[QBERT_ARENA_H][QBERT_ARENA_W / 2] PROGMEM = {
	{ 0x00, 0x00, 0x00, 0x90, 0x00, 0x00, 0x00, 0x00 }, /* 0000009000000000 */
	{ 0x00, 0x00, 0x09, 0x80, 0x00, 0x00, 0x00, 0x00 }, /* 0000098000000000 */
	{ 0x00, 0x00, 0x98, 0x70, 0x00, 0x00, 0x00, 0x00 }, /* 0000987000000000 */
	{ 0x00, 0x09, 0x87, 0x60, 0x00, 0x00, 0x00, 0x00 }, /* 0009876000000000 */
	{ 0x00, 0x98, 0x76, 0x54, 0x32, 0x10, 0x00, 0x00 }, /* 0098765432100000 */
	{ 0x09, 0x87, 0x65, 0x43, 0x21, 0x00, 0x00, 0x00 }, /* 0987654321000000 */
	{ 0x98, 0x76, 0x54, 0x32, 0x10, 0x00, 0x00, 0x00 }, /* 9876543210000000 */
	{ 0x00, 0x00, 0x43, 0x21, 0x00, 0x00, 0x00, 0x00 }, /* 0000432100000000 */
	{ 0x00, 0x00, 0x32, 0x10, 0x00, 0x00, 0x00, 0x00 }, /* 0000321000000000 */
	{ 0x00, 0x00, 0x21, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 0000210000000000 */
	{ 0x00, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 0000100000000000 */
};
static const char qbert_level_bow_enemies[] PROGMEM = "113111";
static const char qbert_level_split_name[] PROGMEM = "round the u bend";
static const u8 qbert_level_split_heights[QBERT_ARENA_H][QBERT_ARENA_W / 2] PROGMEM = {
	{ 0x00, 0x00, 0x00, 0x70, 0x00, 0x00, 0x00, 0x00 }, /* 0000007000000000 */
	{ 0x00, 0x00, 0x07, 0x65, 0x00, 0x00, 0x00, 0x00 }, /* 0000076500000000 */
	{ 0x00, 0x00, 0x76, 0x54, 0x30, 0x00, 0x00, 0x00 }, /* 0000765430000000 */
	{ 0x00, 0x00, 0x00, 0x43, 0x21, 0x00, 0x00, 0x00 }, /* 0000004321000000 */
	{ 0x00, 0x70, 0x00, 0x32, 0x10, 0x00, 0x00, 0x00 }, /* 0070003210000000 */
	{ 0x07, 0x60, 0x03, 0x21, 0x00, 0x00, 0x00, 0x00 }, /* 0760032100000000 */
	{ 0x76, 0x54, 0x32, 0x10, 0x00, 0x00, 0x00, 0x00 }, /* 7654321000000000 */
	{ 0x05, 0x43, 0x21, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 0543210000000000 */
	{ 0x00, 0x32, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 0032100000000000 */
	{ 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 0001000000000000 */
};
static const char qbert_level_split_enemies[] PROGMEM = "113114";
static const char qbert_level_hollow_hex_name[] PROGMEM = "super hexagon";
static const u8 qbert_level_hollow_hex_heights[QBERT_ARENA_H][QBERT_ARENA_W / 2] PROGMEM = {
	{ 0x00, 0x00, 0x76, 0x54, 0x00, 0x00, 0x00, 0x00 }, /* 0000765400000000 */
	{ 0x00, 0x07, 0x65, 0x43, 0x00, 0x00, 0x00, 0x00 }, /* 0007654300000000 */
	{ 0x00, 0x76, 0x00, 0x32, 0x00, 0x00, 0x00, 0x00 }, /* 0076003200000000 */
	{ 0x00, 0x65, 0x00, 0x21, 0x00, 0x00, 0x00, 0x00 }, /* 0065002100000000 */
	{ 0x00, 0x54, 0x32, 0x10, 0x00, 0x00, 0x00, 0x00 }, /* 0054321000000000 */
	{ 0x00, 0x43, 0x21, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 0043210000000000 */
};
static const char qbert_level_hollow_hex_enemies[] PROGMEM = "113114";
static const char qbert_level_batman_name[] PROGMEM = "a dark night";
static const u8 qbert_level_batman_heights[QBERT_ARENA_H][QBERT_ARENA_W / 2] PROGMEM = {
	{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 0000000000000000 */
	{ 0x00, 0x00, 0x07, 0x65, 0x00, 0x00, 0x00, 0x00 }, /* 0000076500000000 */
	{ 0x00, 0x00, 0x00, 0x54, 0x30, 0x00, 0x00, 0x00 }, /* 0000005430000000 */
	{ 0x00, 0x07, 0x60, 0x43, 0x21, 0x00, 0x00, 0x00 }, /* 0007604321000000 */
	{ 0x00, 0x06, 0x54, 0x32, 0x00, 0x00, 0x00, 0x00 }, /* 0006543200000000 */
	{ 0x07, 0x00, 0x43, 0x20, 0x00, 0x00, 0x00, 0x00 }, /* 0700432000000000 */
	{ 0x06, 0x54, 0x32, 0x10, 0x00, 0x00, 0x00, 0x00 }, /* 0654321000000000 */
	{ 0x05, 0x43, 0x20, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 0543200000000000 */
	{ 0x00, 0x32, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 0032000000000000 */
	{ 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 0001000000000000 */
};
static const char qbert_level_batman_enemies[] PROGMEM = "31115";
static const char qbert_level_huge_name[] PROGMEM = "get off my garden!";
static const u8 qbert_level_huge_heights[QBERT_ARENA_H][QBERT_ARENA_W / 2] PROGMEM = {
	{ 0x00, 0x00, 0x09, 0x87, 0x65, 0x40, 0x00, 0x00 }, /* 0000098765400000 */
	{ 0x00, 0x00, 0x98, 0x76, 0x54, 0x30, 0x00, 0x00 }, /* 0000987654300000 */
	{ 0x00, 0x09, 0x87, 0x65, 0x43, 0x20, 0x00, 0x00 }, /* 0009876543200000 */
	{ 0x00, 0x98, 0x00, 0x04, 0x32, 0x10, 0x00, 0x00 }, /* 0098000432100000 */
	{ 0x09, 0x80, 0x65, 0x03, 0x21, 0x00, 0x00, 0x00 }, /* 0980650321000000 */
	{ 0x98, 0x06, 0x54, 0x02, 0x10, 0x00, 0x00, 0x00 }, /* 9806540210000000 */
	{ 0x87, 0x05, 0x43, 0x21, 0x00, 0x00, 0x00, 0x00 }, /* 8705432100000000 */
	{ 0x76, 0x00, 0x02, 0x10, 0x00, 0x00, 0x00, 0x00 }, /* 7600021000000000 */
	{ 0x65, 0x43, 0x21, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 6543210000000000 */
	{ 0x54, 0x32, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 5432100000000000 */
	{ 0x43, 0x21, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* 4321000000000000 */
};
static const char qbert_level_huge_enemies[] PROGMEM = "31115";

#define QBERT_LEVEL_COUNT	13
#define QBERT_ADVENTURE_FIRST_LEVEL	2
#define QBERT_ADVENTURE_LEVEL_COUNT	(QBERT_LEVEL_COUNT - QBERT_ADVENTURE_FIRST_LEVEL)

static const QbertLevelDef qbert_leveldefs[QBERT_LEVEL_COUNT] PROGMEM = {
	{ qbert_level_intro_name, qbert_level_intro_heights, qbert_empty_str, 0, 0, 0, 0, 0,
		{ { 0, 0 }, { 0, 0 }, { 0, 0 } },
		{ { 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0 } },
		{ { 0, 0, 0 }, { 0, 0, 0 } } },
	{ qbert_level_arcade_name, qbert_level_arcade_heights, qbert_empty_str, 0, 0, 2, 0, 0,
		{ { 0, 1 }, { 1, 0 }, { 0, 0 } },
		{ { 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0 } },
		{ { 0, 0, 0 }, { 0, 0, 0 } } },
	{ qbert_level_hollow_name, qbert_level_hollow_heights, qbert_level_hollow_enemies, 0, 0, 2, 2, 0,
		{ { 0, 1 }, { 1, 0 }, { 0, 0 } },
		{ { -1, 5, 2, 0, 0, 9 }, { 2, -1, 5, 0, 0, 9 }, { 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0 } },
		{ { 0, 0, 0 }, { 0, 0, 0 } } },
	{ qbert_level_rectangle_name, qbert_level_rectangle_heights, qbert_level_rectangle_enemies, 4, 4, 2, 0, 0,
		{ { 4, 2 }, { 2, 4 }, { 0, 0 } },
		{ { 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0 } },
		{ { 0, 0, 0 }, { 0, 0, 0 } } },
	{ qbert_level_inverted_name, qbert_level_inverted_heights, qbert_level_inverted_enemies, 4, 4, 2, 2, 0,
		{ { 2, 6 }, { 6, 2 }, { 0, 0 } },
		{ { -1, 6, 7, 5, 1, 8 }, { 6, -1, 7, 1, 5, 8 }, { 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0 } },
		{ { 0, 0, 0 }, { 0, 0, 0 } } },
	{ qbert_level_thing_name, qbert_level_thing_heights, qbert_level_thing_enemies, 5, 3, 2, 2, 1,
		{ { 2, 4 }, { 5, 1 }, { 0, 0 } },
		{ { 1, 6, 2, 2, 3, 7 }, { 8, -1, 2, 5, 0, 7 }, { 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0 } },
		{ { QBERT_CT_THING, 3, 4 }, { 0, 0, 0 } } },
	{ qbert_level_hex_name, qbert_level_hex_heights, qbert_level_hex_enemies, 4, 2, 2, 2, 0,
		{ { 2, 2 }, { 4, 0 }, { 0, 0 } },
		{ { 5, 6, 0, 2, 5, 5 }, { 8, 3, 0, 6, 0, 5 }, { 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0 } },
		{ { 0, 0, 0 }, { 0, 0, 0 } } },
	{ qbert_level_two_pyramids_name, qbert_level_two_pyramids_heights, qbert_level_two_pyramids_enemies, 0, 5, 2, 1, 2,
		{ { 0, 6 }, { 7, 0 }, { 0, 0 } },
		{ { 5, 4, 7, 6, 0, 9 }, { 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0 } },
		{ { QBERT_CT_SLICK, 6, 0 }, { QBERT_CT_SNAKE, 1, 6 } } },
	{ qbert_level_bow_name, qbert_level_bow_heights, qbert_level_bow_enemies, 6, 6, 2, 2, 0,
		{ { 3, 4 }, { 4, 3 }, { 0, 0 } },
		{ { 10, 3, 1, 5, 5, 7 }, { 3, 10, 1, 5, 5, 7 }, { 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0 } },
		{ { 0, 0, 0 }, { 0, 0, 0 } } },
	{ qbert_level_split_name, qbert_level_split_heights, qbert_level_split_enemies, 5, 5, 2, 2, 0,
		{ { 1, 5 }, { 5, 1 }, { 0, 0 } },
		{ { 5, 8, 0, 1, 7, 6 }, { 8, 5, 0, 7, 1, 6 }, { 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0 } },
		{ { 0, 0, 0 }, { 0, 0, 0 } } },
	{ qbert_level_hollow_hex_name, qbert_level_hollow_hex_heights, qbert_level_hollow_hex_enemies, 3, 1, 2, 2, 0,
		{ { 2, 2 }, { 4, 0 }, { 0, 0 } },
		{ { 5, 6, 0, 2, 5, 5 }, { 8, 3, 0, 6, 0, 5 }, { 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0 } },
		{ { 0, 0, 0 }, { 0, 0, 0 } } },
	{ qbert_level_batman_name, qbert_level_batman_heights, qbert_level_batman_enemies, 5, 5, 3, 4, 0,
		{ { 5, 1 }, { 4, 4 }, { 1, 5 } },
		{ { 6, 0, 6, 3, 3, 8 }, { 0, 6, 6, 3, 3, 8 }, { 8, 1, 3, 3, 3, 8 }, { 1, 8, 3, 3, 3, 8 } },
		{ { 0, 0, 0 }, { 0, 0, 0 } } },
	{ qbert_level_huge_name, qbert_level_huge_heights, qbert_level_huge_enemies, 4, 5, 3, 2, 0,
		{ { 4, 5 }, { 0, 5 }, { 5, 0 } },
		{ { 4, 7, 2, 1, 7, 8 }, { 6, 5, 2, 6, 2, 8 }, { 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0 } },
		{ { 0, 0, 0 }, { 0, 0, 0 } } }
};

static const char qbert_title_text[] PROGMEM = "2021 paul hammond - testing by finn - jump on cubes changing their colours. avoid all creatures apart from the green ones. use discs to avoid coily.";

static const char qbert_classic_enemies_0[] PROGMEM = "311";
static const char qbert_classic_enemies_1[] PROGMEM = "3111";
static const char qbert_classic_enemies_2[] PROGMEM = "7636";
static const char qbert_classic_enemies_3[] PROGMEM = "1131";
static const char qbert_classic_enemies_4[] PROGMEM = "7634";
static const char qbert_classic_enemies_5[] PROGMEM = "6347";
static const char qbert_classic_enemies_6[] PROGMEM = "1134";
static const char qbert_classic_enemies_7[] PROGMEM = "14367";
static const char qbert_classic_enemies_8[] PROGMEM = "113";
static const char qbert_classic_enemies_9[] PROGMEM = "7364";
static const char * const qbert_classic_enemies[10] PROGMEM = {
	qbert_classic_enemies_0,
	qbert_classic_enemies_1,
	qbert_classic_enemies_2,
	qbert_classic_enemies_3,
	qbert_classic_enemies_4,
	qbert_classic_enemies_5,
	qbert_classic_enemies_6,
	qbert_classic_enemies_7,
	qbert_classic_enemies_8,
	qbert_classic_enemies_9
};

static const u8 qbert_colour0[9] PROGMEM = { 12, 10, 14, 11, 1, 15, 8, 0, 13 };
static const u8 qbert_colour1[9] PROGMEM = { 11, 8, 8, 13, 12, 10, 10, 4, 1 };
static const u8 qbert_colour2[9] PROGMEM = { 10, 9, 9, 10, 8, 9, 12, 11, 10 };
static const u8 qbert_player_idle_anim[8] PROGMEM = { 1, 32, 34, 36, 34, 32, 1, 1 };

#endif
