#include <stdbool.h>
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <stdint.h>
#include <string.h>

#include <uzebox.h>
#include "spiram.h"
#include "keyboard.h"
#include "Network.h"
#include "Radio.h"
#include "RomUpdater.h"
#include "Rooms.h"
#include "UzeSpy.h"
#include "uzenet_rom_identity.h"

#ifndef UZESPY_BUILD
#define UZESPY_BUILD 1UL
#endif

#define UZESPY_ROOM_ROM_ID "UZESPY00"
const char UN_ROM_IDENTIFIER[] PROGMEM = UZESPY_ROOM_ROM_ID;

/* Machine-readable official-release identity verified by the UzeNet admin
 * uploader. The shared macro guarantees the exact 20-byte little-endian format. */
UZENET_ROM_IDENTITY_DEFINE(UZESPY_RELEASE_MARKER, UZESPY_ROOM_ROM_ID, UZESPY_BUILD);

static void KeepReleaseMarker(void){
    UZENET_ROM_IDENTITY_KEEP(UZESPY_RELEASE_MARKER);
}

static u8 keyboard_seen; /* Latched only after decoded physical keyboard input. */
static u8 dirty_tabs = 1;
static u8 dirty_content = 1;
static u8 dirty_input = 1;
static u8 dirty_status = 1;

static u8 last_tab = 0xFF;
static u8 last_chat_scroll = 0xFF;

/* ---------------------------
	VRAM helpers (Mode 80 text)
	VRAM stores ASCII directly
	We avoid physical x=0 and x=US_W-1 (cropped on some displays)
--------------------------- */

#define US_TILE_SPACE	((u8)' ')

static inline u8 AsciiTile(char c){
	if((u8)c < 32) c = ' ';
	if((u8)c > 126) c = '?';
	return (u8)c;
}

/* SAFE X: 0..US_VIS_W-1 maps to physical x = US_X0 + x */
static inline u16 VramOfs(u8 x, u8 y){
	return (u16)y * (u16)US_W + (u16)US_X0 + (u16)x;
}

static inline u8 VramGet(u8 x, u8 y){
	if(x >= US_VIS_W || y >= US_H) return US_TILE_SPACE;
	return vram[VramOfs(x, y)];
}

static inline void VramSet(u8 x, u8 y, u8 t){
	if(x >= US_VIS_W || y >= US_H) return;
	vram[VramOfs(x, y)] = t;
}

static void VramClearRow(u8 y){
	u16 o = (u16)y * (u16)US_W + (u16)US_X0;
	for(u8 x=0; x<US_VIS_W; x++)
		vram[o + x] = US_TILE_SPACE;
}

static void VramClearAllVisible(void){
	for(u8 y=0; y<US_H; y++)
		VramClearRow(y);
}

static inline u8 *VramRowPtr(u8 y){
	return &vram[(u16)y * (u16)US_W + (u16)US_X0];
}

/* Write exactly US_VIS_W bytes to a row (ASCII already). */
static void VramBlitRow(u8 y, const u8 *src){
	u8 *d = VramRowPtr(y);
	for(u8 x=0; x<US_VIS_W; x++)
		d[x] = src[x];
}

static void PutChar(u8 x, u8 y, char c){
	VramSet(x, y, AsciiTile(c));
}

static void PutStr(u8 x, u8 y, const char *s){
	while(*s && x < US_VIS_W){
		PutChar(x++, y, *s++);
	}
}

static void PutStr_P(u8 x, u8 y, const char *p){
	char c;
	while((c = (char)pgm_read_byte(p++)) != 0 && x < US_VIS_W)
		PutChar(x++, y, c);
}

static void HLine(u8 y, char c){
	u8 t = AsciiTile(c);
	u16 o = (u16)y * (u16)US_W + (u16)US_X0;
	for(u8 x=0; x<US_VIS_W; x++)
		vram[o + x] = t;
}

static void BoxClearContent(void){
	for(u8 y=US_CONTENT_Y0; y<=US_CONTENT_Y1; y++)
		VramClearRow(y);
}

static u8 PutU16(u8 x, u8 y, u16 v){
	char rev[5];
	u8 n = 0;
	if(v == 0){ PutChar(x, y, '0'); return (u8)(x + 1); }
	while(v && n < sizeof(rev)){
		rev[n++] = (char)('0' + (v % 10));
		v = (u16)(v / 10);
	}
	while(n) PutChar(x++, y, rev[--n]);
	return x;
}

static u8 last_ready = 0xFF;
static u8 self_build_reported;
static u8 last_net_error;

static void NetStatusTick(void){
	u8 r = Uzenet_IsNetReady();
	if(last_net_error != uzenet_error){ last_net_error=uzenet_error; dirty_status=dirty_content=1; }
	if(r != last_ready){
		last_ready = r;
		dirty_status = 1;
		if(!r) self_build_reported = 0u;
	}
	/* One compact CHECK per authenticated connection reports this UzeSpy build
	 * to the updater/dashboard. Failure is harmless and retries on later frames. */
	if(r && !(self_build_reported & 1u) && RomUpdater_CheckSelf((u32)UZESPY_BUILD))
		self_build_reported |= 1u;
	else if(r && !(self_build_reported & 2u) && RomUpdater_RequestCatalog())
		self_build_reported |= 2u;
}

static void OnTunnelPayloadSpi(u8 tid, u16 spi_src, u8 n);
static void BoxClearContent(void);
static void Chat_PushStr_P(const char *p);

void Uzenet_OnTunnelFrame(u8 tid, u16 spi_src, u8 len){
	if(tid == US_TUNNEL_ROOMS){
		Rooms_OnFrame(spi_src,len);
		dirty_content = 1;
		return;
	}
	/* Tunnel 5 is the official ROM catalog/updater sidecar.  It is intentionally
	 * independent of Radio so ordinary games can be catalogued and updated. */
	if(tid == US_TUNNEL_ROMS){
		RomUpdater_OnTunnelFrameSpi(spi_src, len);
		if(!len || SpiRamReadU8(UN_SPIRAM_BANK,spi_src)!=(u8)'D')
			dirty_content = dirty_status = 1;
		return;
	}

	/* Radio is high-rate and already lives in SPI RAM.  The updater temporarily
	 * owns all of bank 1 while staging a ROM, so discard late radio frames until
	 * the verified update operation releases that bank. */
	if(tid == US_TUNNEL_RADIO){
		if(!RomUpdater_OwnsBank1()){
			u8 op = len ? SpiRamReadU8(UN_SPIRAM_BANK, spi_src) : 0;
			Radio_OnTunnelFrameSpi(spi_src, len);
			if(op != (u8)'A') dirty_content = dirty_status = 1;
		}else Radio_OnSuspendedFrameSpi(spi_src,len);
		return;
	}

	/* Chat/sideload traffic is also parsed in-place from SPI RAM.  Avoid the
	 * old 255-byte stack copy: Mode 80 + the PCM banks leave stack space at a
	 * premium, and the network parser has already closed its sequential SPI
	 * transaction before invoking this callback. */
	OnTunnelPayloadSpi(tid, spi_src, len);

}

/* ---------------------------
	SPI chat ring
	Record: [len:u8][bytes...]
	We store fixed-width lines: US_VIS_W bytes
--------------------------- */

#define US_LINE_COLS	US_VIS_W

static void Chat_Init(void){
	SpiRamWriteU8(US_SPIRAM_BANK, US_SPIR_CHAT_HEAD+0, 0);
	SpiRamWriteU8(US_SPIRAM_BANK, US_SPIR_CHAT_HEAD+1, 0);
	SpiRamWriteU8(US_SPIRAM_BANK, US_SPIR_CHAT_TAIL+0, 0);
	SpiRamWriteU8(US_SPIRAM_BANK, US_SPIR_CHAT_TAIL+1, 0);
}

