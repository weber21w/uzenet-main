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
/* Export the existing private byte; Stop and Start must share its storage. */
#ifdef __AVR__
extern u8 JoustNet_SessionReusable __attribute__((alias("um_session_reusable"),used,externally_visible));
#endif
#include "un_scores.h"
#include "joust_network_compat.h"
#include "joust7800_ram.h"
#include "joust7800_game.h"
#include "joust_uzebox_input.h"
#include "joust_frontend.h"
#include "joust_prediction.h"
#include "joust_chat.h"
typedef char join_state_must_fill_chunks[(JOUST_ROOM_STATE_BYTES>=JOUST7800_RAM_SIZE+3u && JOUST_ROOM_STATE_BYTES%16u==0)?1:-1];
typedef char network_workspace_must_fit_start[(MAX_SPRITES*4u>=25u)?1:-1];
typedef char network_workspace_must_fit_scores[(MAX_SPRITES*4u>=125u)?1:-1];

void InitUartRxBuffer(void);
void InitUartTxBuffer(void);
u8 UartUnreadCount(void);
int8_t UartSendChar(u8);
int16_t UartReadChar(void);
struct {
 UnMinimal serial;
 /* Requests borrow their storage until both reply and TX complete. During
  * hashing the four CHECK argument bytes hold the running sums directly. */
 union {
  u8 request[8];
  struct __attribute__((packed)) {u8 header[3];u16 sum1,sum2;};
 };
 /* The room seed is consumed before transfer/hash cursors are needed. */
 union {u16 seed,cursor;};
 u8 status,reason,score_flags;
 u16 preview;
} net __attribute__((used,externally_visible));
#ifdef __AVR__
extern u8 joust_network_phase;
extern u16 joust_network_frame;
#else
u8 joust_network_phase;
u16 joust_network_frame;
#endif
extern const u8 JoustNet_Config[25] PROGMEM;
#define config JoustNet_Config
#if !defined(__AVR__) || defined(JOUST_C_UART_TX_REFERENCE)
u8 um_write(u8 byte){return UartSendChar(byte)==0;}
#endif

static void release(void){
#ifdef __AVR__
 __asm__ volatile("cbi %0,7\n\tcbi %1,7"::"I"(_SFR_IO_ADDR(DDRA)),"I"(_SFR_IO_ADDR(PORTA)):"memory");
#else
 um_drive(0);
#endif
}
static u16 now(void){return GetVsyncCounter()*17u;}
static __attribute__((noinline)) bool idle(void){return !(net.serial.pending|net.serial.length);}
/* UM_READY no longer uses the handshake start timestamp. Reuse it for
 * the application deadline while keeping serial.since for retry timing. */
