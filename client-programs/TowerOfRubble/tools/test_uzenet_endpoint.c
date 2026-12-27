/*
 * Host endpoint regression test for Tower of Rubble EX UzeNet UART v4 client.
 *
 * Compiles the actual uzenet.c against the actual custom-firmware v4 endpoint
 * (un_endpoint.c, un_client.c, un_services.c, un_wire.c, un_minimal.c).
 */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "un_endpoint.h"
#include "../uzenet.c"

static UnEndpoint endpoint;
static UrClient client;
static UrGame game;
static UnRx command;
static UnScores scores;

static u32 millis;
static u8 rx_wire[64], tx_wire[16];
static unsigned rx_head, rx_tail, tx_head, tx_tail;
static unsigned current_baud;
static u8 uart_rxtx_enabled;
static u8 entered_sent;
static u8 fail_first_low_ack;
static u8 low_ack_seen;
static u8 fail_start_once;
static u8 start_calls;
static u8 fail_cancel;
static u8 cancel_calls;
static u8 esp_resets;
static u8 cancel_pressed;
static u8 baud_149_reqs;

/* Simulated score backend (fed through real un_scores.c state machine) */
typedef struct {
	u32 score;
	char name[14];
} SimScoreEntry;

static SimScoreEntry sim_board[16];
static unsigned sim_board_count;
static u8 sim_scores_disabled;
static u8 sim_score_inflight;
static u8 sim_score_req[USCORE_REQUEST_BYTES];
static u8 sim_score_delay;

/* Simulated peer state */
static u8 sim_active_mask;
static u8 sim_ready_mask;
static u8 sim_phase;
static u16 sim_epoch;
static u8 sim_peer_pads[UN_MAX_PLAYERS];

u16 TorHostVsyncCounter(void){
	return (u16)(millis / 17u);
}

u8 TorHostUartUnread(void){
	return (u8)((rx_head - rx_tail) & 63u);
}

s16 TorHostUartRead(void){
	if(rx_head == rx_tail)
		return -1;
	u8 v = rx_wire[rx_tail];
	rx_tail = (rx_tail + 1u) & 63u;
	return v;
}

s8 TorHostUartSend(u8 data){
	unsigned next = (tx_head + 1u) & 15u;
	if(next == tx_tail)
		return -1;
	tx_wire[tx_head] = data;
	tx_head = next;
	return 0;
}

u8 TorHostUartTxEmpty(void){
	return tx_head == tx_tail;
}

void TorHostUartConfigure(u8 ubrr, u8 enable_rxtx){
	current_baud = (ubrr == UN_UBRR_149148) ? 149148u : 9600u;
	uart_rxtx_enabled = enable_rxtx;
	rx_head = rx_tail = tx_head = tx_tail = 0u;
}

void TorHostEspReset(void){
	esp_resets++;
	entered_sent = 0u;
	current_baud = 9600u;
}

u8 TorNetCancelPressed(void){
	return cancel_pressed;
}

void um_drive(u8 low){
	(void)low;
}

u8 um_pin(void){
	if(un.serial.phase == UM_LOW_ACK){
		if(fail_first_low_ack){
			/* Keep PA7 high so first cold entry times out in UM_LOW_ACK. */
			return 1u;
		}
		low_ack_seen = 1u;
		return 0u;
	}
	return 1u;
}

void un_put(u8 byte){
	unsigned next = (rx_head + 1u) & 63u;
	assert(next != rx_tail);
	rx_wire[rx_head] = byte;
	rx_head = next;
}

int ur_mac(const uint8_t key[32], uint8_t domain, const uint8_t *body, size_t n, uint8_t tag[16]){
	(void)key; (void)domain; (void)body; (void)n;
	memset(tag, 0x5Au, 16u);
	return 1;
}

uint8_t ue_scores(const uint8_t *p, uint8_t n, uint32_t now, uint8_t out[22]){
	if(sim_scores_disabled)
		return 0u;
	return uscores_command(&scores, p, n, now, out);
}

static void put_be32(u8 *dst, u32 v){
	dst[0] = (u8)(v >> 24);
	dst[1] = (u8)(v >> 16);
	dst[2] = (u8)(v >> 8);
	dst[3] = (u8)v;
}

