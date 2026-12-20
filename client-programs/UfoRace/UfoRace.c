
#include <string.h>
#include <stdlib.h>

#include "UfoRace.h"
#include "UfoRaceMode23/videoMode.h"
#include "SerialLink.h"
#include "UzeNet.h"
#ifdef __AVR__
#include "release_identity.h"
#include "vendor/uzenet/uzenet_rom_identity.h"
UZENET_ROM_IDENTITY_DEFINE(uforace_official_identity,UFORACE_ROOM_ROM_ID,UFORACE_OFFICIAL_BUILD);
#endif
#if UFORACE_ENABLE_GHOST
#include "spiram.h"
#endif
#if UFORACE_ENABLE_GHOST && UFORACE_ENABLE_GHOST_FILE
#include "pff.h"
#endif

/* Compact 5x7 font retained while drawing into Mode 23 vertical pages. */
#ifndef __AVR__
static const u8 uforace_font5x7[] PROGMEM = {
	0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x0E,0x11,0x11,0x1F,0x11,0x11,0x11,
	0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E,0x0E,0x11,0x10,0x10,0x10,0x11,0x0E,
	0x1E,0x11,0x11,0x11,0x11,0x11,0x1E,0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F,
	0x1F,0x10,0x10,0x1E,0x10,0x10,0x10,0x0E,0x11,0x10,0x17,0x11,0x11,0x0F,
	0x11,0x11,0x11,0x1F,0x11,0x11,0x11,0x1F,0x04,0x04,0x04,0x04,0x04,0x1F,
	0x07,0x02,0x02,0x02,0x12,0x12,0x0C,0x11,0x12,0x14,0x18,0x14,0x12,0x11,
	0x10,0x10,0x10,0x10,0x10,0x10,0x1F,0x11,0x1B,0x15,0x15,0x11,0x11,0x11,
	0x11,0x19,0x15,0x13,0x11,0x11,0x11,0x0E,0x11,0x11,0x11,0x11,0x11,0x0E,
	0x1E,0x11,0x11,0x1E,0x10,0x10,0x10,0x0E,0x11,0x11,0x11,0x15,0x12,0x0D,
	0x1E,0x11,0x11,0x1E,0x14,0x12,0x11,0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E,
	0x1F,0x04,0x04,0x04,0x04,0x04,0x04,0x11,0x11,0x11,0x11,0x11,0x11,0x0E,
	0x11,0x11,0x11,0x11,0x11,0x0A,0x04,0x11,0x11,0x11,0x15,0x15,0x15,0x0A,
	0x11,0x11,0x0A,0x04,0x0A,0x11,0x11,0x11,0x11,0x0A,0x04,0x04,0x04,0x04,
	0x1F,0x01,0x02,0x04,0x08,0x10,0x1F,0x0E,0x11,0x13,0x15,0x19,0x11,0x0E,
	0x04,0x0C,0x04,0x04,0x04,0x04,0x0E,0x0E,0x11,0x01,0x02,0x04,0x08,0x1F,
	0x1E,0x01,0x01,0x0E,0x01,0x01,0x1E,0x02,0x06,0x0A,0x12,0x1F,0x02,0x02,
	0x1F,0x10,0x10,0x1E,0x01,0x01,0x1E,0x0E,0x10,0x10,0x1E,0x11,0x11,0x0E,
	0x1F,0x01,0x02,0x04,0x08,0x08,0x08,0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E,
	0x0E,0x11,0x11,0x0F,0x01,0x01,0x0E,0x00,0x00,0x00,0x1F,0x00,0x00,0x00,
	0x01,0x02,0x04,0x08,0x10,0x00,0x00,0x10,0x08,0x04,0x02,0x04,0x08,0x10,
	0x0E,0x11,0x01,0x02,0x04,0x00,0x04
};
#endif
/* Transposed 5x7 glyph columns: native framebuffer bytes, LSB at top. */
static const u8 uforace_font_columns[41*5] PROGMEM = {
	0x00,0x00,0x00,0x00,0x00,
	0x7e,0x09,0x09,0x09,0x7e,
	0x7f,0x49,0x49,0x49,0x36,
	0x3e,0x41,0x41,0x41,0x22,
	0x7f,0x41,0x41,0x41,0x3e,
	0x7f,0x49,0x49,0x49,0x41,
	0x7f,0x09,0x09,0x09,0x01,
	0x3e,0x41,0x49,0x49,0x7a,
	0x7f,0x08,0x08,0x08,0x7f,
	0x41,0x41,0x7f,0x41,0x41,
	0x30,0x40,0x41,0x3f,0x01,
	0x7f,0x08,0x14,0x22,0x41,
	0x7f,0x40,0x40,0x40,0x40,
	0x7f,0x02,0x0c,0x02,0x7f,
	0x7f,0x02,0x04,0x08,0x7f,
	0x3e,0x41,0x41,0x41,0x3e,
	0x7f,0x09,0x09,0x09,0x06,
	0x3e,0x41,0x51,0x21,0x5e,
	0x7f,0x09,0x19,0x29,0x46,
	0x46,0x49,0x49,0x49,0x31,
	0x01,0x01,0x7f,0x01,0x01,
	0x3f,0x40,0x40,0x40,0x3f,
	0x1f,0x20,0x40,0x20,0x1f,
	0x3f,0x40,0x38,0x40,0x3f,
	0x63,0x14,0x08,0x14,0x63,
	0x03,0x04,0x78,0x04,0x03,
	0x61,0x51,0x49,0x45,0x43,
	0x3e,0x51,0x49,0x45,0x3e,
	0x00,0x42,0x7f,0x40,0x00,
	0x42,0x61,0x51,0x49,0x46,
	0x41,0x49,0x49,0x49,0x36,
	0x18,0x14,0x12,0x7f,0x10,
	0x4f,0x49,0x49,0x49,0x31,
	0x3e,0x49,0x49,0x49,0x30,
	0x01,0x71,0x09,0x05,0x03,
	0x36,0x49,0x49,0x49,0x36,
	0x06,0x49,0x49,0x49,0x3e,
	0x08,0x08,0x08,0x08,0x08,
	0x10,0x08,0x04,0x02,0x01,
	0x41,0x22,0x14,0x08,0x00,
	0x02,0x01,0x51,0x09,0x06,
};



typedef struct {
	s32 x;
	s32 y;
	s16 vx;
	s16 vy;
	s16 thrust;
	s32 cam_x;
	s32 cam_y;
	u16 angle_fp;
	u16 lap_time;
	u8 radius;
	u8 lap_started;
	u8 lap_finished;
} UfoRacePlayer;

typedef struct {
	u16 score;
	char name[4];
} UfoRaceScore;

typedef struct {
	u16 x;
	u8 y;
	u8 angle;
} UfoRaceGhostSample;

typedef enum {
	UFORACE_STATE_MENU = 0,
	UFORACE_STATE_LINK_MENU,
	UFORACE_STATE_CONNECT,
	UFORACE_STATE_PLAY,
	UFORACE_STATE_LINK_RESULT,
	UFORACE_STATE_SCORES,
	UFORACE_STATE_POPUP,
	UFORACE_STATE_NEW_SCORE,
	UFORACE_STATE_EVENT_SETUP,
	UFORACE_STATE_EVENT_PREVIEW,
	UFORACE_STATE_EVENT_SYNC,
	UFORACE_STATE_EVENT_READY,
	UFORACE_STATE_EVENT_COUNTDOWN,
	UFORACE_STATE_EVENT_RESULT
} UfoRaceState;

typedef enum {
	UFORACE_MODE_TIME_ATTACK = 0,
	UFORACE_MODE_VS_GHOST,
	UFORACE_MODE_LINK_CABLE,
	UFORACE_MODE_UZENET,
	UFORACE_MODE_SCORES,
	UFORACE_MODE_GRAND_PRIX
} UfoRaceMode;

typedef enum {
	UFORACE_TRANSPORT_NONE = 0,
	UFORACE_TRANSPORT_SERIAL,
	UFORACE_TRANSPORT_UZENET
} UfoRaceTransport;

#define FX_SHIFT	8
#define FX_ONE		(1 << FX_SHIFT)
#define FX_FROM_INT(v)	((v) << FX_SHIFT)

#define TILE_ROAD		0
#define TILE_POWER_RIGHT	1
#define TILE_POWER_DOWN		2
#define TILE_POWER_LEFT		3
#define TILE_POWER_UP		4
#define TILE_SAND		5
#define TILE_ICE		6
#define TILE_START		7
#define TILE_BOUNCER		8

#define SCORE_COUNT	5
#define EMPTY_SCORE	9999

#define UFORACE_TURN_ADD	1280	/* tune: 1638=40-step original, 1536=6.0, 1472=5.75, 1408=5.5, 1280=5.0 */
#define UFORACE_THRUST_ADD	5	/* old: 5 (+0.02f-ish) */
#define UFORACE_BRAKE_MUL	205	/* old: 205 */
#define UFORACE_ROAD_THRUST_MUL	243	/* old: 243 */
#define UFORACE_ROAD_VEL_MUL	230	/* old: 230 */
#define UFORACE_SAND_THRUST_MUL	230	/* old: 230 */
#define UFORACE_SAND_VEL_MUL	205	/* old: 205 */
#define UFORACE_ICE_THRUST_MUL	179	/* old: 179 */
#define UFORACE_ACCEL_PUSH	FX_ONE	/* old: FX_ONE */
#define UFORACE_BOUNCER_SPEED	(FX_ONE * 6)	/* old: FX_ONE * 6 */
#define UFORACE_WALL_BOUNCE_MUL	128	/* old: 128 */

#define UFORACE_NET_LEFT	0x01
#define UFORACE_NET_RIGHT	0x02
#define UFORACE_NET_THRUST	0x04
#define UFORACE_NET_BRAKE	0x08
#define UFORACE_NET_MENU	0x10
#define UFORACE_SERIAL_SETTLE_FRAMES 20

static UfoRacePlayer g_players[4];
static u8 g_local_player_id;
#define g_player (g_players[g_local_player_id])
#define g_remote_player (g_players[g_local_player_id ^ 1])
#define g_counting_time (g_player.lap_started)
#define g_time_measure (g_player.lap_time)

static UfoRaceState g_state = UFORACE_STATE_MENU;
static UfoRaceState g_return_state = UFORACE_STATE_MENU;
static UfoRaceMode g_mode = UFORACE_MODE_TIME_ATTACK;
static UfoRaceTransport g_transport = UFORACE_TRANSPORT_NONE;
static UfoRaceScore g_scores[SCORE_COUNT];