static u16 Chat_GetHead(void){
	u16 h = SpiRamReadU8(US_SPIRAM_BANK, US_SPIR_CHAT_HEAD+0);
	h |= (u16)((u16)SpiRamReadU8(US_SPIRAM_BANK, US_SPIR_CHAT_HEAD+1) << 8);
	return h;
}

static u16 Chat_GetTail(void){
	u16 t = SpiRamReadU8(US_SPIRAM_BANK, US_SPIR_CHAT_TAIL+0);
	t |= (u16)((u16)SpiRamReadU8(US_SPIRAM_BANK, US_SPIR_CHAT_TAIL+1) << 8);
	return t;
}

static void Chat_SetHead(u16 h){
	SpiRamWriteU8(US_SPIRAM_BANK, US_SPIR_CHAT_HEAD+0, (u8)(h & 0xff));
	SpiRamWriteU8(US_SPIRAM_BANK, US_SPIR_CHAT_HEAD+1, (u8)(h >> 8));
}

static void Chat_SetTail(u16 t){
	SpiRamWriteU8(US_SPIRAM_BANK, US_SPIR_CHAT_TAIL+0, (u8)(t & 0xff));
	SpiRamWriteU8(US_SPIRAM_BANK, US_SPIR_CHAT_TAIL+1, (u8)(t >> 8));
}

static u16 Chat_Used(u16 h, u16 t){
	return (u16)((h - t) & (US_SPIR_CHAT_SIZE-1));
}

static u16 Chat_Free(u16 h, u16 t){
	return (u16)((US_SPIR_CHAT_SIZE-1) - Chat_Used(h, t));
}

static void Chat_MakeRoom(u16 need){
	u16 h = Chat_GetHead();
	u16 t = Chat_GetTail();

	while(Chat_Free(h, t) < need){
		if(h == t) break;

		u8 rlen = SpiRamReadU8(US_SPIRAM_BANK, (u16)(US_SPIR_CHAT_DATA + t));
		u16 adv = (u16)(1 + (u16)rlen);
		t = (u16)((t + adv) & (US_SPIR_CHAT_SIZE-1));
	}

	Chat_SetTail(t);
}

static void Chat_Push(const u8 *msg, u8 len){
	if(len == 0) return;
	if(len > US_CHAT_REC_MAX) len = US_CHAT_REC_MAX;

	u16 need = (u16)(1 + (u16)len);

	u16 h = Chat_GetHead();
	u16 t = Chat_GetTail();

	if(Chat_Free(h, t) < need){
		Chat_MakeRoom(need);
		h = Chat_GetHead();
		t = Chat_GetTail();
		if(Chat_Free(h, t) < need)
			return;
	}

	SpiRamWriteU8(US_SPIRAM_BANK, (u16)(US_SPIR_CHAT_DATA + h), len);
	h = (u16)((h + 1) & (US_SPIR_CHAT_SIZE-1));

	for(u8 i=0; i<len; i++){
		SpiRamWriteU8(US_SPIRAM_BANK, (u16)(US_SPIR_CHAT_DATA + h), msg[i]);
		h = (u16)((h + 1) & (US_SPIR_CHAT_SIZE-1));
	}

	Chat_SetHead(h);
	dirty_content = 1;
}

/* N=0 newest. */
static u8 Chat_ReadNthNewest(u8 n, u8 *dst, u8 cap){
	u16 h = Chat_GetHead();
	u16 t = Chat_GetTail();

	u16 pos_list[US_CHAT_ROWS];
	u8  len_list[US_CHAT_ROWS];
	u8  count = 0;

	u16 p = t;
	while(p != h && count < US_CHAT_ROWS){
		u8 rlen = SpiRamReadU8(US_SPIRAM_BANK, (u16)(US_SPIR_CHAT_DATA + p));
		pos_list[count] = p;
		len_list[count] = rlen;
		count++;
		p = (u16)((p + 1 + (u16)rlen) & (US_SPIR_CHAT_SIZE-1));
	}

	if(count == 0) return 0;
	if(n >= count) n = (u8)(count - 1);

	u8 idx = (u8)(count - 1 - n);
	u16 recp = pos_list[idx];
	u8 rlen = len_list[idx];

	if(rlen > cap) rlen = cap;

	recp = (u16)((recp + 1) & (US_SPIR_CHAT_SIZE-1));
	for(u8 i=0; i<rlen; i++){
		dst[i] = SpiRamReadU8(US_SPIRAM_BANK, (u16)(US_SPIR_CHAT_DATA + recp));
		recp = (u16)((recp + 1) & (US_SPIR_CHAT_SIZE-1));
	}

	return rlen;
}

static void Chat_PushStr_P(const char *p){
	u8 line[US_LINE_COLS];
	u8 n = 0;
	while(n < US_LINE_COLS){
		char c = (char)pgm_read_byte(p++);
		if(!c) break;
		if(c < 32 || c > 126) c = ' ';
		line[n++] = (u8)c;
	}
	while(n < US_LINE_COLS) line[n++] = ' ';
	Chat_Push(line, US_LINE_COLS);
}

/* ---------------------------
	Per-tab edit buffers (SPI)
--------------------------- */

typedef struct{
	u16	base;
	u8	max;
	u8	len;
	u8	cur;
	u8	chan;	/* chat only */
}us_edit_t;

static us_edit_t ed_chat  = { US_SPIR_CHAT_EDIT_BASE,  US_EDIT_MAX,       0, 0, 0 };
static us_edit_t ed_radio = { US_SPIR_RADIO_EDIT_BASE, US_RADIO_EDIT_MAX, 0, 0, 0 };

static u8 Ed_Get(const us_edit_t *e, u8 i){
	return SpiRamReadU8(US_SPIRAM_BANK, (u16)(e->base + i));
}
static void Ed_Set(const us_edit_t *e, u8 i, u8 v){
	SpiRamWriteU8(US_SPIRAM_BANK, (u16)(e->base + i), v);
}

static void Ed_Clear(us_edit_t *e){
	for(u16 i=0; i<e->max; i++)
		Ed_Set(e, (u8)i, 0);
	e->len = 0;
	e->cur = 0;
	dirty_input = 1;
}

static void Ed_Insert(us_edit_t *e, u8 ch){
	if(e->len >= e->max) return;
	if(e->cur > e->len) e->cur = e->len;

	for(u8 i=e->len; i>e->cur; i--)
		Ed_Set(e, i, Ed_Get(e, (u8)(i-1)));

	Ed_Set(e, e->cur, ch);
	e->len++;
	e->cur++;
	dirty_input = 1;
}

static void Ed_Backspace(us_edit_t *e){
	if(e->cur == 0) return;

	for(u8 i=(u8)(e->cur-1); (u8)(i+1) < e->len; i++)
		Ed_Set(e, i, Ed_Get(e, (u8)(i+1)));

	e->len--;
	e->cur--;
	Ed_Set(e, e->len, 0);
	dirty_input = 1;
}

static void Ed_Delete(us_edit_t *e){
	if(e->cur >= e->len) return;

	for(u8 i=e->cur; (u8)(i+1) < e->len; i++)
		Ed_Set(e, i, Ed_Get(e, (u8)(i+1)));

	e->len--;
	Ed_Set(e, e->len, 0);
	dirty_input = 1;
}

static void Ed_MoveLeft(us_edit_t *e){ if(e->cur) e->cur--; dirty_input = 1;}
static void Ed_MoveRight(us_edit_t *e){ if(e->cur < e->len) e->cur++; dirty_input = 1; }
static void Ed_Home(us_edit_t *e){ e->cur = 0; dirty_input = 1;}
static void Ed_End(us_edit_t *e){ e->cur = e->len; dirty_input = 1;}

/* ---------------------------
	Tabs + live rooms
--------------------------- */