static void service_score_backend(void){
	if(!sim_score_inflight){
		if(uscores_next(&scores, millis, sim_score_req)){
			assert(sim_score_req[0] == USCORE_CONTROL);
			assert(memcmp(sim_score_req + 6, "TOWRUB01", 8) == 0);
			sim_score_inflight = 1u;
			sim_score_delay = 2u; /* Force client to poll USCORE_PENDING */
		}
		return;
	}
	if(sim_score_delay){
		sim_score_delay--;
		return;
	}
	sim_score_inflight = 0u;

	u8 kind = sim_score_req[1];
	u8 board = sim_score_req[14];
	u32 val = (u32)sim_score_req[15] | ((u32)sim_score_req[16] << 8) |
	          ((u32)sim_score_req[17] << 16) | ((u32)sim_score_req[18] << 24);

	u8 rep[256];
	memcpy(rep, sim_score_req + 2, 4u); /* job_id LE32 */
	if(kind == 1u){
		/* Insert into descending leaderboard */
		unsigned pos = sim_board_count;
		if(sim_board_count < 16u){
			while(pos > 0u && sim_board[pos - 1u].score < val){
				sim_board[pos] = sim_board[pos - 1u];
				pos--;
			}
			sim_board[pos].score = val;
			snprintf(sim_board[pos].name, sizeof(sim_board[pos].name),
			         "Player%u", sim_board_count + 1u);
			sim_board_count++;
		}
		/* Competition rank (ties share rank) */
		u16 rank = 1u;
		for(unsigned i = 0u; i < sim_board_count; i++){
			if(sim_board[i].score > val)
				rank++;
		}
		rep[4] = 0x90u;
		rep[5] = USCORE_OK;
		rep[6] = board;
		put_be32(rep + 7, val);
		rep[11] = (u8)(rank >> 8);
		rep[12] = (u8)rank;
		assert(uscores_receive(&scores, rep, 13u) == 1);
	}else if(kind == 2u){
		unsigned cnt = sim_board_count < val ? sim_board_count : (unsigned)val;
		if(cnt > USCORE_ROWS)
			cnt = USCORE_ROWS;
		rep[4] = 0x91u;
		rep[5] = USCORE_OK;
		rep[6] = board;
		rep[7] = (u8)cnt;
		unsigned at = 8u;
		u8 last_rank = 1u;
		for(unsigned i = 0u; i < cnt; i++){
			u8 rank = (i && sim_board[i].score == sim_board[i - 1u].score)
			        ? last_rank : (u8)(i + 1u);
			last_rank = rank;
			u8 nlen = (u8)strlen(sim_board[i].name);
			rep[at++] = 0u;
			rep[at++] = rank;
			put_be32(rep + at, sim_board[i].score);
			at += 4u;
			rep[at++] = nlen;
			memcpy(rep + at, sim_board[i].name, nlen);
			at += nlen;
		}
		assert(uscores_receive(&scores, rep, at) == 1);
	}
}

uint8_t ue_start(const uint8_t config[19], uint32_t now){
	assert(memcmp(config, "TOWRUB01", 8) == 0);
	assert(config[16] == 1u);
	assert(config[17] == 4u);
	assert(config[18] == 0x31u); /* UR_READYSTART (0x30) | width 1; DEFER stripped */

	start_calls++;
	if(fail_start_once){
		fail_start_once = 0u;
		return UE_NOT_READY;
	}

	memset(&client, 0, sizeof(client));
	memcpy(client.config, config, 19u);
	client.protocol = UR_PROFILE_READYSTART;
	client.state = UC_READY;
	client.born = now;
	client.last_rx = now;
	client.history.local = 0x01u;
	client.history.all = sim_active_mask;
	client.history.width = 1u;
	for(unsigned s = 1; s < 4u; s++){
		if(sim_active_mask & (1u << s)){
			client.peers[s].known = 1u;
			client.peers[s].mask = (u8)(1u << s);
			client.peers[s].last_ok = now;
		}
	}
	client.lobby.active = sim_active_mask;
	client.lobby.ready = sim_ready_mask;
	client.lobby.phase = sim_phase;
	client.lobby.epoch = sim_epoch;

	u32 seed = 0x13579BDFUL;
	memcpy(client.seed, &seed, 4u);

	/* Seed display names for active seats. */
	client.services.active = 1u;
	client.services.ready = 1u;
	client.services.delay = 2u;
	client.services.known = sim_active_mask;
	static const char *const kNames[4] = { "Alice", "Bob", "Carol", "Dave" };
	for(unsigned s = 0; s < 4u; s++){
		if(sim_active_mask & (1u << s)){
			unsigned len = (unsigned)strlen(kNames[s]);
			memcpy(client.services.names[s], kNames[s], len);
			client.services.length[s] = (u8)len;
		}
	}
	return 0u;
}

