#ifndef UZEBOX_H
#define UZEBOX_H
#include <stdint.h>
typedef uint8_t u8; typedef int8_t s8; typedef uint16_t u16; typedef int16_t s16; typedef uint32_t u32; typedef int32_t s32;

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
#define PATCH_END 0xff
#endif
struct PatchStruct { u8 type; const char* pcmData; const char* cmdStream; u16 loopStart; u16 loopEnd; };
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t*)(p))
#define pgm_read_word(p) (*(const uint16_t*)(p))
#define BTN_A 0x0001
#define BTN_B 0x0002
#define BTN_Y 0x0004
#define BTN_SELECT 0x0008
#define BTN_START 0x0010
#define BTN_UP 0x0020
#define BTN_DOWN 0x0040
#define BTN_LEFT 0x0080
#define BTN_RIGHT 0x0100
#define BTN_X 0x0200
#define BTN_SL 0x0400
#define BTN_SR 0x0800
#define OFF_SCREEN (24*8)
#define SPRITE_BANK0 (0<<6)
#define SPRITE_BANK1 (1<<6)
#define SPRITE_BANK2 (2<<6)
#define SPRITE_BANK3 (3<<6)
#ifndef MAX_SPRITES
#define MAX_SPRITES 32
#endif
#ifndef RAM_TILES_COUNT
#define RAM_TILES_COUNT 32
#endif
struct SpriteStruct { u8 x,y,tileIndex,flags; };
extern struct SpriteStruct sprites[MAX_SPRITES];
extern u8 vram[];
struct ScreenType {
    u8 overlayHeight;
    u8 overlayTileBank;
#if SCROLLING == 1
    u8 scrollX;
    u8 scrollY;
    u8 scrollHeight;
    u8 tileBank;
#endif
};
extern struct ScreenType Screen;
static inline void SetFrameRate(u8 x){(void)x;}
static inline void SetTileTable(const char* x){(void)x;}
static inline void SetPalette(const u8* p,u8 n){(void)p;(void)n;}
static inline void SetSpritesTileBank(u8 b,const char* p){(void)b;(void)p;}
#ifdef POOL_HOST_PREVIEW
extern u16 host_joypad;
static inline u16 ReadJoypad(u8 x){(void)x;return host_joypad;}
#else
static inline u16 ReadJoypad(u8 x){(void)x;return 0;}
#endif
static inline void WaitVsync(u8 x){(void)x;}
#ifdef POOL_TEST_VIDEO_CLOCK
extern u16 host_video_clock;
static inline u16 GetVsyncCounter(void){return host_video_clock;}
#else
static inline u16 GetVsyncCounter(void){return 0;}
#endif
#ifdef POOL_HOST_AUDIO_TEST
void TriggerFx(u8 patch,u8 volume,u8 retrig);
void InitMusicPlayer(const struct PatchStruct* patches);
void SetMasterVolume(u8 volume);
#else
static inline void TriggerFx(u8 a,u8 b,u8 c){(void)a;(void)b;(void)c;}
static inline void InitMusicPlayer(const struct PatchStruct* p){(void)p;}
static inline void SetMasterVolume(u8 v){(void)v;}
#endif
static inline void SetTile(u8 x,u8 y,u16 t){(void)x;(void)y;(void)t;}
static inline void ClearVram(void){}
#if SCROLLING == 1
static inline void SetScrolling(char x,char y){(void)x;(void)y;}
#endif
#endif