static u8 g_tab = US_TAB_ROOMS;

static const char P_TAB0[] PROGMEM = "Chat";
static const char P_TAB1[] PROGMEM = "Games";
static const char P_TAB2[] PROGMEM = "Radio";
static const char P_TAB3[] PROGMEM = "ROMs";
static const char* const P_TABS[] PROGMEM = { P_TAB0, P_TAB1, P_TAB2, P_TAB3 };

static void DrawTabs(void){
	VramClearRow(US_TAB_Y);
	PutStr_P(1, US_TAB_Y, PSTR("UZESPY"));
	u8 x = 14;
	for(u8 i=0; i<US_TAB_COUNT; i++){
		const char *p = (const char*)pgm_read_word(&P_TABS[i]);
		PutChar(x++, US_TAB_Y, i == g_tab ? '[' : ' ');
		PutStr_P(x, US_TAB_Y, p);
		x = (u8)(x + (u8)strlen_P(p));
		PutChar(x++, US_TAB_Y, i == g_tab ? ']' : ' ');
		x += 3;
	}
	HLine(US_DIV_Y, '-');
}

static const char P_STATUS_CHAT[] PROGMEM = "(Start) send  (Select) keyboard  (Up/Down) scroll";
static const char P_STATUS_ROOMS[] PROGMEM = "(Up/Down) choose  (Start) select/play  (Y) refresh";
static const char P_STATUS_RADIO[] PROGMEM = "(Start) play/search  (A) pause  (B) stop  (Select) keyboard";
static const char P_STATUS_SETTINGS[] PROGMEM = "(A) play  (Start) update  (Y) refresh";

static const char *StatusMsgForTab_P(void){
	if(g_tab == US_TAB_CHAT) return P_STATUS_CHAT;
	if(g_tab == US_TAB_ROOMS) return P_STATUS_ROOMS;
	if(g_tab == US_TAB_RADIO) return P_STATUS_RADIO;
	return P_STATUS_SETTINGS;
}

static void DrawStatus_P(const char *msg){
	VramClearRow(US_STATUS_Y);
	PutStr_P(0, US_STATUS_Y, msg);

	const char *net=PSTR("Connecting");
	if(Uzenet_IsNetReady()) net=PSTR("Online");
	else if(uzenet_error) net=PSTR("Run UNTool");
	else if(uzenet_step==UN_STEP_IDLE_DISABLED) net=PSTR("Retrying");
	PutStr_P((u8)(US_VIS_W-14),US_STATUS_Y,net);
}

//debug
static void Rooms_MoveSel(s8 delta){
	Rooms_Move(delta);
	dirty_content = 1;
}

static void DrawRoomsTab(void){
	BoxClearContent();
	PutStr_P(0, US_CONTENT_Y0, PSTR(" ONLINE GAMES"));
	PutStr_P(0, (u8)(US_CONTENT_Y0+1), Rooms_Status_P());
	PutStr_P(0, (u8)(US_CONTENT_Y0+2), PSTR(" Match   Game                               Players    Status"));
	HLine((u8)(US_CONTENT_Y0+3), '-');
	u8 sel=Rooms_Selected(), count=Rooms_Count();
	u8 rows=(u8)((US_CONTENT_ROWS-6)/2);
	u8 top=sel>=rows ? (u8)(sel-rows+1) : 0;
	for(u8 r=0;r<rows && (u8)(top+r)<count;r++){
		us_room_t room;
		u8 idx=(u8)(top+r), y=(u8)(US_CONTENT_Y0+4+2*r);
		Rooms_Read(idx,&room);
		PutChar(0,y,idx==sel ? '>' : ' ');
		PutChar(1,y,room.id==Rooms_Chosen() ? '*' : ' ');
		PutU16(3,y,room.id);
		u16 catalog=RomUpdater_FindRom(room.rom);
		if(catalog!=65535u){
			char label[29]; RomUpdater_CopyLabel(catalog,label,sizeof(label)); PutStr(9,y,label);
		}else for(u8 i=0;i<8;i++) PutChar((u8)(9+i),y,room.rom[i]);
		u8 x=PutU16(44,y,room.players);
		PutChar(x++,y,'/'); PutU16(x,y,room.slots);
		PutStr_P(55,y,room.state==UB_PLAYING ? PSTR("RUNNING") : room.state==UB_FILLED ? PSTR("FULL") : room.state==UB_SYNCING ? PSTR("SYNCING") : room.state==UB_JOINABLE ? PSTR("JOINABLE") : PSTR("WAITING"));
	}
	PutStr_P(0, (u8)(US_CONTENT_Y1-1), PSTR("* Selected match: press (Start) again to play."));
}

/* ---------------------------
	Active editor routing
--------------------------- */

static us_edit_t *ActiveEd(void){
	if(g_tab == US_TAB_RADIO) return &ed_radio;
	return &ed_chat;
}


static u8 chat_scroll = 0;

static void OnTunnelPayloadSpi(u8 tid, u16 spi_src, u8 n){
	if(tid == TUNNEL_CHAT){
		if(n < 5) return;
		if(SpiRamReadU8(UN_SPIRAM_BANK, spi_src) != CHAT_EVT_LINE) return;

		u8 chan = SpiRamReadU8(UN_SPIRAM_BANK, (u16)(spi_src + 1u));
		u16 uid = (u16)SpiRamReadU8(UN_SPIRAM_BANK, (u16)(spi_src + 2u)) |
		          ((u16)SpiRamReadU8(UN_SPIRAM_BANK, (u16)(spi_src + 3u)) << 8);
		u8 tlen = SpiRamReadU8(UN_SPIRAM_BANK, (u16)(spi_src + 4u));
		if((u16)(5u + tlen) > n) return;

		u8 line[US_LINE_COLS];
		u8 pos = 0;

		{
			char tmp[8];
			u16 u = uid;
			u8 ti = 0;

			if(u == 0){
				tmp[ti++] = '0';
			}else{
				char rev[6];
				u8 ri = 0;
				while(u && ri < sizeof(rev)){
					rev[ri++] = (char)('0' + (u % 10));
					u = (u16)(u / 10);
				}
				while(ri) tmp[ti++] = rev[--ri];
			}

			for(u8 i=0; i<ti && pos<US_LINE_COLS; i++)
				line[pos++] = (u8)tmp[i];
		}

		if(pos < US_LINE_COLS) line[pos++] = ':';
		if(pos < US_LINE_COLS) line[pos++] = ' ';

		for(u8 i=0; i<tlen && pos<US_LINE_COLS; i++){
			u8 c = SpiRamReadU8(UN_SPIRAM_BANK, (u16)(spi_src + 5u + i));
			if(c < 32 || c > 126) c = ' ';
			line[pos++] = c;
		}

		while(pos < US_LINE_COLS) line[pos++] = ' ';

		(void)chan;
		Chat_Push(line, US_LINE_COLS);
		return;
	}

}


/* ---------------------------
	Tunnel TX
--------------------------- */

static void Chat_SendCurrentLine(void){
	if(ed_chat.len == 0) return;

	u8 pay[3 + US_EDIT_MAX];
	u8 n = 0;

	pay[n++] = CHAT_CMD_SEND;
	pay[n++] = ed_chat.chan;
	pay[n++] = ed_chat.len;

	for(u8 i=0; i<ed_chat.len; i++)
		pay[n++] = Ed_Get(&ed_chat, i);

	Uzenet_SendTunnelFrame(TUNNEL_CHAT, pay, n);
	Ed_Clear(&ed_chat);
}

/* ---------------------------
	Chat tab render
--------------------------- */

