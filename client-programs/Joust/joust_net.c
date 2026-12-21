/* UART v4 / PA7 flow control, as used by FrogFeast. Confirmed lockstep at
 * Joust's 30 Hz simulation rate; no prediction or external RAM required. */
#include "joust_net.h"
#if WITH_UZENET
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <string.h>
#include "uzebox.h"
#include "un_minimal.h"
#include "un_cancel.h"
#include "joust_network_compat.h"
#include "joust7800_ram.h"
#include "joust7800_game.h"
#include "joust_uzebox_input.h"
#include "joust_frontend.h"
typedef char join_state_must_fill_chunks[((JOUST7800_RAM_SIZE+3u)%16u)==0?1:-1];
typedef char network_workspace_must_fit_start[(MAX_SPRITES*4u>=25u)?1:-1];

void InitUartRxBuffer(void);
void InitUartTxBuffer(void);
u8 UartUnreadCount(void);
int8_t UartSendChar(u8);
int16_t UartReadChar(void);
static struct {
 UnMinimal serial;
 /* Requests borrow their storage until both reply and TX complete. During
  * hashing the four CHECK argument bytes hold the running sums directly. */
 union {
  u8 request[8];
  struct __attribute__((packed)) {u8 header[3];u16 sum1,sum2;};
 };
 /* The room seed is consumed before transfer/hash cursors are needed. */
 union {u16 seed,cursor;};
 u8 status,reason;
} net;
u8 joust_network_phase __attribute__((used,externally_visible));
u16 joust_network_frame __attribute__((used,externally_visible));
static const u8 config[25] __attribute__((section(".joust_bg_tail")))={0,0,UM_START,'J','O','U','S','T','7','8','0',
 /* Fixed delay until the shared firmware's post-admission negotiation is ready. */
 JOUST_NET_COMPAT_BYTES,0,0,0,0,1,2,0x11,2,0,0};
u8 um_write(u8 byte){return UartSendChar(byte)==0;}
static void release(void){
#ifdef __AVR__
 __asm__ volatile("cbi %0,7\n\tcbi %1,7"::"I"(_SFR_IO_ADDR(DDRA)),"I"(_SFR_IO_ADDR(PORTA)):"memory");
#else
 um_drive(0);
#endif
}
static u16 now(void){return GetVsyncCounter()*17u;}
static bool idle(void){return !(net.serial.pending|net.serial.length);}
/* UM_READY no longer uses the handshake start timestamp. Reuse it for
 * the application deadline while keeping serial.since for retry timing. */