static u16 g_btn_cur;
static u16 g_btn_prev;
static u8 g_menu_sel;
static u8 g_link_menu_sel;
static u8 g_connect_phase;
static u8 g_connect_wait;
static u8 g_link_lost_frames;
static u8 g_local_network_token;
static u8 g_remote_network_token;
static u16 g_network_seed;
static u16 g_network_frame;
static u16 g_local_random_state;
static u8 g_link_winner;
static u16 g_popup_value;
static u8 g_popup_timer;
static const char* g_popup_text;
static u8 g_popup_has_value;
static u8 g_new_score_index;
static u8 g_initial_pos;
static char g_initials[4] = { 'A', 'A', 'A', 0 };

#if UFORACE_ENABLE_GHOST
static u16 g_loaded_ghost_count;
static u16 g_loaded_ghost_time;
static u16 g_candidate_ghost_count;
static u8 g_have_ghost;
static u8 g_record_ghost;
static u8 g_play_ghost;
#endif
#if UFORACE_ENABLE_GHOST && UFORACE_ENABLE_GHOST_FILE
static FATFS g_ghost_pf_fs;
static u8 g_ghost_pf_mounted;
static u8 g_ghost_sector[UFORACE_GHOST_SECTOR_SIZE];
#endif

static const char str_title[] = "UFO RACE";
static const char str_menu_time[] = "TIME ATTACK";
static const char str_menu_ghost[] = "VS GHOST";
static const char str_menu_link[] = "LINK";
static const char str_menu_scores[] = "SCORES";
static const char str_best_times[] = "BEST TIMES";
static const char str_new_hs[] = "NEW HIGHSCORE";
static const char str_name[] = "NAME";
static const char str_time[] = "TIME";
static const char str_back[] = "A/B BACK";
static const char str_select[] = "A/B SELECT";
static const char str_no_ghost[] = "NO GHOST";
static const char str_link_cable[] = "LINK CABLE";
static const char str_uzenet[] = "UZENET";
static const char str_cancel[] = "B/START CANCEL";
static const char str_connecting[] = "CONNECTING";
static const char str_wait_cable[] = "WAITING FOR CABLE";
static const char str_exchange_seed[] = "EXCHANGING SEED";
static const char str_syncing[] = "SYNCING";
static const char str_esp[] = "ESP8266";
static const char str_wifi[] = "WIFI";
static const char str_server[] = "SERVER";
static const char str_player[] = "WAITING NEXT RACE";
static const char str_starting[] = "STARTING";
static const char str_link_lost[] = "LINK LOST";
static const char str_uzenet_error[] = "UZENET ERROR";
static const char str_no_module[] = "NO UZENET MODULE";
static const char str_protocol_error[] = "UZENET PROTOCOL";
static const char str_match_timeout[] = "MATCH TIMEOUT";
static const char str_you_win[] = "YOU WIN";
static const char str_you_lose[] = "YOU LOSE";
static const char str_draw[] = "DRAW";
static const char str_p1[] = "P1";
static const char str_p2[] = "P2";
static const char str_dash[] = "---";
static const char str_edit_name[] = "L/R MOVE U/D CHANGE";

static const u8 uforace_digit3x5[10][5] PROGMEM = {
	{ 0x07,0x05,0x05,0x05,0x07 },
	{ 0x02,0x06,0x02,0x02,0x07 },
	{ 0x07,0x01,0x07,0x04,0x07 },
	{ 0x07,0x01,0x07,0x01,0x07 },
	{ 0x05,0x05,0x07,0x01,0x01 },
	{ 0x07,0x04,0x07,0x01,0x07 },
	{ 0x07,0x04,0x07,0x05,0x07 },
	{ 0x07,0x01,0x01,0x01,0x01 },
	{ 0x07,0x05,0x07,0x05,0x07 },
	{ 0x07,0x05,0x07,0x01,0x07 }
};

#define UFORACE_TEXT_W	6

#include "UfoRaceData.inc"
#include "UfoRaceSeries.h"
#include "UfoRaceTracks.inc"

static void UfPrintAt(s16 x,s16 y,const char* text);
static void UfPrintCentered(s16 y,const char* text);
static void UfPrintNumAt(s16 x,s16 y,u16 value);
static void UfShowTextPopup(const char* text,u8 timer,UfoRaceState return_state);
static void UfShowTimePopup(u16 value,u8 timer,UfoRaceState return_state);
static void UfStartGame(UfoRaceMode mode);
static void UfFinishLap(u16 score);
static void UfStopNetwork(void);
static void UfStartLinkCable(void);
static void UfStartUzeNet(void);
#if UFORACE_ENABLE_GHOST && UFORACE_ENABLE_GHOST_FILE
static u8 UfGhostLoadFromFile(void);
static u8 UfGhostSaveLoadedToFile(void);
#endif

static s16 UfClampS16(s16 v,s16 lo,s16 hi)
{
	if(v < lo){
		return lo;
	}
	if(v > hi){
		return hi;
	}
	return v;
}

static s16 UfFxMul(s16 a,s16 b)
{
	return (s16)(((s32)a * (s32)b) >> FX_SHIFT);
}

static u8 UfPlayerAngle(const UfoRacePlayer* player)
{
	return (u8)(player->angle_fp >> 8);
}

static u8 UfAngle(void)
{
	return UfPlayerAngle(&g_player);
}

static u8 UfInputHeld(u16 input,u16 mask)
{
	return (input & mask) ? 1 : 0;
}

static u8 UfPackNetworkInput(u16 input)
{
	u8 packed = 0;
	if(input & UFORACE_BTN_LEFT) packed |= UFORACE_NET_LEFT;
	if(input & UFORACE_BTN_RIGHT) packed |= UFORACE_NET_RIGHT;
	if(input & UFORACE_BTN_THRUST) packed |= UFORACE_NET_THRUST;
	if(input & UFORACE_BTN_BRAKE) packed |= UFORACE_NET_BRAKE;
	if(input & UFORACE_BTN_MENU) packed |= UFORACE_NET_MENU;
	return packed;
}

static u16 UfUnpackNetworkInput(u8 input)
{
	u16 unpacked = 0;
	if(input & UFORACE_NET_LEFT) unpacked |= UFORACE_BTN_LEFT;
	if(input & UFORACE_NET_RIGHT) unpacked |= UFORACE_BTN_RIGHT;
	if(input & UFORACE_NET_THRUST) unpacked |= UFORACE_BTN_THRUST;
	if(input & UFORACE_NET_BRAKE) unpacked |= UFORACE_BTN_BRAKE;
	if(input & UFORACE_NET_MENU) unpacked |= UFORACE_BTN_MENU;
	return unpacked;
}

static u16 UfNextLocalRandom(void)
{
	g_local_random_state ^= (u16)(g_local_random_state << 7);
	g_local_random_state ^= (u16)(g_local_random_state >> 9);
	g_local_random_state ^= (u16)(g_local_random_state << 8);
	if(g_local_random_state == 0){
		g_local_random_state = 0xace1;
	}
	return g_local_random_state;
}

static u8 UfGenerateNetworkToken(void)
{
	u8 token;
	do{
		token = (u8)UfNextLocalRandom() | 1;
	}while(token == SERIAL_LINK_MAGIC);
	return token;
}

static s16 UfSin(u8 angle)
{
	return pgm_read_word(&uforace_sin256[angle]);
}

static s16 UfCos(u8 angle)
{
	return pgm_read_word(&uforace_sin256[(u8)(angle + 64)]);
}

static u8 UfPressed(u16 mask)
{
	return (g_btn_cur & (u16)~g_btn_prev & mask) ? 1 : 0;
}

static void UfClearBlack(void)
{
	memset(sBuffer,0,UFORACE_BUF_SIZE);
}

static void UfClearWhite(void)
{
	memset(sBuffer,0xFF,UFORACE_BUF_SIZE);
}

static void UfSetPixel(s16 x,s16 y,u8 color)
{
	u16 idx;
	u8 mask;

	if(x < 0 || x >= UFORACE_SCREEN_W || y < 0 || y >= UFORACE_SCREEN_H){
		return;
	}

	idx = (u16)x + (((u16)y >> 3) * UFORACE_PAGE_STRIDE);
	mask = (u8)(1U << (y & 7));

	if(color){
		sBuffer[idx] |= mask;
	}else{
		sBuffer[idx] &= (u8)~mask;
	}
}

/* Clip once, then touch one byte per column/page, not each pixel. */
static void UfFillRect(s16 x,s16 y,s16 w,s16 h,u8 color)
{
    if(w<=0 || h<=0 || x>=128 || y>=64 || x+w<=0 || y+h<=0)return;
    s16 right=x+w,bottom=y+h;
    if(x<0)x=0;
    if(y<0)y=0;
    if(right>128)right=128;
    if(bottom>64)bottom=64;
    u8 first=(u8)y>>3,last=(u8)(bottom-1)>>3;
    for(u8 page=first;page<=last;page++){
        u8 mask=0xff;
        if(page==first)mask&=(u8)(0xffu<<(y&7));
        if(page==last)mask&=(u8)(0xffu>>(7-((bottom-1)&7)));
        u8* dst=sBuffer+(u16)page*128+x;
        u8 count=(u8)(right-x);
        if(mask==255)memset(dst,color?255:0,count);
        else if(color)while(count--)*dst++|=mask;
        else while(count--)*dst++&=(u8)~mask;
    }
}

static void UfDrawLine(s16 x0,s16 y0,s16 x1,s16 y1,u8 color)
{
	s16 dx;
	s16 sx;
	s16 dy;
	s16 sy;
	s16 err;
	s16 e2;

	dx = x1 >= x0 ? (x1 - x0) : (x0 - x1);
	sx = x0 < x1 ? 1 : -1;
	dy = y1 >= y0 ? (y0 - y1) : (y1 - y0);
	sy = y0 < y1 ? 1 : -1;
	err = dx + dy;

	for(;;){
		UfSetPixel(x0,y0,color);
		if(x0 == x1 && y0 == y1){
			break;
		}
		e2 = err << 1;
		if(e2 >= dy){
			err += dy;
			x0 += sx;
		}
		if(e2 <= dx){
			err += dx;
			y0 += sy;
		}
	}
}

static void UfFillCircle(s16 cx,s16 cy,u8 r,u8 color)
{
	s16 x;
	s16 y;
	s16 rr;

	rr = (s16)r * (s16)r;
	for(y = -(s16)r; y <= (s16)r; y++){
		for(x = -(s16)r; x <= (s16)r; x++){
			if((x * x) + (y * y) <= rr){
				UfSetPixel(cx + x,cy + y,color);
			}
		}
	}
}

