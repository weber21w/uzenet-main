#ifndef HOST_UZEBOX_H
#define HOST_UZEBOX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <avr/pgmspace.h>

typedef uint8_t u8;
typedef int8_t s8;
typedef uint16_t u16;
typedef int16_t s16;

#define BTN_LEFT 0x0001
#define BTN_RIGHT 0x0002
#define BTN_UP 0x0004
#define BTN_DOWN 0x0008
#define BTN_A 0x0010
#define BTN_B 0x0020
#define BTN_X 0x0040
#define BTN_Y 0x0080
#define BTN_SL 0x0100
#define BTN_SR 0x0200
#define BTN_START 0x0400
#define BTN_SELECT 0x0800

#define PC_WAVE 1
#define PC_ENV_SPEED 2
#define PC_ENV_VOL 3
#define PC_NOISE_PARAMS 4
#define PC_PITCH 5
#define PC_NOTE_DOWN 6
#define PC_NOTE_CUT 7
#define PC_TREMOLO_LEVEL 8
#define PC_TREMOLO_RATE 9
#define PC_NOTE_UP 10
#define PATCH_END 0

struct PatchStruct {
	uint8_t type;
	const void *sample;
	const char *commands;
	uint8_t loop_start;
	uint8_t loop_end;
};

struct EepromBlockStruct {
	uint16_t id;
	uint8_t data[30];
};

extern uint8_t vram[40 * 28];

void SetTileTable(const void *table);
void SetFontTilesIndex(uint8_t index);
void ClearVram(void);
void EnableSoundEngine(void);
void DisableSoundEngine(void);
void DrawMap2(uint8_t x, uint8_t y, const void *map);
void Print(uint8_t x, uint8_t y, const char *text);
void SetTile(uint8_t x, uint8_t y, uint8_t tile);
uint16_t ReadJoypad(uint8_t joypad);
void TriggerFx(uint8_t patch, uint8_t volume, bool retrigger);
void InitMusicPlayer(const void *patches);
void StartSong(char *song);
void StopSong(void);

uint8_t EepromReadBlock(uint16_t id, struct EepromBlockStruct *block);
uint8_t EepromWriteBlock(struct EepromBlockStruct *block);

void InitUartRxBuffer(void);
void InitUartTxBuffer(void);
uint8_t IsUartTxBufferFull(void);
int8_t UartSendChar(uint8_t value);
uint8_t UartUnreadCount(void);
int16_t UartReadChar(void);

uint8_t GetVsyncFlag(void);
void ClearVsyncFlag(void);

#endif