extern bool JoustNet_SendRequest(u8 phase,u8 op,u8 n,u8 *body);
extern bool JoustNet_Request(u8 phase,u8 op,u8 n);
#define send_request JoustNet_SendRequest
#define SC_ONLY 8u
#define SC_UNAVAILABLE 16u
#define SC_PENDING 32u
#define SC_QUERY 64u
#define SC_REQ (JoustNet_Workspace()+112)
#define SC_META (JoustNet_Workspace()+104)
extern void JoustNet_Fail(void);
extern void JoustNet_PollRequests(void);
extern void JoustNet_ScoreRequests(u16 time);
extern bool JoustNet_NextRequest(void);
extern void JoustNet_SetupRequest(void);
extern void JoustNet_JoinRequest(void);
extern bool JoustNet_JoinReply(u8 status,u8 n,u8 *v);
extern u8 JoustNet_EarlyReply(u8 status,u8 n,u8 *v);
extern u8 JoustNet_RoomReply(u8 status,u8 n,u8 *v);
extern u8 JoustNet_JoinEntry(u8 n,u8 *v,u16 time);
#if defined(__AVR__) && !defined(JOUST_C_NET_STEP_REFERENCE)
extern void JoustNet_CompleteStep(void);
#define complete_step JoustNet_CompleteStep
#else
static void complete_step(void);
#endif
#if !defined(__AVR__) || defined(JOUST_C_NET_ACCESSORS_REFERENCE)
u8 JoustNet_Status(void){return net.status&15u;}
u8 JoustNet_Seat(void){return net.score_flags&1u;}
u8 JoustNet_Reason(void){return net.reason;}
const char *JoustNet_StatusText(void){return 0;}
bool JoustNet_Stalled(void){return JoustNet_Playing() && JoustNet_Status()>=UM_STATUS_WAIT_INPUT && (u16)(now()-net.serial.started)>=500u;}
const u8 *JoustNet_Name(u8 seat){return JoustNet_Workspace()+MAX_SPRITES*4u-16u+seat*8u;}
#endif
void JoustNet_Init(void){UCSR0B=0;release();}
#if defined(__AVR__) && !defined(JOUST_C_NET_QUERIES_REFERENCE)
#include "tools/native_net_queries_avr.h"
#include "joust_asm_offsets.h"
typedef char JoustUartTxABI[(UART_TX_BUFFER_SIZE==4)?1:-1];
typedef char JoustNetQueryABI[(sizeof(net)==JN_STATE_SIZE &&
 __builtin_offsetof(__typeof__(net),request)==42 && JONLINE==8 && USCORE_ERROR==4 &&
 JNET_SCORE_CAPS==JN_SCORE_CAPS && JNET_SCORE_OPEN==JN_SCORE_OPEN && JNET_SCORE_IDLE==JN_SCORE_IDLE &&
 UM_SCORES==JN_OP_SCORES && USCORE_VERSION==JN_USCORE_VERSION && USCORE_PENDING==JN_USCORE_PENDING && USCORE_OPEN_PART==JN_USCORE_OPEN_PART &&
 USCORE_TOP==JN_USCORE_TOP && USCORE_READ==JN_USCORE_READ && JNET_SCORE_ROW==JN_SCORE_ROW &&
 JNET_SCORE_FETCH==JN_SCORE_FETCH && JNET_SCORE_ROW_NEXT==JN_SCORE_ROW_NEXT && SC_QUERY==64 && USCORE_ERROR==JN_USCORE_ERROR &&
 SC_UNAVAILABLE==16 && SC_PENDING==32 && USCORE_SUBMIT24==128 && JPAUSE==3 && JNET_OFF==0 &&
 UM_SERVICE_INFO==12 && UM_NAME_FORMAT==28 && UM_NAME_UPPERCASE==1 && UM_SCORES==42 &&
 UM_START==1 && JNET_CONNECT==1 && UM_STATUS_CONNECTING==1 && UM_READY==6 &&
 __builtin_offsetof(__typeof__(net),serial.since)==JN_SERIAL_SINCE &&
 __builtin_offsetof(__typeof__(net),serial.phase)==JN_SERIAL_PHASE &&
 __builtin_offsetof(__typeof__(net),serial.ready)==JN_SERIAL_READY &&
 UM_ENTRY==JN_UM_ENTRY && UM_READY==JN_UM_READY && UM_FAULT==JN_UM_FAULT &&
 JNET_CONNECT==JN_CONNECT && UM_REPLY==JN_UM_REPLY && UM_OOB==JN_UM_OOB && UM_JOINING==JN_UM_JOINING &&
 UM_SERVICE_INFO==JN_OP_SERVICE_INFO && USCORE_EMPTY==JN_USCORE_EMPTY && SC_QUERY==JN_SCORE_QUERY && JNET_SCORE_CAPS==31 && JOUST_PREVIEW_DELAY==2 &&
 JNET_WAIT==JN_WAIT && JNET_END==JN_END && JNET_FINISH==JN_FINISH && JNET_FINISH_NEXT==JN_FINISH_NEXT &&
 UM_POLL==JN_OP_POLL && UM_EXCHANGE==JN_OP_EXCHANGE && UM_BARRIER==JN_OP_BARRIER &&
 UM_END==JN_OP_END && UM_DISPLAY_NAME==JN_OP_DISPLAY_NAME && UM_COMPACT_STATUS==JN_OP_COMPACT_STATUS &&
 __builtin_offsetof(__typeof__(net),serial.pending)==JN_SERIAL_PENDING &&
 __builtin_offsetof(__typeof__(net),serial.length)==JN_SERIAL_LENGTH &&
 __builtin_offsetof(__typeof__(net),serial.rx.data[3])==JN_RX_INPUT0 &&
 __builtin_offsetof(__typeof__(net),serial.rx.data[4])==JN_RX_INPUT1 &&
 __builtin_offsetof(__typeof__(net),serial.started)==JN_STARTED &&
 __builtin_offsetof(__typeof__(net),sum1)==JN_SUM1 &&
 __builtin_offsetof(__typeof__(net),sum2)==JN_SUM2 && JN_SUM2==JN_SUM1+2 &&
 __builtin_offsetof(__typeof__(net),cursor)==JN_CURSOR &&
 __builtin_offsetof(__typeof__(net),request[3])==JN_REQUEST_ARG3 &&
 __builtin_offsetof(__typeof__(net),score_flags)==JN_SCORE_FLAGS &&
 __builtin_offsetof(__typeof__(net),status)==JN_STATUS &&
 __builtin_offsetof(__typeof__(net),preview)==JN_PREVIEW &&
 JNET_ROOM==JN_ROOM && JNET_WAITING==JN_WAITING && JNET_BARRIER==JN_BARRIER &&
 JNET_RUN==JN_RUN && JNET_STEP==JN_STEP && JNET_CHECK==JN_CHECK && UM_CHECK==JN_OP_CHECK &&
 JNET_NEXT==JN_NEXT && JNET_HASH==JN_HASH &&
 JNET_ERROR==JN_ERROR && JNET_JOIN_COMMIT==JN_JOIN_COMMIT &&
 JNET_UPLOAD==JN_UPLOAD && JNET_DOWNLOAD==JN_DOWNLOAD && UM_JOIN==JN_OP_JOIN &&
 JOUST7800_RAM_SIZE==JO_RAM_BYTES && JGAME==2 && JWAIT==7 && JLOBBY==1 && UM_JOINING==8 &&
 JNET_INFO==JN_INFO && JNET_FORMAT==JN_FORMAT && JNET_SETUP_NEXT==JN_SETUP_NEXT &&
 JNET_STATUS_LOBBY==JN_STATUS_LOBBY && JNET_POLL==JN_POLL && JNET_RETRY_INPUT==JN_RETRY_INPUT &&
 JNET_STATUS_INPUT==JN_STATUS_INPUT && JNET_NAME0==JN_NAME0 && JNET_NAME1==JN_NAME1 &&
 UM_STATUS_WAIT_INPUT==JN_STATUS_WAIT_INPUT && UM_STATUS_RUNNING==JN_STATUS_RUNNING && __builtin_offsetof(__typeof__(net),seed)==JN_CURSOR &&
 UM_OK==JN_UM_OK && UM_ERROR==JN_UM_ERROR && UM_STATUS_FAILED==JN_STATUS_FAILED &&
 __builtin_offsetof(__typeof__(net),reason)==JN_REASON &&
 JNET_NAME_NEXT==JN_NAME_NEXT && JNET_SCORE_SEND==JN_SCORE_SEND &&
 JNET_SCORE_QUEUE==JN_SCORE_QUEUE && SC_ONLY==JN_SCORE_ONLY)?1:-1];