static void feed_remote_inputs_and_services(void){
	if(!endpoint.running || client.state != UC_READY)
		return;
	client.last_rx = millis;
	for(unsigned s = 1; s < 4u; s++){
		if(client.history.all & (1u << s)){
			client.peers[s].last_ok = millis;
			client.pace.peer[s].mask = (u8)(1u << s);
			client.pace.peer[s].seen_at = millis;
			client.pace.peer[s].frame = endpoint.frame;
		}
	}
	/* Complete any pending remote barrier using real us_barrier peer slots. */
	if(client.services.barrier_wait == 1u){
		UsBarrier *own = &client.services.barrier[client.peer];
		client.services.barrier_send = 0u;
		for(unsigned s = 0; s < 4u; s++){
			if(s == client.peer || !(client.history.all & (1u << s)))
				continue;
			client.services.barrier[s].generation = own->generation;
			client.services.barrier[s].label = own->label;
			client.services.barrier[s].frame = own->frame;
			client.services.barrier[s].mask = (u8)(1u << s);
		}
	}
	/* Supply peer pads for any frame that has local input submitted. */
	for(uint32_t f = client.history.floor; f < client.next; f++){
		UrFrame *slot = &client.history.frames[f & (UR_WINDOW - 1u)];
		if(!slot->mask || slot->frame != f)
			continue;
		for(unsigned s = 0; s < 4u; s++){
			if((client.history.all & (1u << s)) && !(client.history.local & (1u << s))){
				slot->pads[UR_STRIDE(1u) * s] = (u8)(sim_peer_pads[s] ^ (u8)(f & 0x03u));
				slot->mask |= (u8)(1u << s);
			}
		}
	}
}

static void pump_wire(void){
	/* When PA7 entry reaches UM_ENTRY, send ENTERED v4 frame once. */
	if(un.serial.phase == UM_ENTRY && !entered_sent){
		static const u8 entered[10] = { 'U','N',4,2,0xe5,1,0,13,12,40 };
		un_send(0x80u, entered, sizeof(entered));
		entered_sent = 1u;
	}

	while(tx_head != tx_tail){
		u8 b = tx_wire[tx_tail];
		tx_tail = (tx_tail + 1u) & 15u;
		u8 n = un_receive(&command, b);
		if(!n)
			continue;

		if(command.data[0] == UN_SET_BAUD){
			assert(current_baud == 9600u);
			assert(n == 6u);
			u32 req_baud = (u32)command.data[1] | ((u32)command.data[2] << 8) |
			               ((u32)command.data[3] << 16) | ((u32)command.data[4] << 24);
			assert(req_baud == 149148UL && command.data[5] == 12u);
			baud_149_reqs++;
			u8 rep[5];
			memcpy(rep, command.data + 1, 4u);
			rep[4] = command.data[5];
			un_send(UN_SET_BAUD_REPLY, rep, 5u);
		}else if(command.data[0] == UN_CANCEL){
			cancel_calls++;
			u8 st = fail_cancel ? 2u : 1u;
			if(st == 1u){
				ue_reset(&endpoint); ug_reset(&game);
				memset(&client, 0, sizeof(client));
			}
			un_send(UN_CANCEL_REPLY, &st, 1u);
		}else if(command.data[0] == UM_REQUEST){
			ue_command(&endpoint, &game, &client, command.data + 1, (u8)(n - 1u), millis);
			/* Simulate Room server acknowledging lobby READY action. */
			if(client.protocol == UR_PROFILE_READYSTART && client.state == UC_READY &&
			   client.lobby.waiting && client.lobby.action == 2u){
				client.lobby.waiting = 0u;
				client.lobby.ack = 1u;
				client.lobby.ready = client.lobby.active;
				client.lobby.phase = 2u;
				client.history.all = client.lobby.active;
			}
			feed_remote_inputs_and_services();
			ue_service(&endpoint, &game, &client, millis);
		}
	}

	ue_tick(&endpoint, &client, millis);
	if(endpoint.awaiting){
		feed_remote_inputs_and_services();
		ue_service(&endpoint, &game, &client, millis);
	}
	service_score_backend();
}

