#include <uzebox.h>
#include <avr/pgmspace.h>
#include <string.h>

#include "graphics.inc"
#include "patches.inc"
#include "music.inc"
#include "ChessBoard.h"
#include "LichessProtocol.h"
#include "Network.h"
#include "Input.h"
#include "Lichess.h"

#define EVENT_HELLO 0x01
#define EVENT_START 0x02
#define EVENT_OPP_MOVE 0x04
#define EVENT_ACCEPTED 0x08
#define EVENT_END 0x10
#define EVENT_ERROR 0x20
#define EVENT_CLOCK 0x40
#define EVENT_SEEKING 0x80

typedef struct {
	uint8_t minutes;
	uint8_t increment;
} TimeControl;

#define TIME_COUNT 11
#define TIME_UNLIMITED 9
#define TIME_CUSTOM 10
#define OPPONENT_AI 0
#define OPPONENT_HUMAN 1
#define OPPONENT_CHALLENGE 2
static const TimeControl time_controls[TIME_COUNT] PROGMEM = {
 {10,0}, {10,5}, {15,10}, {30,0}, {30,20},
 {3,0}, {3,2}, {5,0}, {5,3}, {0,0}, {0,0}
};
static const char color_names[3][7] PROGMEM = {"Auto", "White", "Black"};
static const char time_names[TIME_COUNT][10] PROGMEM = {
 "10+0", "10+5", "15+10", "30+0", "30+20", "3+0", "3+2", "5+0", "5+3", "Unlimited", "Custom"
};
static uint8_t opponent, ai_level = 1, custom_minutes = 10, custom_increment = 5;
static uint8_t capabilities_known, game_untimed, clock_frames;
static char challenge_name[LCH_USERNAME_MAX + 1];

static ChessBoard board;
static uint8_t cursor_position;
static uint8_t blinking1;
static uint8_t blinking2;
static uint8_t blink_status;
static uint8_t pieces_count;
static uint8_t nonpawn_pieces_count;
static uint16_t move_count;
static uint8_t settings;
static uint8_t color_preference;
static uint8_t time_control;

static uint8_t event_flags;
static uint8_t server_capabilities;
static LchGameStart start_event;
static LchMove opponent_event;
static LchMove accepted_event;
static LchGameEnd end_event;
static LchError error_event;
static LchClock clock_event;

static uint8_t local_side;
static uint8_t side_to_move;
static uint8_t pending_move;
static uint8_t game_finished;
static uint8_t game_interrupted;
static uint8_t resign_requested;
static uint8_t opponent_flash;
static uint16_t white_seconds;
static uint16_t black_seconds;
static LchMove local_move;
static uint8_t ui_game_tiles;
static uint8_t pointer_visible, pointer_x, pointer_y, pointer_under, pointer_tile;

#define POPUP_X 5
#define POPUP_Y 8
#define POPUP_W 22
#define POPUP_H 12
static uint8_t popup_under[POPUP_W * POPUP_H];
static uint8_t popup_visible;

static void process_events(void);
static void draw_board(void);
static void popup_copy(uint8_t restore);

static void hide_pointer(void) {
	if (pointer_visible) {
		uint16_t offset = pointer_x + (uint16_t)pointer_y * 40;
		if (vram[offset] == pointer_tile) vram[offset] = pointer_under;
		pointer_visible = 0;
	}
}

static void show_pointer(void) {
	hide_pointer();
	if (!input.mouse_present) return;
	pointer_x = input.x / TILE_WIDTH;
	pointer_y = input.y / TILE_HEIGHT;
	pointer_under = vram[pointer_x + (uint16_t)pointer_y * 40];
	pointer_tile = ui_game_tiles ? GAME_TEXT_LEFT : MENU_FONT_START + '>' - ' ';
	SetTile(pointer_x, pointer_y, pointer_tile);
	pointer_visible = 1;
}

void Uzenet_OnFrame(void) {
	hide_pointer();
	Input_Update();
	/* Display ticks between authoritative snapshots; results remain server-owned. */
	if (ui_game_tiles && !game_untimed && !game_finished && !game_interrupted
		&& uzenet_step == UN_STEP_READY && ++clock_frames >= 60) {
		clock_frames = 0;
		uint16_t *seconds = side_to_move == LCH_SIDE_WHITE ? &white_seconds : &black_seconds;
		if (*seconds) --*seconds;
	}
}

static void play_sound(uint8_t sound_event) {
	if (settings & SETTINGS_SOUND) {
		TriggerFx(sound_event, 0xFF, true);
	}
}

static void play_song(char *song) {
	if (settings & SETTINGS_MUSIC) {
		StartSong(song);
	}
}

static void wait_release(void) {
	while (input.buttons) {
		Uzenet_WaitVsync(1);
		process_events();
	}
}

static uint8_t shown_network_step = 0xff;
static uint8_t shown_network_error = 0xff;

static void draw_menu_background(void) {
	hide_pointer();
	DrawMap2(0, 0, menu_screen);
	shown_network_step = shown_network_error = 0xff;
}

static void print_network_status(void) {
	const char *text;
	if (shown_network_step == uzenet_step && shown_network_error == uzenet_error) return;
	shown_network_step = uzenet_step;
	shown_network_error = uzenet_error;
	switch (uzenet_step) {
	case UN_STEP_READY: text = PSTR("Net: Ready              "); break;
	case UN_STEP_ERROR:
		text = uzenet_error == UN_ERROR_NO_LINK
			? PSTR("Net: No UzeNet link      ") : PSTR("Net: Connection error    ");
		break;
	case UN_STEP_WAIT_LINK: text = PSTR("Net: Waiting for link    "); break;
	case UN_STEP_LOGIN: text = PSTR("Net: Login              "); break;
	default: text = PSTR("Net: ESP8266            "); break;
	}
	Print(12, 25, text);
}

#define MENU_X 18
#define MENU_VALUE_X 29
#define MENU_CURSOR_X 16
#define MENU_FIRST_Y 14
#define MENU_ROWS 9

static void menu_number(uint8_t y, uint8_t value) {
	uint8_t x = MENU_VALUE_X;
	if (value >= 100) SetTile(x++, y, MENU_FONT_START + '0' - ' ' + value / 100);
	if (value >= 10) SetTile(x++, y, MENU_FONT_START + '0' - ' ' + (value / 10) % 10);
	SetTile(x, y, MENU_FONT_START + '0' - ' ' + value % 10);
}

static TimeControl selected_time(void) {
	TimeControl value;
	if (time_control == TIME_CUSTOM) return (TimeControl){custom_minutes, custom_increment};
	memcpy_P(&value, &time_controls[time_control], sizeof(value));
	return value;
}

static uint8_t time_allowed(uint8_t which) {
	TimeControl value;
	if (which == TIME_CUSTOM) return 1;
	memcpy_P(&value, &time_controls[which], sizeof(value));
	if (!value.minutes && !value.increment) return opponent == OPPONENT_AI;
	return (uint16_t)value.minutes * 60U + (uint16_t)value.increment * 40U >=
		(opponent == OPPONENT_HUMAN ? 480U : 180U);
}