static void DrawChatTab(void){
	for(u8 r=0; r<US_CHAT_ROWS; r++){
		u8 y = (u8)(US_CONTENT_Y0 + r);
		if(y > US_CONTENT_Y1) break;

		u8 line[US_LINE_COLS];
		u8 len = Chat_ReadNthNewest((u8)(chat_scroll + (US_CHAT_ROWS - 1 - r)), line, US_LINE_COLS);

		if(len == 0){
			/* no record: blank row */
			for(u8 i=0; i<US_LINE_COLS; i++)
				line[i] = ' ';
		}else{
			/* ensure it's clean ASCII (chat already pads) */
			for(u8 i=0; i<US_LINE_COLS; i++){
				u8 c = line[i];
				if(c < 32 || c > 126) c = ' ';
				line[i] = c;
			}
		}

		VramBlitRow(y, line);
	}
}


/* ---------------------------
	Radio tab render
--------------------------- */

#define US_RADIO_VISIBLE_ROWS 13

static void DrawRadioTab(void){
	for(u8 y=US_CONTENT_Y0; y<=US_CONTENT_Y1; y++) VramClearRow(y);

	PutStr_P(0, US_CONTENT_Y0, PSTR(" RADIO"));
	if(!Radio_Available()){
		PutStr_P(0, (u8)(US_CONTENT_Y0+2), PSTR("Radio requires the second 64K SPI RAM bank (128K total)."));
		return;
	}

	if(Radio_IsPaused()) PutStr_P(18, US_CONTENT_Y0, PSTR("[PAUSED]"));
	else if(Radio_IsPlaying()) PutStr_P(18, US_CONTENT_Y0, PSTR("[PLAYING]"));
	else PutStr_P(18, US_CONTENT_Y0, PSTR("[IDLE]"));

	char text[64];
	PutStr_P(0, (u8)(US_CONTENT_Y0+1), PSTR("Status: "));
	Radio_CopyStatus(text, sizeof(text));
	PutStr(8, (u8)(US_CONTENT_Y0+1), text);

	PutStr_P(0, (u8)(US_CONTENT_Y0+2), PSTR("Playing: "));
	Radio_CopyCurrent(text, sizeof(text));
	PutStr(9, (u8)(US_CONTENT_Y0+2), text);

	PutStr_P(0, (u8)(US_CONTENT_Y0+3), PSTR("Track: "));
	Radio_CopyMetadata(text, sizeof(text));
	PutStr(7, (u8)(US_CONTENT_Y0+3), text);


	HLine((u8)(US_CONTENT_Y0+5), '-');
	u8 count = Radio_ListCount();
	u8 sel = Radio_Selected();
	u8 list_y = (u8)(US_CONTENT_Y0+6);
	u8 x;
	if(Radio_ListMode() == US_RADIO_LIST_FAVORITES){
		PutStr_P(0, list_y, PSTR(" YOUR FAVORITES "));
		x = PutU16(16, list_y, count ? (u16)(sel + 1u) : 0u);
		PutChar(x++, list_y, '/');
		x = PutU16(x, list_y, count);
		PutStr_P((u8)(x + 2u), list_y, PSTR("(X) remove  (Y) search results"));
	}else{
		PutStr_P(0, list_y, PSTR(" SEARCH RESULTS "));
		x = PutU16(16, list_y, count ? (u16)(sel + 1u) : 0u);
		PutChar(x++, list_y, '/');
		x = PutU16(x, list_y, count);
		PutStr_P((u8)(x + 2u), list_y, PSTR("(X) save  (Y) favorites"));
	}

	u16 top = 0;
	if(sel >= US_RADIO_VISIBLE_ROWS) top = (u8)(sel - (US_RADIO_VISIBLE_ROWS - 1));

	for(u8 r=0; r<US_RADIO_VISIBLE_ROWS; r++){
		u16 idx = (u16)(top + r);
		u8 y = (u8)(US_CONTENT_Y0 + 7 + r);
		if(y > US_CONTENT_Y1) break;
		if(idx >= count) continue;
		PutChar(0, y, (idx == sel) ? '>' : ' ');
		Radio_CopyEntry(idx, text, sizeof(text));
		PutStr(2, y, text);
	}

	PutStr_P(0, US_CONTENT_Y1, PSTR("Choose a station above, or type a search below."));
}


/* ---------------------------
	Global ROM updater (Settings tab)
--------------------------- */

#define US_ROM_VISIBLE_ROWS 15

static char RomStateGlyph(u8 state){
	if(state == US_ROM_STATE_CURRENT) return '=';
	if(state == US_ROM_STATE_UPDATE) return '!';
	if(state == US_ROM_STATE_MISSING) return '-';
	if(state == US_ROM_STATE_BADSIZE) return 'X';
	return '?';
}

static void DrawSettingsTab(void){
	BoxClearContent();
	PutStr_P(0, US_CONTENT_Y0, PSTR(" GAME LIBRARY"));
	PutStr_P(43, US_CONTENT_Y0, PSTR("Network setup: UNTool"));

	if(!RomUpdater_Available()){
		PutStr_P(0, (u8)(US_CONTENT_Y0+2), PSTR("ROMs require 128K SPI RAM."));
		return;
	}

	char text[64];
	PutStr_P(0, (u8)(US_CONTENT_Y0+1), PSTR("Status: "));
	RomUpdater_CopyStatus(text, sizeof(text));
	PutStr(8, (u8)(US_CONTENT_Y0+1), text);

	if(RomUpdater_OwnsBank1()){
		PutStr_P(0, (u8)(US_CONTENT_Y0+2), PSTR("Progress: "));
		(void)PutU16(10, (u8)(US_CONTENT_Y0+2), RomUpdater_Progress());
		PutChar(13, (u8)(US_CONTENT_Y0+2), '%');
		PutStr_P(17, (u8)(US_CONTENT_Y0+2), PSTR("Keep power on until verified."));
	}else{
		PutStr_P(0, (u8)(US_CONTENT_Y0+2), PSTR("    Game                                                SD file"));
	}

	HLine((u8)(US_CONTENT_Y0+3), '-');
	u16 count = RomUpdater_Count();
	u16 sel = RomUpdater_Selected();
	u16 top = 0;
	if(sel >= US_ROM_VISIBLE_ROWS) top = (u16)(sel - (US_ROM_VISIBLE_ROWS - 1));

	for(u8 r=0; r<US_ROM_VISIBLE_ROWS; r++){
		u16 idx = (u16)(top + r);
		u8 y = (u8)(US_CONTENT_Y0 + 4 + r);
		if(y >= US_CONTENT_Y1) break;
		if(idx >= count) continue;
		PutChar(0, y, (idx == sel) ? '>' : ' ');
		PutChar(2, y, RomStateGlyph(RomUpdater_State(idx)));
		RomUpdater_CopyLabel(idx, text, sizeof(text));
		PutStr(4, y, text);
		RomUpdater_CopyFilename(idx, text, sizeof(text));
		PutStr(56, y, text);
	}

	PutStr_P(0, US_CONTENT_Y1, PSTR("? unchecked  = current  ! update  - missing  X wrong size"));
}

/* ---------------------------
	Input line render (active tab)
--------------------------- */

