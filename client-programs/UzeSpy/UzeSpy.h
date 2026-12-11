#ifndef UZESPY_H
#define UZESPY_H

#include <avr/pgmspace.h>
#include <stdint.h>
#include <uzebox.h>

/* ---------------------------
	Mode 80 geometry
--------------------------- */

#ifndef US_W
#define US_W	86
#endif
#ifndef US_H
#define US_H	26
#endif

extern u8 vram[];

/*
	Some displays crop the leftmost/rightmost tile columns in Mode 80.
	We render only within the “safe” band: physical x = 1..US_W-2.
	All UI drawing code should use x in [0 .. US_VIS_W-1] and it will map
	to physical x = US_X0 + x.
*/
#define US_X0		((u8)1)
#define US_X1		((u8)(US_W - 2))
#define US_VIS_W	((u8)(US_W - 2))

/* ---------------------------
	UI layout (y coords are physical)
--------------------------- */

#define US_TAB_Y		((u8)0)
#define US_DIV_Y		((u8)1)
#define US_CONTENT_Y0		((u8)2)
#define US_CONTENT_Y1		((u8)23)
#define US_INPUT_Y		((u8)24)
#define US_STATUS_Y		((u8)25)

#define US_CONTENT_ROWS		((u8)(US_CONTENT_Y1 - US_CONTENT_Y0 + 1))

/*
	Chat rendering uses one full content row per line.
	Columns are safe-band width (US_VIS_W), not physical US_W.
*/
#define US_CHAT_ROWS		US_CONTENT_ROWS
#define US_CHAT_COLS		US_VIS_W

/* ---------------------------
	Room framing (client-side)
--------------------------- */

/* Room tunnel frame: [0xF0|tid][len:u8][payload...] */
#define ROOM_FRAME_TUNNEL_MASK		0xF0
#define ROOM_FRAME_TUNNEL_PREFIX	0xF0
#define ROOM_MAX_FRAME_PAYLOAD		255

/* Tunnel IDs (match uzenet-room-server.h) */
#define TUNNEL_CHAT		0
#define TUNNEL_SIDELOAD		4

/* ---------------------------
	Chat protocol (TUNNEL_CHAT)
--------------------------- */

#define CHAT_CMD_SEND		0x01
#define CHAT_EVT_LINE		0x81
/* TX: [01][chan][len][text...] */
/* RX: [81][chan][uid_lo][uid_hi][len][text...] */

/* ---------------------------
	Sideload protocol (TUNNEL_SIDELOAD)
--------------------------- */

#define SL_CMD_LIST		0x01
#define SL_CMD_GET		0x02
#define SL_CMD_STAT		0x03

#define SL_R_LIST		0x81
#define SL_R_GET		0x82
#define SL_R_STAT		0x83

/* ---------------------------
	Tabs
--------------------------- */

enum{
	US_TAB_CHAT = 0,
	US_TAB_ROOMS,
	US_TAB_RADIO,
	US_TAB_FILES,
	US_TAB_SETTINGS,
	US_TAB_COUNT
};

/* ---------------------------
	Text input sizes
--------------------------- */

/* Chat message cap (wire payload comfortable) */
#ifndef US_EDIT_MAX
#define US_EDIT_MAX		240
#endif

/* Room tab filter/search line */
#ifndef US_ROOMS_EDIT_MAX
#define US_ROOMS_EDIT_MAX	48
#endif

/* Files tab path line */
#ifndef US_FILES_EDIT_MAX
#define US_FILES_EDIT_MAX	96
#endif
#ifndef US_RADIO_EDIT_MAX
#define US_RADIO_EDIT_MAX	48
#endif

/* ---------------------------
	SPI RAM layout (bank 0: UzeSpy UI)
--------------------------- */

#ifndef US_SPIRAM_BANK
#define US_SPIRAM_BANK 0
#endif

/*
	Network.c owns the low bank-0 area through roughly 0x2900 when
	UN_RX_SPIR_SIZE=8192.  Keep all UzeSpy UI state above 0x3000 so chat/edit
	buffers never collide with UzeNet TX/RX scratch space.

	0x3000  Chat edit buffer (US_EDIT_MAX)
	0x3100  Rooms edit buffer
	0x3180  Files edit buffer
	0x3200  Chat ring meta + data (4096 bytes)
	0x4300  Virtual keyboard tile save area
	0x4400  Radio search edit buffer
	0x4800  Global ROM catalog (64 x 64-byte records, through 0x57FF)
	0x5800  Global ROM updater status text

	SPI RAM bank 1 is normally reserved by Radio.c.  During a global ROM update,
	UzeSpy stops Radio and temporarily claims the entire bank to stage one fixed
	61,952-byte .uze image.  The combined build therefore requires >=128K.
*/

#define US_SPIR_CHAT_EDIT_BASE		0x3000
#define US_SPIR_ROOMS_EDIT_BASE		0x3100
#define US_SPIR_FILES_EDIT_BASE		0x3180

#define US_SPIR_CHAT_BASE		0x3200
#define US_SPIR_CHAT_SIZE		4096	/* power of 2 */

#define US_SPIR_CHAT_META		(US_SPIR_CHAT_BASE)
#define US_SPIR_CHAT_HEAD		(US_SPIR_CHAT_META + 0) /* u16 */
#define US_SPIR_CHAT_TAIL		(US_SPIR_CHAT_META + 2) /* u16 */
#define US_SPIR_CHAT_DATA		(US_SPIR_CHAT_META + 4)

#define US_CHAT_REC_MAX			250

#define US_SPIR_KBD_SAVE_BASE		0x4300
#define US_SPIR_KBD_SAVE_SIZE		256
#define US_SPIR_RADIO_EDIT_BASE		0x4400

#if ((US_SPIR_CHAT_SIZE & (US_SPIR_CHAT_SIZE-1)) != 0)
#error US_SPIR_CHAT_SIZE must be power of 2
#endif

/* ---------------------------
	Demo rooms
--------------------------- */

typedef struct{
	const char *name_p;	/* PROGMEM string */
	const char *rom_p;	/* PROGMEM string (8 chars) */
	u8 players;
	u8 max_players;
	u8 st;			/* 0=open 1=armed 2=run */
} us_room_demo_t;

#endif /* UZESPY_H */
