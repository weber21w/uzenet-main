#ifndef _UZENET_H
#define _UZENET_H

#include <stdint.h>

#ifdef __AVR__
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#else
#ifndef u8
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int8_t s8;
typedef int16_t s16;
#endif
#endif

/*
 * UzeNet UART v4 client for Tower of Rubble EX.
 *
 * Uses binary PA7 framing (un_minimal_avr.S / un_minimal.c), 9600 bps cold
 * entry with single-command UN_SET_BAUD(149148, max_batch=12), warm UM_CANCEL
 * session reuse, UM_STATUS_TEXT v2, UM_DISPLAY_NAME, deferred UM_SCORES, and
 * Profile 10 (UR_PROFILE_READYSTART) 2..4 player deterministic lockstep.
 */

#define UN_MAX_PLAYERS          4u
#define UN_STATUS_COLS          18u
#define UN_STATUS_ROWS          2u
#define UN_NAME_MAX_DISPLAY     12u
#define UN_STATUS_WAIT_FLAGS    0x08u
#define UN_STATUS_ERR_FLAGS     0x0Cu
#define UN_SCORE_ROWS_MAX       8u
#define UN_SCORE_NAME_MAX       13u

typedef struct {
	u32 score;
	u8 rank;
	char name[UN_SCORE_NAME_MAX + 1u];
} TorScoreRow;

#define UN_UBRR_9600            0u
#define UN_UBRR_149148          23u

enum {
	UN_STEP_IDLE = 0,
	UN_STEP_ENTER,
	UN_STEP_BAUD,
	UN_STEP_START,
	UN_STEP_LOBBY,
	UN_STEP_PLAYING,
	UN_STEP_ERROR
};

enum {
	UN_ERROR_NONE = 0,
	UN_ERROR_DESYNC = 6,
	UN_ERROR_ENDED = 9,
	UN_ERROR_BARRIER = 10,
	UN_ERROR_TIMEOUT_REMOTE = 11,
	UN_ERROR_CANCELLED = 20,
	UN_ERROR_NO_ESP = 21,
	UN_ERROR_TIMEOUT = 22,
	UN_ERROR_TX = 23,
	UN_ERROR_PROTO = 24,
	UN_ERROR_BAUD = 25
};

extern volatile u8 uzenet_step;
extern volatile u8 uzenet_error;

/* Session lifecycle */
void Uzenet_Begin(void);
void Uzenet_EndMatch(void);
void Uzenet_Close(void);
void Uzenet_PauseFlow(void);

/* Non-blocking connect/lobby step; returns 1 while active, 0 on error/idle. */
u8 Uzenet_StepConnect(void);
u8 Uzenet_LobbyPoll(u8 send_ready);

/* Synchronized gameplay & barrier operations (valid in UN_STEP_PLAYING). */
u8 Uzenet_Barrier(u8 label);
u8 Uzenet_Exchange(u8 local_pad, u8 pads_out[UN_MAX_PLAYERS]);
u8 Uzenet_CheckHash(u32 state_hash);

/* Optional display services (zero static/staging SRAM for status text).
 * Uzenet_FetchStatusRow returns row length (0..18); Uzenet_StatusRowPtr
 * points directly into the UART RX frame until the next UzeNet call. */
u8 Uzenet_FetchStatusRow(u8 row, u8 flags);
const u8 *Uzenet_StatusRowPtr(void);
u8 Uzenet_FetchName(u8 seat, char *dst, u8 max_len);
const char *Uzenet_FallbackErrorText(u8 err);

/* Deferred high scores (UM_SCORES, opcode 42; zero static SRAM).
 * Uzenet_ScoreReadRow(0, ...) issues USCORE_WAIT|USCORE_TOP and returns row 0
 * plus total count; index > 0 reads cached rows directly with 2-byte READ. */
u8 Uzenet_ScoresBegin(u8 fast_probe);
u8 Uzenet_ScoreSubmit(u8 board, u32 score, u16 *rank_out);
u8 Uzenet_ScoreReadRow(u8 index, TorScoreRow *row_out, u8 *count_out);
void Uzenet_ScoresEnd(void);

/* Accessors */
u8 Uzenet_HasRoom(void);
u8 Uzenet_IsPlaying(void);
u8 Uzenet_LocalPlayer(void);
u8 Uzenet_HostPlayer(void);
u8 Uzenet_ActiveMask(void);
u8 Uzenet_ReadyMask(void);
u8 Uzenet_PlayerCount(void);
u32 Uzenet_MatchSeed(void);
u8 Uzenet_SavedUbrr(void);

/* Provided by TowerOfRubble.c (or host test harness): advances one frame
 * while keeping video/audio alive. */
void TorNetYieldFrame(void);
u8 TorNetCancelPressed(void);

#endif
