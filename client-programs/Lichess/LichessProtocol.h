#ifndef LICHESS_PROTOCOL_H
#define LICHESS_PROTOCOL_H

#include <stdint.h>

#define LCH_TUNNEL 6
#define LCH_PROTO_VERSION 1

enum {
	LCH_CL_HELLO = 0x01,
	LCH_CL_NEW_GAME = 0x02,
	LCH_CL_MOVE = 0x03,
	LCH_CL_RESIGN = 0x04,
	LCH_CL_ABORT = 0x05,
	LCH_CL_PING = 0x06,
	LCH_CL_CANCEL_SEEK = 0x0A,
	LCH_CL_CHALLENGE = 0x0B,

	LCH_SV_HELLO = 0x81,
	LCH_SV_GAME_START = 0x82,
	LCH_SV_OPP_MOVE = 0x83,
	LCH_SV_GAME_END = 0x84,
	LCH_SV_ERROR = 0x85,
	LCH_SV_PONG = 0x86,
	LCH_SV_CLOCK = 0x88,
	LCH_SV_SEEKING = 0x8A,
	LCH_SV_MOVE_ACCEPTED = 0x8B
};

#define LCH_FLAG_RATED 0x01
/* Explicit opponent selection; top three bits encode AI level minus one. */
#define LCH_FLAG_AI 0x08
#define LCH_FLAG_HUMAN 0x10
#define LCH_AI_LEVEL_MASK 0xE0
#define LCH_AI_LEVEL_SHIFT 5
#define LCH_COLOR_AUTO 0x00
#define LCH_COLOR_WHITE 0x02
#define LCH_COLOR_BLACK 0x04

enum {
	LCH_PROMO_NONE = 0,
	LCH_PROMO_Q = 1,
	LCH_PROMO_R = 2,
	LCH_PROMO_B = 3,
	LCH_PROMO_N = 4
};

enum {
	LCH_SIDE_WHITE = 0,
	LCH_SIDE_BLACK = 1
};

enum {
	LCH_RESULT_UNKNOWN = 0,
	LCH_RESULT_WIN = 1,
	LCH_RESULT_LOSS = 2,
	LCH_RESULT_DRAW = 3,
	LCH_RESULT_ABORTED = 4
};

enum {
	LCH_ERR_GENERIC = 1,
	LCH_ERR_NO_TOKEN = 2,
	LCH_ERR_LICHESS_HTTP = 3,
	LCH_ERR_ALREADY_GAME = 4,
	LCH_ERR_NO_GAME = 5,
	LCH_ERR_BAD_MOVE = 6,
	LCH_ERR_REMOTE_CLOSED = 7,
	LCH_ERR_SHARED_BUSY = 8,
	LCH_ERR_TIME_CONTROL = 9,
	LCH_ERR_CHALLENGE_DECLINED = 10,
	LCH_ERR_CHALLENGE_ENDED = 11,
	LCH_ERR_USERNAME = 12
};

#define LCH_CAP_SHARED_ACCOUNT 0x01
#define LCH_CAP_GUEST_AI 0x02
#define LCH_CAP_GAME_OPTIONS 0x04
#define LCH_CAP_DIRECT_CHALLENGE 0x08
#define LCH_CAP_GUEST_HUMAN 0x10
#define LCH_USERNAME_MAX 20

#pragma pack(push, 1)
typedef struct {
	uint8_t type;
	uint8_t proto_ver;
	uint8_t reserved[2];
} LchHello;

typedef struct {
	uint8_t type;
	uint8_t flags;
	uint8_t minutes;
	uint8_t increment;
} LchNewGame;

typedef struct {
	uint8_t type, flags, minutes, increment, name_len;
	char username[LCH_USERNAME_MAX];
} LchChallenge;

typedef struct {
	uint8_t type;
	uint8_t from_sq;
	uint8_t to_sq;
	uint8_t promo;
} LchMove;

typedef struct {
	uint8_t type;
} LchOneByte;

typedef struct {
	uint8_t type;
	uint8_t proto_ver;
	uint8_t capabilities;
	uint8_t reserved;
} LchServerHello;

typedef struct {
	uint8_t type;
	uint8_t flags;
	uint8_t minutes;
	uint8_t increment;
	uint8_t my_side;
	uint8_t game_id_len;
	char game_id[8];
} LchGameStart;

typedef struct {
	uint8_t type;
	uint8_t result;
	uint8_t reason;
	uint8_t reserved;
} LchGameEnd;

typedef struct {
	uint8_t type;
	uint8_t code;
	uint8_t arg0;
	uint8_t arg1;
} LchError;

typedef struct {
	uint8_t type;
	uint8_t flags;
	uint8_t white_hi;
	uint8_t white_lo;
	uint8_t black_hi;
	uint8_t black_lo;
} LchClock;
#pragma pack(pop)

#endif