static void DrawInput(void){
	VramClearRow(US_INPUT_Y);
	if(g_tab == US_TAB_SETTINGS){
		PutStr_P(0, US_INPUT_Y, PSTR("(L/R) change tab"));
		if(keyboard_seen) PutStr_P(20, US_INPUT_Y, PSTR("[Enter] update  [P] play  [R] refresh"));
		return;
	}

	if(g_tab == US_TAB_ROOMS){
		PutStr_P(0, US_INPUT_Y, PSTR("(L/R) change tab"));
		return;
	}
	us_edit_t *e = ActiveEd();

	if(g_tab == US_TAB_CHAT) PutStr_P(0, US_INPUT_Y, PSTR("> "));
	else if(g_tab == US_TAB_ROOMS) PutStr_P(0, US_INPUT_Y, PSTR("F: "));
	else if(g_tab == US_TAB_RADIO) PutStr_P(0, US_INPUT_Y, PSTR("Q: "));
	else PutStr_P(0, US_INPUT_Y, PSTR(": "));

	u8 vis_w = (u8)(US_VIS_W - 3);
	u8 start = 0;

	if(e->len > vis_w){
		if(e->cur >= vis_w)
			start = (u8)(e->cur - (vis_w - 1));
		else
			start = 0;

		if((u8)(start + vis_w) > e->len)
			start = (u8)(e->len - vis_w);
	}

	for(u8 x=0; x<vis_w; x++){
		u8 i = (u8)(start + x);
		char c = (i < e->len) ? (char)Ed_Get(e, i) : ' ';
		PutChar((u8)(3 + x), US_INPUT_Y, c);
	}

	u8 cx = 3;
	if(e->cur >= start)
		cx = (u8)(3 + (e->cur - start));
	if(cx >= US_VIS_W) cx = (u8)(US_VIS_W - 1);

	PutChar(cx, US_INPUT_Y, '^');
}

/* ---------------------------
	Mouse overlay (tile save/restore + blink)
--------------------------- */

static u8 mouse_enabled = 1;
static u8 mouse_x = 0, mouse_y = 0;
static u8 mouse_prev_x = 0, mouse_prev_y = 0;
static u8 mouse_saved = 0;
static u8 mouse_has_saved = 0;

static u8 mouse_tile_a = '^';
static u8 mouse_tile_b = '*';
static u8 mouse_blink = 0;

static u8 Mouse_IsCursorTile(u8 t){
	return (u8)((t == mouse_tile_a) || (t == mouse_tile_b));
}

static void Mouse_DrawOverlay(void){
	if(!mouse_enabled) return;

	mouse_blink++;

	u8 cur_tile = (mouse_blink & 4) ? mouse_tile_a : mouse_tile_b;

	/* if not moved, just blink at same position */
	if(mouse_has_saved && mouse_prev_x == mouse_x && mouse_prev_y == mouse_y){
		VramSet(mouse_x, mouse_y, cur_tile);
		return;
	}

	/* restore old only if it still contains our cursor tile */
	if(mouse_has_saved){
		u8 t = VramGet(mouse_prev_x, mouse_prev_y);
		if(Mouse_IsCursorTile(t)){
			VramSet(mouse_prev_x, mouse_prev_y, mouse_saved);
		}
		mouse_has_saved = 0;
	}

	mouse_prev_x = mouse_x;
	mouse_prev_y = mouse_y;

	mouse_saved = VramGet(mouse_x, mouse_y);
	mouse_has_saved = 1;

	VramSet(mouse_x, mouse_y, cur_tile);
}

/* ---------------------------
	Virtual keyboard (SELECT)
	Saves covered tiles to SPI and restores on close.
--------------------------- */

#define KBD_COLS	10
#define KBD_ROWS	5
#define KBD_KEY_STEP	2
#define KBD_REPEAT_DELAY	12
#define KBD_REPEAT_RATE	3

#define KBD_KEY_SHIFT	'^'
#define KBD_KEY_CAPS	'C'
#define KBD_KEY_ENTER	'E'
#define KBD_KEY_SPACE	'_'
#define KBD_KEY_BS		'<'

static u8 kbd_open = 0;
static u8 kbd_x0 = 0, kbd_y0 = 0, kbd_w = 0, kbd_h = 0;
static u16 kbd_spi_base = US_SPIR_KBD_SAVE_BASE;

static u8 kbd_drawn = 0;
static u8 kbd_last_sel_x = 0, kbd_last_sel_y = 0;
static u8 kbd_sel_x = 0, kbd_sel_y = 0;
static u8 kbd_last_blink = 0;
static u8 kbd_sel_char = 0;
static u8 kbd_blink = 0;

static u8 kbd_shift = 0;
static u8 kbd_caps = 0;
static u8 kbd_repeat_dir = 0;
static u8 kbd_repeat_count = 0;

static const char kbd_map[KBD_ROWS][KBD_COLS] PROGMEM = {
	{ 'q','w','e','r','t','y','u','i','o','p' },
	{ 'a','s','d','f','g','h','j','k','l','\'' },
	{ 'z','x','c','v','b','n','m',',','.','\\' },
	{ '1','2','3','4','5','6','7','8','9','0' },
	{ KBD_KEY_SHIFT, KBD_KEY_CAPS, KBD_KEY_SPACE, KBD_KEY_ENTER, KBD_KEY_BS, '-','=','/',';','\'' },
};

static u8 Kbd_GetKey(u8 ry, u8 rx){
	return (u8)pgm_read_byte(&kbd_map[ry][rx]);
}

static u8 Kbd_KeyScreenX(u8 rx){
	return (u8)(kbd_x0 + 1u + (u8)(rx * KBD_KEY_STEP));
}

static u8 Kbd_FirstDir(u8 mask){
	if(mask & BTN_LEFT) return BTN_LEFT;
	if(mask & BTN_RIGHT) return BTN_RIGHT;
	if(mask & BTN_UP) return BTN_UP;
	if(mask & BTN_DOWN) return BTN_DOWN;
	return 0;
}

static void Kbd_Move(u8 dir){
	if(dir == BTN_LEFT){
		kbd_sel_x = kbd_sel_x ? (u8)(kbd_sel_x - 1u) : (u8)(KBD_COLS - 1u);
	}else if(dir == BTN_RIGHT){
		kbd_sel_x++;
		if(kbd_sel_x >= KBD_COLS) kbd_sel_x = 0;
	}else if(dir == BTN_UP){
		kbd_sel_y = kbd_sel_y ? (u8)(kbd_sel_y - 1u) : (u8)(KBD_ROWS - 1u);
	}else if(dir == BTN_DOWN){
		kbd_sel_y++;
		if(kbd_sel_y >= KBD_ROWS) kbd_sel_y = 0;
	}
}

static u8 ApplyShift(u8 c){
	switch(c){
		case '1': return '!';
		case '2': return '@';
		case '3': return '#';
		case '4': return '$';
		case '5': return '%';
		case '6': return '^';
		case '7': return '&';
		case '8': return '*';
		case '9': return '(';
		case '0': return ')';
		case '-': return '_';
		case '=': return '+';
		case '[': return '{';
		case ']': return '}';
		case ';': return ':';
		case '\'': return '"';
		case ',': return '<';
		case '.': return '>';
		case '/': return '?';
		case '\\': return '|';
		default:  return c;
	}
}

static u8 Kbd_DisplayChar(u8 c){
	if(c == KBD_KEY_SHIFT || c == KBD_KEY_CAPS || c == KBD_KEY_ENTER ||
	   c == KBD_KEY_SPACE || c == KBD_KEY_BS) return c;

	if(c >= 'a' && c <= 'z'){
		if(kbd_caps ^ kbd_shift) c = (u8)(c - 32);
	}else if(kbd_shift){
		c = ApplyShift(c);
	}
	return c;
}

static void Kbd_SaveRect(void){
	SpiRamSeqWriteStart(US_SPIRAM_BANK, kbd_spi_base);
	for(u8 y=0; y<kbd_h; y++){
		for(u8 x=0; x<kbd_w; x++){
			SpiRamSeqWriteU8(VramGet((u8)(kbd_x0 + x), (u8)(kbd_y0 + y)));
		}
	}
	SpiRamSeqWriteEnd();
}

static void Kbd_RestoreRect(void){
	SpiRamSeqReadStart(US_SPIRAM_BANK, kbd_spi_base);
	for(u8 y=0; y<kbd_h; y++){
		for(u8 x=0; x<kbd_w; x++){
			VramSet((u8)(kbd_x0 + x), (u8)(kbd_y0 + y), SpiRamSeqReadU8());
		}
	}
	SpiRamSeqReadEnd();
}

