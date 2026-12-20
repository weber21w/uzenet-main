#pragma once
#include <stdint.h>

/* Direct Uzelink: 9600 baud, 8N1, crossed TX/RX and common ground.
 * No USART interrupts: the fixed-cycle mixer services the kernel rings. */
#define RCP_LINK_BAUD 9600UL
#define RCP_LINK_DELAY 2u
#define RCP_LINK_SLOTS 8u
#define RCP_LINK_MENU 0x08u
#define RCP_LINK_RESTART 0x10u
#define RCP_LINK_QUIT 0x20u
/* Historical replay-harness names for the same event bits. */
#define RCP_LINK_RESET RCP_LINK_MENU
#define RCP_LINK_DIFFICULTY RCP_LINK_RESTART
#define RCP_LINK_SOLO 0u
#define RCP_LINK_HOST 1u
#define RCP_LINK_JOIN 2u
#define RCP_LINK_WAIT 0u
#define RCP_LINK_START 1u
#define RCP_LINK_FRAME 2u

typedef struct {
    uint16_t session, frame, reply_frame, local_until;
    uint8_t local[RCP_LINK_SLOTS], remote[RCP_LINK_SLOTS];
    uint8_t remote_valid;
    uint8_t role, running, started, difficulty, ticks, pending_events, track;
    uint8_t reply, rx_len, rx[8], tx_len, tx_pos, tx[8];
} RcpLink;

void RcpLinkBegin(RcpLink *s,uint8_t role,uint16_t session,uint8_t difficulty);
void RcpLinkFeed(RcpLink *s,uint8_t byte);
uint8_t RcpLinkTxByte(RcpLink *s,uint8_t *byte);
/* Call once per displayed frame, even while waiting. START resets the race;
 * FRAME supplies canonical red/green inputs and advances the simulation.
 * WAIT leaves all shared game state untouched. */
uint8_t RcpLinkTick(RcpLink *s,uint8_t input,uint8_t inputs[2]);

void RcpLinkUartStart(void);
void RcpLinkUartStop(void);
void RcpLinkUartReceive(RcpLink *s);
void RcpLinkUartTransmit(RcpLink *s);
