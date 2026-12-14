#ifndef CHESS_UZENET_NETWORK_H
#define CHESS_UZENET_NETWORK_H

#include <stdint.h>

enum {
	UN_STEP_WAIT_LINK = 0,
	UN_STEP_LOGIN,
	UN_STEP_READY,
	UN_STEP_ERROR
};

enum {
	UN_ERROR_NONE = 0,
	UN_ERROR_NO_LINK = 1,
	UN_ERROR_LOGIN = 2,
	UN_ERROR_RX_OVERFLOW = 3
};

extern volatile uint8_t uzenet_step;
extern volatile uint8_t uzenet_error;

void Uzenet_Init(void);
void Uzenet_Retry(void);
void Uzenet_Update(void);
void Uzenet_FrameTick(void);
void Uzenet_WaitVsync(uint8_t frames);
void Uzenet_OnFrame(void);

uint8_t Uzenet_IsReady(void);
uint8_t Uzenet_TxIdle(void);
uint8_t Uzenet_TrySendTunnel(
	uint8_t tunnel,
	const void *payload,
	uint8_t length
);

void Uzenet_OnTunnelFrame(
	uint8_t tunnel,
	const uint8_t *payload,
	uint8_t length
);

#endif
