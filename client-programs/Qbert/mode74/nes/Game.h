#ifndef QBERT_NES_GAME_H
#define QBERT_NES_GAME_H
#include <uzebox.h>
#define QBERT_PLAYERS 2
#define NES_ACTORS 9
#define NES_DISCS 7
#define QBERT_GS_TITLES 0
#define QBERT_GS_GAME 3
/* Exact NES RAM areas needed by gameplay. OAM, PPU queues and the APU are
 * replaced by native rendering or omitted; no NES video/audio emulator. */
typedef struct {u8 up,down,left,right,fire1,fire2;} QbertInput;
typedef struct {
 u8 zp[256],stack[64];
 union{struct{u8 objects[256],scores[256],aux[256],level[256];};u8 ram[1024];};
 QbertInput input,input2;
 u32 frame;
 u16 timer,invulnerable[2],dead_timer[2];
 u8 state,mode,phase,fault,primary,old_buttons[2];
} QbertGame;
extern QbertGame qbert;
extern volatile u16 nes_fault_pc;
u8 NesRead(u16 address);
void NesWrite(u16 address,u8 value);
u8 NesCall(u16 address,u8 x);
u8 NesCallAX(u16 address,u8 a,u8 x);
u8 NesTarget(void);
void NesBuildBoard(void);
void NesPaintBoard(void);
u8 NesInitialColour(void);
u8 NesRom(u16 address);
void QbertInit(void);
void QbertStartNetworkGame(u8 mode,u32 seed);
void QbertSetPlayerInput(u8 p,u8 up,u8 down,u8 left,u8 right,u8 fire1,u8 fire2);
void QbertPollControllers(void);
void QbertTick(void);
QbertGame *QbertGetGame(void);
u32 QbertStateHash(void);
u32 NesScore(void);
#endif
