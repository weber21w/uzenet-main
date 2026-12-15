#include <assert.h>
#include <stdio.h>

#define main lichess_rom_main
#include "../Lichess.c"
#undef main

uint8_t vram[40 * 28];
volatile uint8_t uzenet_step = UN_STEP_READY;
volatile uint8_t uzenet_error;

static uint8_t simulate_handshake;
static uint8_t handshake_capabilities;
static uint8_t new_game_requests;
static uint8_t direct_requests;
static uint8_t personal_account_prompt;
static const uint16_t *input_script;
static uint8_t input_count, input_offset;
static uint16_t frame_buttons;
static uint8_t frames;
static uint8_t inject_clock_frame;
static uint8_t inject_end_frame;
static uint8_t menu_draws, status_draws, retries, ready_frame;
static uint8_t expected_minutes = 10, expected_increment, last_request_flags;

void Input_ReadRaw(InputRaw *raw) {
	*raw = (InputRaw){{frame_buttons, 0}, {0, 0}};
}

static void script(const uint16_t *buttons, uint8_t count) {
	input_script = buttons;
	input_count = count;
	input_offset = 0;
	frames = 0;
	frame_buttons = 0;
	Input_Init();
}

void SetTileTable(const void *table) { (void)table; }
void SetFontTilesIndex(uint8_t index) { (void)index; }
void ClearVram(void) {}
void EnableSoundEngine(void) {}
void DrawMap2(uint8_t x, uint8_t y, const void *map) {
	(void)x; (void)y; (void)map;
	if (map == menu_screen) ++menu_draws;
}
void Print(uint8_t x, uint8_t y, const char *text) {
	(void)x; (void)y;
	if (y == 25) ++status_draws;
	if (strcmp(text, "Connect your Lichess") == 0) personal_account_prompt = 1;
}
void Uzenet_Retry(void) { ++retries; uzenet_step = UN_STEP_WAIT_LINK; }
uint8_t Uzenet_IsReady(void) { return uzenet_step == UN_STEP_READY; }
void SetTile(uint8_t x, uint8_t y, uint8_t tile) {
	assert(x < 40 && y < 28);
	vram[x + y * 40] = tile;
}
uint16_t ReadJoypad(uint8_t joypad) {
	(void)joypad;
	return 0;
}
void TriggerFx(uint8_t patch, uint8_t volume, bool retrigger) {
	(void)patch; (void)volume; (void)retrigger;
}
void Uzenet_WaitVsync(uint8_t count) {
	while (count--) {
		assert(++frames < 100);
		frame_buttons = input_offset < input_count ? input_script[input_offset++] : 0;
		Uzenet_OnFrame();
		if (ready_frame && frames == ready_frame) uzenet_step = UN_STEP_READY;
		if (inject_clock_frame && frames == inject_clock_frame) {
			LchClock clock = {LCH_SV_CLOCK, 0, 1, 2, 1, 3};
			Uzenet_OnTunnelFrame(LCH_TUNNEL, (const uint8_t *)&clock, sizeof(clock));
		}
		if (inject_end_frame && frames == inject_end_frame) {
			LchGameEnd end = {LCH_SV_GAME_END, LCH_RESULT_LOSS, 1, 0};
			Uzenet_OnTunnelFrame(LCH_TUNNEL, (const uint8_t *)&end, sizeof(end));
		}
	}
}
uint8_t Uzenet_TrySendTunnel(uint8_t tunnel, const void *payload, uint8_t length) {
	const uint8_t *packet = payload;
	assert(tunnel == LCH_TUNNEL);
	assert(length != 0);
	if (simulate_handshake && packet[0] == LCH_CL_HELLO) {
		LchServerHello hello = {
			LCH_SV_HELLO, LCH_PROTO_VERSION,
			handshake_capabilities, 0
		};
		Uzenet_OnTunnelFrame(tunnel, (const uint8_t *)&hello, sizeof(hello));
	} else if (packet[0] == LCH_CL_CHALLENGE) {
		const LchChallenge *request=payload;
		assert(length==25 && request->name_len==2 && !memcmp(request->username,"AB",2));
		assert(request->minutes==3 && request->increment==3 && (request->flags & LCH_FLAG_HUMAN));
		++direct_requests;
		LchGameStart start={LCH_SV_GAME_START,request->flags,3,3,0,8,"test1234"};
		Uzenet_OnTunnelFrame(tunnel,(const uint8_t *)&start,sizeof(start));
	} else if (packet[0] == LCH_CL_NEW_GAME) {
		const LchNewGame *request = payload;
		LchGameStart start = {LCH_SV_GAME_START, 0, 10, 0, 0, 8, "test1234"};
		++new_game_requests;
		assert(request->minutes == expected_minutes && request->increment == expected_increment);
		last_request_flags = request->flags;
		Uzenet_OnTunnelFrame(tunnel, (const uint8_t *)&start, sizeof(start));
	}
	return 1;
}

