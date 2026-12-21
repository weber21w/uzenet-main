#pragma once
#include <stdint.h>
enum { MOLE_NET_OFF, MOLE_NET_ENTER, MOLE_NET_MATCH, MOLE_NET_FENCE,
       MOLE_NET_PLAY, MOLE_NET_ERROR, MOLE_NET_ENDING, MOLE_NET_FINISHED };
void MoleNetBegin(void);
void MoleNetPoll(void);
uint8_t MoleNetTake(uint16_t pads[2]);
void MoleNetSend(uint16_t pad);
void MoleNetCheck(uint32_t frame,uint32_t hash);
void MoleNetEnd(void);
void MoleNetClose(void);
uint8_t MoleNetPhase(void);
uint8_t MoleNetError(void);
uint8_t MoleNetSeat(void);
uint32_t MoleNetSeed(void);
uint8_t MoleNetPreviewCount(void);
uint16_t MoleNetPreviewInput(uint8_t index);