static void UfFrameRect(s16 x,s16 y,s16 w,s16 h,u8 color)
{
	UfFillRect(x,y,w,1,color);
	UfFillRect(x,y + h - 1,w,1,color);
	UfFillRect(x,y,1,h,color);
	UfFillRect(x + w - 1,y,1,h,color);
}

static u16 UfPackName3(const char* name)
{
	u16 packed;
	u8 c0;
	u8 c1;
	u8 c2;

	c0 = (name[0] >= 'A' && name[0] <= 'Z') ? (u8)(name[0] - 'A') : 0;
	c1 = (name[1] >= 'A' && name[1] <= 'Z') ? (u8)(name[1] - 'A') : 0;
	c2 = (name[2] >= 'A' && name[2] <= 'Z') ? (u8)(name[2] - 'A') : 0;
	packed = (u16)(c0 | (c1 << 5) | (c2 << 10));
	packed |= 0x8000;
	return packed;
}

static void UfUnpackName3(u16 packed,char* name)
{
	name[0] = (char)('A' + (packed & 31));
	name[1] = (char)('A' + ((packed >> 5) & 31));
	name[2] = (char)('A' + ((packed >> 10) & 31));
	name[3] = 0;
}

static void UfStorePackedScore(u8* dst,const UfoRaceScore* score)
{
	u16 packed;

	packed = UfPackName3(score->name);
	dst[0] = (u8)(score->score & 0xFF);
	dst[1] = (u8)(score->score >> 8);
	dst[2] = (u8)(packed & 0xFF);
	dst[3] = (u8)(packed >> 8);
}

static u8 UfLoadPackedScore(const u8* src,UfoRaceScore* score)
{
	u16 packed;
	u16 time;

	time = (u16)src[0] | ((u16)src[1] << 8);
	packed = (u16)src[2] | ((u16)src[3] << 8);
	if((packed & 0x8000) == 0){
		return 0;
	}
	if(time == 0xFFFF || time == 0){
		return 0;
	}
	score->score = time;
	UfUnpackName3(packed,score->name);
	return 1;
}

static s16 UfTextWidth(const char* text)
{
	s16 w;

	w = 0;
	while(*text++){
		w += UFORACE_TEXT_W;
	}
	return w;
}

static void UfPrintCentered(s16 y,const char* text)
{
	s16 x;

	x = (UFORACE_SCREEN_W - UfTextWidth(text)) >> 1;
	if(x < 0){
		x = 0;
	}
	UfPrintAt(x,y,text);
}

static u8 UfFontIndex(char ch)
{
	if(ch == ' ') return 0;
	if(ch >= 'A' && ch <= 'Z') return (u8)(1 + ch - 'A');
	if(ch >= '0' && ch <= '9') return (u8)(27 + ch - '0');
	if(ch == '-') return 37;
	if(ch == '/') return 38;
	if(ch == '>') return 39;
	return 40;
}

static void UfPrintAt(s16 x,s16 y,const char* text)
{
    if(y<=-8 || y>=64)return;
    u8 top=y<0,shift=top?(u8)-y:(u8)y&7;
    u8 page=top?0:(u8)y>>3;
    u8 mask0=top?(u8)(255u>>shift):(u8)(255u<<shift);
    u8 mask1=(!top && shift)?(u8)(255u>>(8-shift)):0;
    while(*text && x<128){
        u8 glyph=UfFontIndex(*text++);
        if(x>-6){
            u8 first=x<0?(u8)-x:0,last=x+6>128?(u8)(128-x):6;
            u8* dst=sBuffer+(u16)page*128+x+first;
            const u8* font=uforace_font_columns+(u16)glyph*5;
            for(u8 col=first;col<last;col++,dst++){
                u8 bits=col<5?pgm_read_byte(font+col):0;
                u8 value=top?(u8)(bits>>shift):(u8)(bits<<shift);
                *dst=(*dst&(u8)~mask0)|value;
                if(mask1 && page<7){
                    u8* next=dst+128;
                    *next=(*next&(u8)~mask1)|(u8)(bits>>(8-shift));
                }
            }
        }
        x+=6;
    }
}

static void UfU16ToStr(u16 value,char* out)
{
	char tmp[6];
	u8 i;
	u8 j;

	if(value == 0){
		out[0] = '0';
		out[1] = 0;
		return;
	}

	i = 0;
	while(value && i < sizeof(tmp)){
		tmp[i++] = (char)('0' + (value % 10));
		value /= 10;
	}

	for(j = 0; j < i; j++){
		out[j] = tmp[i - 1 - j];
	}
	out[i] = 0;
}

static void UfPrintNumAt(s16 x,s16 y,u16 value)
{
	char buf[8];
	UfU16ToStr(value,buf);
	UfPrintAt(x,y,buf);
}

static void UfDrawDigit3x5(s16 x,s16 y,u8 digit,u8 color)
{
	u8 row;
	u8 bits;
	u8 col;

	if(digit > 9){
		return;
	}

	for(row = 0; row < 5; row++){
		bits = pgm_read_byte(&uforace_digit3x5[digit][row]);
		for(col = 0; col < 3; col++){
			if(bits & (0x04 >> col)){
				UfSetPixel(x + col,y + row,color);
			}
		}
	}
}

static void UfDrawNum3x5(s16 x,s16 y,u16 value,u8 color)
{
	char buf[8];
	u8 i;

	UfU16ToStr(value,buf);
	for(i = 0; buf[i]; i++){
		UfDrawDigit3x5(x + ((s16)i * 4),y,(u8)(buf[i] - '0'),color);
	}
}

static void UfBlitTileBits(const u8* bmp,s16 x,s16 y)
{
	u8 w;
	u8 h;
	u8 col;
	u8 first_col;
	u8 last_col;
	u8 shift;
	u8 page;
	u8 upper;
	u8 lower;
	u8 mask0;
	u8 mask1;
	u8 mask2;
	u8* dst0;
	u8* dst1;
	u8* dst2;

	w = pgm_read_byte(&bmp[0]);
	h = pgm_read_byte(&bmp[1]);
	if(w != 16 || h != 16){
		return;
	}

	if(x <= -16 || x >= UFORACE_SCREEN_W || y <= -16 || y >= UFORACE_SCREEN_H){
		return;
	}

	/* Clip by columns, but retain the vertical-page byte blit for every camera
	 * position. The previous edge fallback tested all 256 source pixels and
	 * called UfSetPixel for each set bit, making render time depend heavily on
	 * the graphics in the tiles along the screen edge. */
	first_col = x < 0 ? (u8)(-x) : 0;
	last_col = (x + 16 > UFORACE_SCREEN_W) ? (u8)(UFORACE_SCREEN_W - x) : 16;

	if(y < 0){
		/* The top-clipped tile always begins in display page zero. Shift away
		 * rows above the screen, then write at most the first two pages. */
		shift = (u8)(-y);
		dst0 = &sBuffer[(u16)(x + first_col)];

		if(shift < 8){
			dst1 = dst0 + UFORACE_PAGE_STRIDE;
			for(col = first_col; col < last_col; col++){
				upper = pgm_read_byte(&bmp[2 + col]);
				lower = pgm_read_byte(&bmp[18 + col]);
				mask0 = (u8)((upper >> shift) | (lower << (8 - shift)));
				mask1 = (u8)(lower >> shift);
				*dst0++ &= (u8)~mask0;
				*dst1++ &= (u8)~mask1;
			}
		}else if(shift == 8){
			for(col = first_col; col < last_col; col++){
				lower = pgm_read_byte(&bmp[18 + col]);
				*dst0++ &= (u8)~lower;
			}
		}else{
			shift -= 8;
			for(col = first_col; col < last_col; col++){
				lower = pgm_read_byte(&bmp[18 + col]);
				*dst0++ &= (u8)~(lower >> shift);
			}
		}
		return;
	}

	page = (u8)y >> 3;
	shift = (u8)y & 7;
	dst0 = &sBuffer[((u16)page * UFORACE_PAGE_STRIDE) + (u16)(x + first_col)];

	if(shift == 0){
		if(page < (UFORACE_PAGE_COUNT - 1)){
			dst1 = dst0 + UFORACE_PAGE_STRIDE;
			for(col = first_col; col < last_col; col++){
				upper = pgm_read_byte(&bmp[2 + col]);
				lower = pgm_read_byte(&bmp[18 + col]);
				*dst0++ &= (u8)~upper;
				*dst1++ &= (u8)~lower;
			}
		}else{
			/* Bottom page: only the upper source page is visible. */
			for(col = first_col; col < last_col; col++){
				upper = pgm_read_byte(&bmp[2 + col]);
				*dst0++ &= (u8)~upper;
			}
		}
		return;
	}

	/* An unaligned 16-pixel tile spans three destination pages. Select the
	 * bottom-clipped case once, outside the column loop, so every visible tile
	 * still has a small and predictable byte-blit cost. */
	if(page >= (UFORACE_PAGE_COUNT - 1)){
		for(col = first_col; col < last_col; col++){
			upper = pgm_read_byte(&bmp[2 + col]);
			mask0 = (u8)(upper << shift);
			*dst0++ &= (u8)~mask0;
		}
	}else if(page == (UFORACE_PAGE_COUNT - 2)){
		dst1 = dst0 + UFORACE_PAGE_STRIDE;
		for(col = first_col; col < last_col; col++){
			upper = pgm_read_byte(&bmp[2 + col]);
			lower = pgm_read_byte(&bmp[18 + col]);
			mask0 = (u8)(upper << shift);
			mask1 = (u8)((upper >> (8 - shift)) | (lower << shift));
			*dst0++ &= (u8)~mask0;
			*dst1++ &= (u8)~mask1;
		}
	}else{
		dst1 = dst0 + UFORACE_PAGE_STRIDE;
		dst2 = dst1 + UFORACE_PAGE_STRIDE;
		for(col = first_col; col < last_col; col++){
			upper = pgm_read_byte(&bmp[2 + col]);
			lower = pgm_read_byte(&bmp[18 + col]);
			mask0 = (u8)(upper << shift);
			mask1 = (u8)((upper >> (8 - shift)) | (lower << shift));
			mask2 = (u8)(lower >> (8 - shift));
			*dst0++ &= (u8)~mask0;
			*dst1++ &= (u8)~mask1;
			*dst2++ &= (u8)~mask2;
		}
	}
}

