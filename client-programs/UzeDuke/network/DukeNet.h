/*
 * DukeNet.h - UzeNet v4 4-player lockstep deathmatch + drop-in late-join
 *             host snapshots + 4-seat display names + 894.9k baud PA7
 *             idle-boundary 0x7E/0xA5 coprocessor muxing for UzeDuke.
 */
#ifndef UZEDUKE_NET_H
#define UZEDUKE_NET_H

#include <stdint.h>

/* Game state snapshot hooks implemented in duke_game.c */
uint16_t DukeNetStateSize(void);
uint8_t  DukeNetStateByte(uint16_t offset, uint8_t write, uint8_t value);
void     DukeNetStateDone(void);

/* Start 4-player UzeNet v4 session for (map_idx, frag_limit) */
void           DukeNetBegin(uint8_t map_idx, uint8_t frag_limit);
/* Drive PA7 state machine, baud negotiation, UM_START, and RX draining */
uint8_t        DukeNetPoll(void);
/* Returns 0=connecting, 1=connected (sets *seat, *seed), 2=failed */
uint8_t        DukeNetConnect(uint8_t *seat, uint16_t *seed);
/* Exchange 3-byte deterministic input {input, aux, pitch}; returns 12-byte
 * 4-seat confirmed input frame (3 bytes/seat) when ready, else NULL. */
const uint8_t *DukeNetExchange(uint8_t input, uint8_t aux, int8_t pitch);

uint8_t        DukeNetMask(void);
uint8_t        DukeNetJoining(void);
uint8_t        DukeNetFailed(void);
uint8_t        DukeNetError(void);
const char    *DukeNetName(uint8_t seat);
const char    *DukeNetStatusText(void);
uint16_t       DukeNetActiveUbrr(void);

/* Pause PA7 RX cleanly before sending 0xA5 coprocessor frames at idle boundary */
void           DukeNetPauseForCoproc(void);
uint8_t        DukeNetCoprocSafe(void);
/* Leave match gracefully (keeps PA7 session warm via UM_CANCEL for fast rejoin) */
void           DukeNetStop(void);

#endif /* UZEDUKE_NET_H */
