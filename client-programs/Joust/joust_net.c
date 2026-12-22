/* UART v4 / PA7 flow control, pure binary 9600 -> UN_SET_BAUD(149148, cap=12)
 * with 115200 fallback, cold-boot UM_LOW_ACK retry, and UM_STATUS_TEXT v2.
 * Confirmed lockstep at Joust's 30 Hz simulation rate; no prediction or external RAM. */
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
typedef char network_workspace_must_fit_status[(MAX_SPRITES*4u-16u>=66u)?1:-1];

#define JNET_FAST_BAUD 149148UL     /* UBRR0=23 (U2X0=1): 14,915 B/s < 15,734 Hz scanline */
#define JNET_FAST_UBRR 23u
#define JNET_FALLBACK_BAUD 115200UL /* UBRR0=30 (U2X0=1): fallback for older firmware/emu */
#define JNET_FALLBACK_UBRR 30u
#define JNET_FAST_BATCH 12u         /* PA7 TX burst cap: tail=13, reserve=15 inside 32 B RX */
#define JNET_STATUS_COLS 18u        /* inside Mode 13's 20-col screen border */
#define JNET_STATUS_MAX 37u         /* 18 + '\n' + 18 */
#define JNET_STATUS_OFFSET 26u      /* borrowed in JoustNet_Workspace(), clear of START & names */
#define JNET_FRESH 0x80u            /* reset application deadline on send_req */

/* Packed into net.status_flags (low 4 bits hold UM_STATUS_* 0..9). */
#define JNET_F_NO_STATUS 0x10u
#define JNET_F_HAS_STATUS 0x20u
#define JNET_F_BAUD_READY 0x40u
#define JNET_F_BAUD_FALLBACK 0x80u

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
 /* Shared per-phase state (zero extra SRAM so 48 RAM tiles stay intact):
  * - JNET_CONNECT: conn_state (0:need,1:wait cap,2:wait 115200) + retries/last_sphase
  * - JNET_LOBBY_TEXT / JNET_FAIL_STATUS: st_off
  * - JNET_ROOM: seed; JNET_MAP/HASH/EXCHANGE/JOIN: cursor */
 union {
  u16 seed,cursor;
  struct {u8 st_off,conn;}; /* conn: bits 0..2 retries, bit 3 was_low_ack, bits 4..5 baud_wait */
 };
 u8 status_flags,reason;
} net;
u8 joust_network_phase __attribute__((used,externally_visible));
u16 joust_network_frame __attribute__((used,externally_visible));
static const u8 config[25] __attribute__((section(".joust_bg_tail")))={0,0,UM_START,'J','O','U','S','T','7','8','0',
 /* Fixed delay until the shared firmware's post-admission negotiation is ready. */
 JOUST_NET_COMPAT_BYTES,0,0,0,0,1,2,0x11,2,0,0};
static const char default_names[16] __attribute__((section(".joust_bg_tail")))="PLAYER 1PLAYER 2";
u8 um_write(u8 byte){return UartSendChar(byte)==0;}
static void release(void){
#ifdef __AVR__
 __asm__ volatile("cbi %0,7\n\tcbi %1,7"::"I"(_SFR_IO_ADDR(DDRA)),"I"(_SFR_IO_ADDR(PORTA)):"memory");
#else
 um_drive(0);
#endif
}
static __attribute__((noinline)) u16 now(void){return GetVsyncCounter()*17u;}
static __attribute__((noinline)) bool idle(void){return !(net.serial.pending|net.serial.length);}
static void set_status(u8 st){net.status_flags=(u8)((net.status_flags&0xf0u)|(st&15u));}
/* ubrr==0 selects 9600 bps (U2X0=1, UBRR0=372); nonzero selects UBRR0L=ubrr. */
static __attribute__((noinline)) void uart_init(u8 ubrr){
 UCSR0B=0;InitUartRxBuffer();InitUartTxBuffer();
 PORTD|=_BV(PD1);DDRD|=_BV(PD1);
 UCSR0A=_BV(U2X0);UBRR0H=ubrr?0u:1u;UBRR0L=ubrr?ubrr:116u;
 UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
 if(ubrr)UCSR0B=_BV(RXEN0)|_BV(TXEN0);
}
static __attribute__((noinline)) char *status_buf(void){return (char *)(JoustNet_Workspace()+JNET_STATUS_OFFSET);}
/* UM_READY no longer uses the handshake start timestamp. Reuse it for
 * the application deadline while keeping serial.since for retry timing. */
