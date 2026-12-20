#pragma once
#include <stdint.h>
#include "input.h"
#define WOLF_RAM_BYTES 0x580
/* Source-addressed deterministic state. No framebuffer, SPI, UART, timer,
 * host pointers or device deltas are part of the simulation. */
typedef struct {
    uint8_t ram[WOLF_RAM_BYTES];
    uint16_t ticks,fault_address;
    uint8_t fault,previous_buttons,first;
    uint8_t second_weapon[10],second_buttons;
    uint8_t damage[2],hurt_turn,weapon_owner,coop;
    uint8_t second_grenade[7];
    /* One uncommitted 60 Hz sample pair; only complete intervals advance. */
    WolfInput pending[2];
    uint16_t updates;
    uint8_t last_players;
} WolfGame;
#ifdef __AVR__
extern WolfGame wolf_game;
#endif
void WolfGameInit(WolfGame *state);
void WolfGameInitStage(WolfGame *state,uint8_t stage);
uint8_t WolfGameContinue(WolfGame *state);
void WolfGamePlan(WolfGame *state,uint16_t seed);
uint8_t WolfGameAmbush(WolfGame *state);
void WolfGameRetry(WolfGame *state);
void WolfGameTick(WolfGame *state,const WolfInput *input);
/* Two-player extension: shared world, independent health and weapons.
 * This entry point never advances the actor timers a second time. */
void WolfGameTickPair(WolfGame *state,const WolfInput pair[2],uint8_t players);
void WolfGameJoin(WolfGame *state,uint8_t previous_players);
/* Consume 60 Hz inputs, commit one 30 Hz world interval after two samples.
 * Timers retain source-tick units and ordered half-interval events. */
uint8_t WolfGameSample(WolfGame *state,const WolfInput pair[2],uint8_t players);