static void Kbd_Open(void){
	kbd_w = (u8)(KBD_COLS * KBD_KEY_STEP + 2u);
	kbd_h = (u8)(KBD_ROWS + 2u);

	kbd_x0 = (u8)((US_VIS_W - kbd_w) / 2);
	kbd_y0 = (u8)(US_CONTENT_Y0 + 4);

	if((u8)(kbd_y0 + kbd_h - 1) > US_CONTENT_Y1)
		kbd_y0 = (u8)(US_CONTENT_Y1 - kbd_h + 1);

	Kbd_SaveRect();

	mouse_enabled = 0;
	mouse_has_saved = 0;

	kbd_open = 1;
	kbd_sel_x = 0;
	kbd_sel_y = 0;
	kbd_shift = 0;
	kbd_repeat_dir = 0;
	kbd_repeat_count = 0;
	kbd_blink = 0;
	kbd_drawn = 0;
	dirty_content = 1;
	dirty_input = 1;
	dirty_status = 1;
}

static void Kbd_Close(void){
	if(!kbd_open) return;

	Kbd_RestoreRect();

	kbd_open = 0;
	kbd_repeat_dir = 0;
	kbd_repeat_count = 0;
	mouse_enabled = 1;
	mouse_has_saved = 0;
	dirty_content = 1;
	dirty_input = 1;
	dirty_status = 1;
}

static void Kbd_Toggle(void){
	if(kbd_open) Kbd_Close();
	else Kbd_Open();
}

static void Kbd_DrawFull(void){
	if(!kbd_open) return;

	for(u8 y=0; y<kbd_h; y++)
		for(u8 x=0; x<kbd_w; x++)
			PutChar((u8)(kbd_x0 + x), (u8)(kbd_y0 + y), ' ');

	/* top/bottom border doubles as a compact joypad legend */
	for(u8 x=0; x<kbd_w; x++){
		PutChar((u8)(kbd_x0 + x), kbd_y0, '#');
		PutChar((u8)(kbd_x0 + x), (u8)(kbd_y0 + kbd_h - 1u), '#');
	}
	for(u8 y=1; y<(u8)(kbd_h-1u); y++){
		PutChar(kbd_x0, (u8)(kbd_y0 + y), '#');
		PutChar((u8)(kbd_x0 + kbd_w - 1u), (u8)(kbd_y0 + y), '#');
	}

	PutStr_P((u8)(kbd_x0 + 2u), kbd_y0, PSTR("(A)type (X)sp (B)bs"));
	PutStr_P((u8)(kbd_x0 + 2u), (u8)(kbd_y0 + kbd_h - 1u), PSTR("(Y)^ (ST)send (SEL)x"));

	/* keys are spaced one column apart for easier cursor tracking */
	for(u8 ry=0; ry<KBD_ROWS; ry++){
		for(u8 rx=0; rx<KBD_COLS; rx++){
			u8 c = Kbd_DisplayChar(Kbd_GetKey(ry, rx));
			PutChar(Kbd_KeyScreenX(rx), (u8)(kbd_y0 + 1u + ry), (char)c);
		}
	}
}

static void Kbd_DrawTick(void){
	if(!kbd_open){
		kbd_drawn = 0;
		return;
	}

	if(!kbd_drawn){
		Kbd_DrawFull();
		kbd_drawn = 1;
		kbd_last_sel_x = 0xFF;
		kbd_last_sel_y = 0xFF;
		kbd_last_blink = 0;
	}

	/* selection changed? restore old tile */
	if(kbd_last_sel_x != kbd_sel_x || kbd_last_sel_y != kbd_sel_y){
		if(kbd_last_sel_x != 0xFF){
			u8 ox = Kbd_KeyScreenX(kbd_last_sel_x);
			u8 oy = (u8)(kbd_y0 + 1 + kbd_last_sel_y);
			u8 oldc = Kbd_DisplayChar(Kbd_GetKey(kbd_last_sel_y, kbd_last_sel_x));
			PutChar(ox, oy, (char)oldc);
		}

		kbd_sel_char = Kbd_DisplayChar(Kbd_GetKey(kbd_sel_y, kbd_sel_x));
		kbd_last_sel_x = kbd_sel_x;
		kbd_last_sel_y = kbd_sel_y;
		kbd_last_blink = 0; /* force redraw */
	}

	/* blink only touches one tile */
	kbd_blink++;
	u8 blink_on = (u8)(kbd_blink & 1);

	if(blink_on != kbd_last_blink){
		u8 sx = Kbd_KeyScreenX(kbd_sel_x);
		u8 sy = (u8)(kbd_y0 + 1 + kbd_sel_y);
		PutChar(sx, sy, blink_on ? '*' : (char)kbd_sel_char);
		kbd_last_blink = blink_on;
	}
}
/* ---------------------------
	Actions
--------------------------- */

static void Active_Enter(void){
	if(g_tab == US_TAB_CHAT){
		Chat_SendCurrentLine();
		return;
	}
	if(g_tab == US_TAB_ROOMS){
		us_room_t room; Rooms_Read(Rooms_Selected(),&room);
		if(room.id && room.id==Rooms_Chosen()){
			g_tab=US_TAB_SETTINGS; RomUpdater_LaunchRom(room.rom);
		}else Rooms_Select();
		dirty_content = dirty_input = 1;
		return;
	}
	if(g_tab == US_TAB_RADIO){
		if(ed_radio.len){
			Radio_SearchFromSpi(US_SPIRAM_BANK, ed_radio.base, ed_radio.len);
			Ed_Clear(&ed_radio);
		}else{
			Radio_ActivateSelection();
		}
		dirty_content = dirty_status = 1;
		return;
	}
	if(g_tab == US_TAB_SETTINGS){
		RomUpdater_ActivateSelection();
		dirty_content = dirty_status = 1;
		return;
	}
}

/* ---------------------------
	Input handling
--------------------------- */

static u16 joy_prev = 0;