static void reset_game(void) {
	ChessBoard_Init(&board);
	event_flags = 0;
	settings = 0;
	local_side = LCH_SIDE_WHITE;
	side_to_move = LCH_SIDE_WHITE;
	pending_move = 1;
	game_finished = 0;
	game_interrupted = 0;
	move_count = 0;
	local_move = (LchMove){LCH_CL_MOVE, 12, 28, 0};
}

static void receive_move(uint8_t type, uint8_t from, uint8_t to) {
	LchMove move = {type, from, to, 0};
	Uzenet_OnTunnelFrame(LCH_TUNNEL, (const uint8_t *)&move, sizeof(move));
}

int main(void) {
	/* The complete old logo, including the raised 4, is replaced in the map. */
	assert((uint8_t)menu_screen[2 + 8 * 40 + 23] == MENU_FONT_START);
	assert((uint8_t)menu_screen[2 + 8 * 40 + 24] == MENU_FONT_START);
	for (uint8_t i = 0; i < 7; ++i)
		assert((uint8_t)menu_screen[2 + 9 * 40 + 22 + i] == MENU_FONT_START + "LICHESS"[i] - ' ');
	/* Idle frames repaint neither the background nor the unchanged status. */
	const uint16_t start_menu[] = {0, 0, 0, 0, BTN_START, 0};
	script(start_menu, sizeof(start_menu) / sizeof(start_menu[0]));
	show_menu();
	assert(menu_draws == 1 && status_draws == 1);
	/* START after a link timeout retries, allowing a late browser connection. */
	uzenet_step = UN_STEP_ERROR;
	uzenet_error = UN_ERROR_NO_LINK;
	script(NULL, 0);
	ready_frame = 5;
	assert(wait_for_network() && retries == 1 && frames == 5);
	ready_frame = 0;
	assert(menu_draws == 2 && status_draws == 2);
	/* No coordinate frame remains outside the 8x8 board. */
	for (uint8_t y = 0; y < 28; ++y) {
		for (uint8_t x = 0; x < 40; ++x) {
			uint8_t tile = (uint8_t)game_board[2 + y * 40 + x];
			if (x >= BOARD_OFFSET_X && x < BOARD_OFFSET_X + 24
				&& y >= BOARD_OFFSET_Y && y < BOARD_OFFSET_Y + 24) {
				assert(tile == 171 || tile == 172);
			} else assert(tile == 0);
		}
	}
	/* Promotion and ordinary moves reuse the bottom row after scrolling.
	 * Clear both the old promotion glyph and White's number on Black's row. */
	move_count = 24;
	LchMove promotion = {LCH_CL_MOVE, 48, 56, LCH_PROMO_Q};
	log_move(&promotion, LCH_SIDE_WHITE);
	assert(vram[36 + 25 * 40] == GAME_FONT_QUEEN);
	LchMove ordinary = {LCH_CL_MOVE, 63, 62, LCH_PROMO_NONE};
	log_move(&ordinary, LCH_SIDE_BLACK);
	assert(vram[36 + 25 * 40] == 0);
	assert(vram[28 + 25 * 40] == 0 && vram[30 + 25 * 40] == 0);
	assert(vram[36 + 24 * 40] == GAME_FONT_QUEEN);
	log_move(&ordinary, LCH_SIDE_WHITE);
	assert(vram[36 + 25 * 40] == 0 && vram[28 + 25 * 40] == GAME_FONT_0);
	log_move(&ordinary, LCH_SIDE_BLACK);
	assert(vram[36 + 25 * 40] == 0 && vram[28 + 25 * 40] == 0);


	/* Timed clocks tick on the active side and resync to server snapshots. */
	reset_game(); ui_game_tiles = 1; game_untimed = clock_frames = 0;
	white_seconds = 10; black_seconds = 20;
	for (uint8_t i = 0; i < 60; ++i) Uzenet_OnFrame();
	assert(white_seconds == 9 && black_seconds == 20);
	LchClock sync = {LCH_SV_CLOCK,1,0,30,0,40};
	Uzenet_OnTunnelFrame(LCH_TUNNEL,(const uint8_t *)&sync,sizeof(sync));process_events();
	for (uint8_t i = 0; i < 60; ++i) Uzenet_OnFrame();
	assert(white_seconds == 30 && black_seconds == 39);
	game_untimed = 1;
	for (uint8_t i = 0; i < 60; ++i) Uzenet_OnFrame();
	assert(black_seconds == 39);
	game_untimed = 0; game_finished = 1;
	for (uint8_t i = 0; i < 60; ++i) Uzenet_OnFrame();
	assert(black_seconds == 39);
	ui_game_tiles = 0;
	LchClock clock = {LCH_SV_CLOCK, 0, 2, 87, 2, 86};
	LchError error = {LCH_SV_ERROR, LCH_ERR_BAD_MOVE, 0, 0};
	LchGameEnd end = {LCH_SV_GAME_END, LCH_RESULT_WIN, 1, 0};
	show_status(PSTR("YOUR TURN"));
	assert(vram[28 + 27 * 40] == GAME_TEXT_A + 'Y' - 'A');
	assert(vram[32 + 27 * 40] == 0);
	assert(vram[39 + 27 * 40] == 0);

	reset_game();
	receive_move(LCH_SV_MOVE_ACCEPTED, 12, 28);
	receive_move(LCH_SV_OPP_MOVE, 52, 36);
	Uzenet_OnTunnelFrame(LCH_TUNNEL, (const uint8_t *)&clock, sizeof(clock));
	process_events();
	assert(!pending_move && side_to_move == LCH_SIDE_WHITE);
	assert(ChessBoard_Piece(&board, 28) == CH_PIECE_PAWN);
	assert(ChessBoard_Piece(&board, 36) == (CH_PIECE_PAWN | CH_COLOR_BLACK));
	assert(move_count == 2 && white_seconds == 599 && black_seconds == 598);

	/* A repeated confirmation must not apply the same move twice. */
	receive_move(LCH_SV_MOVE_ACCEPTED, 12, 28);
	process_events();
	assert(move_count == 2);

	reset_game();
	receive_move(LCH_SV_MOVE_ACCEPTED, 11, 27);
	process_events();
	assert(pending_move && move_count == 0);
	Uzenet_OnTunnelFrame(LCH_TUNNEL, (const uint8_t *)&error, sizeof(error));
	process_events();
	assert(!pending_move && move_count == 0);
	assert(ChessBoard_Piece(&board, 12) == CH_PIECE_PAWN);
	for (uint8_t code = LCH_ERR_ALREADY_GAME; code <= LCH_ERR_REMOTE_CLOSED; ++code) {
		if (code == LCH_ERR_BAD_MOVE) continue;
		reset_game();
		error.code = code;
		Uzenet_OnTunnelFrame(LCH_TUNNEL, (const uint8_t *)&error, sizeof(error));
		process_events();
		assert(game_finished && game_interrupted && !pending_move);
		assert(move_count == 0);
	}

	/* Locally selected e1g1 is confirmed by Lichess as e1h1. */
	reset_game();
	board.squares[5] = board.squares[6] = CH_PIECE_NONE;
	local_move = (LchMove){LCH_CL_MOVE, 4, 6, 0};
	receive_move(LCH_SV_MOVE_ACCEPTED, 4, 7);
	process_events();
	assert(!pending_move && move_count == 1);
	assert(ChessBoard_Piece(&board, 6) == CH_PIECE_KING);
	assert(ChessBoard_Piece(&board, 5) == CH_PIECE_ROOK);

	board.squares[61] = board.squares[62] = CH_PIECE_NONE;
	receive_move(LCH_SV_OPP_MOVE, 60, 63);
	process_events();
	assert(ChessBoard_Piece(&board, 62) == (CH_PIECE_KING | CH_COLOR_BLACK));
	assert(ChessBoard_Piece(&board, 61) == (CH_PIECE_ROOK | CH_COLOR_BLACK));
	Uzenet_OnTunnelFrame(LCH_TUNNEL, (const uint8_t *)&end, sizeof(end));
	process_events();
	assert(game_finished);

	/* A fallback HELLO must never result in a public seek. */
	simulate_handshake = 1;
	handshake_capabilities = LCH_CAP_SHARED_ACCOUNT | LCH_CAP_GAME_OPTIONS;
	const uint16_t dismiss[] = {BTN_A, 0};
	script(dismiss, sizeof(dismiss) / sizeof(dismiss[0]));
	assert(begin_seek() == 0);
	assert(personal_account_prompt && new_game_requests == 0);
	handshake_capabilities = LCH_CAP_GAME_OPTIONS;
	opponent = OPPONENT_HUMAN;
	assert(begin_seek() == 1);
	assert(new_game_requests == 1);
	/* The deployed ROM ignores the additive AI capability. The relay routes
	 * this same NEW_GAME packet to AI and clears its rated flag server-side. */
	handshake_capabilities = LCH_CAP_GUEST_AI | LCH_CAP_GAME_OPTIONS;
	opponent = OPPONENT_AI;
	assert(begin_seek() == 1);
	assert(new_game_requests == 2);
	/* Every mode is explicit, and AI requests can never retain the rated bit. */
	assert(last_request_flags == LCH_FLAG_AI);
	settings = SETTINGS_RATED;
	ai_level = 8;
	time_control = TIME_UNLIMITED;
	expected_minutes = expected_increment = 0;
	assert(begin_seek());
	assert(last_request_flags == (LCH_FLAG_AI | (7 << LCH_AI_LEVEL_SHIFT)));
	assert(!(last_request_flags & LCH_FLAG_RATED));
	game_untimed = 1; draw_clock_value(0, 0);
	assert(vram[31] == GAME_FONT_DASH && vram[33] == GAME_FONT_COLON);
	game_untimed = 0; draw_clock_value(0, 10800);
	assert(vram[30] == GAME_FONT_0 + 1 && vram[31] == GAME_FONT_0 + 8 && vram[32] == GAME_FONT_0);
	opponent = OPPONENT_HUMAN;
	for (uint8_t i = 0; i < TIME_UNLIMITED; ++i) assert(time_allowed(i) == (i < 5));
	assert(!time_allowed(TIME_UNLIMITED));
	time_control = TIME_CUSTOM; custom_minutes = 3; custom_increment = 2;
	assert(!clock_valid()); opponent = OPPONENT_AI; assert(clock_valid());
	custom_minutes = 1; custom_increment = 0; assert(!clock_valid());
	custom_minutes = 2; custom_increment = 1; assert(!clock_valid());
	opponent = OPPONENT_HUMAN;
	script(dismiss, sizeof(dismiss) / sizeof(dismiss[0]));
	assert(!begin_seek() && new_game_requests == 3); /* shared guest cannot seek a human */
	handshake_capabilities = 0;
	opponent = OPPONENT_AI;
	script(dismiss, sizeof(dismiss) / sizeof(dismiss[0]));
	assert(!begin_seek() && new_game_requests == 3); /* old relay cannot silently select another opponent */
	time_control = 0; ai_level = 1; settings = 0;
	expected_minutes = 10;
	/* The new rows accept level, custom minutes/increment and side edits. */
	simulate_handshake = 0;
	time_control = 1; custom_minutes = 10; custom_increment = 5;
	const uint16_t options[] = {
	 BTN_DOWN,0,BTN_RIGHT,0, BTN_DOWN,0,BTN_LEFT,0,BTN_LEFT,0,
	 BTN_DOWN,0,BTN_RIGHT,0, BTN_DOWN,0,BTN_LEFT,0,
	 BTN_DOWN,0,BTN_RIGHT,0, BTN_START,0
	};
	script(options,sizeof(options)/sizeof(options[0]));show_menu();
	assert(ai_level == 2 && time_control == TIME_CUSTOM);
	assert(custom_minutes == 11 && custom_increment == 4 && color_preference == 1);
	assert(clock_valid());
	/* A live guest HELLO changes the menu to AI-only before Start. */
	simulate_handshake = 1; handshake_capabilities = LCH_CAP_GAME_OPTIONS | LCH_CAP_GUEST_AI;
	opponent = OPPONENT_HUMAN;
	const uint16_t guest[] = {BTN_RIGHT,0,BTN_START,0};
	script(guest,sizeof(guest)/sizeof(guest[0]));show_menu();
	assert(opponent == OPPONENT_AI && guest_only());
	color_preference = 0;
	/* Challenge clocks allow Blitz, and the controller keyboard edits a name. */
	assert(valid_username("AB") && valid_username("Player_123-AB"));
	assert(!valid_username("A") && !valid_username("a/b") && !valid_username("ABCDEFGHIJKLMNOPQRSTU"));
	capabilities_known=0;challenge_name[0]=0;
	const uint16_t name_keys[]={BTN_A,0,BTN_RIGHT,0,BTN_A,0,BTN_START,0};
	script(name_keys,sizeof(name_keys)/sizeof(name_keys[0]));
	assert(edit_challenge_name() && !strcmp(challenge_name,"AB"));
	const uint16_t name_cancel[]={BTN_B,0,BTN_SELECT,0};
	script(name_cancel,sizeof(name_cancel)/sizeof(name_cancel[0]));
	assert(!edit_challenge_name() && !strcmp(challenge_name,"AB"));
	opponent=OPPONENT_CHALLENGE;time_control=TIME_CUSTOM;custom_minutes=3;custom_increment=3;
	assert(clock_valid() && !time_allowed(TIME_UNLIMITED));
	handshake_capabilities=LCH_CAP_GAME_OPTIONS|LCH_CAP_DIRECT_CHALLENGE;
	script(NULL,0);assert(begin_seek() && direct_requests==1 && new_game_requests==3);
	handshake_capabilities=LCH_CAP_GAME_OPTIONS;
	script(dismiss,2);assert(!begin_seek() && direct_requests==1);
	handshake_capabilities=LCH_CAP_GAME_OPTIONS|LCH_CAP_DIRECT_CHALLENGE|LCH_CAP_GUEST_AI;
	script(dismiss,2);assert(!begin_seek() && direct_requests==1);
	/* Opt-in shared human play stays casual and cannot access direct challenges. */
	handshake_capabilities=LCH_CAP_GAME_OPTIONS|LCH_CAP_DIRECT_CHALLENGE|LCH_CAP_GUEST_AI|LCH_CAP_GUEST_HUMAN;
	capabilities_known=1;server_capabilities=handshake_capabilities;opponent=OPPONENT_CHALLENGE;
	script(dismiss,2);assert(!begin_seek() && direct_requests==1);
	opponent=OPPONENT_HUMAN;time_control=1;settings=SETTINGS_RATED;
	expected_minutes=10;expected_increment=5;
	script(NULL,0);assert(begin_seek() && last_request_flags==LCH_FLAG_HUMAN && new_game_requests==4);
	/* Cycling a connected guest's menu never reaches Challenge. */
	opponent=OPPONENT_HUMAN;
	const uint16_t shared_menu[]={BTN_RIGHT,0,BTN_RIGHT,0,BTN_START,0};
	script(shared_menu,sizeof(shared_menu)/sizeof(shared_menu[0]));show_menu();
	assert(opponent==OPPONENT_HUMAN && guest_account() && !guest_only());



	/* Opening the menu and selecting Resume never requests resignation. */
	reset_game();
	const uint16_t resume[] = {BTN_A, 0};
	script(resume, sizeof(resume) / sizeof(resume[0]));
	assert(game_menu() == 0 && !resign_requested);

	/* A first Resign choice opens confirmation with Cancel selected. */
	const uint16_t cancel[] = {BTN_DOWN, 0, BTN_A, 0, BTN_A, 0};
	script(cancel, sizeof(cancel) / sizeof(cancel[0]));
	assert(game_menu() == 0 && !resign_requested);

	/* Explicit second confirmation is required; network clocks keep flowing. */
	const uint16_t confirm[] = {BTN_DOWN, 0, BTN_A, 0, BTN_DOWN, 0, BTN_A, 0};
	script(confirm, sizeof(confirm) / sizeof(confirm[0]));
	inject_clock_frame = 4;
	assert(game_menu() == 1);
	assert(white_seconds == 258 && black_seconds == 259);
	inject_clock_frame = 0;
	assert(vram[11 + 10 * 40] != GAME_TEXT_A + 'R' - 'A');

	/* A game ending while confirmation is open closes the popup safely. */
	script(confirm, sizeof(confirm) / sizeof(confirm[0]));
	inject_end_frame = 4;
	assert(game_menu() == 0 && game_finished && !popup_visible);
	inject_end_frame = 0;

	/* Actual mouse words select a board square without becoming pad buttons. */
	reset_game();
	const uint16_t click[] = {MOUSE_SIGNATURE | 0x0200, MOUSE_SIGNATURE};
	script(click, sizeof(click) / sizeof(click[0]));
	input.x = (BOARD_OFFSET_X + 4 * BOARD_SQUARE_SIZE_X + 1) * TILE_WIDTH;
	input.y = (BOARD_OFFSET_Y + 6 * BOARD_SQUARE_SIZE_Y + 1) * TILE_HEIGHT;
	uint8_t position = 0, square = 0;
	assert(select_square(&position, &square) && square == 12 && position == 0x64);

	/* A left click outside the board never selects the previous square. */
	const uint16_t outside[] = {MOUSE_SIGNATURE | 0x0200, MOUSE_SIGNATURE, BTN_A, 0};
	script(outside, sizeof(outside) / sizeof(outside[0]));
	input.x = input.y = 0;
	position = 0x64;
	assert(select_square(&position, &square) && square == 12 && frames == 4);

	/* The mouse can activate Resume in the popup. */
	script(click, sizeof(click) / sizeof(click[0]));
	input.x = 12 * TILE_WIDTH;
	input.y = 12 * TILE_HEIGHT;
	assert(game_menu() == 0);

	puts("PASS: ROM move confirmation, reply ordering, castling, rejection, personal account seek");
	return 0;
}