static const u8* UfGetSpritePtr(u8 tile)
{
	switch(tile){
		case 0: return uforace_road;
		case 1: return uforace_power_right;
		case 2: return uforace_power_down;
		case 3: return uforace_power_left;
		case 4: return uforace_power_up;
		case 5: return uforace_sand;
		case 6: return uforace_ice;
		case 7: return uforace_start;
		case 8: return uforace_block_bouncer;
		case 9: return uforace_block_single;
		case 10: return uforace_block_right;
		case 11: return uforace_block_down;
		case 12: return uforace_block_left;
		case 13: return uforace_block_up;
		case 14: return uforace_block_horizontal;
		default: return uforace_block_vertical;
	}
}

static u8 UfGetTile(s16 tile_x,s16 tile_y)
{
	u8 packed;
	if(g_series.active) return UfSeriesTile(tile_x,tile_y);

	if(tile_x < 0 || tile_x >= WORLD_W || tile_y < 0 || tile_y >= WORLD_H){
		return TILE_BOUNCER + 1;
	}

	packed = pgm_read_byte(&uforace_world[(tile_y * (WORLD_W / 2)) + (tile_x >> 1)]);
	if(tile_x & 1){
		return (u8)(packed & 0x0F);
	}
	return (u8)(packed >> 4);
}

#if UFORACE_ENABLE_GHOST
static u16 UfGhostSampleAddr(u16 base,u16 index)
{
	return (u16)(base + (index * (u16)sizeof(UfoRaceGhostSample)));
}

static void UfGhostReadSample(u16 base,u16 index,UfoRaceGhostSample* sample)
{
	SpiRamReadInto(UFORACE_GHOST_SPIRAM_BANK,UfGhostSampleAddr(base,index),sample,(u16)sizeof(UfoRaceGhostSample));
}

static void UfGhostWriteSample(u16 base,u16 index,const UfoRaceGhostSample* sample)
{
	SpiRamWriteFrom(UFORACE_GHOST_SPIRAM_BANK,UfGhostSampleAddr(base,index),(void*)sample,(u16)sizeof(UfoRaceGhostSample));
}

#if UFORACE_ENABLE_GHOST_FILE
static void UfGhostWriteLe16(u8* dst,u16 value)
{
	dst[0] = (u8)(value & 0xFF);
	dst[1] = (u8)(value >> 8);
}

static u16 UfGhostReadLe16(const u8* src)
{
	return (u16)src[0] | ((u16)src[1] << 8);
}

static u8 UfGhostFileEnsureMounted(void)
{
#if UFORACE_GHOST_FILE_AUTOMOUNT
	if(!g_ghost_pf_mounted){
		if(pf_mount(&g_ghost_pf_fs) != FR_OK){
			return 0;
		}
		g_ghost_pf_mounted = 1;
	}
	return 1;
#else
	return 1;
#endif
}

static void UfGhostBuildHeaderSector(u16 best_time,u16 sample_count)
{
	u16 i;

	for(i = 0; i < UFORACE_GHOST_SECTOR_SIZE; i++){
		g_ghost_sector[i] = 0;
	}

	g_ghost_sector[0] = 'U';
	g_ghost_sector[1] = 'F';
	g_ghost_sector[2] = 'G';
	g_ghost_sector[3] = 'H';
	g_ghost_sector[4] = 1;
	g_ghost_sector[5] = UFORACE_GHOST_SAMPLE_SHIFT;
	UfGhostWriteLe16(&g_ghost_sector[6],best_time);
	UfGhostWriteLe16(&g_ghost_sector[8],sample_count);
	UfGhostWriteLe16(&g_ghost_sector[10],(u16)sizeof(UfoRaceGhostSample));
}

static u8 UfGhostLoadFromFile(void)
{
	UINT br;
	u16 remaining;
	u16 offset;

	UfGhostResetLoaded();

	if(!UfGhostFileEnsureMounted()){
		return 0;
	}
	if(pf_open(UFORACE_GHOST_FILENAME) != FR_OK){
		return 0;
	}
	if(pf_lseek(0) != FR_OK){
		return 0;
	}
	br = 0;
	if(pf_read(g_ghost_sector,UFORACE_GHOST_SECTOR_SIZE,&br) != FR_OK){
		return 0;
	}
	if(br != UFORACE_GHOST_SECTOR_SIZE){
		return 0;
	}
	if(g_ghost_sector[0] != 'U' || g_ghost_sector[1] != 'F' || g_ghost_sector[2] != 'G' || g_ghost_sector[3] != 'H'){
		return 0;
	}
	if(g_ghost_sector[4] != 1){
		return 0;
	}
	if(g_ghost_sector[5] != UFORACE_GHOST_SAMPLE_SHIFT){
		return 0;
	}

	g_loaded_ghost_time = UfGhostReadLe16(&g_ghost_sector[6]);
	g_loaded_ghost_count = UfGhostReadLe16(&g_ghost_sector[8]);
	if(g_loaded_ghost_count == 0 || g_loaded_ghost_count > UFORACE_GHOST_MAX_SAMPLES){
		UfGhostResetLoaded();
		return 0;
	}

	remaining = (u16)(g_loaded_ghost_count * (u16)sizeof(UfoRaceGhostSample));
	offset = 0;
	while(remaining){
		u16 copy_len;

		br = 0;
		if(pf_read(g_ghost_sector,UFORACE_GHOST_SECTOR_SIZE,&br) != FR_OK){
			UfGhostResetLoaded();
			return 0;
		}
		if(br != UFORACE_GHOST_SECTOR_SIZE){
			UfGhostResetLoaded();
			return 0;
		}

		copy_len = remaining;
		if(copy_len > UFORACE_GHOST_SECTOR_SIZE){
			copy_len = UFORACE_GHOST_SECTOR_SIZE;
		}

		SpiRamWriteFrom(UFORACE_GHOST_SPIRAM_BANK,(u16)(UFORACE_GHOST_LOADED_SPIRAM_ADDR + offset),g_ghost_sector,copy_len);
		offset += copy_len;
		remaining -= copy_len;
	}

	g_have_ghost = 1;
	return 1;
}

static u8 UfGhostSaveLoadedToFile(void)
{
	UINT bw;
	u16 remaining;
	u16 offset;

	if(!g_have_ghost || g_loaded_ghost_count == 0){
		return 0;
	}
	if(!UfGhostFileEnsureMounted()){
		return 0;
	}
	if(pf_open(UFORACE_GHOST_FILENAME) != FR_OK){
		return 0;
	}
	if(pf_lseek(0) != FR_OK){
		return 0;
	}

	UfGhostBuildHeaderSector(g_loaded_ghost_time,g_loaded_ghost_count);
	bw = 0;
	if(pf_write(g_ghost_sector,UFORACE_GHOST_SECTOR_SIZE,&bw) != FR_OK){
		return 0;
	}
	if(bw != UFORACE_GHOST_SECTOR_SIZE){
		return 0;
	}

	remaining = (u16)(g_loaded_ghost_count * (u16)sizeof(UfoRaceGhostSample));
	offset = 0;
	while(remaining){
		u16 copy_len;
		u16 i;

		for(i = 0; i < UFORACE_GHOST_SECTOR_SIZE; i++){
			g_ghost_sector[i] = 0;
		}

		copy_len = remaining;
		if(copy_len > UFORACE_GHOST_SECTOR_SIZE){
			copy_len = UFORACE_GHOST_SECTOR_SIZE;
		}

		SpiRamReadInto(UFORACE_GHOST_SPIRAM_BANK,(u16)(UFORACE_GHOST_LOADED_SPIRAM_ADDR + offset),g_ghost_sector,copy_len);

		bw = 0;
		if(pf_write(g_ghost_sector,UFORACE_GHOST_SECTOR_SIZE,&bw) != FR_OK){
			return 0;
		}
		if(bw != UFORACE_GHOST_SECTOR_SIZE){
			return 0;
		}

		offset += copy_len;
		remaining -= copy_len;
	}

	bw = 0;
	if(pf_write(0,0,&bw) != FR_OK){
		return 0;
	}
	return 1;
}
#endif

static void UfGhostResetLoaded(void)
{
	g_have_ghost = 0;
	g_loaded_ghost_count = 0;
	g_loaded_ghost_time = 0;
}

static void UfGhostBeginRun(void)
{
	g_candidate_ghost_count = 0;
	g_record_ghost = (g_mode == UFORACE_MODE_TIME_ATTACK || g_mode == UFORACE_MODE_VS_GHOST) ? 1 : 0;
	g_play_ghost = (g_mode == UFORACE_MODE_VS_GHOST && g_have_ghost) ? 1 : 0;
}

static void UfGhostRecordStep(void)
{
	UfoRaceGhostSample sample;

	if(!g_record_ghost || !g_counting_time){
		return;
	}
	if((g_time_measure & ((1 << UFORACE_GHOST_SAMPLE_SHIFT) - 1)) != 0){
		return;
	}
	if(g_candidate_ghost_count >= UFORACE_GHOST_MAX_SAMPLES){
		return;
	}

	sample.x = (u16)(g_player.x >> FX_SHIFT);
	sample.y = (u8)(g_player.y >> FX_SHIFT);
	sample.angle = UfAngle();
	UfGhostWriteSample(UFORACE_GHOST_CANDIDATE_SPIRAM_ADDR,g_candidate_ghost_count,&sample);
	g_candidate_ghost_count++;
}

static u8 UfGhostCandidateBeatsLoaded(u16 score)
{
	if(g_candidate_ghost_count == 0){
		return 0;
	}
	if(!g_have_ghost){
		return 1;
	}
	return (score < g_loaded_ghost_time) ? 1 : 0;
}

static u8 UfGhostPromoteCandidate(u16 score)
{
	UfoRaceGhostSample sample;
	u16 i;

	if(!UfGhostCandidateBeatsLoaded(score)){
		return 0;
	}

	for(i = 0; i < g_candidate_ghost_count; i++){
		UfGhostReadSample(UFORACE_GHOST_CANDIDATE_SPIRAM_ADDR,i,&sample);
		UfGhostWriteSample(UFORACE_GHOST_LOADED_SPIRAM_ADDR,i,&sample);
	}
	g_loaded_ghost_count = g_candidate_ghost_count;
	g_loaded_ghost_time = score;
	g_have_ghost = 1;
	return 1;
}