typedef char JoustChatABI[(sizeof(JoustChatState)==26 && __builtin_offsetof(JoustChatState,stamp)==23 && JNET_CHAT_READ==JN_CHAT_READ && JNET_CHAT_NEXT==JN_CHAT_NEXT)?1:-1];
#else
__attribute__((noinline)) u8 JoustNet_Phase(void){return joust_network_phase==JNET_ROOM && !idle()?JNET_WAITING:joust_network_phase;}
#endif
#if !defined(__AVR__) || defined(JOUST_C_NET_ACCESSORS_REFERENCE)
u16 JoustNet_Seed(void){return net.seed;}
u8 JoustNet_Players(void){return net.serial.rx.data[4]>>1;}
#endif
#if !defined(__AVR__) || defined(JOUST_C_NET_QUERIES_REFERENCE)
__attribute__((noinline)) bool JoustNet_Playing(void){
 return (joust_network_phase>=JNET_BARRIER && joust_network_phase<=JNET_JOIN_COMMIT && joust_network_phase!=JNET_ERROR) ||
        joust_network_phase==JNET_SCORE_QUEUE || (joust_network_phase==JNET_SCORE_SEND && !(net.score_flags&SC_ONLY)) ||
        (joust_network_phase>=JNET_STATUS_INPUT && joust_network_phase<=JNET_NAME1) || joust_network_phase==JNET_NAME_NEXT ||
        (joust_network_phase>=JNET_CHAT_READ && joust_network_phase<=JNET_CHAT_NEXT);
}
#endif
#if !defined(__AVR__) || defined(JOUST_C_NET_START_REFERENCE)
void JoustNet_Start(void){
 memset(&joust_chat,0,sizeof joust_chat);
 if((net.score_flags&SC_ONLY) && joust_network_phase!=JNET_OFF)JoustNet_Stop();
 JoustNet_Init();memset(&net,0,sizeof net);joust_network_frame=0;
 net.preview=JoustPreview_Reset();
 InitUartRxBuffer();InitUartTxBuffer();
 UCSR0A=_BV(U2X0);UBRR0H=0;UBRR0L=30;UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
 um_reconnect(&net.serial,now(),13,2);
 net.status=UM_STATUS_CONNECTING;
 joust_network_phase=JNET_CONNECT;
}
#endif