static void HandleInput(void){
	u16 j = ReadJoypad(0);
	u16 pressed = (u16)(j & (u16)~joy_prev);
	joy_prev = j;

	/* Toggle virtual keyboard */
	if((pressed & BTN_SELECT) && g_tab != US_TAB_SETTINGS && g_tab != US_TAB_ROOMS){
		Kbd_Toggle();
		return;
	}

	/* Virtual keyboard input: the common editing actions have direct joypad
	 * shortcuts so the cursor normally stays on letters/numbers. */
	if(kbd_open){
		u8 dir_now = (u8)(j & (BTN_LEFT | BTN_RIGHT | BTN_UP | BTN_DOWN));
		u8 dir_pressed = (u8)(pressed & (BTN_LEFT | BTN_RIGHT | BTN_UP | BTN_DOWN));
		u8 move = 0;

		if(dir_pressed){
			kbd_repeat_dir = Kbd_FirstDir(dir_pressed);
			kbd_repeat_count = KBD_REPEAT_DELAY;
			move = kbd_repeat_dir;
		}else if(!dir_now){
			kbd_repeat_dir = 0;
			kbd_repeat_count = 0;
		}else{
			if(!(dir_now & kbd_repeat_dir)){
				kbd_repeat_dir = Kbd_FirstDir(dir_now);
				kbd_repeat_count = KBD_REPEAT_DELAY;
			}else if(kbd_repeat_count){
				kbd_repeat_count--;
			}else{
				move = kbd_repeat_dir;
				kbd_repeat_count = (u8)(KBD_REPEAT_RATE - 1u);
			}
		}
		if(move) Kbd_Move(move);

		us_edit_t *e = ActiveEd();

		if(pressed & BTN_START){
			Active_Enter();
			kbd_shift = 0;
			Kbd_Close();
			return;
		}
		if(pressed & BTN_B){
			Ed_Backspace(e);
			return;
		}
		if(pressed & BTN_X){
			Ed_Insert(e, ' ');
			kbd_shift = 0;
			kbd_drawn = 0;
			return;
		}
		if(pressed & BTN_Y){
			kbd_shift ^= 1u;
			kbd_drawn = 0;
			return;
		}

		if(pressed & BTN_A){
			u8 c = Kbd_GetKey(kbd_sel_y, kbd_sel_x);

			if(c == KBD_KEY_SHIFT){
				kbd_shift ^= 1u;
				kbd_drawn = 0;
			}else if(c == KBD_KEY_CAPS){
				kbd_caps ^= 1u;
				kbd_drawn = 0;
			}else if(c == KBD_KEY_SPACE){
				Ed_Insert(e, ' ');
				kbd_shift = 0;
				kbd_drawn = 0;
			}else if(c == KBD_KEY_BS){
				Ed_Backspace(e);
			}else if(c == KBD_KEY_ENTER){
				Active_Enter();
				kbd_shift = 0;
				Kbd_Close();
			}else{
				u8 out = c;

				if(out >= 'a' && out <= 'z'){
					if(kbd_caps ^ kbd_shift) out = (u8)(out - 32);
				}else if(kbd_shift){
					out = ApplyShift(out);
				}

				Ed_Insert(e, out);
				kbd_shift = 0;
				kbd_drawn = 0;
			}
		}

		return;
	}

	/* Tab switch */
	if(pressed & BTN_SL){
		if(g_tab == 0) g_tab = (u8)(US_TAB_COUNT - 1);
		else g_tab--;
	}
	if(pressed & BTN_SR){
		g_tab++;
		if(g_tab >= US_TAB_COUNT) g_tab = 0;
	}

	/* Settings is a selection-only global ROM catalog; never let its keys edit
	 * the chat buffer through ActiveEd()'s fallback. */
	if(g_tab == US_TAB_SETTINGS){
		if(pressed & BTN_UP){ RomUpdater_MoveSelection(-1); dirty_content = 1; }
		if(pressed & BTN_DOWN){ RomUpdater_MoveSelection(+1); dirty_content = 1; }
		if(pressed & BTN_START){ RomUpdater_ActivateSelection(); dirty_content = dirty_status = 1; }
		if(pressed & BTN_A){ RomUpdater_LaunchSelection(); dirty_content = dirty_status = 1; }
		if(pressed & BTN_Y){ RomUpdater_Refresh(); dirty_content = dirty_status = 1; }
	}else if(g_tab == US_TAB_ROOMS){
		if(pressed & BTN_Y){ Rooms_Refresh(); dirty_content = 1; }
	}else if(g_tab == US_TAB_RADIO){
		if(pressed & BTN_LEFT) Ed_MoveLeft(&ed_radio);
		if(pressed & BTN_RIGHT) Ed_MoveRight(&ed_radio);
		if(pressed & BTN_B){
			if(ed_radio.len) Ed_Backspace(&ed_radio);
			else Radio_Stop();
		}
		if(pressed & BTN_Y){ Radio_ToggleList(); dirty_content = 1; }
		if(pressed & BTN_X){
			if(Radio_ListMode() == US_RADIO_LIST_FAVORITES)
				(void)Radio_DeleteSelectedFavorite();
			else
				(void)Radio_AddSelectionToFavorites();
			dirty_content = dirty_status = 1;
		}
		if(pressed & BTN_A){ Radio_TogglePause(); dirty_content = 1; }
	}else{
		us_edit_t *e = ActiveEd();
		if(pressed & BTN_LEFT) Ed_MoveLeft(e);
		if(pressed & BTN_RIGHT) Ed_MoveRight(e);
		if(pressed & BTN_B) Ed_Backspace(e);
		if(pressed & BTN_Y) Ed_Delete(e);
	}

	if(g_tab == US_TAB_CHAT){
		if(pressed & BTN_UP){
			if(chat_scroll < 200) chat_scroll++;
		}
		if(pressed & BTN_DOWN){
			if(chat_scroll) chat_scroll--;
		}
		if(pressed & BTN_START){
			Chat_SendCurrentLine();
		}
	}else if(g_tab == US_TAB_ROOMS){
		if(pressed & BTN_UP) Rooms_MoveSel(-1);
		if(pressed & BTN_DOWN) Rooms_MoveSel(+1);
		if(pressed & BTN_START) Active_Enter();
	}else if(g_tab == US_TAB_RADIO){
		if(pressed & BTN_UP){ Radio_MoveSelection(-1); dirty_content = 1; }
		if(pressed & BTN_DOWN){ Radio_MoveSelection(+1); dirty_content = 1; }
		if(pressed & BTN_START) Active_Enter();
	}else if(g_tab == US_TAB_SETTINGS){
		/* handled above */
	}else{
		/* other tabs later */
	}
}

/* ---------------------------
	SPI RAM detection banner
--------------------------- */

static void ShowSpiRamBanner(u8 banks){
	if(banks >= 2u) return;
	VramClearAllVisible();
	PutStr_P(0, US_CONTENT_Y0, PSTR("128K SPI RAM required."));
	DrawStatus_P(PSTR("HALT"));
	while(1) WaitVsync(60);
}

void VsyncRoutine(){
	KeyboardPoll();
}
/* ---------------------------
	Main
--------------------------- */
static void Mouse_MoveBy(s8 dx, s8 dy){
	s16 nx = (s16)mouse_x + (s16)dx;
	s16 ny = (s16)mouse_y + (s16)dy;

	if(nx < 0) nx = 0;
	if(ny < 0) ny = 0;
	if(nx >= (s16)US_VIS_W) nx = (s16)US_VIS_W - 1;
	if(ny >= (s16)US_H) ny = (s16)US_H - 1;

	mouse_x = (u8)nx;
	mouse_y = (u8)ny;

	/* ensure overlay draws */
	mouse_enabled = 1;
}