void TorNetYieldFrame(void){
	millis += 17u;
	if(fail_first_low_ack && un.serial.phase == UM_FAULT){
		fail_first_low_ack = 0u;
	}
	pump_wire();
}

static void reset_sim(void){
	memset(&endpoint, 0, sizeof(endpoint));
	memset(&client, 0, sizeof(client));
	memset(&game, 0, sizeof(game));
	memset(&command, 0, sizeof(command));
	memset(&scores, 0, sizeof(scores));
	memset(sim_board, 0, sizeof(sim_board));
	sim_board_count = 0u;
	sim_scores_disabled = 0u;
	sim_score_inflight = 0u;
	sim_score_delay = 0u;
	ue_reset(&endpoint); ug_reset(&game);
	millis = 100u;
	rx_head = rx_tail = tx_head = tx_tail = 0u;
	current_baud = 9600u;
	uart_rxtx_enabled = 0u;
	entered_sent = 0u;
	fail_first_low_ack = 0u;
	low_ack_seen = 0u;
	fail_start_once = 0u;
	start_calls = 0u;
	fail_cancel = 0u;
	cancel_calls = 0u;
	esp_resets = 0u;
	cancel_pressed = 0u;
	baud_149_reqs = 0u;
	sim_active_mask = 0x07u; /* 3 players: seats 0, 1, 2 */
	sim_ready_mask = 0x06u;  /* peers 1 & 2 ready; waiting on local seat 0 */
	sim_phase = 0u;
	sim_epoch = 1u;
	sim_peer_pads[0] = 0u;
	sim_peer_pads[1] = 0x40u;
	sim_peer_pads[2] = 0x80u;
	sim_peer_pads[3] = 0xFFu;
	un_saved_ubrr = 0u;
	um_session_reusable = 0u;
}

static void drive_connect_to_lobby(void){
	for(unsigned guard = 0; guard < 500u && uzenet_step != UN_STEP_LOBBY; guard++){
		if(!Uzenet_StepConnect()){
			fprintf(stderr, "CONNECT FAILED: step=%u err=%u sphase=%u last=%u entry_ret=%u start_calls=%u baud=%u b149=%u entered=%u\n",
				uzenet_step, uzenet_error, un.serial.phase, un.last_sphase,
				un.entry_retries, start_calls, current_baud, baud_149_reqs, entered_sent);
			assert(0);
		}
		TorNetYieldFrame();
		if(fail_first_low_ack && un.entry_retries > 0u)
			fail_first_low_ack = 0u;
	}
	assert(uzenet_step == UN_STEP_LOBBY);
}