static uint8_t clock_valid(void) {
	TimeControl value = selected_time();
	if (!value.minutes && !value.increment) return opponent == OPPONENT_AI;
	return (uint16_t)value.minutes * 60U + (uint16_t)value.increment * 40U >=
		(opponent == OPPONENT_HUMAN ? 480U : 180U);
}

static uint8_t guest_account(void) {
	return capabilities_known && (server_capabilities & LCH_CAP_GUEST_AI);
}

static uint8_t guest_only(void) {
	return guest_account() && !(server_capabilities & LCH_CAP_GUEST_HUMAN);
}

static void draw_menu_values(void) {
	for (uint8_t y = MENU_FIRST_Y; y < MENU_FIRST_Y + MENU_ROWS; ++y)
		Print(MENU_VALUE_X, y, PSTR("           "));
	Print(MENU_VALUE_X, 14, guest_only() ? PSTR("AI only") : opponent == OPPONENT_AI ? PSTR("AI") : opponent == OPPONENT_HUMAN ? PSTR("Human") : PSTR("Challenge"));
	Print(MENU_X, 15, opponent == OPPONENT_CHALLENGE ? PSTR("Player:  ") : PSTR("Strength:"));
	if (opponent == OPPONENT_AI) menu_number(15, ai_level);
	else if (opponent == OPPONENT_CHALLENGE) {
		if (!challenge_name[0]) Print(MENU_VALUE_X, 15, PSTR("A to enter"));
		else for (uint8_t i=0; i<10 && challenge_name[i]; ++i)
			SetTile(MENU_VALUE_X+i, 15, MENU_FONT_START + challenge_name[i] - ' ');
	} else Print(MENU_VALUE_X, 15, PSTR("--"));
	Print(MENU_VALUE_X, 16, time_names[time_control]);
	if (time_control == TIME_CUSTOM) { menu_number(17, custom_minutes); menu_number(18, custom_increment); }
	else { Print(MENU_VALUE_X, 17, PSTR("--")); Print(MENU_VALUE_X, 18, PSTR("--")); }
	Print(MENU_VALUE_X, 19, color_names[color_preference]);
	Print(MENU_VALUE_X, 20, yesno[opponent != OPPONENT_AI && !guest_account() && (settings & SETTINGS_RATED)]);
	Print(MENU_VALUE_X, 21, yesno[(settings & SETTINGS_SOUND) != 0]);
	Print(MENU_VALUE_X, 22, yesno[(settings & SETTINGS_MUSIC) != 0]);
	Print(16, 23, PSTR("                        "));
	Print(16, 23, opponent == OPPONENT_AI ? (time_control == TIME_UNLIMITED ? PSTR("Disconnect resigns AI") : PSTR("AI: blitz+ or unlimited")) : opponent == OPPONENT_HUMAN ? (guest_account() ? PSTR("Guest: casual rapid+") : PSTR("Human: rapid or slower")) : PSTR("A edits player; blitz+"));
}

static void draw_setup_screen(void) {
	hide_pointer(); ui_game_tiles = 0;
	SetTileTable(menu); SetFontTilesIndex(MENU_FONT_START); ClearVram(); EnableSoundEngine();
	draw_menu_background();
	for (uint8_t y = 14; y <= 24; ++y)
		for (uint8_t x = 16; x < 40; ++x) SetTile(x, y, MENU_FONT_START);
	Print(MENU_X, 14, PSTR("Opponent:")); Print(MENU_X, 15, PSTR("Strength:"));
	Print(MENU_X, 16, PSTR("Time:")); Print(MENU_X, 17, PSTR("Minutes:"));
	Print(MENU_X, 18, PSTR("Inc secs:")); Print(MENU_X, 19, PSTR("Side:"));
	Print(MENU_X, 20, PSTR("Rated:")); Print(MENU_X, 21, PSTR("Sound:"));
	Print(MENU_X, 22, PSTR("Music:")); Print(12, 26, PSTR("press START to play"));
}