static void UfDrawGhost(void)
{
	UfoRaceGhostSample sample;
	u16 index;
	s16 x;
	s16 y;
	s16 hx;
	s16 hy;

	if(!g_play_ghost || !g_have_ghost || !g_counting_time){
		return;
	}

	index = (u16)(g_time_measure >> UFORACE_GHOST_SAMPLE_SHIFT);
	if(index >= g_loaded_ghost_count){
		return;
	}

	UfGhostReadSample(UFORACE_GHOST_LOADED_SPIRAM_ADDR,index,&sample);
	x = (s16)sample.x - (s16)(g_player.cam_x >> FX_SHIFT);
	y = (s16)sample.y - (s16)(g_player.cam_y >> FX_SHIFT);
	if(x < -8 || x >= UFORACE_SCREEN_W + 8 || y < -8 || y >= UFORACE_SCREEN_H + 8){
		return;
	}
	UfFillCircle(x,y,2,0);
	hx = x + (UfCos(sample.angle) * 3) / 256;
	hy = y + (UfSin(sample.angle) * 3) / 256;
	UfDrawLine(x,y,hx,hy,1);
}
#else
static void UfGhostResetLoaded(void){}
static void UfGhostBeginRun(void){}
static void UfGhostRecordStep(void){}
static u8 UfGhostPromoteCandidate(u16 score){ (void)score; return 0; }
static void UfDrawGhost(void){}
#endif

static void UfInitScores(void)
{
	u8 i;

	for(i = 0; i < SCORE_COUNT; i++){
		g_scores[i].score = EMPTY_SCORE;
		g_scores[i].name[0] = '-';
		g_scores[i].name[1] = '-';
		g_scores[i].name[2] = '-';
		g_scores[i].name[3] = 0;
	}
}

static void UfLoadScores(void)
{
	u8 i;

	UfInitScores();
#if UFORACE_ENABLE_PERSISTENT_SCORES
	{
		struct EepromBlockStruct ebs;
		ebs.id = UFORACE_EEPROM_ID;
		if(EepromReadBlock(ebs.id,&ebs) == 0){
			for(i = 0; i < UFORACE_PERSIST_COUNT; i++){
				if(!UfLoadPackedScore(&ebs.data[UFORACE_EEPROM_OFFSET + (i << 2)],&g_scores[i])){
					g_scores[i].score = EMPTY_SCORE;
					g_scores[i].name[0] = '-';
					g_scores[i].name[1] = '-';
					g_scores[i].name[2] = '-';
					g_scores[i].name[3] = 0;
				}
			}
		}
	}
#endif
}

static void UfSaveScores(void)
{
#if UFORACE_ENABLE_PERSISTENT_SCORES
	struct EepromBlockStruct ebs;
	u8 i;

	ebs.id = UFORACE_EEPROM_ID;
	if(EepromReadBlock(ebs.id,&ebs) != 0){
		for(i = 0; i < 30; i++){
			ebs.data[i] = 0xFF;
		}
	}
	for(i = 0; i < UFORACE_PERSIST_COUNT; i++){
		if(g_scores[i].score != EMPTY_SCORE){
			UfStorePackedScore(&ebs.data[UFORACE_EEPROM_OFFSET + (i << 2)],&g_scores[i]);
		}else{
			ebs.data[UFORACE_EEPROM_OFFSET + (i << 2) + 0] = 0xFF;
			ebs.data[UFORACE_EEPROM_OFFSET + (i << 2) + 1] = 0xFF;
			ebs.data[UFORACE_EEPROM_OFFSET + (i << 2) + 2] = 0xFF;
			ebs.data[UFORACE_EEPROM_OFFSET + (i << 2) + 3] = 0xFF;
		}
	}
	EepromWriteBlock(&ebs);
#endif
}

static void UfInsertScore(u16 score,const char* name)
{
	s8 i;
	s8 pos;

	pos = -1;
	for(i = 0; i < SCORE_COUNT; i++){
		if(score < g_scores[i].score){
			pos = i;
			break;
		}
	}
	if(pos < 0){
		return;
	}

	for(i = SCORE_COUNT - 1; i > pos; i--){
		g_scores[i] = g_scores[i - 1];
	}

	g_scores[pos].score = score;
	strncpy(g_scores[pos].name,name,3);
	g_scores[pos].name[3] = 0;
	UfSaveScores();
}

static void UfShowTextPopup(const char* text,u8 timer,UfoRaceState return_state)
{
	g_popup_text = text;
	g_popup_value = 0;
	g_popup_has_value = 0;
	g_popup_timer = timer;
	g_return_state = return_state;
	g_state = UFORACE_STATE_POPUP;
}

static void UfShowTimePopup(u16 value,u8 timer,UfoRaceState return_state)
{
	g_popup_text = str_time;
	g_popup_value = value;
	g_popup_has_value = 1;
	g_popup_timer = timer;
	g_return_state = return_state;
	g_state = UFORACE_STATE_POPUP;
}

static void UfSubmitScore(u16 score)
{
	s8 i;

	g_new_score_index = 0xFF;
	for(i = 0; i < SCORE_COUNT; i++){
		if(score < g_scores[i].score){
			g_new_score_index = (u8)i;
			break;
		}
	}

	g_popup_value = score;
	if(g_new_score_index != 0xFF){
		g_initials[0] = 'A';
		g_initials[1] = 'A';
		g_initials[2] = 'A';
		g_initials[3] = 0;
		g_initial_pos = 0;
		g_state = UFORACE_STATE_NEW_SCORE;
	}else{
		UfShowTimePopup(score,90,UFORACE_STATE_MENU);
	}
}

static void UfFinishLap(u16 score)
{
	g_player.lap_started = 0;
	g_player.lap_finished = 1;
	if(UfGhostPromoteCandidate(score)){
#if UFORACE_ENABLE_GHOST && UFORACE_ENABLE_GHOST_FILE
		UfGhostSaveLoadedToFile();
#endif
	}
	UfSubmitScore(score);
}

static u8 UfIsNetworkMode(void)
{
	return g_mode == UFORACE_MODE_LINK_CABLE || g_mode == UFORACE_MODE_UZENET;
}

static void UfStopNetwork(void)
{
	if(g_transport == UFORACE_TRANSPORT_SERIAL){
		SerialLink_Stop();
	}else if(g_transport == UFORACE_TRANSPORT_UZENET){
		UzeNet_Stop();
	}
	g_transport = UFORACE_TRANSPORT_NONE;
}

static void UfNetworkFailure(const char* text)
{
	UfStopNetwork();
	g_series.active = 0;
	UfShowTextPopup(text,90,UFORACE_STATE_MENU);
}

static const char* UfUzeNetErrorText(void)
{
	switch(UzeNet_GetError()){
		case UZENET_ERROR_NO_ESP: return str_no_module;
		case UZENET_ERROR_PROTOCOL: return str_protocol_error;
		case UZENET_ERROR_SERVER: return str_match_timeout;
		case UZENET_ERROR_CLOSED: return str_link_lost;
		default: return str_uzenet_error;
	}
}

static void UfResetPlayer(UfoRacePlayer* player,u8 player_id)
{
	if(g_series.active){ UfSeriesResetPlayer(player,player_id); return; }
	player->radius = 3;
	player->x = FX_FROM_INT(20);
	if(UfIsNetworkMode()){
		player->y = FX_FROM_INT(player_id == 0 ? 17 : 23);
	}else{
		player->y = FX_FROM_INT(20);
	}
	player->vx = 0;
	player->vy = 0;
	player->thrust = 0;
	player->angle_fp = 0;
	player->cam_x = 0;
	player->cam_y = 0;
	player->lap_time = 0;
	player->lap_started = 0;
	player->lap_finished = 0;
}

static void UfResetRun(void)
{
	UfResetPlayer(&g_players[0],0);
	UfResetPlayer(&g_players[1],1);
	g_network_frame = 0;
	g_link_lost_frames = 0;
	UfGhostBeginRun();
}

static void UfStartGame(UfoRaceMode mode)
{
	UfStopNetwork();
	g_series.active = 0;
	g_mode = mode;
	g_local_player_id = 0;
	UfResetRun();
	g_state = UFORACE_STATE_PLAY;
}

static void UfBeginNetworkRace(UfoRaceMode mode)
{
	g_mode = mode;
	UfResetRun();
	if(g_transport == UFORACE_TRANSPORT_SERIAL){
		SerialLink_BeginGameplay((u16)(g_network_seed ^ 0x5243U));
	}else if(g_transport == UFORACE_TRANSPORT_UZENET){
		UzeNet_BeginLevel();
	}
	UfSeriesBegin(g_transport == UFORACE_TRANSPORT_UZENET ? UzeNet_GetHumanMask() : 3,1);
}

static void UfStartLinkCable(void)
{
#if UFORACE_ENABLE_LINK_CABLE
	UfStopNetwork();
	g_series.active = 0;
	g_transport = UFORACE_TRANSPORT_SERIAL;
	g_mode = UFORACE_MODE_LINK_CABLE;
	g_connect_phase = 0;
	g_connect_wait = 0;
	g_link_lost_frames = 0;
	g_remote_network_token = 0;
	g_local_network_token = UfGenerateNetworkToken();
	g_network_seed = 0;
	SerialLink_Init();
	g_state = UFORACE_STATE_CONNECT;
#else
	UfShowTextPopup(str_link_lost,60,UFORACE_STATE_LINK_MENU);
#endif
}

static void UfStartUzeNet(void)
{
#if UFORACE_ENABLE_UZENET && WITH_UZENET
	UfStopNetwork();
	g_series.active = 0;
	g_transport = UFORACE_TRANSPORT_UZENET;
	g_mode = UFORACE_MODE_UZENET;
	g_connect_phase = 0;
	g_connect_wait = 0;
	g_link_lost_frames = 0;
	UzeNet_Start();
	g_state = UFORACE_STATE_CONNECT;
#else
	UfShowTextPopup(str_uzenet_error,60,UFORACE_STATE_LINK_MENU);
#endif
}

static void UfUpdatePlayerTime(u8 player_id)
{
	UfoRacePlayer* player = &g_players[player_id];
	u8 tile;

	if(player->lap_finished){
		return;
	}

	tile = UfGetTile((player->x >> FX_SHIFT) >> 4,(player->y >> FX_SHIFT) >> 4);
	if(tile == TILE_START){
		if(!player->lap_started){
			player->lap_started = 1;
			player->lap_time = 0;
		}else if(player->lap_time > 100){
			if(UfIsNetworkMode()){
				player->lap_started = 0;
				player->lap_finished = 1;
			}else if(player_id == g_local_player_id){
				UfFinishLap(player->lap_time);
			}
			return;
		}
	}

	if(player->lap_started){
		player->lap_time++;
	}
}