static void test_full_v4_lifecycle_and_warm_reuse(void){
	reset_sim();
	fail_first_low_ack = 1u;
	fail_start_once = 1u;

	Uzenet_Begin();
	drive_connect_to_lobby();

	/* AVR sends UM_START once; firmware holds UE_NOT_READY and retries in background! */
	assert(un.entry_retries >= 1u);
	assert(start_calls == 1u && endpoint.start_retry == 1u);
	assert(current_baud == 149148u);
	assert(baud_149_reqs == 1u);

	/* While firmware retries Wi-Fi/TLS bring-up, row-indexed status reports CONNECTING... */
	u8 rlen = Uzenet_FetchStatusRow(0u, UN_STATUS_WAIT_FLAGS);
	assert(rlen == 13u && memcmp(Uzenet_StatusRowPtr(), "CONNECTING...", 13u) == 0);
	assert(Uzenet_FetchStatusRow(1u, UN_STATUS_WAIT_FLAGS) == 0u);

	/* Advance >=250ms so firmware retries ue_start() internally and connects. */
	for(unsigned w = 0u; w < 20u && endpoint.start_retry; w++)
		TorNetYieldFrame();
	assert(start_calls == 2u && !endpoint.start_retry);

	/* Poll lobby roster before pressing ready. */
	assert(Uzenet_LobbyPoll(0u));
	assert(!Uzenet_IsPlaying());
	assert(Uzenet_ActiveMask() == 0x07u);
	assert(Uzenet_ReadyMask() == 0x06u);
	assert(Uzenet_PlayerCount() == 3u);
	assert(Uzenet_LocalPlayer() == 0u);
	assert(Uzenet_HostPlayer() == 0u);

	/* Fetch display names for seats 0..2. */
	char name[16];
	assert(Uzenet_FetchName(0u, name, 12u) && strcmp(name, "ALICE") == 0);
	assert(Uzenet_FetchName(1u, name, 12u) && strcmp(name, "BOB") == 0);
	assert(Uzenet_FetchName(2u, name, 12u) && strcmp(name, "CAROL") == 0);
	assert(!Uzenet_FetchName(3u, name, 12u));

	/* Fetch firmware-formatted line-indexed UM_STATUS_TEXT (2 rows, zero staging buffer). */
	rlen = Uzenet_FetchStatusRow(0u, UN_STATUS_WAIT_FLAGS);
	assert(rlen == 11u && memcmp(Uzenet_StatusRowPtr(), "WAITING FOR", 11u) == 0);
	rlen = Uzenet_FetchStatusRow(1u, UN_STATUS_WAIT_FLAGS);
	assert(rlen == 5u && memcmp(Uzenet_StatusRowPtr(), "READY", 5u) == 0);

	/* Mark ready -> Room ACKs asynchronously -> next poll observes phase 2,
	 * embeds 4-byte seed, and enters UN_STEP_PLAYING with zero UM_POLL! */
	assert(Uzenet_LobbyPoll(1u));
	assert(Uzenet_LobbyPoll(0u));
	assert(Uzenet_IsPlaying());
	assert(Uzenet_MatchSeed() == 0x13579BDFUL);
	assert(Uzenet_Barrier(1u));

	/* Exchange 10 lockstep frames; verify 2-frame delay + zeroed inactive seat 3. */
	for(unsigned f = 0; f < 10u; f++){
		u8 pads[UN_MAX_PLAYERS];
		u8 local = (u8)(0x10u + f);
		if(!Uzenet_Exchange(local, pads)){
			fprintf(stderr, "EXCHANGE FAILED f=%u step=%u err=%u c.state=%u c.err=%u s.fail=%u s.end=%u rx=[%02x %02x %02x %02x]\n",
				f, uzenet_step, uzenet_error, client.state, client.error,
				client.services.failure, client.services.end_result,
				un.serial.rx.data[0], un.serial.rx.data[1], un.serial.rx.data[2], un.serial.rx.data[3]);
			assert(0);
		}
		if(f < 2u){
			assert(pads[0] == 0u); /* 2-frame neutral delay prefix */
		}else{
			assert(pads[0] == (u8)(0x10u + (f - 2u)));
		}
		assert(pads[1] == (u8)(sim_peer_pads[1] ^ (u8)(f & 0x03u)));
		assert(pads[2] == (u8)(sim_peer_pads[2] ^ (u8)(f & 0x03u)));
		assert(pads[3] == 0u);
	}

	/* Submit an online score mid-session without disturbing UN_STEP_PLAYING. */
	u16 match_rank = 0u;
	assert(Uzenet_ScoresBegin(1u));
	assert(Uzenet_ScoreSubmit(0u, 9900UL, &match_rank));
	assert(match_rank == 1u);
	Uzenet_ScoresEnd();
	assert(Uzenet_IsPlaying());

	/* Unsupported firmware must fail score submit cleanly without breaking match. */
	sim_scores_disabled = 1u;
	assert(!Uzenet_ScoreSubmit(0u, 1234UL, &match_rank));
	assert(Uzenet_IsPlaying());
	sim_scores_disabled = 0u;

	/* State checksum OK, then inject peer checksum mismatch -> UN_ERROR_DESYNC. */
	assert(Uzenet_CheckHash(0xCAFEBABEUL));
	/* Force a desync flag in services and verify next exchange catches error 6. */
	client.services.desync = 0x02u;
	u8 pads_after[UN_MAX_PLAYERS];
	assert(!Uzenet_Exchange(0u, pads_after));
	assert(uzenet_step == UN_STEP_ERROR);
	assert(uzenet_error == UN_ERROR_DESYNC);

	/* Fetch line-indexed error UM_STATUS_TEXT before warm close. */
	rlen = Uzenet_FetchStatusRow(0u, UN_STATUS_ERR_FLAGS);
	assert(rlen == 11u && memcmp(Uzenet_StatusRowPtr(), "OUT OF SYNC", 11u) == 0);
	rlen = Uzenet_FetchStatusRow(1u, UN_STATUS_ERR_FLAGS);
	assert(rlen == 9u && memcmp(Uzenet_StatusRowPtr(), "CHECK ROM", 9u) == 0);

	/* Close via UM_CANCEL -> warm reuse preserved, zero ESP resets! */
	Uzenet_Close();
	assert(uzenet_step == UN_STEP_IDLE);
	assert(cancel_calls == 1u);
	assert(esp_resets == 0u);
	assert(Uzenet_SavedUbrr() == UN_UBRR_149148);

	/* Second join must warm-reconnect directly at 149148 without PA7/baud! */
	unsigned prev_149 = baud_149_reqs;
	Uzenet_Begin();
	assert(un.serial.phase == UM_READY);
	assert(!un.need_baud);
	drive_connect_to_lobby();
	assert(baud_149_reqs == prev_149);
	assert(current_baud == 149148u);

	Uzenet_Close();
	assert(esp_resets == 0u);
}

