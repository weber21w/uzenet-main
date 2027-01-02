/* NES gameplay orchestration plus simultaneous shared-board co-op.
 * Movement, enemies, collisions, tile rules, scoring and round completion
 * execute the original routines in the supplied cartridge, not PICO-8 code. */
#include <stddef.h>
#include <string.h>
#include <avr/pgmspace.h>
#include "Game.h"
#include "../game/audio.h"
#ifdef __AVR__
/* Linker-reserved canonical state; its middle 1 KiB doubles as a Mode 74
 * tile bank only after a complete SPI snapshot, until the next field. */
typedef char CanonicalStateSize[(sizeof(QbertGame)==1377)?1:-1];
#else
QbertGame qbert;
#endif
const u16 qbert_hash_layout[] PROGMEM={sizeof(QbertGame),0,0,0,0,offsetof(QbertGame,objects),16,0,1,offsetof(QbertGame,frame)};
static u8 ValidPlayer(u8 p){u8 phase=qbert.zp[0x53+p];return phase<5||phase>=12;}
u8 NesTarget(void){
 if(!ValidPlayer(0))return 1;
 if(!ValidPlayer(1))return 0;
 for(u8 i=2;i<NES_ACTORS;i++)if(qbert.objects[i]&&qbert.aux[0x11+i]==7){
  s16 dx0=(s16)qbert.objects[0x80]-qbert.objects[0x80+i],dy0=(s16)qbert.objects[0x60]-qbert.objects[0x60+i];
  s16 dx1=(s16)qbert.objects[0x81]-qbert.objects[0x80+i],dy1=(s16)qbert.objects[0x61]-qbert.objects[0x60+i];
  if(dx0<0)dx0=-dx0;
  if(dy0<0)dy0=-dy0;
  if(dx1<0)dx1=-dx1;
  if(dy1<0)dy1=-dy1;
  return dx1+dy1<dx0+dy0;
 }
 return qbert.frame&1;
}
u8 NesInitialColour(void){
 u8 level=(qbert.zp[0x49]/4)%9;u16 pointer=NesRom(0xbead+2*level)|((u16)NesRom(0xbeae + 2*level)<<8);
 /* All occupied cubes share the colour of cell 4 in the NES packed masks. */
 return (NesRom(pointer+1)>>6)&3;
}
void NesPaintBoard(void){
 u8 stage=qbert.zp[0x49]%36,remaining=NesRom(0x9ea4+stage);
 qbert.zp[0x8c]=remaining;qbert.zp[0x8d]=stage>=8;
 u8 initial=NesInitialColour();
 for(u8 i=0;i<56;i++)if(qbert.level[i]&128)qbert.level[i]=128|initial;
}
void NesBuildBoard(void){
 u8 level=(qbert.zp[0x49]/4)%9;u16 pointer=NesRom(0xbdab+2*level)|((u16)NesRom(0xbdac+2*level)<<8);
 memset(qbert.level,0,120);
 for(u8 row=0;row<7;row++){u8 bits=NesRom(pointer+row);for(u8 col=0;col<8;col++)if(bits&(128>>col))qbert.level[row*8+col]=128;}
 NesPaintBoard();
}
static void Controls(void){
 for(u8 i=0;i<2;i++){
  QbertInput *in=i?&qbert.input2:&qbert.input;
  u8 pad=(!!in->up<<3)|(!!in->left<<1)|(!!in->down<<2)|!!in->right|(!!in->fire1<<7)|(!!in->fire2<<6);
  qbert.zp[0x30+i]=pad&~qbert.old_buttons[i];qbert.zp[0x32+i]=pad;qbert.old_buttons[i]=pad;
 }
}
static void Random(void){
 u8 lo=qbert.zp[0x3c],hi=qbert.zp[0x3d],bit=!!((lo^hi)&2);
 qbert.zp[0x3c]=(lo>>1)|(bit<<7);qbert.zp[0x3d]=(hi>>1)|(lo<<7);qbert.zp[0x1b]++;
}
static void Players(void){
 qbert.zp[0x48]=qbert.zp[0x52]=0;
 NesCall(0xc145,0);
 qbert.zp[0x52]=1;NesCall(0xc268,1);qbert.zp[0x52]=0;
 qbert.invulnerable[0]=qbert.invulnerable[1]=90;
}
static void Respawn(u8 p,u8 cell){
 qbert.zp[0x53+p]=0;qbert.zp[0x61+p]=cell;qbert.zp[0x79+p]=0;
 qbert.objects[0xa0+p]=0;qbert.objects[0x40+p]&=~32;
 qbert.zp[0x52]=p;NesCallAX(0xc4e3,cell,p);NesCall(0xc268,p);
 qbert.invulnerable[p]=90;qbert.dead_timer[p]=0;
}
void QbertStartNetworkGame(u8 mode,u32 seed){
 memset(&qbert,0,sizeof(qbert));qbert.state=QBERT_GS_GAME;qbert.mode=mode%9;
 qbert.zp[0x18]=4;qbert.zp[0x34]=6;qbert.zp[0x49]=qbert.mode*4;
 qbert.zp[0x4a]=qbert.zp[0x4b]=6;qbert.zp[0x4c]=5;
 qbert.zp[0x3c]=(u8)(seed^(seed>>16))|1;qbert.zp[0x3d]=seed>>8;
 qbert.zp[0x24]=qbert.zp[0x28]=8;qbert.zp[0x25]=qbert.zp[0x29]=1;
 qbert.zp[0x26]=qbert.zp[0x2a]=4;qbert.zp[0x27]=qbert.zp[0x2b]=2;
 qbert.zp[0x8b]=qbert.mode;NesBuildBoard();Players();NesCall(0xc77a,0);
 nes_fault_pc=0;
 NesSoundRequest(0);NesSoundRequest(27);
}
void QbertInit(void){memset(&qbert,0,sizeof(qbert));nes_fault_pc=0;}
QbertGame *QbertGetGame(void){return &qbert;}
void QbertSetPlayerInput(u8 p,u8 up,u8 down,u8 left,u8 right,u8 fire1,u8 fire2){
 if(p>1)return;
 QbertInput *in=p?&qbert.input2:&qbert.input;
 in->up=!!up;in->down=!!down;in->left=!!left;in->right=!!right;in->fire1=!!fire1;in->fire2=!!fire2;
}
void QbertPollControllers(void){for(u8 p=0;p<2;p++){u16 b=ReadJoypad(p);QbertSetPlayerInput(p,b&BTN_UP,b&BTN_DOWN,b&BTN_LEFT,b&BTN_RIGHT,b&(BTN_A|BTN_START),b&(BTN_B|BTN_SELECT));}}
u32 QbertStateHash(void){u32 h=2166136261UL;for(u16 i=0;i<sizeof(qbert);i++)h=(h^((const u8 *)&qbert)[i])*16777619UL;return h;}
u32 NesScore(void){u32 value=0;for(s8 i=2;i>=0;i--){u8 b=qbert.level[0xd0+i];value=value*100+(b>>4)*10+(b&15);}return value;}
void QbertTick(void){
 if(qbert.fault)return;
 qbert.frame++;Controls();Random();
 if(!qbert.state){if(qbert.input.fire1||qbert.input2.fire1)QbertStartNetworkGame(qbert.mode,qbert.frame|1);return;}
 for(u8 i=0;i<2;i++)if(qbert.invulnerable[i])qbert.invulnerable[i]--;
 if(qbert.phase>=2){if(++qbert.timer>=180)qbert.state=QBERT_GS_TITLES;return;}
 if(qbert.phase==1){
  if(++qbert.timer>=90){
   if(qbert.zp[0x4c]>1){
    qbert.zp[0x4c]--;memset(qbert.objects,0,sizeof(qbert.objects));memset(qbert.aux,0,sizeof(qbert.aux));
    Players();NesCall(0xc77a,0);qbert.zp[0x34]=6;qbert.zp[0x86]=0;qbert.phase=0;qbert.timer=0;
   }else{qbert.zp[0x4c]=0;qbert.phase=2;qbert.timer=0;NesSoundRequest(0);NesSoundRequest(35);}
  }
  return;
 }
 u8 play=qbert.zp[0x34]==6;
 if(play&&qbert.zp[0x53]==11&&qbert.zp[0x54]==11){qbert.phase=1;qbert.timer=0;return;}
 qbert.primary=ValidPlayer(0)?0:1;qbert.zp[0x52]=qbert.primary;qbert.zp[0x48]=0;
 /* The NES death latch lasts until its next alternating turn. In co-op the
  * actor phases retain each death; a stale latch must not freeze live AI. */
 if(play)qbert.zp[0x86]=0;
 u8 old_stage=qbert.zp[0x49];
 NesCall(0x9c73,0);
 if(qbert.zp[0x49]!=old_stage){
  if(qbert.zp[0x49]>=36){qbert.phase=3;qbert.timer=0;NesSoundRequest(0);NesSoundRequest(65);return;}
  memset(qbert.objects,0,sizeof(qbert.objects));memset(qbert.aux,0,sizeof(qbert.aux));
  qbert.zp[0x8b]=qbert.zp[0x49]/4;NesBuildBoard();Players();NesCall(0xc77a,0);qbert.zp[0x34]=6;
 }
 /* The NES alternates turns after one death; co-op waits for the team. */
 if(qbert.zp[0x34]==11)qbert.zp[0x34]=6;
 if(qbert.zp[0x34]==6){
  u8 secondary=qbert.primary^1;qbert.zp[0x52]=secondary;
  if(!qbert.invulnerable[secondary]){
   u8 previous_hit=qbert.zp[0x86];qbert.zp[0x86]=0;NesCall(0xb9c3,0);
   if(qbert.zp[0x86]==1&&qbert.zp[0x53+secondary]<12){qbert.zp[0x53+secondary]=7;qbert.zp[0x86]=2;}
   if(previous_hit>qbert.zp[0x86])qbert.zp[0x86]=previous_hit;
  }
  NesCall(0xc1f1,secondary);
  for(u8 i=0;i<2;i++){
   if(qbert.zp[0x53+i]==11&&ValidPlayer(i^1)){
    if(++qbert.dead_timer[i]>=30)Respawn(i,qbert.zp[0x61+(i^1)]);
   }else qbert.dead_timer[i]=0;
  }
 }
 qbert.zp[0x52]=0;
}