static void UfDrawWorld(void)
{
	s16 cam_px_x;
	s16 cam_px_y;
	s16 tx0;
	s16 ty0;
	s16 tx1;
	s16 ty1;
	s16 tx;
	s16 ty;
	s16 sx;
	s16 sy;
	u8 tile;
	const u8* sprite;

	cam_px_x = g_player.cam_x >> FX_SHIFT;
	cam_px_y = g_player.cam_y >> FX_SHIFT;

	tx0 = cam_px_x >> 4;
	ty0 = cam_px_y >> 4;
	tx1 = (cam_px_x + UFORACE_SCREEN_W - 1) >> 4;
	ty1 = (cam_px_y + UFORACE_SCREEN_H - 1) >> 4;

	for(ty = ty0; ty <= ty1; ty++){
		sy = (ty << 4) - cam_px_y;
		for(tx = tx0; tx <= tx1; tx++){
			tile = UfGetTile(tx,ty);
			if(tile > 15){
				continue;
			}
			sx = (tx << 4) - cam_px_x;
			sprite = UfGetSpritePtr(tile);
			UfBlitTileBits(sprite,sx,sy);
		}
	}
}

static volatile u16 g_render_frames,g_render_misses;
static volatile u8 g_render_max_ticks;
static u8 g_minimap_phase;
static void UfDrawMiniMap(void)
{
	s16 px;
	s16 py;
	s16 tile_x;
	s16 tile_y;
	s16 x;
	s16 y;

	/* Complementary checkerboards cover half the overlay per completed
	 * frame. Untouched pixels retain the freshly drawn world, producing
	 * temporal translucency without a cached map or another framebuffer.
	 * Toggle per draw: VSync parity can lock when rendering misses a VSync. */
	u8 phase = g_minimap_phase;
	g_minimap_phase ^= 1;
	for(u8 column = 0; column < 18; column++){
		u8 mask = ((column ^ phase) & 1) ? 0xaa : 0x55;
		sBuffer[column] &= (u8)~mask;
		sBuffer[column + UFORACE_PAGE_STRIDE] &= (u8)~mask;
		sBuffer[column + 2 * UFORACE_PAGE_STRIDE] &= (u8)~(mask & 3);
	}
	px = g_player.x >> FX_SHIFT;
	py = g_player.y >> FX_SHIFT;
	tile_y = (py / TILE_SIZE) - 8;
	for(y = 0; y < 16; y++, tile_y++){
		x = (y ^ phase) & 1;
		tile_x = (px / TILE_SIZE) - 8 + x;
		for(; x < 16; x += 2, tile_x += 2){
			if(UfGetTile(tile_x,tile_y) < 8){
				UfSetPixel(x + 1,y + 1,1);
			}
		}
	}
	UfSetPixel(9,9,0);

	if(g_series.active){
		for(u8 i=0;i<4;i++)if(i!=g_local_player_id){
			s16 mx=((g_players[i].x>>FX_SHIFT)/TILE_SIZE)-((px/TILE_SIZE)-8)+1;
			s16 my=((g_players[i].y>>FX_SHIFT)/TILE_SIZE)-((py/TILE_SIZE)-8)+1;
			if(mx>=1 && mx<=16 && my>=1 && my<=16)UfSetPixel(mx,my,0);
		}
	}else if(UfIsNetworkMode()){
		s16 remote_x = ((g_remote_player.x >> FX_SHIFT) / TILE_SIZE) -
					((px / TILE_SIZE) - 8) + 1;
		s16 remote_y = ((g_remote_player.y >> FX_SHIFT) / TILE_SIZE) -
					((py / TILE_SIZE) - 8) + 1;
		if(remote_x >= 1 && remote_x <= 16 && remote_y >= 1 && remote_y <= 16){
			UfSetPixel(remote_x,remote_y,0);
			UfSetPixel(remote_x + 1,remote_y,0);
			UfSetPixel(remote_x,remote_y + 1,0);
		}
	}
}

static void UfDrawRacer(const UfoRacePlayer* player,u8 remote)
{
	s16 x;
	s16 y;
	s16 hx;
	s16 hy;
	u8 angle;

	x = (player->x - g_player.cam_x) >> FX_SHIFT;
	y = (player->y - g_player.cam_y) >> FX_SHIFT;
	if(x < -16 || x >= UFORACE_SCREEN_W + 16 || y < -16 || y >= UFORACE_SCREEN_H + 16){
		return;
	}

	angle = UfPlayerAngle(player);
	UfFillCircle(x,y,player->radius,0);
	if(remote){
		UfFillCircle(x,y,1,1);
		hx = x + (UfCos(angle) * 4) / 256;
		hy = y + (UfSin(angle) * 4) / 256;
		UfDrawLine(x,y,hx,hy,0);
	}else{
		hx = x + (UfCos(angle) * 3) / 256;
		hy = y + (UfSin(angle) * 3) / 256;
		UfDrawLine(x,y,hx,hy,1);
	}
}

static void UfDrawPlayer(void)
{
	if(g_series.active){
		for(u8 i=0;i<4;i++) if(i!=g_local_player_id) UfDrawRacer(&g_players[i],1);
	}else if(UfIsNetworkMode()){
		UfDrawRacer(&g_remote_player,1);
	}
	UfDrawRacer(&g_player,0);
}

static void UfDrawPlayHud(void)
{
	if(g_series.active){
		UfFillRect(0,0,128,8,0);
		UfPrintAt(1,0,"P"); UfPrintNumAt(8,0,g_local_player_id+1);
		UfPrintAt(24,0,"L"); UfPrintNumAt(31,0,g_series.lap[g_local_player_id]<g_series.laps?g_series.lap[g_local_player_id]+1:g_series.laps);
		UfPrintAt(43,0,"/"); UfPrintNumAt(50,0,g_series.laps);
		UfPrintAt(75,0,"R"); UfPrintNumAt(82,0,g_series.round+1);
		UfPrintAt(94,0,"/"); UfPrintNumAt(101,0,g_series.selection&UF_GP_FLAG?3:1);
		return;
	}
	UfFillRect(0,UFORACE_SCREEN_H - 7,20,7,0);
	UfDrawNum3x5(1,UFORACE_SCREEN_H - 6,g_time_measure,1);
	if(UfIsNetworkMode()){
		UfFillRect(110,0,18,8,0);
		UfPrintAt(113,0,g_local_player_id == 0 ? str_p1 : str_p2);
	}
}

static void UfDrawMenu(void)
{
	static const char* const items[5] = {
		str_menu_time,
		str_menu_ghost,
		"GRAND PRIX",
		str_menu_link,
		str_menu_scores
	};
	u8 i;
	s16 x;
	s16 y;

	UfClearBlack();
	UfFrameRect(0,0,UFORACE_SCREEN_W,UFORACE_SCREEN_H,1);
	UfPrintCentered(6,str_title);

	for(i = 0; i < 5; i++){
		y = 15 + ((s16)i * 8);
		x = (UFORACE_SCREEN_W - UfTextWidth(items[i])) >> 1;
		UfPrintAt(x,y,items[i]);
		if(g_menu_sel == i){
			UfPrintAt(x - 8,y,">");
		}
	}

	UfPrintCentered(58,str_select);
}

static void UfDrawLinkMenu(void)
{
	static const char* const items[3] = {
		str_link_cable,
		str_uzenet,
		str_back
	};
	u8 i;
	s16 x;
	s16 y;

	UfClearBlack();
	UfFrameRect(0,0,UFORACE_SCREEN_W,UFORACE_SCREEN_H,1);
	UfPrintCentered(6,str_menu_link);
	for(i = 0; i < 3; i++){
		y = 22 + ((s16)i * 12);
		x = (UFORACE_SCREEN_W - UfTextWidth(items[i])) >> 1;
		UfPrintAt(x,y,items[i]);
		if(g_link_menu_sel == i){
			UfPrintAt(x - 8,y,">");
		}
	}
	UfPrintCentered(58,str_select);
}

static const char* UfUzeNetPhaseText(void)
{
	switch(UzeNet_GetPhase()){
		case UZENET_PHASE_ESP: return str_esp;
		case UZENET_PHASE_WIFI: return str_wifi;
		case UZENET_PHASE_SERVER: return str_server;
		case UZENET_PHASE_PLAYER: return str_player;
		case UZENET_PHASE_STARTING: return str_starting;
		default: return str_uzenet_error;
	}
}

static void UfDrawConnect(void)
{
	const char* phase = str_connecting;
	if(g_transport == UFORACE_TRANSPORT_UZENET && UzeNet_LobbyAvailable()){
		UfClearBlack(); UfFrameRect(0,0,128,64,1);
		UfPrintCentered(4,"UZENET LOBBY");
		for(u8 i=0;i<4;i++){
			if(i==UzeNet_GetLocalSlot())UfPrintAt(2,15+i*9,">");
			UfPrintAt(8,15+i*9,"P"); UfPrintNumAt(15,15+i*9,i+1);
			UfPrintAt(32,15+i*9,(UzeNet_GetHumanMask()&(1<<i)) ?
				((UzeNet_GetReadyMask()&(1<<i))?"READY":"JOINED") : "CPU / OPEN");
		}
		UfPrintCentered(55,"A READY  B CANCEL"); return;
	}

	if(g_transport == UFORACE_TRANSPORT_SERIAL){
		if(g_connect_phase == 0) phase = str_wait_cable;
		else if(g_connect_phase == 1) phase = str_exchange_seed;
		else phase = str_syncing;
	}else if(g_transport == UFORACE_TRANSPORT_UZENET){
		phase = UfUzeNetPhaseText();
	}

	UfClearBlack();
	UfFrameRect(0,0,UFORACE_SCREEN_W,UFORACE_SCREEN_H,1);
	UfPrintCentered(10,g_transport == UFORACE_TRANSPORT_UZENET ? str_uzenet : str_link_cable);
	UfPrintCentered(28,phase);
	UfPrintCentered(50,str_cancel);
}

static void UfDrawLinkResult(void)
{
	const char* result;
	if(g_link_winner == 2){
		result = str_draw;
	}else if(g_link_winner == g_local_player_id){
		result = str_you_win;
	}else{
		result = str_you_lose;
	}

	UfClearBlack();
	UfFrameRect(0,0,UFORACE_SCREEN_W,UFORACE_SCREEN_H,1);
	UfPrintCentered(6,result);
	UfPrintAt(20,22,str_p1);
	UfPrintNumAt(70,22,g_players[0].lap_time);
	UfPrintAt(20,34,str_p2);
	UfPrintNumAt(70,34,g_players[1].lap_time);
	UfPrintCentered(52,str_back);
}