/* Score-only mode leaves normal local gameplay running. Pending score bytes
 * borrow seed/cursor/status/reason, which this mode never needs for lockstep. */
typedef char score_pending_bytes_contiguous[(__builtin_offsetof(__typeof__(net),reason)==__builtin_offsetof(__typeof__(net),seed)+3)?1:-1];
/* Pending score bytes are consumed directly by assembly at JN_CURSOR. */
#if !defined(__AVR__) || defined(JOUST_C_SCORE_LIFECYCLE_REFERENCE)
void JoustScores_LocalBegin(void){
 if(JoustNet_Playing() || joust_network_phase==JNET_ROOM || joust_network_phase==JNET_WAITING)return;
 if(!(net.score_flags&SC_ONLY) || joust_network_phase==JNET_OFF){JoustNet_Start();net.score_flags=SC_ONLY;}
 else net.score_flags&=(u8)~6u;
}
#endif
extern u32 JoustNet_ScoreValue(u8 seat) __attribute__((pure));
#define score_value JoustNet_ScoreValue

#if !defined(__AVR__) || defined(JOUST_C_SCORE_LIFECYCLE_REFERENCE)
void JoustScores_Close(void){if(net.score_flags&SC_ONLY){JoustNet_Stop();net.score_flags=0;}}
#endif
#if !defined(__AVR__) || defined(JOUST_C_NET_WORKSPACE_REFERENCE)
u8 *JoustScores_Data(void){return JoustNet_Workspace();}
#endif
#if !defined(__AVR__) || defined(JOUST_C_SCORE_LIFECYCLE_REFERENCE)
void JoustScores_Board(u8 board){
 if(JoustNet_Playing())return;
 if(!(net.score_flags&SC_ONLY) || joust_network_phase==JNET_OFF){JoustNet_Start();net.score_flags=SC_ONLY;}
 memset(JoustNet_Workspace(),0,112);SC_META[6]=USCORE_PENDING;SC_META[7]=board;
 net.score_flags|=SC_QUERY;
}
#endif
extern void JoustNet_ScoreOpen(u8 offset);
#define score_open JoustNet_ScoreOpen
extern bool JoustNet_ScoreFetchReply(u8 n,u8 *v);
extern bool JoustNet_ScoreReplyHead(u8 status,u8 n,u8 *v);