static __attribute__((noinline)) bool send_req(u8 phase,u8 op,u8 n,u8 *body){
 body[2]=op;
 if(!um_request(&net.serial,body,n))return false;
 joust_network_phase=phase&0x7fu;
 if(phase&JNET_FRESH)net.serial.started=now();
 return true;
}
static __attribute__((noinline)) bool req(u8 phase,u8 op,u8 n){return send_req(phase,op,n,net.request);}
static __attribute__((noinline)) void fail_final(void){
 if(joust_network_phase!=JNET_FAIL_STATUS)net.status_flags&=(u8)~JNET_F_HAS_STATUS;
 um_flow(&net.serial,0);joust_network_phase=JNET_ERROR;
}
static __attribute__((noinline)) void fail(void){
 net.status_flags&=(u8)~JNET_F_HAS_STATUS;
 if(!(net.status_flags&JNET_F_NO_STATUS) && net.reason!=255u && joust_network_phase!=JNET_FAIL_STATUS &&
    net.serial.phase==UM_READY && idle()){
  joust_frontend_mode=JERROR;net.st_off=0;joust_network_phase=JNET_FAIL_STATUS;net.serial.started=now();return;
 }
 fail_final();
}
static __attribute__((noinline)) void send_baud(u8 fallback,u16 time){
 if(um_set_baud_cap(&net.serial,net.request,fallback?JNET_FALLBACK_BAUD:JNET_FAST_BAUD,fallback?0u:JNET_FAST_BATCH)){
  net.conn=(u8)((fallback+1u)<<4);net.serial.started=net.serial.since=time;
 }else if(fallback)fail_final();
}
static __attribute__((noinline)) void start_serial(u8 ubrr,u16 time){
 uart_init(ubrr);um_start(&net.serial,time,13,2);
}
u8 JoustNet_Status(void){return net.status_flags&15u;}
u8 JoustNet_Reason(void){return net.reason;}
const char *JoustNet_StatusText(void){return (net.status_flags&JNET_F_HAS_STATUS)?status_buf():0;}
bool JoustNet_Stalled(void){return JoustNet_Playing() && JoustNet_Status()>=UM_STATUS_WAIT_INPUT && (u16)(now()-net.serial.started)>=500u;}
const u8 *JoustNet_Name(u8 seat){return JoustNet_Workspace()+MAX_SPRITES*4u-16u+seat*8u;}
void JoustNet_Init(void){UCSR0B=0;release();}
u8 JoustNet_Phase(void){return joust_network_phase==JNET_ROOM && !idle()?JNET_WAITING:joust_network_phase;}
u16 JoustNet_Seed(void){return net.seed;}
u8 JoustNet_Players(void){return net.serial.rx.data[4]>>1;}
bool JoustNet_Playing(void){
 u8 p=joust_network_phase;
 return ((u8)(p-JNET_BARRIER)<=(u8)(JNET_JOIN_COMMIT-JNET_BARRIER) && p!=JNET_ERROR) ||
        (u8)(p-JNET_STATUS_INPUT)<=(u8)(JNET_NAME1-JNET_STATUS_INPUT) || p==JNET_NAME_NEXT;
}
void JoustNet_Start(u8 setup[25]){
 (void)setup;JoustNet_Init();memset(&net,0,sizeof net);joust_network_frame=0;
 u8 reuse_ubrr=um_session_reusable;um_session_reusable=0;
 start_serial(reuse_ubrr,now());
 net.status_flags=UM_STATUS_CONNECTING;
 if(reuse_ubrr){
  net.serial.phase=UM_READY;
  net.status_flags|=JNET_F_BAUD_READY|(reuse_ubrr==JNET_FALLBACK_UBRR?JNET_F_BAUD_FALLBACK:0u);
 }
 joust_network_phase=JNET_CONNECT;
}
__attribute__((noinline)) void JoustNet_Stop(void){
 u8 cancelled=(net.status_flags&JNET_F_BAUD_READY) &&
  UM_CANCEL_WAIT(&net.serial,(u8)(31u-UartUnreadCount()),UartReadChar(),now(),WaitVsync(1));
 UCSR0B=0;um_abort(&net.serial);joust_network_phase=JNET_OFF;
 joust_pressed[0]=joust_pressed[1]=0;
 if(cancelled){
  um_session_reusable=(net.status_flags&JNET_F_BAUD_FALLBACK)?JNET_FALLBACK_UBRR:JNET_FAST_UBRR;
 }else{
  um_session_reusable=0;
  PORTD&=(u8)~_BV(PD3);DDRD|=_BV(PD3);WaitVsync(2);DDRD&=(u8)~_BV(PD3);
 }
 InitUartRxBuffer();InitUartTxBuffer();
}
void JoustNet_Begin(void){
 if(joust_network_phase!=JNET_ROOM || !idle()){fail();return;}
 net.status_flags&=(u8)~JNET_F_HAS_STATUS;joust_buttons[0]=joust_buttons[1]=0;
 net.request[3]=1;req(JNET_BARRIER|JNET_FRESH,UM_BARRIER,1);
}
void JoustNet_End(void){
 /* Both applications must consume the terminal grant before either sends
  * END. An all-actual grant alone does not prove the peer has consumed it. */
 if(idle()){net.request[3]=2;req(JNET_FINISH|JNET_FRESH,UM_BARRIER,1);}else fail();
}
static __attribute__((noinline)) void handle_rx(u16 time){
 u8 budget=32;
 while(budget--){
  u8 p=joust_network_phase;
  if(p==JNET_ROOM || p==JNET_RUN)break;
  int16_t byte=UartReadChar();if(byte<0)break;
  u8 n=um_byte(&net.serial,(u8)byte);if(!n)continue;
  u8 *v=net.serial.rx.data;
  if(p==JNET_CONNECT && (net.conn&0x30u)){
   u8 bw=net.conn>>4;
   if(v[0]==UN_SET_BAUD_REPLY && n==6u){
    um_flow(&net.serial,0);WaitVsync(2);
    u8 fb=(bw==2u);
    uart_init(fb?JNET_FALLBACK_UBRR:JNET_FAST_UBRR);
    net.status_flags|=JNET_F_BAUD_READY|(fb?JNET_F_BAUD_FALLBACK:0u);
    net.conn=0;net.serial.started=now();
   }else if(v[0]==UN_ERROR && v[1]==UN_SET_BAUD && bw==1u){
    send_baud(1,time);
   }else{fail_final();break;}
   continue;
  }
  if(v[0]!=UM_REPLY)continue;
  u8 status=v[2]&~UM_OOB;
  if(p==JNET_LOBBY_TEXT || p==JNET_FAIL_STATUS){
   u8 done=1u;
   if(status==UM_OK && n>=7u && v[6]==net.st_off){
    char *dst=status_buf();
    u8 total=v[5]>JNET_STATUS_MAX?JNET_STATUS_MAX:v[5];
    u8 chunk=(u8)(n-7u),off=net.st_off;
    if(chunk>total-off)chunk=(u8)(total-off);
    memcpy(dst+off,v+7u,chunk);off+=chunk;dst[off]=0;net.st_off=off;
    if(chunk && off<total)done=0u;
    else if(dst[0])net.status_flags|=JNET_F_HAS_STATUS;
   }else if(p!=JNET_FAIL_STATUS)net.status_flags|=JNET_F_NO_STATUS;
   if(done){
    net.st_off=0;
    if(p==JNET_FAIL_STATUS){fail_final();break;}
    joust_network_phase=JNET_POLL;
   }
   continue;
  }
  if(p==JNET_INFO){
   if(status!=UM_OK || n!=8 || v[3]<3 || (v[4]&0x60)!=0x60){net.reason=0xff;goto bad;}
   net.cursor=0;joust_network_phase=JNET_SETUP_NEXT;continue;
  }
  if(p==JNET_FORMAT || p==JNET_MAP){
   if(status!=UM_OK || n!=3){net.reason=0xff;goto bad;}
   if(p==JNET_MAP)net.cursor+=16;
   joust_network_phase=JNET_SETUP_NEXT;continue;
  }
  if(p==JNET_STATUS_LOBBY || p==JNET_STATUS_INPUT){
   if(status!=UM_OK || n!=7 || v[3]>UM_STATUS_FAILED)goto bad;
   set_status(v[3]);net.reason=(v[4]<<4)|(v[5]&15);
   if(v[3]==UM_STATUS_FAILED)goto bad;
   if(p==JNET_STATUS_LOBBY){
    net.st_off=0;joust_network_phase=(net.status_flags&JNET_F_NO_STATUS)?JNET_POLL:JNET_LOBBY_TEXT;
   }else joust_network_phase=JNET_RETRY_INPUT;
   continue;
  }
  if(p==JNET_NAME0 || p==JNET_NAME1){
   u8 seat=p-JNET_NAME0;
   if(status==UM_OK){
    if(n<5 || v[3]!=seat || v[4]>8 || n!=5+v[4])goto bad;
    u8 *name=(u8 *)JoustNet_Name(seat);memset(name,' ',8);
    memcpy(name,v+5,v[4]); /* The drawing path also rejects unsupported glyphs. */
   }else if((status || n!=3) && !(status==UM_ERROR && n==4 && v[3]==3))goto bad;
   joust_network_phase=seat?JNET_NEXT:JNET_NAME_NEXT;continue;
  }
  if(!status && n==3){
   if(p==JNET_WAITING || p==JNET_WAIT){
    joust_network_phase=p==JNET_WAIT?JNET_STATUS_INPUT:JNET_STATUS_LOBBY;continue;
   }
   if(p==JNET_BARRIER || p==JNET_FINISH || p==JNET_END)continue;
   if(p==JNET_CHECK){joust_network_phase=JNET_HASH;continue;}
  }
  /* The other seat may complete END before our cached END reply arrives. */
  if((p==JNET_END || p==JNET_FINISH) && n==4 && status==UM_ERROR && v[3]==9){JoustNet_Stop();return;}
  if(p==JNET_WAIT && status==UM_JOINING && n==4 && (u8)(v[3]-1u)<2u){
   joust_network_phase=v[3]==1?JNET_UPLOAD:JNET_DOWNLOAD;net.cursor=0;net.serial.started=time;
   if(v[3]==1 && !JoustFrontend_JoinPlayer2())goto bad;
   /* The presenter must not inspect a partially overwritten guest state. */
   joust_frontend_mode=JLOBBY;
   continue;
  }
  if(p>=JNET_UPLOAD && p<=JNET_JOIN_COMMIT){
   if(status==UM_OK){
    if(p==JNET_JOIN_COMMIT){joust_buttons[0]=joust_buttons[1]=0;joust_frontend_mode=JGAME;joust_network_phase=JNET_NEXT;continue;}
    if(p==JNET_DOWNLOAD){
     if(n!=19)goto bad;
     u16 cur=net.cursor;
     if(cur<JOUST7800_RAM_SIZE-13u)memcpy(ram+cur,v+3,16);
     else{
      memcpy(ram+cur,v+3,13);Cpu_SetCarry(v[16]);
      joust_network_frame=(u16)v[17]|((u16)v[18]<<8);
     }
    }else if(n!=3)goto bad;
    net.cursor+=16;
   }else if(status || n!=3)goto bad;
   continue;
  }
  if(status!=UM_OK){if(n==4)net.reason=0x20|(v[3]&15);goto bad;}
  if(p==JNET_WAITING && n==10 && (u8)(v[3]-1u)<2u && (v[4]&~2u)==1u && v[5]==1){
   net.seed=(u16)(v[6]^v[8])|((u16)(v[7]^v[9])<<8);joust_network_phase=JNET_ROOM;
  }else if(p==JNET_WAIT && n==5){joust_network_phase=JNET_RUN;set_status(UM_STATUS_RUNNING);}
  else if((p==JNET_BARRIER || p==JNET_CHECK) && n==3)joust_network_phase=JNET_NEXT;
  else if(p==JNET_FINISH && n==3)joust_network_phase=JNET_FINISH_NEXT;
  else if(p==JNET_END && n==3){JoustNet_Stop();return;}
  else{
bad:
   fail();break;
  }
 }
}
void JoustNet_Pump(void){
 u8 p=joust_network_phase;
 if(p==JNET_OFF || p==JNET_ERROR)return;
 u16 time=now();um_poll(&net.serial,time,7);
 if(net.serial.phase==UM_FAULT){
  if(p==JNET_CONNECT && !(net.status_flags&JNET_F_BAUD_READY) &&
     !(net.conn&0x30u) && (net.conn&8u) && (net.conn&7u)<5u){
   net.conn=(u8)((net.conn&7u)+1u);start_serial(0u,time);return;
  }
  fail_final();return;
 }
 if(p==JNET_CONNECT && !(net.status_flags&JNET_F_BAUD_READY) && !(net.conn&0x30u)){
  if(net.serial.phase==UM_LOW_ACK)net.conn|=8u;else net.conn&=(u8)~8u;
 }
 if((u8)(net.serial.phase-UM_ENTRY)<2u)UCSR0B=_BV(RXEN0)|_BV(TXEN0);
 if(net.serial.phase==UM_READY){
  if(!net.serial.pending)net.serial.since=time;
  else if((u16)(time-net.serial.since)>=250 && um_retry(&net.serial))net.serial.since=time;
 }
 handle_rx(time);
 p=joust_network_phase;
 if(p==JNET_OFF || p==JNET_ERROR)return;
 if(net.serial.phase==UM_FAULT){fail_final();return;}
 /* Do not mask video interrupts for flow bookkeeping. At most one HSYNC
  * receive can intervene in this short path; reserve its slot in advance.
  * RX releases PA7, and the assembly flow hook changes it atomically. */
 u8 used=UartUnreadCount();net.serial.ready=0;um_flow(&net.serial,used<30?30-used:0);
 u16 elapsed=(u16)(time-net.serial.started);
 if(p==JNET_FAIL_STATUS){if(elapsed>=400u){fail_final();return;}}
 else if(p==JNET_CONNECT){if((net.conn&0x30u) && elapsed>=2000u){fail_final();return;}}
 else if(p>JNET_ROOM && p<JNET_LOBBY_TEXT && (u8)(p-JNET_RUN)>1u && (u8)(p-JNET_STATUS_LOBBY)>1u && elapsed>=15000u){
  net.reason=254;fail();return;
 }
 if(!idle())return;
 if(p==JNET_CONNECT){
  if(net.serial.phase==UM_READY){
   if(net.status_flags&JNET_F_BAUD_READY)req(JNET_INFO|JNET_FRESH,UM_SERVICE_INFO,0);
   else if(!(net.conn&0x30u))send_baud(0,time);
  }
 }else if(p==JNET_HASH){
  /* Hash in short batches while waiting; never add a full-state hash to the
   * already busy logic/command preparation interval. */
  u16 cur=net.cursor,s1=net.sum1,s2=net.sum2;
  for(u8 n=0;n<16 && cur<JOUST7800_RAM_SIZE;n++){
   s1+=ram[cur++];s2+=s1;
  }
  if(cur==JOUST7800_RAM_SIZE){s1+=Cpu_GetCarry();s2+=s1;cur++;}
  net.sum1=s1;net.sum2=s2;net.cursor=cur;
  if(cur==JOUST7800_RAM_SIZE+1u)req(JNET_CHECK,UM_CHECK,4);
 }else if(p==JNET_NEXT){
  UzeboxRawInput raw=UzeboxInput_ReadRaw();net.cursor=(u8)raw.p0_buttons;net.request[3]=(u8)net.cursor;
  req(JNET_WAIT|JNET_FRESH,UM_EXCHANGE,1);
 }else if(p==JNET_SETUP_NEXT){
  u8 op=net.request[2],*body=JoustNet_Workspace();
  if(op==UM_SERVICE_INFO){net.request[3]=UM_NAME_CUSTOM_MAP;net.request[4]=' ';req(JNET_FORMAT|JNET_FRESH,UM_NAME_FORMAT,2);}
  else if(op==UM_NAME_FORMAT || (op==UM_NAME_MAP && net.cursor<95)){
   u8 cur=(u8)net.cursor;body[3]=cur;u8 count=95-cur;if(count>16)count=16;
   for(u8 i=0;i<count;i++){
    u8 c=32+cur+i;if((u8)(c-'a')<26u)c-=32u;
    body[4+i]=((u8)(c-'A')<26u || (u8)(c-'0')<10u)?c:' ';
   }
   net.request[2]=UM_NAME_MAP;send_req(JNET_MAP|JNET_FRESH,UM_NAME_MAP,count+1,body);
  }else{memcpy_P(body,config,25);body[14]^=R8(Difficulty);send_req(JNET_WAITING|JNET_FRESH,UM_START,21,body);}
 }else if(p==JNET_STATUS_LOBBY || p==JNET_STATUS_INPUT){
  req(p,UM_COMPACT_STATUS,0);
 }else if(p==JNET_LOBBY_TEXT || p==JNET_FAIL_STATUS){
  net.request[3]=JNET_STATUS_COLS;net.request[4]=2u;
  net.request[5]=p==JNET_FAIL_STATUS?(UM_TXT_WAIT_PLAYER|UM_TXT_PREFER_NAME):UM_TXT_WAIT_PLAYER;
  net.request[6]=net.st_off;req(p,UM_STATUS_TEXT,4u);
 }else if(p==JNET_POLL || p==JNET_RETRY_INPUT){
  net.request[3]=(u8)net.cursor;
  u8 poll=p==JNET_POLL;
  req(poll?JNET_WAITING:JNET_WAIT,poll?UM_POLL:UM_EXCHANGE,poll?0u:1u);
 }else if(p==JNET_NAME_NEXT){
  u8 seat=net.request[3]==0?1:0;net.request[3]=seat;net.request[4]=8;
  req((u8)((seat?JNET_NAME1:JNET_NAME0)|JNET_FRESH),UM_DISPLAY_NAME,2);
 }else if(p==JNET_FINISH_NEXT || p==JNET_END){
  req(p==JNET_FINISH_NEXT?(JNET_END|JNET_FRESH):JNET_END,UM_END,0);
 }else if(p==JNET_BARRIER || p==JNET_FINISH){
  net.request[3]=p==JNET_BARRIER?1:2;
  req(p,UM_BARRIER,1);
 }else if(p>=JNET_UPLOAD && p<=JNET_JOIN_COMMIT){
  u16 cur=net.cursor;
  if(cur==JOUST7800_RAM_SIZE+3u){
   net.request[3]=net.request[4]=255;
   net.request[5]=(u8)(JOUST7800_RAM_SIZE+3u);net.request[6]=(JOUST7800_RAM_SIZE+3u)>>8;
   req(JNET_JOIN_COMMIT,UM_JOIN,4);
  }else{
   u8 *body=p==JNET_UPLOAD?JoustNet_Workspace():net.request;
   body[3]=(u8)cur;body[4]=cur>>8;
   u8 n=2;
   if(p==JNET_UPLOAD){
    /* The frozen lobby lends command storage until reply AND TX complete. */
    if(cur<JOUST7800_RAM_SIZE-13u)memcpy(body+5,ram+cur,16);
    else{
     memcpy(body+5,ram+cur,13);body[18]=Cpu_GetCarry();
     body[19]=(u8)joust_network_frame;body[20]=(u8)(joust_network_frame>>8);
    }
    n=18;
   }
   send_req(p,UM_JOIN,n,body);
  }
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
  memcpy_P((u8 *)JoustNet_Name(0),default_names,16);joust_title_option|=64u;
 }
 if(!((u8)joust_network_frame&63u)){
  net.sum1=1;net.sum2=0;net.cursor=0;joust_network_phase=JNET_HASH;net.serial.started=now();
 }else if(joust_frontend_mode==JPAUSE){
  net.request[3]=255;joust_network_phase=JNET_NAME_NEXT;
 }else joust_network_phase=JNET_NEXT;
}
#endif