static void UfDrawScores(void)
{
	u8 i;
	UfClearBlack();
	UfFrameRect(0,0,UFORACE_SCREEN_W,UFORACE_SCREEN_H,1);
	UfPrintCentered(4,str_best_times);
	for(i = 0; i < SCORE_COUNT; i++){
		UfPrintAt(12,14 + (i * 9),g_scores[i].score == EMPTY_SCORE ? str_dash : g_scores[i].name);
		if(g_scores[i].score != EMPTY_SCORE){
			UfPrintNumAt(80,14 + (i * 9),g_scores[i].score);
		}else{
			UfPrintAt(80,14 + (i * 9),str_dash);
		}
	}
	UfPrintAt(32,56,str_back);
}

static void UfDrawPopup(void)
{
	UfClearBlack();
	UfFrameRect(16,18,96,28,1);
	if(g_popup_text){
		UfPrintCentered(24,g_popup_text);
	}
	if(g_popup_has_value){
		UfPrintNumAt(58,34,g_popup_value);
	}else{
		UfPrintCentered(36,str_back);
	}
}

static void UfDrawNewScore(void)
{
	UfClearBlack();
	UfFrameRect(0,0,UFORACE_SCREEN_W,UFORACE_SCREEN_H,1);
	UfPrintCentered(4,str_new_hs);
	UfPrintNumAt(48,16,g_popup_value);
	UfPrintAt(50,28,str_name);
	UfPrintAt(54,38,g_initials);
	UfDrawLine(54 + (g_initial_pos * 6),46,58 + (g_initial_pos * 6),46,1);
	UfPrintAt(10,54,str_edit_name);
}

static void UfDrawPlay(void)
{
	UfClearWhite();
	UfDrawWorld();
	UfDrawMiniMap();
	UfDrawGhost();
	UfDrawPlayer();
	UfDrawPlayHud();
}

static void UfMenuUpdate(void)
{
	if(UfPressed(UFORACE_BTN_UP)){
		if(g_menu_sel == 0){
			g_menu_sel = 4;
		}else{
			g_menu_sel--;
		}
	}
	if(UfPressed(UFORACE_BTN_DOWN)){
		g_menu_sel++;
		if(g_menu_sel >= 5){
			g_menu_sel = 0;
		}
	}
	if(UfPressed(UFORACE_BTN_THRUST) || UfPressed(UFORACE_BTN_BRAKE)){
		switch(g_menu_sel){
			case 0:
				UfStartGame(UFORACE_MODE_TIME_ATTACK);
				break;
			case 1:
#if UFORACE_ENABLE_GHOST
				if(g_have_ghost){
					UfStartGame(UFORACE_MODE_VS_GHOST);
				}else{
					UfShowTextPopup(str_no_ghost,60,UFORACE_STATE_MENU);
				}
#else
				UfShowTextPopup(str_no_ghost,60,UFORACE_STATE_MENU);
#endif
				break;
			case 2:
				UfStopNetwork(); g_mode=UFORACE_MODE_GRAND_PRIX; g_local_player_id=0;
				UfSeriesBegin(1,1);
				break;
			case 3:
				g_link_menu_sel = 0;
				g_state = UFORACE_STATE_LINK_MENU;
				break;
			default:
				g_state = UFORACE_STATE_SCORES;
				break;
		}
	}
}

static void UfLinkMenuUpdate(void)
{
	if(UfPressed(UFORACE_BTN_UP)){
		if(g_link_menu_sel == 0) g_link_menu_sel = 2;
		else g_link_menu_sel--;
	}
	if(UfPressed(UFORACE_BTN_DOWN)){
		g_link_menu_sel++;
		if(g_link_menu_sel >= 3) g_link_menu_sel = 0;
	}
	if(UfPressed(UFORACE_BTN_BRAKE) || UfPressed(UFORACE_BTN_MENU)){
		g_state = UFORACE_STATE_MENU;
		return;
	}
	if(UfPressed(UFORACE_BTN_THRUST)){
		if(g_link_menu_sel == 0) UfStartLinkCable();
		else if(g_link_menu_sel == 1) UfStartUzeNet();
		else g_state = UFORACE_STATE_MENU;
	}
}

static void UfConnectUpdate(void)
{
	if(UfPressed(UFORACE_BTN_BRAKE) || UfPressed(UFORACE_BTN_MENU)){
		UfStopNetwork();
		g_state = UFORACE_STATE_LINK_MENU;
		return;
	}

	if(g_transport == UFORACE_TRANSPORT_UZENET){
		if(UzeNet_HasError()){
			UfNetworkFailure(UfUzeNetErrorText());
			return;
		}
		if(UzeNet_MatchStarted()){
			g_local_player_id = UzeNet_GetLocalSlot();
			g_network_seed = UzeNet_GetSeed();
			UfBeginNetworkRace(UFORACE_MODE_UZENET);
		}else if(UzeNet_LobbyAvailable() && UfPressed(UFORACE_BTN_THRUST)){
			UzeNet_Ready();
		}
		return;
	}

	if(g_transport != UFORACE_TRANSPORT_SERIAL){
		UfNetworkFailure(str_link_lost);
		return;
	}

	if(g_connect_phase == 0){
		SerialAutoConnectResult result;
		result = SerialLink_AutoConnect(g_local_network_token,&g_remote_network_token);
		if(result == SERIAL_AUTO_TOKEN_CLASH){
			g_local_network_token = UfGenerateNetworkToken();
			return;
		}
		if(result != SERIAL_AUTO_CONNECTED) return;
		g_local_player_id = g_local_network_token < g_remote_network_token ? 0 : 1;
		g_network_seed = g_local_player_id == 0 ? UfNextLocalRandom() : 0;
		g_connect_phase = 1;
		g_connect_wait = 0;
		SerialLink_ResetSync();
	}

	if(g_connect_phase == 1){
		SerialLink_Advertise(g_local_network_token);
		if(!SerialLink_ExchangeSeed(g_local_player_id == 0,&g_network_seed)){
			if(g_connect_wait < UFORACE_LINK_HANDSHAKE_TIMEOUT_FRAMES) g_connect_wait++;
			else UfNetworkFailure(str_link_lost);
			return;
		}
		g_connect_phase = 2;
		g_connect_wait = 0;
		SerialLink_BeginSync();
	}

	if(g_connect_phase == 2){
		if(!SerialLink_Sync()){
			if(g_connect_wait < UFORACE_LINK_HANDSHAKE_TIMEOUT_FRAMES) g_connect_wait++;
			else UfNetworkFailure(str_link_lost);
			return;
		}
		g_connect_phase = 3;
		g_connect_wait = UFORACE_SERIAL_SETTLE_FRAMES;
		return;
	}

	if(g_connect_phase == 3){
		(void)SerialLink_Sync();
		if(g_connect_wait){
			g_connect_wait--;
			return;
		}
		UfBeginNetworkRace(UFORACE_MODE_LINK_CABLE);
	}
}

static void UfLinkResultUpdate(void)
{
	if(UfPressed(UFORACE_BTN_THRUST) || UfPressed(UFORACE_BTN_BRAKE) || UfPressed(UFORACE_BTN_MENU)){
		g_state = UFORACE_STATE_MENU;
	}
}

static void UfScoresUpdate(void)
{
	if(UfPressed(UFORACE_BTN_THRUST) || UfPressed(UFORACE_BTN_BRAKE) || UfPressed(UFORACE_BTN_MENU)){
		g_state = UFORACE_STATE_MENU;
	}
}

static void UfPopupUpdate(void)
{
	if(g_popup_timer){
		g_popup_timer--;
	}
	if(!g_popup_timer || UfPressed(UFORACE_BTN_THRUST) || UfPressed(UFORACE_BTN_BRAKE) || UfPressed(UFORACE_BTN_MENU)){
		g_state = g_return_state;
	}
}

static void UfNewScoreUpdate(void)
{
	if(UfPressed(UFORACE_BTN_LEFT) && g_initial_pos > 0){
		g_initial_pos--;
	}
	if(UfPressed(UFORACE_BTN_RIGHT) && g_initial_pos < 2){
		g_initial_pos++;
	}
	if(UfPressed(UFORACE_BTN_UP)){
		if(g_initials[g_initial_pos] >= 'Z'){
			g_initials[g_initial_pos] = 'A';
		}else{
			g_initials[g_initial_pos]++;
		}
	}
	if(UfPressed(UFORACE_BTN_DOWN)){
		if(g_initials[g_initial_pos] <= 'A'){
			g_initials[g_initial_pos] = 'Z';
		}else{
			g_initials[g_initial_pos]--;
		}
	}
	if(UfPressed(UFORACE_BTN_THRUST) || UfPressed(UFORACE_BTN_BRAKE)){
		UfInsertScore(g_popup_value,g_initials);
		g_state = UFORACE_STATE_SCORES;
	}
}