__attribute__((noinline)) void JoustNet_Stop(void){
 joust_chat.flags=0;
    uint8_t cancelled=UM_CANCEL_KERNEL(&net.serial,31u);
 UCSR0B=0;um_abort(&net.serial);joust_network_phase=JNET_OFF;
 joust_pressed[0]=joust_pressed[1]=0;
 /* Lockstep buttons can lag the physical quit chord. Latch local buttons
  * before returning to the title so a held START cannot open a new room. */
 UzeboxRawInput held=UzeboxInput_ReadRaw();joust_buttons[0]=(u8)held.p0_buttons;joust_buttons[1]=(u8)held.p1_buttons;
 if(!cancelled){PORTD&=(u8)~_BV(PD3);DDRD|=_BV(PD3);WaitVsync(2);DDRD&=(u8)~_BV(PD3);}
 InitUartRxBuffer();InitUartTxBuffer();
}
#if !defined(__AVR__) || defined(JOUST_C_NET_BARRIER_REFERENCE)
void JoustNet_Begin(void){
 if(joust_network_phase!=JNET_ROOM || !idle()){JoustNet_Fail();return;}
 joust_buttons[0]=joust_buttons[1]=0;
 net.request[3]=1;JoustNet_Request(JNET_BARRIER,UM_BARRIER,1);
}
void JoustNet_End(void){
 /* Both applications must consume the terminal grant before either sends
  * END. An all-actual grant alone does not prove the peer has consumed it. */
 if(idle()){net.request[3]=2;JoustNet_Request(JNET_FINISH,UM_BARRIER,1);}else JoustNet_Fail();
}

#endif

#if defined(__AVR__) && !defined(JOUST_C_NET_HASH_REFERENCE)
extern void JoustNet_HashBatch(void);
#else
void JoustNet_HashBatch(void){
  /* Hash in short batches while waiting; never add a full-state hash to the
   * already busy logic/command preparation interval. */
  for(u8 n=0;n<16 && net.cursor<JOUST7800_RAM_SIZE;n++){
   net.sum1+=ram[net.cursor++];net.sum2+=net.sum1;
  }
  if(net.cursor==JOUST7800_RAM_SIZE){net.sum1+=Cpu_GetCarry();net.sum2+=net.sum1;net.cursor++;}
  if(net.cursor==JOUST7800_RAM_SIZE+1u){
   u16 since=net.serial.started;JoustNet_Request(JNET_CHECK,UM_CHECK,4);net.serial.started=since;
  }
}
#endif

