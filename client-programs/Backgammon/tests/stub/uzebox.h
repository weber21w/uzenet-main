#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <assert.h>
typedef uint8_t u8;
typedef int8_t s8;
typedef uint16_t u16;
typedef int16_t s16;
enum { BTN_B=1,BTN_SELECT=4,BTN_START=8,BTN_UP=16,BTN_DOWN=32,
       BTN_Y=2,BTN_LEFT=64,BTN_RIGHT=128,BTN_A=256,BTN_X=512,BTN_SL=1024,BTN_SR=2048,
       BTN_MOUSE_LEFT=512,BTN_MOUSE_RIGHT=256,MOUSE_SIGNATURE=32768,SPRITE_OFF=1 };
static struct { u8 x,y,tileIndex,flags; } sprites[32];
static u16 fakePad[2],fakeMotion[2];
static u8 testVram[896];
static const unsigned char *testTiles;
u16 joypad1_status_lo,joypad2_status_lo,joypad1_status_hi,joypad2_status_hi;
static unsigned fakeSamples,fakeDelays,fakeResets;
static u8 fakeOut;
#define _BV(n) (1u<<(n))
#define JOYPAD_OUT_PORT fakeOut
#define JOYPAD_LATCH_PIN 0
#define JOYPAD_CLOCK_PIN 1
#define JOYPAD_DATA1_PIN 2
#define JOYPAD_DATA2_PIN 3
/* Each controller line is sampled once per clock. Status bits arrive LSB
   first, extended mouse bits MSB first, exactly as on the controller pins. */
static u8 fakeInputLines(void) {
    unsigned bit=fakeSamples/2;
    assert(bit<32);
    u8 lines=255;
    for(u8 port=0;port<2;port++) {
        u16 word=bit<16 ? fakePad[port] : fakeMotion[port];
        unsigned shift=bit<16 ? bit : 31-bit;
        if(word&(1u<<shift)) lines&=~_BV(2+port);
    }
    fakeSamples++; return lines;
}
#define JOYPAD_IN_PORT fakeInputLines()
static void Wait200ns(void) { fakeDelays++; }
static void SoftReset(void) { fakeResets++; }
static void WaitVsync(int n) { (void)n; fakeSamples=fakeDelays=0; }
static void SetTileTable(const char *p) { testTiles=(const unsigned char *)p; }
static void SetSpritesTileTable(const char *p) { (void)p; }
static void SetFontTilesIndex(u8 n) { (void)n; }
static void SetTile(u8 x,u8 y,u16 tile) { assert(x<32 && y<28 && tile<248); testVram[y*32+x]=tile; }
static void PrintChar(u8 x,u8 y,char c) { SetTile(x,y,(u8)c-32); }
static void ClearVram(void) { memset(testVram,0,sizeof(testVram)); }
static void Fill(u8 x,u8 y,u8 w,u8 h,u8 tile) {
    for(u8 row=0;row<h;row++) for(u8 col=0;col<w;col++) SetTile(x+col,y+row,tile);
}
static void DrawMap(u8 x,u8 y,const char *map) {
    const u8 *m=(const u8 *)map;
    for(u8 row=0;row<m[1];row++) for(u8 col=0;col<m[0];col++) SetTile(x+col,y+row,m[2+row*m[0]+col]);
}
static void MapSprite(u8 i,const char *map) { for(u8 n=0;n<map[0]*map[1];n++) sprites[i+n].tileIndex=map[2+n]; }
static void MoveSprite(u8 i,u8 x,u8 y,u8 w,u8 h) {
    for(u8 row=0;row<h;row++) for(u8 col=0;col<w;col++) { sprites[i].x=x+8*col; sprites[i].y=y+8*row; i++; }
}
enum { PC_ENV_SPEED,PC_NOISE_PARAMS,PC_WAVE,PC_NOTE_UP,PC_NOTE_DOWN,PC_NOTE_CUT,PC_NOTE_HOLD,PC_ENV_VOL,PATCH_END=255 };
struct PatchStruct { u8 type; const char *pcmData,*cmdStream; u16 loopStart,loopEnd; };
static unsigned fakeFxCalls;
static u8 fakeLastFx,fakeVolume;
static void InitMusicPlayer(const struct PatchStruct *patches) { assert(patches); }
static void SetMasterVolume(u8 v) { fakeVolume=v; }
static void TriggerFx(u8 fx,u8 volume,bool retrig) { (void)volume; (void)retrig; fakeFxCalls++; fakeLastFx=fx; }
static u16 GetPrngNumber(u16 seed) { static u16 rng=1; rng=seed ? seed : rng*25173u+13849u; return rng; }