static void test_cancel_reset_fallback(void){
	reset_sim();
	fail_cancel = 1u;

	Uzenet_Begin();
	drive_connect_to_lobby();

	assert(baud_149_reqs == 1u);
	assert(current_baud == 149148u);

	/* Failed UM_CANCEL must clear saved UBRR and trigger hardware ESP reset. */
	Uzenet_Close();
	assert(cancel_calls >= 1u);
	assert(esp_resets == 1u);
	assert(Uzenet_SavedUbrr() == 0u);
}

static void test_scores_standalone_and_warm_reuse(void){
	reset_sim();

	/* Standalone connect (no UM_START / multiplayer room needed) + empty board. */
	assert(Uzenet_ScoresBegin(0u));
	assert(current_baud == 149148u);
	assert(uzenet_step == UN_STEP_START);

	TorScoreRow row;
	u8 count = 99u;
	assert(Uzenet_ScoreReadRow(0u, &row, &count));
	assert(count == 0u);

	/* Submit three scores including a tie and verify competition ranks. */
	u16 rank = 0u;
	assert(Uzenet_ScoreSubmit(0u, 4250UL, &rank) && rank == 1u);
	assert(Uzenet_ScoreSubmit(0u, 1800UL, &rank) && rank == 2u);
	assert(Uzenet_ScoreSubmit(0u, 4250UL, &rank) && rank == 1u);

	/* Read back leaderboard rows via deferred USCORE_WAIT|TOP + 2-byte READ. */
	assert(Uzenet_ScoreReadRow(0u, &row, &count));
	assert(count == 3u);
	assert(row.rank == 1u && row.score == 4250UL && strcmp(row.name, "PLAYER1") == 0);
	assert(Uzenet_ScoreReadRow(1u, &row, &count));
	assert(row.rank == 1u && row.score == 4250UL && strcmp(row.name, "PLAYER3") == 0);
	assert(Uzenet_ScoreReadRow(2u, &row, &count));
	assert(row.rank == 3u && row.score == 1800UL && strcmp(row.name, "PLAYER2") == 0);

	/* End scores session via warm UM_CANCEL -> zero ESP resets, saved 149148 baud. */
	Uzenet_ScoresEnd();
	assert(uzenet_step == UN_STEP_IDLE);
	assert(esp_resets == 0u);
	assert(Uzenet_SavedUbrr() == UN_UBRR_149148);

	/* Second fast-probe submit reuses warm session with zero baud renegotiation. */
	unsigned prev_149 = baud_149_reqs;
	assert(Uzenet_ScoresBegin(1u));
	assert(baud_149_reqs == prev_149);
	assert(Uzenet_ScoreSubmit(0u, 7777UL, &rank) && rank == 1u);
	Uzenet_ScoresEnd();
	assert(esp_resets == 0u);
}

int main(void){
	test_full_v4_lifecycle_and_warm_reuse();
	test_cancel_reset_fallback();
	test_scores_standalone_and_warm_reuse();
	printf("PASS: TowerOfRubble UzeNet v4 endpoint suite (PA7 retry, 149148 single-baud, firmware-held UM_START retry, READYSTART 3P lobby phase-2 seed+autostart, names, status_text, barrier, lockstep exchange, desync check, deferred UM_SCORES submit+top+read+ties+offline, warm cancel reuse, reset fallback)\n");
	return 0;
}