#if defined(__AVR__) && !defined(JOUST_C_NET_SETUP_REFERENCE)
extern bool JoustNet_SetupReply(u8 status,u8 n,u8 *v);
#else
bool JoustNet_SetupReply(u8 status,u8 n,u8 *v){
  if(joust_network_phase==JNET_INFO){
   if(status!=UM_OK || n!=8 || v[3]<3 || (v[4]&0x60)!=0x60){net.reason=0xff;JoustNet_Fail();return false;}
   joust_network_phase=JNET_SETUP_NEXT;return true;
  }
  if(joust_network_phase==JNET_FORMAT){
   if(status!=UM_OK || n!=3){net.reason=0xff;JoustNet_Fail();return false;}
   joust_network_phase=JNET_SETUP_NEXT;return true;
  }
  if(joust_network_phase==JNET_STATUS_LOBBY || joust_network_phase==JNET_STATUS_INPUT){
   if(status!=UM_OK || n!=7 || v[3]>UM_STATUS_FAILED){JoustNet_Fail();return false;}
   net.status=(net.status&240u)|v[3];net.reason=(v[4]<<4)|(v[5]&15);
   if(JoustNet_Status()==UM_STATUS_FAILED){JoustNet_Fail();return false;}
   joust_network_phase=joust_network_phase==JNET_STATUS_LOBBY?JNET_POLL:JNET_RETRY_INPUT;
   return true;
  }
  if(joust_network_phase==JNET_NAME0 || joust_network_phase==JNET_NAME1){
   u8 seat=joust_network_phase-JNET_NAME0;
   if(status==UM_OK){
    if(n<5 || v[3]!=seat || v[4]>8 || n!=5+v[4]){JoustNet_Fail();return false;}
    u8 *name=(u8 *)JoustNet_Name(seat);memset(name,' ',8);
    memcpy(name,v+5,v[4]); /* The drawing path also rejects unsupported glyphs. */
   }else if((status || n!=3) && !(status==UM_ERROR && n==4 && v[3]==3)){JoustNet_Fail();return false;}
   /* An absent second seat has no profile yet; do not surface its expected
    * missing-name reply as a browser connection error. */
   joust_network_phase=seat==R8(PlayerCount)?JNET_NEXT:JNET_NAME_NEXT;return true;
  }
 return false;
}
#endif
void JoustNet_Pump(void){
 if(joust_network_phase==JNET_OFF || joust_network_phase==JNET_ERROR)return;
 u16 time=now();um_poll(&net.serial,time,7);
 if(net.serial.phase==UM_FAULT){JoustNet_Fail();return;}
 if(net.serial.phase>=UM_ENTRY && net.serial.phase<=UM_READY)UCSR0B=_BV(RXEN0)|_BV(TXEN0);
 if(net.serial.phase==UM_READY){
  if(joust_network_phase==JNET_CONNECT && idle())JoustNet_Request(JNET_INFO,UM_SERVICE_INFO,0);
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
  if(joust_network_phase==JNET_CHAT_READ || joust_network_phase==JNET_CHAT_NEXT){
   JoustChat_Receive(status,n,v);joust_network_phase=JNET_NEXT;continue;
  }
  if(v[2]&UM_OOB)joust_chat.stamp|=128;
  if(joust_network_phase>=JNET_SCORE_CAPS){
   if(JoustNet_ScoreReplyHead(status,n,v))continue;
   u8 phase=joust_network_phase;
   if(phase==JNET_SCORE_ROW){
    if(memcmp(SC_REQ+4,SC_META,4)){joust_network_phase=JNET_SCORE_IDLE;continue;}
    if(n>=4 && v[3]==USCORE_PENDING){joust_network_phase=JNET_SCORE_ROW_NEXT;continue;}
    if(n==6 && v[3]==USCORE_EMPTY){SC_META[4]=v[4];SC_META[6]=USCORE_EMPTY;net.score_flags&=(u8)~SC_QUERY;joust_network_phase=JNET_SCORE_IDLE;continue;}
    if(n<12 || v[3] || v[4]>8 || v[5]!=SC_META[5] || v[11]>13 || n!=12+v[11]){
     SC_META[6]=n>=4?v[3]:USCORE_ERROR;net.score_flags&=(u8)~SC_QUERY;joust_network_phase=JNET_SCORE_IDLE;continue;
    }
    u8 *row=JoustNet_Workspace()+13u*v[5];row[0]=v[6];memset(row+1,' ',8);
    memcpy(row+1,v+12,v[11]>8?8:v[11]);memcpy(row+9,v+7,4);SC_META[4]=v[4];SC_META[6]=USCORE_OK;
    if(++SC_META[5]<SC_META[4])joust_network_phase=JNET_SCORE_ROW_NEXT;
    else{net.score_flags&=(u8)~SC_QUERY;joust_network_phase=JNET_SCORE_IDLE;}
    continue;
   }
   continue;
  }
  if(joust_network_phase==JNET_INFO || joust_network_phase==JNET_FORMAT ||
     joust_network_phase==JNET_STATUS_LOBBY || joust_network_phase==JNET_STATUS_INPUT ||
     joust_network_phase==JNET_NAME0 || joust_network_phase==JNET_NAME1){
   if(!JoustNet_SetupReply(status,n,v))break;
   continue;
  }
  u8 early=JoustNet_EarlyReply(status,n,v);
  if(early){if(early==2)return;continue;}
  if(joust_network_phase==JNET_WAIT && status==UM_JOINING){
   u8 joined=JoustNet_JoinEntry(n,v,time);
   if(joined){if(joined==2)break;continue;}
  }
  if(joust_network_phase>=JNET_UPLOAD && joust_network_phase<=JNET_JOIN_COMMIT){
   if(!JoustNet_JoinReply(status,n,v))break;
   continue;
  }
  u8 action=JoustNet_RoomReply(status,n,v);
  if(!action)break;
  if(action==2)return;
 }
 if(net.serial.phase==UM_FAULT){JoustNet_Fail();return;}
 /* Do not mask video interrupts for flow bookkeeping. At most one HSYNC
  * receive can intervene in this short path; reserve its slot in advance.
  * RX releases PA7, and the assembly flow hook changes it atomically. */
 u8 used=UartUnreadCount();net.serial.ready=0;um_flow(&net.serial,used<30?30-used:0);
 /* A request above stamps started with a fresh VSYNC time. Refresh our sample
  * too: using the entry timestamp after an intervening VSYNC would underflow
  * the unsigned age and immediately reject the newly queued request. */
 time=now();
 if(joust_network_phase!=JNET_CONNECT && joust_network_phase!=JNET_WAITING && joust_network_phase!=JNET_ROOM &&
    joust_network_phase!=JNET_STATUS_LOBBY && joust_network_phase!=JNET_POLL &&
    joust_network_phase!=JNET_RUN && joust_network_phase!=JNET_STEP && joust_network_phase!=JNET_SCORE_IDLE && (u16)(time-net.serial.started)>=15000u){net.reason=254;JoustNet_Fail();return;}
 if(joust_network_phase==JNET_HASH && idle()){
  JoustNet_HashBatch();
 }
 JoustNet_ScoreRequests(time);
 if(JoustNet_NextRequest())return;
 JoustNet_SetupRequest();
 JoustNet_PollRequests();
 JoustNet_JoinRequest();
}
bool JoustNet_Inputs(u8 local,u8 *p0,u8 *p1){
 (void)local;JoustNet_Pump();
 if(joust_network_phase!=JNET_RUN || !idle())return false;
 *p0=net.serial.rx.data[3];*p1=net.serial.rx.data[4];joust_network_phase=JNET_STEP;return true;
}

