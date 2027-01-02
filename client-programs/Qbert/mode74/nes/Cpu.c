/* Native translation of the supplied NES gameplay. Native.inc resolves
 * opcodes, branches, memory operands and jump tables at build time. The
 * instruction interpreter is compiled only by host equivalence tests.
 * No NES CPU clock, PPU or APU is emulated in the cartridge. */
#include <avr/pgmspace.h>
#include "Game.h"
#include "../game/audio.h"
#ifdef QBERT_NES_INTERPRETER
#include "Program.inc"
#else
#include "Data.inc"
#endif
volatile u16 nes_fault_pc;
static u8 a,x,y,sp,c,z,n,v,p;
static u16 pc;
u8 NesRom(u16 at){
 if(at<0x8000||at>=0xca85)return 0;
#ifdef QBERT_NES_INTERPRETER
 return pgm_read_byte(nes_program+at-0x8000);
#else
 at-=0x8000;
#ifdef __AVR__
 return NesTableByte(at);
#else
 return pgm_read_byte(nes_data+at);
#endif
#endif
}
u8 NesRead(u16 at){
 if(at<0x100)return qbert.zp[at];
 if(at>=0x8000)return NesRom(at);
 if(at>=0x400&&at<0x800)return qbert.ram[at-0x400];
 if(at>=0x1c0&&at<0x200)return qbert.stack[at-0x1c0];
 return 0;
}
void NesWrite(u16 at,u8 value){
 if(at<0x100)qbert.zp[at]=value;
 else if(at>=0x400&&at<0x800)qbert.ram[at-0x400]=value;
 else if(at>=0x1c0&&at<0x200)qbert.stack[at-0x1c0]=value;
 /* NES PPU/OAM writes have no side effects on native game state. */
}
static inline __attribute__((always_inline)) u8 NZ(u8 value){z=!value;n=value>>7;return value;}
#ifdef QBERT_NES_INTERPRETER
static u8 Fetch(void){return NesRom(pc++);}
static u16 Word(void){u8 lo=Fetch();return lo|((u16)Fetch()<<8);}
#endif
static void Push(u8 value){if(sp<0xc0){qbert.fault=2;return;}qbert.stack[sp--&63]=value;}
static u8 Pull(void){if(sp==255){qbert.fault=3;return 0;}return qbert.stack[++sp&63];}
static void Return(void){u8 lo=Pull();pc=(lo|((u16)Pull()<<8))+1;}
static inline __attribute__((always_inline)) void Compare(u8 left,u8 right){c=left>=right;NZ(left-right);}
static inline __attribute__((always_inline)) void Add(u8 value){u16 sum=(u16)a+value+c;v=!!((a^sum)&(value^sum)&128);c=sum>255;a=NZ(sum);}
#ifdef QBERT_NES_INTERPRETER
static u16 GroupAddress(u8 mode){
 u8 lo;
 switch(mode){
 case 0:lo=Fetch()+x;return NesRead(lo)|((u16)NesRead((u8)(lo+1))<<8);
 case 1:return Fetch();
 case 2:return pc++;
 case 3:return Word();
 case 4:lo=Fetch();return (NesRead(lo)|((u16)NesRead((u8)(lo+1))<<8))+y;
 case 5:return (u8)(Fetch()+x);
 case 6:return Word()+y;
 default:return Word()+x;
 }
}
static u8 ReadOperand(u16 at){return at>=0x8000?NesRom(at):NesRead(at);}
#endif
u8 NesCallAX(u16 address,u8 initial_a,u8 initial_x){
 a=initial_a;y=c=z=n=v=p=0;x=initial_x;sp=255;pc=address;Push(255);Push(254);u16 steps=0;
#ifndef QBERT_NES_INTERPRETER
 u8 value;u16 at,tmp;
 #include "Native.inc"
#else
 while(pc!=65535&&!qbert.fault&&steps++<8192){
  /* Replace only hardware presentation services. Checksum-visible gameplay
   * routines, curves, random choices, tile mutations and scores are original. */
  if(pc==0x9f25)qbert.zp[0x52]=NesTarget();
  if(pc==0x9f2b)qbert.zp[0x52]=qbert.primary;
  switch(pc){
  case 0xbc24:NesBuildBoard();Return();continue;
  case 0xbe1c:NesPaintBoard();Return();continue;
  case 0xb9c3:if(qbert.invulnerable[qbert.zp[0x52]&1]){Return();continue;}break;
  case 0xcb5d:case 0xcb89:case 0xe4c6:Return();continue;
  case 0xcbc3: NesSoundRequest(a);a=NZ(qbert.zp[0x1c]&127);Return();continue;
  case 0x84a1:case 0x83e0:case 0x83e4:case 0xbfad:case 0xbfcb:
  case 0x8236:case 0x8265:case 0x832d:Return();continue; /* NES video services */
  }
  if(pc<0x8000||pc>=0xca85){qbert.fault=4;break;}
  u8 op=Fetch(),value,mode;u16 at,tmp;
  if((op&3)==1){
   at=GroupAddress((op>>2)&7);value=ReadOperand(at);
   switch(op>>5){case 0:a=NZ(a|value);break;case 1:a=NZ(a&value);break;case 2:a=NZ(a^value);break;case 3:Add(value);break;case 4:NesWrite(at,a);break;case 5:a=NZ(value);break;case 6:Compare(a,value);break;case 7:Add(value^255);break;}
   continue;
  }
  if((op&0x1f)==0x10){
   value=Fetch();u8 take=0;
   switch(op>>5){case 0:take=!n;break;case 1:take=n;break;case 2:take=!v;break;case 3:take=v;break;case 4:take=!c;break;case 5:take=c;break;case 6:take=!z;break;case 7:take=z;break;}
   if(take)pc+=(s8)value;
   continue;
  }
  if((op&3)==2&&(op&0x1f)!=0x1a&&!((op&0x1f)==0x0a&&op>=0x80)){
   mode=(op>>2)&7;u8 family=op>>5;
   if(mode==2&&family<4){at=65535;value=a;}
   else{
    switch(mode){case 0:at=pc++;break;case 1:at=Fetch();break;case 3:at=Word();break;case 5:at=(u8)(Fetch()+((family==4||family==5)?y:x));break;case 7:at=Word()+((family==5)?y:x);break;default:qbert.fault=op;continue;}
    value=ReadOperand(at);
   }
   switch(family){
   case 0:c=value>>7;value=NZ(value<<1);break;
   case 1:{u8 carry=c;c=value>>7;value=NZ((value<<1)|carry);break;}
   case 2:c=value&1;value=NZ(value>>1);break;
   case 3:{u8 carry=c;c=value&1;value=NZ((value>>1)|(carry<<7));break;}
   case 4:NesWrite(at,x);continue;
   case 5:x=NZ(value);continue;
   case 6:value=NZ(value-1);break;
   default:value=NZ(value+1);break;
   }
   if(at==65535)a=value;else NesWrite(at,value);
   continue;
  }
  switch(op){
  case 0x00:qbert.fault=1;break;
  case 0x08:Push(c|(z<<1)|(p&12)|48|(v<<6)|(n<<7));break;
  case 0x28:value=Pull();c=value&1;z=!!(value&2);p=value&12;v=!!(value&64);n=value>>7;break;
  case 0x48:Push(a);break;case 0x68:a=NZ(Pull());break;
  case 0x18:c=0;break;case 0x38:c=1;break;case 0x58:p&=~4;break;case 0x78:p|=4;break;
  case 0xb8:v=0;break;case 0xd8:p&=~8;break;case 0xf8:p|=8;break;
  case 0x20:at=Word();tmp=pc-1;Push(tmp>>8);Push(tmp);pc=at;break;
  case 0x60:Return();break;
  case 0x4c:pc=Word();break;
  case 0x6c:at=Word();pc=NesRead(at)|((u16)NesRead((at&0xff00)|((at+1)&255))<<8);break;
  case 0x24:at=Fetch();goto bit;
  case 0x2c:at=Word();bit:value=ReadOperand(at);z=!(a&value);n=value>>7;v=!!(value&64);break;
  case 0x84:at=Fetch();goto sty;
  case 0x94:at=(u8)(Fetch()+x);goto sty;
  case 0x8c:at=Word();sty:NesWrite(at,y);break;
  case 0xa0:y=NZ(Fetch());break;
  case 0xa4:at=Fetch();goto ldy;
  case 0xb4:at=(u8)(Fetch()+x);goto ldy;
  case 0xac:at=Word();goto ldy;
  case 0xbc:at=Word()+x;ldy:y=NZ(ReadOperand(at));break;
  case 0xc0:Compare(y,Fetch());break;case 0xc4:Compare(y,NesRead(Fetch()));break;case 0xcc:Compare(y,ReadOperand(Word()));break;
  case 0xe0:Compare(x,Fetch());break;case 0xe4:Compare(x,NesRead(Fetch()));break;case 0xec:Compare(x,ReadOperand(Word()));break;
  case 0x88:y=NZ(y-1);break;case 0xc8:y=NZ(y+1);break;case 0xca:x=NZ(x-1);break;case 0xe8:x=NZ(x+1);break;
  case 0x8a:a=NZ(x);break;case 0x98:a=NZ(y);break;case 0xaa:x=NZ(a);break;case 0xa8:y=NZ(a);break;
  case 0xba:x=NZ(sp);break;case 0x9a:sp=x;break;case 0xea:break;
  default:qbert.fault=op;break;
  }
 }
#endif
 if(steps>=8192)qbert.fault=5;
 if(qbert.fault&&!nes_fault_pc)nes_fault_pc=pc;
 return a;
}

u8 NesCall(u16 address,u8 initial_x){return NesCallAX(address,0,initial_x);}