static void HandleKey(u8 k){
	us_edit_t *e = ActiveEd();

	/* Physical keyboard remains usable while the overlay is visible. */
	if(kbd_open){
		if(k == KB_ESC){ Kbd_Close(); return; }
		if(k == KB_ENTER){ Active_Enter(); Kbd_Close(); return; }
	}

	if(g_tab == US_TAB_ROOMS && k != KB_TAB){
		if(k == KB_ENTER) Active_Enter();
		else if(k == KB_UP) Rooms_MoveSel(-1);
		else if(k == KB_DOWN) Rooms_MoveSel(1);
		else if(k == 'r' || k == 'R' || k == KB_F5) Rooms_Refresh();
		dirty_content = dirty_input = 1;
		return;
	}

	/* Settings is a non-text ROM catalog.  Handle it before ActiveEd() can
	 * accidentally point at the chat editor. */
	if(g_tab == US_TAB_SETTINGS){
		if(k == 'p' || k == 'P'){ RomUpdater_LaunchSelection(); dirty_content = dirty_status = 1; return; }
		if(k == KB_ENTER){ RomUpdater_ActivateSelection(); dirty_content = dirty_status = 1; return; }
		if(k == KB_UP){ RomUpdater_MoveSelection(-1); dirty_content = 1; return; }
		if(k == KB_DOWN){ RomUpdater_MoveSelection(+1); dirty_content = 1; return; }
		if(k == 'r' || k == 'R' || k == KB_F5){ RomUpdater_Refresh(); dirty_content = dirty_status = 1; return; }
		if(k == KB_TAB){
			if(KeyboardGetModifiers() & KB_FLAG_SHIFT){ if(g_tab == 0) g_tab = (u8)(US_TAB_COUNT - 1); else g_tab--; }
			else { g_tab++; if(g_tab >= US_TAB_COUNT) g_tab = 0; }
			return;
		}
		return;
	}

	/* CTRL+arrows => move on-screen cursor instead of edit cursor */
	if(KeyboardGetModifiers() & KB_FLAG_CTRL){
		if(g_tab == US_TAB_RADIO && (k == 'f' || k == 'F')){
			Radio_ToggleList(); dirty_content = 1; return;
		}
		if(g_tab == US_TAB_RADIO && (k == 'p' || k == 'P')){
			Radio_TogglePause(); dirty_content = 1; return;
		}
		if(g_tab == US_TAB_RADIO && (k == 's' || k == 'S')){
			(void)Radio_AddSelectionToFavorites();
			dirty_content = dirty_status = 1; return;
		}
		if(g_tab == US_TAB_RADIO && (k == 'd' || k == 'D')){
			(void)Radio_DeleteSelectedFavorite();
			dirty_content = dirty_status = 1; return;
		}
		/* optional: SHIFT accelerates */
		s8 step = (KeyboardGetModifiers() & KB_FLAG_SHIFT) ? 5 : 1;

		switch(k){
			case KB_LEFT:  Mouse_MoveBy((s8)-step, 0); return;
			case KB_RIGHT: Mouse_MoveBy((s8)+step, 0); return;
			case KB_UP:    Mouse_MoveBy(0, (s8)-step); return;
			case KB_DOWN:  Mouse_MoveBy(0, (s8)+step); return;
			default: break;
		}
	}

	switch(k){
		case 0:
			return;

		case KB_ENTER:
			Active_Enter();
			return;

		case KB_BCKSP:
			Ed_Backspace(e);
			return;

		case KB_DEL:
			Ed_Delete(e);
			return;

		case KB_LEFT:
			Ed_MoveLeft(e);
			return;

		case KB_RIGHT:
			Ed_MoveRight(e);
			return;

		case KB_HOME:
			Ed_Home(e);
			return;

		case KB_END:
			Ed_End(e);
			return;

		case KB_UP:
			if(g_tab == US_TAB_CHAT){
				if(chat_scroll < 200) chat_scroll++;
			}else if(g_tab == US_TAB_ROOMS){
				Rooms_MoveSel(-1);
			}else if(g_tab == US_TAB_RADIO){
				Radio_MoveSelection(-1); dirty_content = 1;
			}
			return;

		case KB_DOWN:
			if(g_tab == US_TAB_CHAT){
				if(chat_scroll) chat_scroll--;
			}else if(g_tab == US_TAB_ROOMS){
				Rooms_MoveSel(+1);
			}else if(g_tab == US_TAB_RADIO){
				Radio_MoveSelection(+1); dirty_content = 1;
			}
			return;

		case KB_TAB:
			/* Shift+Tab = reverse tabs */
			if(KeyboardGetModifiers() & KB_FLAG_SHIFT){
				if(g_tab == 0) g_tab = (u8)(US_TAB_COUNT - 1);
				else g_tab--;
			}else{
				g_tab++;
				if(g_tab >= US_TAB_COUNT) g_tab = 0;
			}
			return;

		case KB_ESC:
			/* Optional: ESC closes VKBD if open handled above; otherwise could clear line */
			return;

		default:
			/* printable ASCII */
			if(k >= 32 && k <= 126){
				Ed_Insert(e, k);
			}
			return;
	}
}

static void UzeSpy_VsyncPoll(void){
	KeyboardPoll();
}

int main(void){
	KeepReleaseMarker();
	/* ClearVram() leaves zeros; for ASCII VRAM we want spaces */
	ClearVram();
	VramClearAllVisible();
	SetUserPostVsyncCallback(&UzeSpy_VsyncPoll);

	/* cursor tiles are ASCII */
	mouse_tile_a = '^';
	mouse_tile_b = '*';

	u8 bank_count = SpiRamInitGetSize();
	ShowSpiRamBanner(bank_count);

	Radio_Init(bank_count);
	RomUpdater_Init(bank_count);
	Rooms_Init();
	Uzenet_Init();
	/* Recover ordinary ROMs from the verified SD copy. Large dependency
	 * transfers retain their journal for an explicit network retry in Settings. */
	(void)RomUpdater_RecoverPending();
	dirty_status = 1;

	Chat_Init();
	Ed_Clear(&ed_chat);
	Ed_Clear(&ed_radio);

	/* Welcome and controller help */
	Chat_PushStr_P(PSTR("Welcome to UzeSpy"));
	Chat_PushStr_P(PSTR("(L/R) tabs. Games: (Start) select/play."));
	Chat_PushStr_P(PSTR("Chat: (Up/Down) scroll  (Start) send."));
	Chat_PushStr_P(PSTR("(Select) keyboard  (Start) send."));

	while(1){
		Uzenet_Update();
		RomUpdater_Tick();

		if(!RomUpdater_OwnsBank1()){
			Radio_Tick();
			Radio_ServiceAudio();
		}

		NetStatusTick();
		if(Rooms_Tick(g_tab == US_TAB_ROOMS && !RomUpdater_OwnsBank1()))
			dirty_content = dirty_input = 1;

		HandleInput();

		if(!keyboard_seen && (KeyboardHasKey() || KeyboardGetModifiers())){
			keyboard_seen = 1;
			dirty_input = 1;
		}
		if(KeyboardHasKey()){
			u8 k = KeyboardGetKey(true);
			HandleKey(k);
		}

		/* Keep draining the ESP/UART while waiting for the next video frame.
		 * A once-per-frame pump is adequate for chat, but continuous Radio and
		 * tunnel-5 ROM packets can otherwise fill the UART ring between VSyncs. */
		Uzenet_WaitVsyncPump();
		if(!RomUpdater_OwnsBank1()) Radio_ServiceAudio();

		/* Uzenet_Update() can run many times while waiting for VSync, so retry
		 * timing is counted here exactly once per video frame. */
		static u8 reconnect_frames = 0u;
		if(Uzenet_IsNetReady() || uzenet_step != UN_STEP_IDLE_DISABLED)
			reconnect_frames = 0u;
		else if(++reconnect_frames >= 240u){
			reconnect_frames = 0u;
			Uzenet_Retry();
		}

		if(g_tab != last_tab){
			last_tab = g_tab;
			if(g_tab == US_TAB_SETTINGS && RomUpdater_Count() == 0u &&
			   Uzenet_IsNetReady())
				RomUpdater_Refresh();
			dirty_tabs = dirty_content = dirty_input = dirty_status = 1;
		}

		if(g_tab == US_TAB_CHAT && chat_scroll != last_chat_scroll){
			last_chat_scroll = chat_scroll;
			dirty_content = 1;
		}

		static u8 radio_refresh = 0;
		if(g_tab == US_TAB_SETTINGS && RomUpdater_OwnsBank1() && ++radio_refresh>=15u){
			radio_refresh=0u; dirty_content=1;
		}
		if(g_tab == US_TAB_RADIO && ++radio_refresh >= 15){
			radio_refresh = 0;
			dirty_content = 1;
		}

		if(dirty_tabs){
			DrawTabs();
			dirty_tabs = 0;
		}

		if(dirty_content){
			if(g_tab == US_TAB_CHAT) DrawChatTab();
			else if(g_tab == US_TAB_ROOMS) DrawRoomsTab();
			else if(g_tab == US_TAB_RADIO) DrawRadioTab();
			else if(g_tab == US_TAB_SETTINGS) DrawSettingsTab();
			else { BoxClearContent(); /* etc */ }
			dirty_content = 0;
		}
		if(dirty_status){
			DrawStatus_P(StatusMsgForTab_P());
			dirty_status = 0;
		}

		if(dirty_input){
			DrawInput();
			dirty_input = 0;
		}

		/* overlays (small) */
		Kbd_DrawTick();
		Mouse_DrawOverlay(); /* should only touch 1 tile when blinking */
	}

}