#if !defined(__AVR__) || defined(JOUST_C_NET_PREVIEW_REFERENCE)
u8 JoustNet_Preview(u8 live,u8 inputs[2]){
 if(!JoustNet_Playing() || JoustPreview_Prefix(net.preview)==3 || (net.status>>4)>=8)return 0;
 net.status+=32; /* Compositions are two fields apart; saturate at eight. */
 u8 n=JoustPreview_Count(net.preview);u16 pending=net.preview&0x0fffu;
 for(u8 i=0;i<n;i++,pending>>=4)if(pending&8u)return 0;
 u8 current=JoustPreview_Pack(live);if(current&8u)return 0;
 inputs[0]=n?(net.preview&15u):current;
 inputs[1]=n>1?((net.preview>>4)&15u):current;
 return n?2:1;
}
#endif
#if !defined(__AVR__) || defined(JOUST_C_NET_STEP_REFERENCE)
static void complete_step(void){
 if(!(joust_network_frame&63)){
  net.sum1=1;net.sum2=0;net.cursor=0;joust_network_phase=JNET_HASH;net.serial.started=now();
 }else if((joust_frontend_mode&3u)==3u){
  net.request[3]=255;joust_network_phase=JNET_NAME_NEXT;
 }else joust_network_phase=JNET_NEXT;
}
#endif
#endif