static uint8_t valid_username(const char *name) {
	uint8_t len = 0;
	while (name[len]) {
		char c = name[len];
		if (++len > LCH_USERNAME_MAX || !((c >= 'A' && c <= 'Z') ||
			(c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) return 0;
	}
	return len >= 2;
}

/* A controller/mouse keyboard works on physical hardware and in the browser. */
static uint8_t edit_challenge_name(void) {
	static const char keys[] PROGMEM = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-";
	char draft[LCH_USERNAME_MAX+1];
	uint8_t selected = 0, drawn = 0xff, dirty = 1, length;
	memcpy(draft, challenge_name, sizeof(draft)); length = strlen(draft);
	hide_pointer(); memset(vram,MENU_FONT_START,SCREEN_TILES_H*SCREEN_TILES_V);
	Print(7,4,PSTR("Challenge Lichess player"));
	Print(5,6,PSTR("Username (2-20 characters):"));
	for (uint8_t i=0;i<38;++i)
		SetTile(5+(i%8)*4,11+(i/8)*2,MENU_FONT_START+pgm_read_byte(keys+i)-' ');
	Print(4,22,PSTR("DELETE")); Print(17,22,PSTR("DONE")); Print(27,22,PSTR("CANCEL"));
	Print(4,25,PSTR("A add  B delete  START done"));
	Print(4,26,PSTR("SELECT cancel"));
	wait_release();
	for (;;) {
		uint16_t buttons;
		Uzenet_WaitVsync(1); process_events();
		if (guest_account()) { wait_release(); return 0; }
		if (input.mouse_present && (input.mouse_moved || (input.buttons & INPUT_MOUSE_LEFT)) && input.y/8 >= 11 && input.y/8 <= 19
			&& input.x/6 >= 4 && input.x/6 < 36) {
			uint8_t cell = ((input.y/8-11)/2)*8+(input.x/6-4)/4;
			if (cell < 38) selected = cell;
		}
		if (selected != drawn) {
			if (drawn != 0xff) Print(4+(drawn%8)*4,11+(drawn/8)*2,PSTR(" "));
			Print(4+(selected%8)*4,11+(selected/8)*2,PSTR(">")); drawn=selected;
		}
		if (dirty) {
			for (uint8_t i=0;i<LCH_USERNAME_MAX;++i)
				SetTile(7+i,8,MENU_FONT_START+(i<length ? draft[i] : '_')-' ');
			dirty=0;
		}
		show_pointer(); buttons=input.buttons;
		if (buttons & INPUT_MOUSE_LEFT) {
			uint8_t row=input.y/8, col=input.x/6;
			buttons = row>=11 && row<=19 && col>=4 && col<36 && ((row-11)/2)*8+(col-4)/4<38 ? BTN_A :
				row==22 && col>=4 && col<10 ? BTN_B : row==22 && col>=17 && col<21 ? BTN_START : row==22 && col>=27 && col<33 ? BTN_SELECT : 0;
		}
		if (buttons & (BTN_SELECT | INPUT_MOUSE_RIGHT)) { wait_release(); return 0; }
		if (buttons & BTN_START) {
			wait_release();
			if (valid_username(draft)) { memcpy(challenge_name,draft,sizeof(draft)); return 1; }
			Print(4,24,PSTR("Enter 2-20 letters/numbers")); continue;
		}
		if ((buttons & BTN_A) && length < LCH_USERNAME_MAX) { draft[length++]=pgm_read_byte(keys+selected); draft[length]=0; dirty=1; }
		else if ((buttons & BTN_B) && length) { draft[--length]=0; dirty=1; }
		else if (buttons & BTN_LEFT) selected=selected ? selected-1 : 37;
		else if (buttons & BTN_RIGHT) selected=(selected+1)%38;
		else if (buttons & BTN_UP) selected=selected>=8 ? selected-8 : selected;
		else if (buttons & BTN_DOWN) selected=selected+8<38 ? selected+8 : selected;
		wait_release();
	}
}

static void show_menu(void) {
	uint8_t cursor = 0, drawn_cursor = 0xff, dirty = 1, hello_sent = 0, shown_caps = 0xff;
	draw_setup_screen();
	capabilities_known = 0;
	for (;;) {
		uint16_t buttons;
		Uzenet_WaitVsync(1);
		if (uzenet_step != UN_STEP_READY) { hello_sent = capabilities_known = 0; }
		else if (!hello_sent) {
			LchHello hello = {LCH_CL_HELLO, LCH_PROTO_VERSION, {0, 0}};
			hello_sent = Uzenet_TrySendTunnel(LCH_TUNNEL, &hello, sizeof(hello));
		}
		uint8_t caps = capabilities_known ? server_capabilities & (LCH_CAP_GUEST_AI|LCH_CAP_GUEST_HUMAN) : 0;
		if (caps != shown_caps) {
			shown_caps = caps; dirty = 1;
			if (guest_only() || (guest_account() && opponent==OPPONENT_CHALLENGE)) opponent = OPPONENT_AI;
		}
		if (input.mouse_present && input.mouse_moved && input.x / TILE_WIDTH >= MENU_CURSOR_X
			&& input.y / TILE_HEIGHT >= MENU_FIRST_Y && input.y / TILE_HEIGHT < MENU_FIRST_Y + MENU_ROWS)
			cursor = input.y / TILE_HEIGHT - MENU_FIRST_Y;
		if (drawn_cursor != cursor) {
			if (drawn_cursor != 0xff) Print(MENU_CURSOR_X, MENU_FIRST_Y + drawn_cursor, PSTR(" "));
			Print(MENU_CURSOR_X, MENU_FIRST_Y + cursor, PSTR(">")); drawn_cursor = cursor;
		}
		if (dirty) { draw_menu_values(); dirty = 0; }
		print_network_status(); show_pointer(); buttons = input.buttons;
		if (buttons & INPUT_MOUSE_LEFT) {
			uint8_t row = input.y / TILE_HEIGHT;
			if (input.x / TILE_WIDTH >= MENU_CURSOR_X && row >= MENU_FIRST_Y && row < MENU_FIRST_Y + MENU_ROWS) {
				cursor = row - MENU_FIRST_Y; buttons = BTN_RIGHT;
			} else if (row == 26 && input.x / TILE_WIDTH >= 10) buttons = BTN_START;
			else buttons = 0;
		}
		if (!buttons) continue;
		if (opponent == OPPONENT_CHALLENGE && ((cursor==1 && (buttons & (BTN_A|BTN_LEFT|BTN_RIGHT))) ||
			((buttons & BTN_START) && !valid_username(challenge_name)))) {
			(void)edit_challenge_name(); draw_setup_screen(); drawn_cursor=0xff; dirty=1; continue;
		}
		if (buttons & BTN_START) {
			wait_release();
			if (clock_valid()) { play_sound(SOUND_SELECT); return; }
			Print(16, 23, PSTR("Clock is too fast       ")); continue;
		}
		if ((buttons & BTN_UP) && cursor) --cursor;
		else if ((buttons & BTN_DOWN) && cursor < MENU_ROWS - 1) ++cursor;
		else if (buttons & (BTN_LEFT | BTN_RIGHT)) {
			int8_t direction = (buttons & BTN_RIGHT) ? 1 : -1;
			dirty = 1;
			if (cursor == 0 && !guest_only()) {
				uint8_t count=guest_account() ? 2 : 3;
				opponent = (opponent + count + direction) % count;
				if (!time_allowed(time_control)) time_control = 1;
			} else if (cursor == 1 && opponent == OPPONENT_AI) {
				int8_t next = (int8_t)ai_level + direction;
				if (next >= 1 && next <= 8) ai_level = next;
			} else if (cursor == 2) {
				uint8_t next = time_control;
				do { next = (uint8_t)((next + TIME_COUNT + direction) % TIME_COUNT); } while (!time_allowed(next));
				time_control = next;
			} else if ((cursor == 3 || cursor == 4) && time_control == TIME_CUSTOM) {
				uint8_t *value = cursor == 3 ? &custom_minutes : &custom_increment;
				int16_t next = *value + direction;
				if (next >= (cursor == 3 ? 1 : 0) && next <= (cursor == 3 ? 180 : 60)) *value = next;
			} else if (cursor == 5) {
				int8_t next = (int8_t)color_preference + direction;
				if (next >= 0 && next < 3) color_preference = next;
			} else if (cursor >= 6 && (cursor != 6 || (opponent != OPPONENT_AI && !guest_account()))) {
				uint8_t bit = cursor == 6 ? SETTINGS_RATED : cursor == 7 ? SETTINGS_SOUND : SETTINGS_MUSIC;
				if (direction > 0) settings |= bit; else settings &= (uint8_t)~bit;
			}
			play_sound(SOUND_MOVE_CURSOR);
		}
		wait_release();
	}
}

static void show_connection_screen(const char *message) {
	hide_pointer();
	ui_game_tiles = 0;
	SetTileTable(menu);
	SetFontTilesIndex(MENU_FONT_START);
	ClearVram();
	draw_menu_background();
	Print(12, 20, message);
	print_network_status();
}

static uint8_t wait_for_network(void) {
	uint8_t showed_error = 0;
	if (uzenet_step == UN_STEP_ERROR) Uzenet_Retry();
	show_connection_screen(PSTR("Connecting..."));
	for (;;) {
		Uzenet_WaitVsync(1);
		if (Uzenet_IsReady()) {
			return 1;
		}
		if (uzenet_step == UN_STEP_ERROR) {
			if (!showed_error) show_connection_screen(PSTR("A retry  SELECT back"));
			showed_error = 1;
			if (input.buttons & (BTN_A | INPUT_MOUSE_LEFT)) {
				wait_release();
				Uzenet_Retry();
				showed_error = 0;
				show_connection_screen(PSTR("Connecting..."));
			}
		}
		if (input.buttons & (BTN_SELECT | INPUT_MOUSE_RIGHT)) {
			wait_release();
			return 0;
		}
		print_network_status();
	}
}

static uint8_t send_packet(const void *packet, uint8_t length) {
	for (;;) {
		if (Uzenet_TrySendTunnel(LCH_TUNNEL, packet, length)) {
			return 1;
		}
		if (uzenet_step == UN_STEP_ERROR) {
			return 0;
		}
		Uzenet_WaitVsync(1);
	}
}

static void print_seek_error(uint8_t code) {
	if (code == LCH_ERR_NO_TOKEN) {
		show_connection_screen(PSTR("Connect your Lichess"));
		Print(12, 21, PSTR("on UzeNet Account page"));
	} else if (code == LCH_ERR_SHARED_BUSY) {
		show_connection_screen(PSTR("Connect your Lichess"));
		Print(12, 21, PSTR("on UzeNet Account page"));
	} else if (code == LCH_ERR_TIME_CONTROL) {
		show_connection_screen(PSTR("Unsupported clock"));
		Print(12, 21, PSTR("Seek rapid+ Others blitz+"));
	} else if (code == LCH_ERR_CHALLENGE_DECLINED) {
		show_connection_screen(PSTR("Challenge declined"));
	} else if (code == LCH_ERR_CHALLENGE_ENDED) {
		show_connection_screen(PSTR("Challenge ended"));
	} else if (code == LCH_ERR_USERNAME) {
		show_connection_screen(PSTR("Invalid Lichess username"));
	} else if (code == LCH_ERR_ALREADY_GAME) {
		show_connection_screen(PSTR("Finish active game"));
		Print(12, 21, PSTR("on Lichess first"));
	} else {
		show_connection_screen(PSTR("Lichess server error"));
	}
	Print(12, 22, PSTR("press a button"));
	wait_release();
	while (!(input.buttons)) {
		Uzenet_WaitVsync(1);
	}
	wait_release();
}

static uint8_t begin_seek(void) {
	LchHello hello = {LCH_CL_HELLO, LCH_PROTO_VERSION, {0, 0}};
	LchNewGame request;
	TimeControl selected;

	event_flags = 0;
	server_capabilities = 0;
	if (!send_packet(&hello, sizeof(hello))) {
		return 0;
	}
	show_connection_screen(PSTR("Lichess handshake"));
	while (!(event_flags & EVENT_HELLO)) {
		Uzenet_WaitVsync(1);
		if (event_flags & EVENT_ERROR) {
			print_seek_error(error_event.code);
			return 0;
		}
		if (uzenet_step == UN_STEP_ERROR) {
			return 0;
		}
	}
	event_flags &= (uint8_t)~EVENT_HELLO;
	if (server_capabilities & LCH_CAP_SHARED_ACCOUNT) {
		print_seek_error(LCH_ERR_NO_TOKEN);
		return 0;
	}

	if (!(server_capabilities & LCH_CAP_GAME_OPTIONS) || (opponent == OPPONENT_CHALLENGE && !(server_capabilities & LCH_CAP_DIRECT_CHALLENGE))) {
		show_connection_screen(PSTR("Update UzeNet server"));
		wait_release();
		while (!input.buttons) Uzenet_WaitVsync(1);
		wait_release();
		return 0;
	}
	if ((opponent == OPPONENT_HUMAN && (server_capabilities & LCH_CAP_GUEST_AI) && !(server_capabilities & LCH_CAP_GUEST_HUMAN)) ||
		(opponent == OPPONENT_CHALLENGE && (server_capabilities & LCH_CAP_GUEST_AI))) {
		print_seek_error(LCH_ERR_NO_TOKEN);
		return 0;
	}
	selected = selected_time();
	request.type = LCH_CL_NEW_GAME;
	request.flags = opponent == OPPONENT_AI
		? LCH_FLAG_AI | ((ai_level - 1) << LCH_AI_LEVEL_SHIFT)
		: LCH_FLAG_HUMAN | (((settings & SETTINGS_RATED) && !(server_capabilities & LCH_CAP_GUEST_AI)) ? LCH_FLAG_RATED : 0);
	if (color_preference == 1) {
		request.flags |= LCH_COLOR_WHITE;
	} else if (color_preference == 2) {
		request.flags |= LCH_COLOR_BLACK;
	}
	request.minutes = selected.minutes;
	request.increment = selected.increment;
	if (opponent == OPPONENT_CHALLENGE) {
		LchChallenge challenge = {LCH_CL_CHALLENGE,request.flags,request.minutes,request.increment,0,{0}};
		if (!valid_username(challenge_name)) { print_seek_error(LCH_ERR_USERNAME); return 0; }
		challenge.name_len = strlen(challenge_name);
		memcpy(challenge.username,challenge_name,challenge.name_len);
		if (!send_packet(&challenge,sizeof(challenge))) return 0;
	} else if (!send_packet(&request, sizeof(request))) {
		return 0;
	}

	show_connection_screen(opponent == OPPONENT_AI ? PSTR("Starting Lichess AI") : opponent == OPPONENT_HUMAN ? PSTR("Seeking human") : PSTR("Waiting for acceptance"));
	if (opponent == OPPONENT_CHALLENGE) {
		for (uint8_t i=0;challenge_name[i];++i) SetTile(12+i,21,MENU_FONT_START+challenge_name[i]-' ');
		Print(12,22,PSTR("SELECT cancels"));
	}
	for (;;) {
		Uzenet_WaitVsync(1);
		if (event_flags & EVENT_START) {
			event_flags &= (uint8_t)~(EVENT_START | EVENT_SEEKING);
			return 1;
		}
		if (event_flags & EVENT_ERROR) {
			uint8_t code = error_event.code;
			event_flags &= (uint8_t)~EVENT_ERROR;
			print_seek_error(code);
			return 0;
		}
		if (input.buttons & (BTN_SELECT | INPUT_MOUSE_RIGHT)) {
			LchOneByte cancel = {LCH_CL_CANCEL_SEEK};
			wait_release();
			(void)send_packet(&cancel, sizeof(cancel));
			return 0;
		}
		if (uzenet_step == UN_STEP_ERROR) {
			return 0;
		}
	}
}

static uint8_t display_position(uint8_t square) {
	uint8_t file = square & 7;
	uint8_t display_rank = (uint8_t)(7 - (square >> 3));
	return (uint8_t)((display_rank << 4) | file);
}

static uint8_t square_from_display(uint8_t position) {
	uint8_t file = position & 7;
	uint8_t display_rank = (position >> 4) & 7;
	return (uint8_t)(file + (7 - display_rank) * 8);
}

static void draw_piece(
	uint8_t x,
	uint8_t y,
	uint8_t piece_type,
	uint8_t piece_color
) {
	const char *piece_map;
	uint8_t square_color = ((x - y) % 2)
		? SQUARE_COLOR_BLACK
		: SQUARE_COLOR_WHITE;

	piece_map = pieces_map[piece_color][square_color][piece_type];
	if (((blinking1 == (uint8_t)(y * 16 + x))
		|| (blinking2 == (uint8_t)(y * 16 + x)))
		&& (blink_status & 8)) {
		piece_map = blink_piece_map;
	}
	DrawMap2(
		(uint8_t)(x * BOARD_SQUARE_SIZE_X + BOARD_OFFSET_X),
		(uint8_t)(y * BOARD_SQUARE_SIZE_Y + BOARD_OFFSET_Y),
		piece_map
	);
}

static void print_game_text(uint8_t x, uint8_t y, const char *text) {
	uint8_t character;
	while (x < 40 && (character = pgm_read_byte(text++)) != 0) {
		uint8_t tile = 0;
		if (character >= 'A' && character <= 'Z') {
			tile = GAME_TEXT_A + character - 'A';
		} else if (character >= '0' && character <= '9') {
			tile = GAME_FONT_0 + character - '0';
		} else if (character == '<') {
			tile = GAME_TEXT_LEFT;
		}
		SetTile(x++, y, tile);
	}
}

static void draw_clock_value(uint8_t y, uint16_t seconds) {
	uint16_t minutes = seconds / 60;
	if (minutes > 999) minutes = 999;
	seconds %= 60;
	SetTile(30,y,game_untimed || minutes < 100 ? 0 : GAME_FONT_0 + minutes / 100);
	SetTile(31,y,game_untimed ? GAME_FONT_DASH : GAME_FONT_0 + (minutes / 10) % 10);
	SetTile(32,y,game_untimed ? GAME_FONT_DASH : GAME_FONT_0 + minutes % 10);
	SetTile(33,y,GAME_FONT_COLON);
	SetTile(34,y,game_untimed ? GAME_FONT_DASH : GAME_FONT_0 + seconds / 10);
	SetTile(35,y,game_untimed ? GAME_FONT_DASH : GAME_FONT_0 + seconds % 10);
}

static void draw_clocks(void) {
	print_game_text(28, 0, PSTR("W"));
	print_game_text(28, 1, PSTR("B"));
	draw_clock_value(0, white_seconds);
	draw_clock_value(1, black_seconds);
	print_game_text(37, 0, side_to_move == LCH_SIDE_WHITE ? PSTR("<") : PSTR(" "));
	print_game_text(37, 1, side_to_move == LCH_SIDE_BLACK ? PSTR("<") : PSTR(" "));
}

static void draw_board(void) {
	uint8_t x;
	uint8_t y;
	uint8_t count = 0;
	uint8_t nonpawns = 0;

	++blink_status;
	Uzenet_WaitVsync(1);
	process_events();

	for (y = 0; y < 8; ++y) {
		for (x = 0; x < 8; ++x) {
			uint8_t square = (uint8_t)(x + (7 - y) * 8);
			uint8_t piece = ChessBoard_Piece(&board, square);
			uint8_t type = piece & CH_TYPE_MASK;
			uint8_t color = (piece & CH_COLOR_MASK)
				? PIECE_COLOR_BLACK
				: PIECE_COLOR_WHITE;
			if (type != CH_PIECE_NONE) {
				++count;
				if (type != CH_PIECE_PAWN) {
					++nonpawns;
				}
			}
			draw_piece(x, y, type, color);
		}
	}
	if (count < pieces_count) {
		play_sound(SOUND_CAPTURE);
	}
	if (nonpawns > nonpawn_pieces_count) {
		play_sound(SOUND_PROMOTION);
	}
	pieces_count = count;
	nonpawn_pieces_count = nonpawns;
	draw_clocks();

	if (opponent_flash != 0) {
		--opponent_flash;
		if (opponent_flash == 0) {
			blinking1 = blinking2 = 0xFF;
		}
	}
}

static void clear_status(void) {
	print_game_text(28, 27, PSTR("            "));
}

static void show_status(const char *message) {
	clear_status();
	print_game_text(28, 27, message);
}

static void popup_copy(uint8_t restore) {
	hide_pointer();
	for (uint8_t y = 0; y < POPUP_H; ++y) {
		for (uint8_t x = 0; x < POPUP_W; ++x) {
			uint16_t offset = POPUP_X + x + (uint16_t)(POPUP_Y + y) * 40;
			uint16_t saved = x + (uint16_t)y * POPUP_W;
			if (restore) vram[offset] = popup_under[saved];
			else popup_under[saved] = vram[offset];
		}
	}
	if (restore) popup_visible = 0;
}

static void draw_game_menu(uint8_t confirm, uint8_t selected) {
	for (uint8_t y = 0; y < POPUP_H; ++y) {
		for (uint8_t x = 0; x < POPUP_W; ++x) {
			SetTile(POPUP_X + x, POPUP_Y + y,
				x == 0 || x == POPUP_W - 1 || y == 0 || y == POPUP_H - 1 ? 172 : 0);
		}
	}
	print_game_text(11, 10, confirm ? PSTR("RESIGN GAME") : PSTR("GAME MENU"));
	print_game_text(11, 12, confirm ? PSTR("CANCEL") : PSTR("RESUME"));
	print_game_text(11, 14, PSTR("RESIGN"));
	print_game_text(23, (uint8_t)(12 + selected * 2), PSTR("<"));
	print_game_text(6, 17, PSTR("CLOCKS KEEP RUNNING"));
	popup_visible = 1;
	show_pointer();
}

/* Cover only the board, leaving live clocks, move log and status unobscured.
 * Keep rendering cheap enough for the AVR's blanking interval. Board state is
 * still updated by events and redrawn when the menu closes. */
static uint8_t game_menu(void) {
	uint8_t selected = 0, confirm = 0, result = 0;
	wait_release();
	popup_copy(0);
	for (;;) {
		uint16_t buttons;
		Uzenet_WaitVsync(1);
		process_events();
		if (game_finished) break;
		draw_clocks();
		draw_game_menu(confirm, selected);
		buttons = input.pressed;
		if (buttons & (BTN_SELECT | BTN_B | INPUT_MOUSE_RIGHT)) {
			break;
		}
		if (buttons & BTN_UP) selected = 0;
		else if (buttons & BTN_DOWN) selected = 1;
		if (input.mouse_present && (input.mouse_moved || (buttons & INPUT_MOUSE_LEFT))) {
			uint8_t row = input.y / TILE_HEIGHT;
			if (input.x / TILE_WIDTH >= 7 && input.x / TILE_WIDTH <= 24
				&& (row == 12 || row == 14)) selected = (row - 12) / 2;
			else buttons &= (uint16_t)~INPUT_MOUSE_LEFT;
		}
		if (buttons & (BTN_A | BTN_START | INPUT_MOUSE_LEFT)) {
			if (selected == 0) break;
			if (confirm) {
				result = !game_finished;
				break;
			}
			confirm = 1;
			selected = 0;
		}
	}
	popup_copy(1);
	wait_release();
	return result && !game_finished;
}

static void log_move(const LchMove *move, uint8_t moving_side) {
	uint8_t y;
	uint16_t number;

	++move_count;
	y = (uint8_t)(move_count + 1);
	if (y > 25) {
		y = 25;
		Uzenet_WaitVsync(1);
		for (uint8_t x = 28; x < 40; ++x) {
			for (uint8_t row = 2; row < 25; ++row) {
				vram[x + row * 40] = vram[x + (row + 1) * 40];
			}
		}
	}
	/* The last visible row is reused after scrolling. Clear every field,
	 * including promotion and the move number on Black's rows. */
	for (uint8_t x = 28; x < 40; ++x) SetTile(x, y, 0);
	if (moving_side == LCH_SIDE_WHITE) {
		number = (uint16_t)((move_count + 1) / 2);
		SetTile(28, y, (uint8_t)(GAME_FONT_0 + (number / 100) % 10));
		SetTile(29, y, (uint8_t)(GAME_FONT_0 + (number / 10) % 10));
		SetTile(30, y, (uint8_t)(GAME_FONT_0 + number % 10));
	}
	SetTile(32, y, (uint8_t)(GAME_FONT_A + (move->from_sq & 7)));
	SetTile(33, y, (uint8_t)(GAME_FONT_0 + (move->from_sq >> 3) + 1));
	SetTile(34, y, (uint8_t)(GAME_FONT_A + (move->to_sq & 7)));
	SetTile(35, y, (uint8_t)(GAME_FONT_0 + (move->to_sq >> 3) + 1));
	if (move->promo == LCH_PROMO_Q) {
		SetTile(36, y, GAME_FONT_QUEEN);
	} else if (move->promo == LCH_PROMO_R) {
		SetTile(36, y, GAME_FONT_ROOK);
	} else if (move->promo == LCH_PROMO_B) {
		SetTile(36, y, GAME_FONT_BISHOP);
	} else if (move->promo == LCH_PROMO_N) {
		SetTile(36, y, GAME_FONT_KNIGHT);
	}
}

static uint8_t select_square(uint8_t *position, uint8_t *selected) {
	for (;;) {
		uint16_t buttons;
		draw_board();
		if (game_finished || uzenet_step == UN_STEP_ERROR) {
			return 0;
		}
		buttons = input.buttons;
		if (buttons & (BTN_SELECT | INPUT_MOUSE_RIGHT)) {
			if (game_menu()) {
				resign_requested = 1;
				return 0;
			}
			continue;
		}
		if (input.mouse_present && (input.mouse_moved || (buttons & INPUT_MOUSE_LEFT))) {
			uint8_t x = input.x / TILE_WIDTH;
			uint8_t y = input.y / TILE_HEIGHT;
			if (x >= BOARD_OFFSET_X && x < BOARD_OFFSET_X + BOARD_SQUARE_SIZE_X * 8
				&& y >= BOARD_OFFSET_Y && y < BOARD_OFFSET_Y + BOARD_SQUARE_SIZE_Y * 8) {
				*position = (uint8_t)(((y - BOARD_OFFSET_Y) / BOARD_SQUARE_SIZE_Y) * 16
					+ (x - BOARD_OFFSET_X) / BOARD_SQUARE_SIZE_X);
			} else buttons &= (uint16_t)~INPUT_MOUSE_LEFT;
		}
		show_pointer();
		if (buttons & BTN_LEFT) {
			if ((*position & 7) != 0) {
				--*position;
				play_sound(SOUND_MOVE_CURSOR);
			} else {
				play_sound(SOUND_CANT_MOVE_CURSOR);
			}
		} else if (buttons & BTN_RIGHT) {
			if ((*position & 7) != 7) {
				++*position;
				play_sound(SOUND_MOVE_CURSOR);
			} else {
				play_sound(SOUND_CANT_MOVE_CURSOR);
			}
		} else if (buttons & BTN_UP) {
			if ((*position & 0x70) != 0) {
				*position -= 16;
				play_sound(SOUND_MOVE_CURSOR);
			} else {
				play_sound(SOUND_CANT_MOVE_CURSOR);
			}
		} else if (buttons & BTN_DOWN) {
			if ((*position & 0x70) != 0x70) {
				*position += 16;
				play_sound(SOUND_MOVE_CURSOR);
			} else {
				play_sound(SOUND_CANT_MOVE_CURSOR);
			}
		} else if (buttons & (BTN_A | BTN_B | BTN_X | BTN_Y | BTN_SL | BTN_SR | INPUT_MOUSE_LEFT)) {
			*selected = square_from_display(*position);
			play_sound(SOUND_SELECT);
			wait_release();
			return 1;
		}
		blinking1 = *position;
		if (buttons) {
			wait_release();
		}
	}
}

static uint8_t choose_promotion(uint8_t destination) {
	uint8_t selected_piece = 0;
	uint8_t piece_color = local_side == LCH_SIDE_WHITE
		? PIECE_COLOR_WHITE
		: PIECE_COLOR_BLACK;

	for (;;) {
		uint16_t buttons;
		DrawMap2(BOARD_PROMOTION_X, BOARD_PROMOTION_Y, game_promotion);
		DrawMap2(
			BOARD_PROMOTION_X + 1,
			BOARD_PROMOTION_Y + 1,
			pieces_map[piece_color][0][PIECE_TYPE_QUEEN]
		);
		DrawMap2(
			BOARD_PROMOTION_X + 1 + BOARD_SQUARE_SIZE_X,
			BOARD_PROMOTION_Y + 1,
			pieces_map[piece_color][0][PIECE_TYPE_KNIGHT]
		);
		DrawMap2(
			BOARD_PROMOTION_X + 1 + BOARD_SQUARE_SIZE_X * 2,
			BOARD_PROMOTION_Y + 1,
			pieces_map[piece_color][0][PIECE_TYPE_ROOK]
		);
		DrawMap2(
			BOARD_PROMOTION_X + 1 + BOARD_SQUARE_SIZE_X * 3,
			BOARD_PROMOTION_Y + 1,
			pieces_map[piece_color][0][PIECE_TYPE_BISHOP]
		);
		if (blink_status & 8) {
			DrawMap2(
				BOARD_PROMOTION_X + 1
					+ BOARD_SQUARE_SIZE_X * selected_piece,
				BOARD_PROMOTION_Y + 1,
				blink_piece_map
			);
		}
		Uzenet_WaitVsync(1);
		process_events();
		if (game_finished) {
			return LCH_PROMO_NONE;
		}
		++blink_status;
		buttons = input.buttons;
		if (buttons & (BTN_SELECT | INPUT_MOUSE_RIGHT)) {
			if (game_menu()) {
				resign_requested = 1;
				return LCH_PROMO_NONE;
			}
			continue;
		}
		if (input.mouse_present && (input.mouse_moved || (buttons & INPUT_MOUSE_LEFT))) {
			uint8_t x = input.x / TILE_WIDTH, y = input.y / TILE_HEIGHT;
			if (x >= BOARD_PROMOTION_X + 1 && x < BOARD_PROMOTION_X + 13
				&& y >= BOARD_PROMOTION_Y + 1 && y < BOARD_PROMOTION_Y + 4) {
				selected_piece = (x - BOARD_PROMOTION_X - 1) / BOARD_SQUARE_SIZE_X;
			} else buttons &= (uint16_t)~INPUT_MOUSE_LEFT;
		}
		show_pointer();
		if (buttons & BTN_LEFT) {
			if (selected_piece != 0) {
				--selected_piece;
				play_sound(SOUND_MOVE_CURSOR);
			}
			wait_release();
		} else if (buttons & BTN_RIGHT) {
			if (selected_piece != 3) {
				++selected_piece;
				play_sound(SOUND_MOVE_CURSOR);
			}
			wait_release();
		} else if (buttons & (BTN_A | BTN_B | BTN_X | BTN_Y | BTN_SL | BTN_SR | INPUT_MOUSE_LEFT)) {
			(void)destination;
			play_sound(SOUND_SELECT);
			wait_release();
			if (selected_piece == 1) {
				return LCH_PROMO_N;
			}
			if (selected_piece == 2) {
				return LCH_PROMO_R;
			}
			if (selected_piece == 3) {
				return LCH_PROMO_B;
			}
			return LCH_PROMO_Q;
		}
	}
}

static uint8_t read_local_move(LchMove *move) {
	uint8_t source;
	uint8_t target;
	uint8_t own_color = local_side == LCH_SIDE_BLACK
		? CH_COLOR_BLACK
		: CH_COLOR_WHITE;

restart_selection:
	blinking1 = blinking2 = 0xFF;
	for (;;) {
		uint8_t piece;
		if (!select_square(&cursor_position, &source)) {
			return 0;
		}
		piece = ChessBoard_Piece(&board, source);
		if ((piece & CH_TYPE_MASK) != CH_PIECE_NONE
			&& (piece & CH_COLOR_MASK) == own_color) {
			break;
		}
		play_sound(SOUND_CANT_MOVE_CURSOR);
	}

	blinking2 = display_position(source);
	for (;;) {
		uint8_t piece;
		if (!select_square(&cursor_position, &target)) {
			return 0;
		}
		if (target == source) {
			blinking2 = 0xFF;
			goto restart_selection;
		}
		piece = ChessBoard_Piece(&board, target);
		if ((piece & CH_TYPE_MASK) == CH_PIECE_NONE
			|| (piece & CH_COLOR_MASK) != own_color) {
			break;
		}
		play_sound(SOUND_CANT_MOVE_CURSOR);
	}

	move->type = LCH_CL_MOVE;
	move->from_sq = source;
	move->to_sq = target;
	move->promo = LCH_PROMO_NONE;
	if ((ChessBoard_Piece(&board, source) & CH_TYPE_MASK) == CH_PIECE_PAWN
		&& ((target >> 3) == 0 || (target >> 3) == 7)) {
		move->promo = choose_promotion(target);
	}
	blinking1 = blinking2 = 0xFF;
	return !game_finished && !resign_requested;
}

static void init_game(void) {
	hide_pointer();
	ui_game_tiles = 1;
	SetTileTable(game);
	ClearVram();
	DrawMap2(0, 0, game_board);

	ChessBoard_Init(&board);
	local_side = start_event.my_side <= LCH_SIDE_BLACK
		? start_event.my_side
		: LCH_SIDE_WHITE;
	side_to_move = LCH_SIDE_WHITE;
	cursor_position = local_side == LCH_SIDE_WHITE ? 0x64 : 0x14;
	blinking1 = blinking2 = 0xFF;
	blink_status = 0;
	pieces_count = 32;
	nonpawn_pieces_count = 16;
	move_count = 0;
	pending_move = 0;
	game_finished = 0;
	game_interrupted = 0;
	resign_requested = 0;
	opponent_flash = 0;

	clock_frames = 0;
	game_untimed = start_event.minutes == 0 && start_event.increment == 0;
	white_seconds = black_seconds = (uint16_t)start_event.minutes * 60;
	if (start_event.flags & LCH_FLAG_RATED) {
		show_status(PSTR("RATED"));
	} else {
		show_status(PSTR("CASUAL"));
	}
	draw_board();
}

static void process_events(void) {
	if (event_flags & EVENT_CLOCK) {
		clock_frames = 0;
		white_seconds = ((uint16_t)clock_event.white_hi << 8)
			| clock_event.white_lo;
		black_seconds = ((uint16_t)clock_event.black_hi << 8)
			| clock_event.black_lo;
		side_to_move = clock_event.flags & 1
			? LCH_SIDE_BLACK
			: LCH_SIDE_WHITE;
		event_flags &= (uint8_t)~EVENT_CLOCK;
	}
	if (event_flags & EVENT_ACCEPTED) {
		if (pending_move
			&& accepted_event.from_sq == local_move.from_sq
			&& ChessBoard_NormalizeDestination(
				&board, accepted_event.from_sq, accepted_event.to_sq
			) == local_move.to_sq
			&& accepted_event.promo == local_move.promo) {
			ChessBoard_ApplyMove(
				&board,
				local_move.from_sq,
				local_move.to_sq,
				local_move.promo
			);
			log_move(&local_move, local_side);
			pending_move = 0;
			side_to_move = local_side ^ 1;
			show_status(PSTR("THEIR TURN"));
		}
		event_flags &= (uint8_t)~EVENT_ACCEPTED;
	}
	if (event_flags & EVENT_OPP_MOVE) {
		blinking1 = display_position(opponent_event.from_sq);
		blinking2 = display_position(opponent_event.to_sq);
		opponent_flash = 45;
		ChessBoard_ApplyMove(
			&board,
			opponent_event.from_sq,
			opponent_event.to_sq,
			opponent_event.promo
		);
		log_move(&opponent_event, local_side ^ 1);
		side_to_move = local_side;
		play_sound(SOUND_REMOTE_MOVE);
		show_status(PSTR("YOUR TURN"));
		event_flags &= (uint8_t)~EVENT_OPP_MOVE;
	}
	if (event_flags & EVENT_ERROR) {
		if (resign_requested == 2) resign_requested = 0;
		if (error_event.code == LCH_ERR_REMOTE_CLOSED
			|| error_event.code == LCH_ERR_NO_GAME
			|| error_event.code == LCH_ERR_ALREADY_GAME) {
			pending_move = 0;
			game_interrupted = 1;
			game_finished = 1;
			show_status(PSTR("INTERRUPTED"));
		} else if (pending_move) {
			pending_move = 0;
			side_to_move = local_side;
			play_sound(SOUND_MOVE_ERROR);
			show_status(PSTR("BAD MOVE"));
		} else {
			show_status(PSTR("SERVER ERROR"));
		}
		event_flags &= (uint8_t)~EVENT_ERROR;
	}
	if (event_flags & EVENT_END) {
		game_finished = 1;
		event_flags &= (uint8_t)~EVENT_END;
	}
	if (uzenet_step == UN_STEP_ERROR) {
		game_finished = 1;
	}
}

static void send_resign(void) {
	LchOneByte resign = {LCH_CL_RESIGN};
	if (send_packet(&resign, sizeof(resign))) {
		resign_requested = 2;
		show_status(PSTR("RESIGNING"));
	}
}

static void show_game_result(void) {
	blinking1 = blinking2 = 0xFF;
	draw_board();
	if (uzenet_step == UN_STEP_ERROR) {
		show_status(PSTR("NETWORK LOST"));
	} else if (game_interrupted) {
		print_game_text(28, 26, PSTR("GAME"));
		show_status(PSTR("INTERRUPTED"));
	} else if (end_event.result == LCH_RESULT_WIN) {
		show_status(PSTR("YOU WIN"));
		play_sound(SOUND_MATE);
	} else if (end_event.result == LCH_RESULT_LOSS) {
		show_status(PSTR("YOU LOSE"));
		play_sound(SOUND_MATE);
	} else if (end_event.result == LCH_RESULT_DRAW) {
		show_status(PSTR("DRAW"));
		play_sound(SOUND_DRAW);
	} else {
		show_status(PSTR("GAME ENDED"));
	}
	wait_release();
	while (!(input.buttons)) {
		draw_board();
	}
	wait_release();
}

static void play_game(void) {
	while (!game_finished) {
		process_events();
		if (game_finished) {
			break;
		}
		if (resign_requested == 1) {
			resign_requested = 0;
			send_resign();
		}
		if (side_to_move == local_side && !pending_move && !resign_requested) {
			show_status(PSTR("YOUR TURN"));
			if (read_local_move(&local_move)) {
				if (send_packet(&local_move, sizeof(local_move))) {
					pending_move = 1;
					show_status(PSTR("VALIDATING"));
				}
			}
		} else {
			uint16_t buttons;
			draw_board();
			buttons = input.buttons;
			show_pointer();
			if ((buttons & (BTN_SELECT | INPUT_MOUSE_RIGHT)) && game_menu())
				resign_requested = 1;
		}
	}
	show_game_result();
}

void Uzenet_OnTunnelFrame(
	uint8_t tunnel,
	const uint8_t *payload,
	uint8_t length
) {
	if (tunnel != LCH_TUNNEL || length == 0) {
		return;
	}
	switch (payload[0]) {
	case LCH_SV_HELLO:
		if (length >= sizeof(LchServerHello)) {
			const LchServerHello *hello = (const LchServerHello *)payload;
			server_capabilities = hello->capabilities;
			capabilities_known = 1;
			event_flags |= EVENT_HELLO;
		}
		break;
	case LCH_SV_GAME_START:
		if (length >= sizeof(LchGameStart)) {
			memcpy(&start_event, payload, sizeof(start_event));
			event_flags |= EVENT_START;
		}
		break;
	case LCH_SV_OPP_MOVE:
		if (length >= sizeof(LchMove)) {
			memcpy(&opponent_event, payload, sizeof(opponent_event));
			event_flags |= EVENT_OPP_MOVE;
		}
		break;
	case LCH_SV_MOVE_ACCEPTED:
		if (length >= sizeof(LchMove)) {
			memcpy(&accepted_event, payload, sizeof(accepted_event));
			event_flags |= EVENT_ACCEPTED;
		}
		break;
	case LCH_SV_GAME_END:
		if (length >= sizeof(LchGameEnd)) {
			memcpy(&end_event, payload, sizeof(end_event));
			event_flags |= EVENT_END;
		}
		break;
	case LCH_SV_ERROR:
		if (length >= sizeof(LchError)) {
			memcpy(&error_event, payload, sizeof(error_event));
			event_flags |= EVENT_ERROR;
		}
		break;
	case LCH_SV_CLOCK:
		if (length >= sizeof(LchClock)) {
			memcpy(&clock_event, payload, sizeof(clock_event));
			event_flags |= EVENT_CLOCK;
		}
		break;
	case LCH_SV_SEEKING:
		event_flags |= EVENT_SEEKING;
		break;
	default:
		break;
	}
}

int main(void) {
	struct EepromBlockStruct eeprom_data = {0};

	InitMusicPlayer(patches);
	settings = SETTINGS_SOUND | SETTINGS_MUSIC;
	color_preference = 0;
	time_control = 1;
	if (EepromReadBlock(EEPR_BLOCK_ID, &eeprom_data) == 0
		&& (eeprom_data.data[EEPR_SIGNATURE_POS] == EEPR_SIGNATURE || eeprom_data.data[EEPR_SIGNATURE_POS] == EEPR_OPTIONS_SIGNATURE || eeprom_data.data[EEPR_SIGNATURE_POS] == EEPR_LEGACY_SIGNATURE)) {
		if (eeprom_data.data[EEPR_COLOR_POS] < 3) {
			color_preference = eeprom_data.data[EEPR_COLOR_POS];
		}
		if (eeprom_data.data[EEPR_TIME_POS] < (eeprom_data.data[EEPR_SIGNATURE_POS] == EEPR_LEGACY_SIGNATURE ? 4 : TIME_COUNT)) {
			time_control = eeprom_data.data[EEPR_TIME_POS];
		}
		settings = eeprom_data.data[EEPR_SETTINGS_POS]
			& (SETTINGS_SOUND | SETTINGS_MUSIC | SETTINGS_RATED);
	}

	if (eeprom_data.data[EEPR_SIGNATURE_POS] == EEPR_SIGNATURE || eeprom_data.data[EEPR_SIGNATURE_POS] == EEPR_OPTIONS_SIGNATURE) {
		if (eeprom_data.data[EEPR_OPPONENT_POS] <= (eeprom_data.data[EEPR_SIGNATURE_POS] == EEPR_SIGNATURE ? OPPONENT_CHALLENGE : OPPONENT_HUMAN)) opponent = eeprom_data.data[EEPR_OPPONENT_POS];
		if (eeprom_data.data[EEPR_LEVEL_POS] >= 1 && eeprom_data.data[EEPR_LEVEL_POS] <= 8) ai_level = eeprom_data.data[EEPR_LEVEL_POS];
		if (eeprom_data.data[EEPR_MINUTES_POS] >= 1 && eeprom_data.data[EEPR_MINUTES_POS] <= 180) custom_minutes = eeprom_data.data[EEPR_MINUTES_POS];
		if (eeprom_data.data[EEPR_INCREMENT_POS] <= 60) custom_increment = eeprom_data.data[EEPR_INCREMENT_POS];
	}
	if (eeprom_data.data[EEPR_SIGNATURE_POS] == EEPR_SIGNATURE && eeprom_data.data[EEPR_NAME_LEN_POS] <= LCH_USERNAME_MAX) {
		uint8_t length = eeprom_data.data[EEPR_NAME_LEN_POS];
		memcpy(challenge_name,eeprom_data.data+EEPR_NAME_POS,length); challenge_name[length]=0;
		if (!valid_username(challenge_name)) challenge_name[0]=0;
	}
	if (!time_allowed(time_control)) time_control = 1;
	Input_Init();
	Uzenet_Init();
	for (;;) {
		show_menu();
		eeprom_data.id = EEPR_BLOCK_ID;
		eeprom_data.data[EEPR_COLOR_POS] = color_preference;
		eeprom_data.data[EEPR_SETTINGS_POS] = settings;
		eeprom_data.data[EEPR_TIME_POS] = time_control;
		eeprom_data.data[EEPR_SIGNATURE_POS] = EEPR_SIGNATURE;
		eeprom_data.data[EEPR_OPPONENT_POS] = opponent;
		eeprom_data.data[EEPR_LEVEL_POS] = ai_level;
		eeprom_data.data[EEPR_MINUTES_POS] = custom_minutes;
		eeprom_data.data[EEPR_INCREMENT_POS] = custom_increment;
		eeprom_data.data[EEPR_NAME_LEN_POS] = strlen(challenge_name);
		memcpy(eeprom_data.data+EEPR_NAME_POS,challenge_name,LCH_USERNAME_MAX);
		EepromWriteBlock(&eeprom_data);

		if (!wait_for_network()) {
			continue;
		}
		if (!begin_seek()) {
			continue;
		}
		play_song((char *)music);
		if ((settings & (SETTINGS_SOUND | SETTINGS_MUSIC)) == 0) {
			DisableSoundEngine();
		}
		init_game();
		play_game();
		StopSong();
	}
}