static void UfUpdatePlayerPhysics(UfoRacePlayer* player,u16 input)
{
	u8 tile;
	s16 sinv;
	s16 cosv;
	s32 cam_target_x;
	s32 cam_target_y;
	s16 px;
	s16 py;
	u8 angle;

	if(UfInputHeld(input,UFORACE_BTN_RIGHT)){
		player->angle_fp += UFORACE_TURN_ADD;
	}
	if(UfInputHeld(input,UFORACE_BTN_LEFT)){
		player->angle_fp -= UFORACE_TURN_ADD;
	}
	if(UfInputHeld(input,UFORACE_BTN_THRUST)){
		player->thrust += UFORACE_THRUST_ADD;
	}
	if(UfInputHeld(input,UFORACE_BTN_BRAKE)){
		player->thrust = UfFxMul(player->thrust,UFORACE_BRAKE_MUL);
		player->vx = UfFxMul(player->vx,UFORACE_BRAKE_MUL);
		player->vy = UfFxMul(player->vy,UFORACE_BRAKE_MUL);
	}

	px = player->x >> FX_SHIFT;
	py = player->y >> FX_SHIFT;
	tile = UfGetTile(px >> 4,py >> 4);

	switch(tile){
		case TILE_ROAD:
			player->thrust = UfFxMul(player->thrust,UFORACE_ROAD_THRUST_MUL);
			player->vx = UfFxMul(player->vx,UFORACE_ROAD_VEL_MUL);
			player->vy = UfFxMul(player->vy,UFORACE_ROAD_VEL_MUL);
			break;
		case TILE_SAND:
			player->thrust = UfFxMul(player->thrust,UFORACE_SAND_THRUST_MUL);
			player->vx = UfFxMul(player->vx,UFORACE_SAND_VEL_MUL);
			player->vy = UfFxMul(player->vy,UFORACE_SAND_VEL_MUL);
			break;
		case TILE_ICE:
			player->thrust = UfFxMul(player->thrust,UFORACE_ICE_THRUST_MUL);
			break;
		default:
			player->thrust = UfFxMul(player->thrust,UFORACE_ROAD_THRUST_MUL);
			player->vx = UfFxMul(player->vx,UFORACE_ROAD_VEL_MUL);
			player->vy = UfFxMul(player->vy,UFORACE_ROAD_VEL_MUL);
			break;
	}

	switch(tile){
		case TILE_POWER_RIGHT:
			player->vx += UFORACE_ACCEL_PUSH;
			break;
		case TILE_START:
			player->vx += g_series.active && (g_series.track&4) ? -UFORACE_ACCEL_PUSH : UFORACE_ACCEL_PUSH;
			break;
		case TILE_POWER_DOWN:
			player->vy += UFORACE_ACCEL_PUSH;
			break;
		case TILE_POWER_LEFT:
			player->vx -= UFORACE_ACCEL_PUSH;
			break;
		case TILE_POWER_UP:
			player->vy -= UFORACE_ACCEL_PUSH;
			break;
	}

	angle = UfPlayerAngle(player);
	sinv = UfSin(angle);
	cosv = UfCos(angle);
	player->vx += UfFxMul(cosv,player->thrust);
	player->vy += UfFxMul(sinv,player->thrust);

	player->vx = UfClampS16(player->vx,-(FX_ONE * 8),FX_ONE * 8);
	player->vy = UfClampS16(player->vy,-(FX_ONE * 8),FX_ONE * 8);
	player->thrust = UfClampS16(player->thrust,0,FX_ONE * 2);

	player->x += player->vx;
	px = player->x >> FX_SHIFT;
	py = player->y >> FX_SHIFT;
	tile = UfGetTile(px >> 4,py >> 4);
	if(tile >= 8){
		player->x -= player->vx;
		if(tile == TILE_BOUNCER){
			player->vx = player->vx >= 0 ? -UFORACE_BOUNCER_SPEED : UFORACE_BOUNCER_SPEED;
		}else{
			player->vx = -UfFxMul(player->vx,UFORACE_WALL_BOUNCE_MUL);
		}
		player->thrust = UfFxMul(player->thrust,UFORACE_WALL_BOUNCE_MUL);
	}

	player->y += player->vy;
	px = player->x >> FX_SHIFT;
	py = player->y >> FX_SHIFT;
	tile = UfGetTile(px >> 4,py >> 4);
	if(tile >= 8){
		player->y -= player->vy;
		if(tile == TILE_BOUNCER){
			player->vy = player->vy >= 0 ? -UFORACE_BOUNCER_SPEED : UFORACE_BOUNCER_SPEED;
		}else{
			player->vy = -UfFxMul(player->vy,UFORACE_WALL_BOUNCE_MUL);
		}
		player->thrust = UfFxMul(player->thrust,UFORACE_WALL_BOUNCE_MUL);
	}

	cam_target_x = player->x + (UfFxMul(cosv,player->thrust) << 6) - FX_FROM_INT(UFORACE_SCREEN_W / 2);
	cam_target_y = player->y + (UfFxMul(sinv,player->thrust) << 6) - FX_FROM_INT(UFORACE_SCREEN_H / 2);
	player->cam_x = (player->cam_x * 3 + cam_target_x) / 4;
	player->cam_y = (player->cam_y * 3 + cam_target_y) / 4;

	if(player->cam_x < 0) player->cam_x = 0;
	if(player->cam_y < 0) player->cam_y = 0;
	if(player->cam_x > ((s32)((WORLD_W * TILE_SIZE) - UFORACE_SCREEN_W) << FX_SHIFT)){
		player->cam_x = ((s32)((WORLD_W * TILE_SIZE) - UFORACE_SCREEN_W) << FX_SHIFT);
	}
	if(player->cam_y > ((s32)((WORLD_H * TILE_SIZE) - UFORACE_SCREEN_H) << FX_SHIFT)){
		player->cam_y = ((s32)((WORLD_H * TILE_SIZE) - UFORACE_SCREEN_H) << FX_SHIFT);
	}
}

static void UfFinishNetworkRace(void)
{
	if(g_players[0].lap_finished && g_players[1].lap_finished){
		if(g_players[0].lap_time < g_players[1].lap_time) g_link_winner = 0;
		else if(g_players[1].lap_time < g_players[0].lap_time) g_link_winner = 1;
		else g_link_winner = 2;
	}else{
		g_link_winner = g_players[0].lap_finished ? 0 : 1;
	}
	UfStopNetwork();
	g_state = UFORACE_STATE_LINK_RESULT;
}

static void UfUpdatePlay(void)
{
	if(g_series.active){ UfSeriesUpdate(); return; }
	if(!UfIsNetworkMode()){
		if(UfPressed(UFORACE_BTN_MENU)){
			g_state = UFORACE_STATE_MENU;
			return;
		}
		UfUpdatePlayerPhysics(&g_player,g_btn_cur);
		UfUpdatePlayerTime(g_local_player_id);
		if(g_state == UFORACE_STATE_PLAY){
			UfGhostRecordStep();
		}
		return;
	}

	{
		u8 local_input;
		u8 remote_input;
		s8 local_turn;
		s8 remote_turn;
		u8 input0;
		u8 input1;
		u8 ready;

		if(g_transport == UFORACE_TRANSPORT_UZENET && UzeNet_HasError()){
			UfNetworkFailure(UfUzeNetErrorText());
			return;
		}

		local_input = remote_input = 0;
		local_turn = remote_turn = 0;
		if(g_transport == UFORACE_TRANSPORT_UZENET){
			ready = UzeNet_ExchangeInputs(g_network_frame,UfPackNetworkInput(g_btn_cur),0,
				&local_input,&local_turn,&remote_input,&remote_turn);
		}else{
			ready = SerialLink_ExchangeInputs(g_network_frame,UfPackNetworkInput(g_btn_cur),0,
				&local_input,&local_turn,&remote_input,&remote_turn);
		}

		if(!ready){
			if(g_link_lost_frames < UFORACE_LINK_TIMEOUT_FRAMES){
				g_link_lost_frames++;
			}else{
				UfNetworkFailure(str_link_lost);
			}
			return;
		}
		g_link_lost_frames = 0;

		if(g_local_player_id == 0){
			input0 = local_input;
			input1 = remote_input;
		}else{
			input0 = remote_input;
			input1 = local_input;
		}

		if((input0 | input1) & UFORACE_NET_MENU){
			UfStopNetwork();
			g_state = UFORACE_STATE_MENU;
			return;
		}

		UfUpdatePlayerPhysics(&g_players[0],UfUnpackNetworkInput(input0));
		UfUpdatePlayerPhysics(&g_players[1],UfUnpackNetworkInput(input1));
		UfUpdatePlayerTime(0);
		UfUpdatePlayerTime(1);
		g_network_frame++;

		if(g_players[0].lap_finished || g_players[1].lap_finished){
			UfFinishNetworkRace();
		}
	}
}

#include "UfoRaceSeries.inc"

void UfoRaceMain(void)
{
#ifdef __AVR__
	UZENET_ROM_IDENTITY_KEEP(uforace_official_identity);
#endif
	SetPalette(0xff,0x00);
	ClearVram();
	ClearDisplayBuffer();
	Display();
#if UFORACE_ENABLE_UZENET && WITH_UZENET
	UzeNet_Stop();
#endif
#if UFORACE_ENABLE_GHOST
	SpiRamInit();
#endif
	SerialLink_Reset();
	g_local_random_state = GetTrueRandomSeed();
	if(g_local_random_state == 0) g_local_random_state = 0xace1;
	UfLoadScores();
	UfGhostResetLoaded();
#if UFORACE_ENABLE_GHOST && UFORACE_ENABLE_GHOST_FILE
	UfGhostLoadFromFile();
#endif
	g_menu_sel = 0;
	g_state = UFORACE_STATE_MENU;
	g_btn_cur = 0;
	g_btn_prev = 0;

	for(;;){
		WaitVsync(1);
		u16 render_start=GetVsyncCounter();
		u8 measuring=g_series.active;
		g_btn_prev = g_btn_cur;
		g_btn_cur = ReadJoypad(0);

		if(g_transport == UFORACE_TRANSPORT_UZENET){
			UzeNet_Update();
		}

		switch(g_state){
			case UFORACE_STATE_MENU: UfMenuUpdate(); break;
			case UFORACE_STATE_LINK_MENU: UfLinkMenuUpdate(); break;
			case UFORACE_STATE_CONNECT: UfConnectUpdate(); break;
			case UFORACE_STATE_PLAY: UfUpdatePlay(); break;
			case UFORACE_STATE_LINK_RESULT: UfLinkResultUpdate(); break;
			case UFORACE_STATE_SCORES: UfScoresUpdate(); break;
			case UFORACE_STATE_POPUP: UfPopupUpdate(); break;
			case UFORACE_STATE_NEW_SCORE: UfNewScoreUpdate(); break;
			case UFORACE_STATE_EVENT_SETUP:
			case UFORACE_STATE_EVENT_PREVIEW:
			case UFORACE_STATE_EVENT_SYNC:
			case UFORACE_STATE_EVENT_READY:
			case UFORACE_STATE_EVENT_COUNTDOWN:
			case UFORACE_STATE_EVENT_RESULT: UfSeriesUpdate(); break;
		}

		switch(g_state){
			case UFORACE_STATE_MENU: UfDrawMenu(); break;
			case UFORACE_STATE_LINK_MENU: UfDrawLinkMenu(); break;
			case UFORACE_STATE_CONNECT: UfDrawConnect(); break;
			case UFORACE_STATE_PLAY: UfDrawPlay(); break;
			case UFORACE_STATE_LINK_RESULT: UfDrawLinkResult(); break;
			case UFORACE_STATE_SCORES: UfDrawScores(); break;
			case UFORACE_STATE_POPUP: UfDrawPopup(); break;
			case UFORACE_STATE_NEW_SCORE: UfDrawNewScore(); break;
			case UFORACE_STATE_EVENT_SETUP:
			case UFORACE_STATE_EVENT_PREVIEW:
			case UFORACE_STATE_EVENT_SYNC:
			case UFORACE_STATE_EVENT_READY:
			case UFORACE_STATE_EVENT_COUNTDOWN:
			case UFORACE_STATE_EVENT_RESULT: UfSeriesDraw(); break;
		}
		Display();
		if(measuring && g_series.active){
			u16 ticks=GetVsyncCounter()-render_start;
			g_render_frames++;
			if(GetVsyncFlag())g_render_misses++;
			if(ticks>g_render_max_ticks)g_render_max_ticks=ticks>255?255:ticks;
		}
	}
}

int main(void)
{
	UfoRaceMain();
	return 0;
}
