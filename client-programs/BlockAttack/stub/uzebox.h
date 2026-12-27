#ifndef UZEBOX_H
#define UZEBOX_H
#include <stdint.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef int8_t s8; typedef int16_t s16; typedef int32_t s32;

#ifndef PROGMEM
#define PROGMEM
#endif
#ifndef PC_ENV_SPEED
#define PC_ENV_SPEED 0
#define PC_NOISE_PARAMS 1
#define PC_WAVE 2
#define PC_NOTE_UP 3
#define PC_NOTE_DOWN 4
#define PC_NOTE_CUT 5
#define PC_NOTE_HOLD 6
#define PC_ENV_VOL 7
#define PC_PITCH 8
#define PC_TREMOLO_LEVEL 9
#define PC_TREMOLO_RATE 10
#define PC_SLIDE 11
#define PC_SLIDE_SPEED 12
#define PC_LOOP_START 13
#define PC_LOOP_END 14
#define PATCH_END 0xff
#endif
struct PatchStruct {
    unsigned char type;
    const char *pcmData;
    const char *cmdStream;
    unsigned int loopStart;
    unsigned int loopEnd;
};
void SetMasterVolume(unsigned char vol);
void TriggerFx(unsigned char patch,unsigned char volume,int retrig);
void TriggerNote(unsigned char channel,unsigned char patch,unsigned char note,unsigned char volume);
void InitMusicPlayer(const struct PatchStruct *patches);
void EnableSoundEngine(void);
extern unsigned stub_sound_fx_count;
extern unsigned char stub_sound_last_patch;
extern unsigned char stub_sound_last_volume;
extern unsigned stub_sound_init_count;
extern unsigned stub_sound_note_count;
extern unsigned stub_sound_note_channel_count[5];
extern unsigned char stub_sound_last_note[5];
extern unsigned char stub_sound_last_note_patch[5];
extern unsigned char stub_sound_last_note_volume[5];
#define BTN_LEFT 0x0001
#define BTN_RIGHT 0x0002
#define BTN_UP 0x0004
#define BTN_DOWN 0x0008
#define BTN_A 0x0010
#define BTN_B 0x0020
#define BTN_START 0x0040
#define BTN_SELECT 0x0080
#ifndef SPRITE_FLIP_X
#define SPRITE_FLIP_X 1
#define SPRITE_FLIP_Y 2
#define SPRITE_OFF 4
#define SPRITE_BANK0 (0u<<6)
#define SPRITE_BANK1 (1u<<6)
#define SPRITE_BANK2 (2u<<6)
#define SPRITE_BANK3 (3u<<6)
#endif
struct SpriteStruct { u8 x; u8 y; u8 tileIndex; u8 flags; };
extern struct SpriteStruct sprites[];
void SetTile(u8 x,u8 y,u8 t);
u8 GetTile(u8 x,u8 y);
void SetTileTable(const char *table);
void SetSpritesTileBank(u8 bank,const char *table);
void SetUserRamTilesCount(u8 count);
void ClearVram(void);
u16 ReadJoypad(u8 p);
void WaitVsync(u8 n);
u16 GetTrueRandomSeed(void);
u16 GetVsyncCounter(void);
extern u8 volatile * const debug_port1;
extern u8 volatile * const debug_port2;
s16 UartReadChar(void);
s8 UartSendChar(u8 data);
void InitUartTxBuffer(void);
void InitUartRxBuffer(void);
u8 UartUnreadCount(void);
u8 IsUartRxBufferEmpty(void);
#endif

#ifndef PSTR
#define PSTR(text) (text)
#endif