static bool send_request(u8 phase,u8 op,u8 n,u8 *body){
 body[2]=op;
 if(!um_request(&net.serial,body,n))return false;
 joust_network_phase=phase;net.serial.started=now();return true;
}
static bool request(u8 phase,u8 op,u8 n){return send_request(phase,op,n,net.request);}
static void fail(void){um_flow(&net.serial,0);joust_network_phase=JNET_ERROR;}
u8 JoustNet_Status(void){return net.status;}
u8 JoustNet_Reason(void){return net.reason;}
bool JoustNet_Stalled(void){return JoustNet_Playing() && net.status>=UM_STATUS_WAIT_INPUT && (u16)(now()-net.serial.started)>=500u;}
const u8 *JoustNet_Name(u8 seat){return JoustNet_Workspace()+MAX_SPRITES*4u-16u+seat*8u;}
void JoustNet_Init(void){UCSR0B=0;release();}
u8 JoustNet_Phase(void){return joust_network_phase==JNET_ROOM && !idle()?JNET_WAITING:joust_network_phase;}
u16 JoustNet_Seed(void){return net.seed;}
u8 JoustNet_Players(void){return net.serial.rx.data[4]>>1;}
bool JoustNet_Playing(void){
 return (joust_network_phase>=JNET_BARRIER && joust_network_phase<=JNET_JOIN_COMMIT && joust_network_phase!=JNET_ERROR) ||
        (joust_network_phase>=JNET_STATUS_INPUT && joust_network_phase<=JNET_NAME1) || joust_network_phase==JNET_NAME_NEXT;
}
void JoustNet_Start(u8 setup[25]){
 JoustNet_Init();memset(&net,0,sizeof net);joust_network_frame=0;
 InitUartRxBuffer();InitUartTxBuffer();
 UCSR0A=_BV(U2X0);UBRR0H=0;UBRR0L=30;UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
 memcpy_P(setup,config,25);setup[14]^=R8(Difficulty);um_reconnect(&net.serial,now(),13,2);
 net.status=UM_STATUS_CONNECTING;
 net.serial.tx=setup;joust_network_phase=JNET_CONNECT;
}
__attribute__((noinline)) void JoustNet_Stop(void){
    uint8_t cancelled=UM_CANCEL_KERNEL(&net.serial,31u);
 UCSR0B=0;um_abort(&net.serial);joust_network_phase=JNET_OFF;
 joust_pressed[0]=joust_pressed[1]=0;
 if(!cancelled){PORTD&=(u8)~_BV(PD3);DDRD|=_BV(PD3);WaitVsync(2);DDRD&=(u8)~_BV(PD3);}
 InitUartRxBuffer();InitUartTxBuffer();
}
void JoustNet_Begin(void){
 if(joust_network_phase!=JNET_ROOM || !idle()){fail();return;}
 joust_buttons[0]=joust_buttons[1]=0;
 net.request[3]=1;request(JNET_BARRIER,UM_BARRIER,1);
}
void JoustNet_End(void){
 /* Both applications must consume the terminal grant before either sends
  * END. An all-actual grant alone does not prove the peer has consumed it. */
 if(idle()){net.request[3]=2;request(JNET_FINISH,UM_BARRIER,1);}else fail();
}
void JoustNet_Pump(void){
 if(joust_network_phase==JNET_OFF || joust_network_phase==JNET_ERROR)return;
 u16 time=now();um_poll(&net.serial,time,7);
 if(net.serial.phase==UM_FAULT){fail();return;}
 if(net.serial.phase>=UM_ENTRY && net.serial.phase<=UM_READY)UCSR0B=_BV(RXEN0)|_BV(TXEN0);
 if(net.serial.phase==UM_READY){
  if(joust_network_phase==JNET_CONNECT && idle())request(JNET_INFO,UM_SERVICE_INFO,0);
  if(!net.serial.pending)net.serial.since=time;
  else if((u16)(time-net.serial.since)>=250 && um_retry(&net.serial))net.serial.since=time;
 }
 u8 budget=32;
 while(joust_network_phase!=JNET_ROOM && joust_network_phase!=JNET_RUN && budget--){
  int16_t byte=UartReadChar();if(byte<0)break;
  u8 n=um_byte(&net.serial,(u8)byte);if(!n)continue;
  u8 *v=net.serial.rx.data;
  if(v[0]!=UM_REPLY)continue;
  u8 status=v[2]&~UM_OOB;
  if(joust_network_phase==JNET_INFO){
   if(status!=UM_OK || n!=8 || v[3]<3 || (v[4]&0x60)!=0x60){net.reason=0xff;fail();break;}
   net.cursor=0;joust_network_phase=JNET_SETUP_NEXT;continue;
  }
  if(joust_network_phase==JNET_FORMAT || joust_network_phase==JNET_MAP){
   if(status!=UM_OK || n!=3){net.reason=0xff;fail();break;}
   if(joust_network_phase==JNET_MAP)net.cursor+=16;
   joust_network_phase=JNET_SETUP_NEXT;continue;
  }
  if(joust_network_phase==JNET_STATUS_LOBBY || joust_network_phase==JNET_STATUS_INPUT){
   if(status!=UM_OK || n!=7 || v[3]>UM_STATUS_FAILED){fail();break;}
   net.status=v[3];net.reason=(v[4]<<4)|(v[5]&15);
   if(net.status==UM_STATUS_FAILED){fail();break;}
   joust_network_phase=joust_network_phase==JNET_STATUS_LOBBY?JNET_POLL:JNET_RETRY_INPUT;
   continue;
  }
  if(joust_network_phase==JNET_NAME0 || joust_network_phase==JNET_NAME1){
   u8 seat=joust_network_phase-JNET_NAME0;
   if(status==UM_OK){
    if(n<5 || v[3]!=seat || v[4]>8 || n!=5+v[4]){fail();break;}
    u8 *name=(u8 *)JoustNet_Name(seat);memset(name,' ',8);
    memcpy(name,v+5,v[4]); /* The drawing path also rejects unsupported glyphs. */
   }else if((status || n!=3) && !(status==UM_ERROR && n==4 && v[3]==3)){fail();break;}
   joust_network_phase=seat?JNET_NEXT:JNET_NAME_NEXT;continue;
  }
  if(!status && n==3 && (joust_network_phase==JNET_WAITING || joust_network_phase==JNET_WAIT)){
   joust_network_phase=joust_network_phase==JNET_WAIT?JNET_STATUS_INPUT:JNET_STATUS_LOBBY;continue;
  }
  if(!status && n==3 && (joust_network_phase==JNET_BARRIER || joust_network_phase==JNET_FINISH || joust_network_phase==JNET_END))continue;
  /* The other seat may complete END before our cached END reply arrives. */
  if((joust_network_phase==JNET_END || joust_network_phase==JNET_FINISH) && n==4 && status==UM_ERROR && v[3]==9){JoustNet_Stop();return;}
  if(!status && n==3 && joust_network_phase==JNET_CHECK){joust_network_phase=JNET_HASH;continue;}
  if(joust_network_phase==JNET_WAIT && status==UM_JOINING && n==4 && (v[3]==1 || v[3]==2)){
   joust_network_phase=v[3]==1?JNET_UPLOAD:JNET_DOWNLOAD;net.cursor=0;net.serial.started=time;
   if(v[3]==1 && !JoustFrontend_JoinPlayer2()){fail();break;}
   /* The presenter must not inspect a partially overwritten guest state. */
   joust_frontend_mode=JLOBBY;
   continue;
  }
  if(joust_network_phase>=JNET_UPLOAD && joust_network_phase<=JNET_JOIN_COMMIT){
   if(status==UM_OK){
    if(joust_network_phase==JNET_JOIN_COMMIT){joust_buttons[0]=joust_buttons[1]=0;joust_frontend_mode=JGAME;joust_network_phase=JNET_NEXT;continue;}
    if(joust_network_phase==JNET_DOWNLOAD){
     if(n!=19){fail();break;}
     for(u8 i=0;i<16;i++){
      u16 at=net.cursor+i;u8 byte=v[3+i];
      if(at<JOUST7800_RAM_SIZE)ram[at]=byte;
      else if(at==JOUST7800_RAM_SIZE)Cpu_SetCarry(byte);
      else ((u8 *)&joust_network_frame)[at-JOUST7800_RAM_SIZE-1]=byte;
     }
    }else if(n!=3){fail();break;}
    net.cursor+=16;
   }else if(status || n!=3){fail();break;}
   continue;
  }
  if(status!=UM_OK){if(n==4)net.reason=0x20|(v[3]&15);fail();break;}
  if(joust_network_phase==JNET_WAITING && n==10 && (v[3]==1 || v[3]==2) && (v[4]==1 || v[4]==3) && v[5]==1){
   net.seed=((u16)v[6]|((u16)v[7]<<8))^((u16)v[8]|((u16)v[9]<<8));joust_network_phase=JNET_ROOM;
  }else if(joust_network_phase==JNET_WAIT && n==5){joust_network_phase=JNET_RUN;net.status=UM_STATUS_RUNNING;}
  else if((joust_network_phase==JNET_BARRIER || joust_network_phase==JNET_CHECK) && n==3)joust_network_phase=JNET_NEXT;
  else if(joust_network_phase==JNET_FINISH && n==3)joust_network_phase=JNET_FINISH_NEXT;
  else if(joust_network_phase==JNET_END && n==3){JoustNet_Stop();return;}
  else{fail();break;}
 }
 if(net.serial.phase==UM_FAULT){fail();return;}
 /* Do not mask video interrupts for flow bookkeeping. At most one HSYNC
  * receive can intervene in this short path; reserve its slot in advance.
  * RX releases PA7, and the assembly flow hook changes it atomically. */
 u8 used=UartUnreadCount();net.serial.ready=0;um_flow(&net.serial,used<30?30-used:0);
 if(joust_network_phase!=JNET_CONNECT && joust_network_phase!=JNET_WAITING && joust_network_phase!=JNET_ROOM &&
    joust_network_phase!=JNET_STATUS_LOBBY && joust_network_phase!=JNET_POLL &&
    joust_network_phase!=JNET_RUN && joust_network_phase!=JNET_STEP && (u16)(time-net.serial.started)>=15000u){net.reason=254;fail();return;}
 if(joust_network_phase==JNET_HASH && idle()){
  /* Hash in short batches while waiting; never add a full-state hash to the
   * already busy logic/command preparation interval. */
  for(u8 n=0;n<16 && net.cursor<JOUST7800_RAM_SIZE;n++){
   net.sum1+=ram[net.cursor++];net.sum2+=net.sum1;
  }
  if(net.cursor==JOUST7800_RAM_SIZE){net.sum1+=Cpu_GetCarry();net.sum2+=net.sum1;net.cursor++;}
  if(net.cursor==JOUST7800_RAM_SIZE+1u){
   u16 since=net.serial.started;request(JNET_CHECK,UM_CHECK,4);net.serial.started=since;
  }
 }
 if(joust_network_phase==JNET_NEXT && idle()){
  UzeboxRawInput raw=UzeboxInput_ReadRaw();net.cursor=(u8)raw.p0_buttons;net.request[3]=(u8)net.cursor;
  request(JNET_WAIT,UM_EXCHANGE,1);
 }
 if(joust_network_phase==JNET_SETUP_NEXT && idle()){
  u8 op=net.request[2],*body=JoustNet_Workspace();
  if(op==UM_SERVICE_INFO){net.request[3]=UM_NAME_CUSTOM_MAP;net.request[4]=' ';request(JNET_FORMAT,UM_NAME_FORMAT,2);}
  else if(op==UM_NAME_FORMAT || (op==UM_NAME_MAP && net.cursor<95)){
   body[3]=net.cursor;u8 count=95-net.cursor;if(count>16)count=16;
   for(u8 i=0;i<count;i++){
    u8 c=32+net.cursor+i;if(c>='a' && c<='z')c-='a'-'A';
    body[4+i]=(c>='A'&&c<='Z') || (c>='0'&&c<='9')?c:' ';
   }
   net.request[2]=UM_NAME_MAP;send_request(JNET_MAP,UM_NAME_MAP,count+1,body);
  }else {memcpy_P(body,config,25);body[14]^=R8(Difficulty);send_request(JNET_WAITING,UM_START,21,body);}
 }
 if((joust_network_phase==JNET_STATUS_LOBBY || joust_network_phase==JNET_STATUS_INPUT) && idle()){
  u16 since=net.serial.started;request(joust_network_phase,UM_COMPACT_STATUS,0);net.serial.started=since;
 }
 if((joust_network_phase==JNET_POLL || joust_network_phase==JNET_RETRY_INPUT) && idle()){
  u16 since=net.serial.started;net.request[3]=(u8)net.cursor;
  if(joust_network_phase==JNET_POLL)request(JNET_WAITING,UM_POLL,0);
  else request(JNET_WAIT,UM_EXCHANGE,1);
  net.serial.started=since;
 }
 if(joust_network_phase==JNET_NAME_NEXT && idle()){
  u8 seat=net.request[3]==0?1:0;net.request[3]=seat;net.request[4]=8;
  request(seat?JNET_NAME1:JNET_NAME0,UM_DISPLAY_NAME,2);
 }
 if(joust_network_phase==JNET_FINISH_NEXT && idle())request(JNET_END,UM_END,0);
 if((joust_network_phase==JNET_BARRIER || joust_network_phase==JNET_FINISH || joust_network_phase==JNET_END) && idle()){
  u16 since=net.serial.started;
  net.request[3]=joust_network_phase==JNET_BARRIER?1:2;
  request(joust_network_phase,joust_network_phase==JNET_END?UM_END:UM_BARRIER,joust_network_phase==JNET_END?0:1);
  net.serial.started=since;
 }
 if(joust_network_phase>=JNET_UPLOAD && joust_network_phase<=JNET_JOIN_COMMIT && idle()){
  u16 since=net.serial.started;
  if(net.cursor==JOUST7800_RAM_SIZE+3u){
   net.request[3]=net.request[4]=255;
   net.request[5]=(u8)(JOUST7800_RAM_SIZE+3u);net.request[6]=(JOUST7800_RAM_SIZE+3u)>>8;
   request(JNET_JOIN_COMMIT,UM_JOIN,4);
  }else{
   u8 *body=joust_network_phase==JNET_UPLOAD?JoustNet_Workspace():net.request;
   body[3]=(u8)net.cursor;body[4]=net.cursor>>8;
   u8 n=2;
   if(joust_network_phase==JNET_UPLOAD){
    /* The frozen lobby lends command storage until reply AND TX complete. */
    for(u8 i=0;i<16;i++){
     u16 at=net.cursor+i;
     body[5+i]=at<JOUST7800_RAM_SIZE?ram[at]:at==JOUST7800_RAM_SIZE?Cpu_GetCarry():((u8 *)&joust_network_frame)[at-JOUST7800_RAM_SIZE-1];
    }
    n=18;
   }
   send_request(joust_network_phase,UM_JOIN,n,body);
  }
  net.serial.started=since;
 }
}
bool JoustNet_Inputs(u8 local,u8 *p0,u8 *p1){
 (void)local;JoustNet_Pump();
 if(joust_network_phase!=JNET_RUN || !idle())return false;
 *p0=net.serial.rx.data[3];*p1=net.serial.rx.data[4];joust_network_phase=JNET_STEP;return true;
}
void JoustNet_Complete(void){
 if(joust_network_phase!=JNET_STEP)return;
 joust_network_frame++;
#ifdef __AVR__
 __asm__ volatile(".global joust_network_step_done\njoust_network_step_done:\nnop":::"memory");
#endif
 if(joust_frontend_mode==JPAUSE && !(joust_title_option&64u)){
  memcpy_P((u8 *)JoustNet_Name(0),PSTR("PLAYER 1PLAYER 2"),16);joust_title_option|=64u;
 }
 if(!(joust_network_frame&63)){
  net.sum1=1;net.sum2=0;net.cursor=0;joust_network_phase=JNET_HASH;net.serial.started=now();
 }else if(joust_frontend_mode==JPAUSE){
  net.request[3]=255;joust_network_phase=JNET_NAME_NEXT;
 }else joust_network_phase=JNET_NEXT;
}
#endif
