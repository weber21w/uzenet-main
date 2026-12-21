/* UART v4 Ready-start: one physical controller per console, CPU fill and
 * host-driven shared menus. Resident builds preserve the live ESP session
 * across all map overlays. No rollback, late join or CPU replacement.
 * Blocking transactions leave interrupts and the UART mixer running.
 */
#if MAP != 0 && !defined(MB_RESIDENT_PROTOTYPE)
#error MB_NET_TEST currently supports MAP0 only
#endif
#if !MB_NET_DISTRIBUTED
#error pipeline requires four-byte distributed input records
#endif
#include "v4/un_minimal.h"
#include "v4/un_cancel.h"
#if MB_NET_DISTRIBUTED
#include "bot_ownership.h"
static u8 mb_net_bot_pad[4],mb_net_bot_mask;
static u16 mb_net_bot_rng;
static void MbNetPlanBots(void);
#define MB_NET_WIDTH 4
#ifdef MB_RESIDENT_MIDI
#define MB_NET_BUILD 31
#else
#define MB_NET_BUILD 7
#endif
#else
#define MB_NET_WIDTH 1
#define MB_NET_BUILD 4
#endif
#ifdef MB_RESIDENT_PROTOTYPE
#include "../kernel/spiram.h"
#endif
static UnMinimal mb_net;
static u8 mb_net_request[8];
static u8 mb_net_frame;
#define mb_net_result_stream uzenet_join_mask /* no late joins in Ready-start */
static u8 mb_net_error;
static volatile u16 mb_net_ticks;
static void MbNetTick(void){ ++mb_net_ticks; }
static u16 MbNetTicks(void){
   u16 a,b;
   do{ a=mb_net_ticks; b=mb_net_ticks; }while(a!=b);
   return a;
}
static u32 MbNetStateHash(void);
static void MbNetFaultScreen(void) __attribute__((noreturn));
static void MbNetConnectScreen(void);
static void MbNetRosterScreen(void);
static void MbNetLobbyScreen(u8 ready);

u8 um_write(u8 b){ return UartWriteChar(b); }
static u16 __attribute__((noinline,noclone)) MbNetNow(void){ return (u16)(MbNetTicks()*17U); }
static void MbNetFail(u8 code){
   mb_net_error=code?code:255;
   um_flow(&mb_net,0);
}
/* Stock Uzenet boots at 9600 in saved TLS passthrough. Escape only during
 * startup, temporarily change UART_CUR, then resume that same connection.
 * ESP-AT acknowledges UART_CUR at the OLD rate and drains TX before switching
 * (upstream esp-at/main/interface/uart/at_uart_task.c). Never write UART_DEF. */
static void MbNetAtSend(const char *p){
   u8 b;
   while((b=pgm_read_byte(p++))){
      while(!UartWriteChar(b)) WaitVsync(1);
   }
   while(uart_tx_head!=uart_tx_tail) WaitVsync(1);
   /* Ring empty can precede the last stop bit by two hardware bytes. */
   WaitVsync(2);
}
static bool MbNetAt(const char *cmd,const char *reply){
   while(UartUnreadCount()) (void)UartReadChar();
   MbNetAtSend(cmd);
   u8 pos=0;
   for(u8 ticks=0;ticks<120;ticks++){
      while(UartUnreadCount()){
         u8 b=UartReadChar();
         if(b==pgm_read_byte(reply+pos)) pos++;
         else pos=(b==pgm_read_byte(reply));
         if(!pgm_read_byte(reply+pos)) return true;
      }
      WaitVsync(1);
   }
   return false;
}
static bool MbNetSetGameBaud(void){
   um_abort(&mb_net); /* Release GPIO0 before touching stock AT mode. */
   UartInit();        /* U2X=1, UBRR=372: nominal 9600, 8N1. */
   WaitVsync(90);     /* Transparent-mode escape guard, no UART writes. */
   MbNetAtSend(PSTR("+++"));
   WaitVsync(90);
   MbNetAtSend(PSTR("\r\n")); /* Also tolerate already being in command mode. */
   if(!MbNetAt(PSTR("AT\r\n"),PSTR("\r\nOK\r\n"))) return false;
   if(!MbNetAt(PSTR("AT+UART_CUR=115200,8,1,0,0\r\n"),PSTR("\r\nOK\r\n"))) return false;
   UCSR0B=0;
   UBRR0H=0; UBRR0L=30; /* SFA2 game rate; preserve U2X and 8N1. */
   uart_rx_tail=uart_rx_head;
   UCSR0B=_BV(RXEN0)|_BV(TXEN0);
   WaitVsync(2);
   if(!MbNetAt(PSTR("AT\r\n"),PSTR("\r\nOK\r\n"))) return false;
   /* Preserve CIPMODE, the saved endpoint, TLS credentials and connection. */
   return MbNetAt(PSTR("AT+CIPSEND\r\n"),PSTR(">"));
}
/* Return one validated reply, preserving rx.data until the caller reads it.
 * A retry retains the exact tag and pad sample. Never resample on WAIT.
 * The 64-byte ring holds two worst-case escaped START replies (48 bytes),
 * including a response racing a retry while scanout owns the CPU. This
 * adapter deliberately requests no large/unsolicited service messages.
 */
static u8 MbNetPump(void){
   u16 now=MbNetNow();
   u8 used=(u8)(uart_rx_head-uart_rx_tail);
   if(used>UART_RX_BUFFER_SIZE){ MbNetFail(241); return 0; }
   um_flow(&mb_net,(u8)(UART_RX_BUFFER_SIZE-used));
   um_poll(&mb_net,now,8);
   if(mb_net.phase==UM_FAULT){ MbNetFail(242); return 0; }
   while(UartUnreadCount()){
      u8 byte=UartReadChar();
      /* The adapter's longest reply is 20 decoded bytes. Reserve the unused
         RX tail for the rolling hash, including when a corrupt frame is long. */
      if(mb_net.rx.count>=22 && byte!=UN_DELIM) mb_net.rx.flags|=4;
      u8 n=um_byte(&mb_net,byte);
      if(n && mb_net.rx.data[0]==UM_REPLY){
         um_flow(&mb_net,0);
         return n;
      }
   }
   return 0;
}
static u8 MbNetTransaction(u8 *request,u8 nargs){
   u8 n=0,previous_sprites=manual_sprite_processing;
   manual_sprite_processing=1;
   u16 started=MbNetTicks(),retry=MbNetNow();
   if(!mb_net.pending && !um_request(&mb_net,request,nargs)){ MbNetFail(243); goto finished; }
   while(!mb_net_error){
      n=MbNetPump();
      if(n) break;
      if((u16)(MbNetNow()-retry)>=250U){
         um_retry(&mb_net); retry=MbNetNow();
      }
      if((u16)(MbNetTicks()-started)>=7200U){ MbNetFail(244); break; }
   }
   /* A response may race an in-flight retry. Keep its borrowed buffer valid
    * until the encoder and physical UART have finished sending that retry.
    * PA7 remains paused so its cached reply cannot overwrite this response. */
   while(!mb_net_error && (mb_net.length || uart_tx_head!=uart_tx_tail || !(UCSR0A&_BV(TXC0)))){
      um_poll(&mb_net,MbNetNow(),8);
      if((u16)(MbNetTicks()-started)>=7200U) MbNetFail(244);
   }
   if(mb_net_error) goto finished;
   /* NAME_GET uses explicit WAIT: retry with a fresh tag to refresh the
    * metadata snapshot. Transport retries still retain their original tag. */
   if(n && mb_net.rx.data[2]!=(u8)UM_OK &&
      !((request[2]==UM_NAME_GET || request[2]==UM_START || request[2]==UM_LOBBY) && n==3 && mb_net.rx.data[2]==0)){
      MbNetFail(n>3?mb_net.rx.data[3]:245); return 0;
   }
finished:
   manual_sprite_processing=previous_sprites;
   return mb_net_error?0:n;
}
static bool MbNetFence(u8 label){
   mb_net_request[2]=UM_BARRIER; mb_net_request[3]=label;
   if(MbNetTransaction(mb_net_request,1)!=3){
      if(!mb_net_error) MbNetFail(249);
      MbNetFaultScreen(); return false;
   }
   return true;
}
bool UzeNetConnect(u8 local_count){
   (void)local_count;
   MbNetConnectScreen();
   /* START buffer only lives during matchmaking, saving 17 static bytes.
    * Distinct compatibility token for each audio edition: EX consumes PRNG
    * for audio variations. Cross-edition determinism is a later task. */
   static const u8 config[25] PROGMEM={0,0,UM_START,
#ifdef MEGABOMBER_ADPCM
      'M','B','4','A','D','P','C','0',MB_NET_BUILD,0,0,0,
#else
      'M','B','4','M','I','D','I','0',MB_NET_BUILD,0,0,0,
#endif
      0,0,0,0,1,4,(0x70|MB_NET_WIDTH),2,0,0};
   u8 setup[25];
   memcpy_P(setup,config,sizeof setup);
   uzenet_active=0; mb_net_error=0; mb_net_frame=1;
   SetUserPreVsyncCallback(MbNetTick);
   uzenet_join_mask=0;
   memset(uzenet_frame_pad,0,sizeof uzenet_frame_pad);
   if(!um_session_reusable && !MbNetSetGameBaud()){
      MbNetFail(250); MbNetFaultScreen(); return false;
   }
   UCSR0B=0;
   um_reconnect(&mb_net,MbNetNow(),13,2);
   if(mb_net.phase==UM_READY)UCSR0B=_BV(RXEN0)|_BV(TXEN0);
   while(mb_net.phase!=UM_READY && !mb_net_error){
      if(mb_net.phase>=UM_ENTRY) UCSR0B=_BV(RXEN0)|_BV(TXEN0);
      MbNetPump();
   }
   if(mb_net_error){ MbNetFaultScreen(); return false; }
   if(MbNetTransaction(setup,21)!=3){
      if(!mb_net_error) MbNetFail(246);
      MbNetFaultScreen(); return false;
   }
   u16 epoch=0;u8 action=0,pressed=0;
   for(;;){
      mb_net_request[2]=UM_LOBBY;mb_net_request[3]=action;
      mb_net_request[4]=(u8)epoch;mb_net_request[5]=(u8)(epoch>>8);
      u8 n=MbNetTransaction(mb_net_request,3);action=0;
      if(!n){MbNetFaultScreen();return false;}
      if(n==10){
         u8 *r=mb_net.rx.data;
         if(!r[3] || r[3]>15 || r[4] || (r[5]!=0 && r[5]!=2) ||
            (r[6]&~r[3]) || !r[9] || (r[9]&(r[9]-1)) || !(r[9]&r[3])){
            MbNetFail(246);MbNetFaultScreen();return false;
         }
         uzenet_network_mask=r[3];uzenet_local_mask=r[9];epoch=r[7]|((u16)r[8]<<8);
         if(r[5]==2)break;
         MbNetLobbyScreen(r[6]);
         MbReadControllers();u8 down=!!(MbReadJoypad(0)&BTN_START);
         if(down && !pressed)action=2;
         pressed=down;
      }else if(n!=3){MbNetFail(246);MbNetFaultScreen();return false;}
      WaitVsync(10);
   }
   mb_net_request[2]=UM_POLL;
   if(MbNetTransaction(mb_net_request,0)!=10){
      if(!mb_net_error)MbNetFail(246);
      MbNetFaultScreen();return false;
   }
   u8 *r=mb_net.rx.data;
   if(r[3]!=uzenet_local_mask || r[4]!=uzenet_network_mask || r[5]!=MB_NET_WIDTH){ MbNetFail(246); MbNetFaultScreen(); return false; }
   uzenet_seed=r[6]^r[7]^r[8]^r[9];
   if(!uzenet_seed) uzenet_seed=1;
   playerslots=UzeNetSlotsFromMask(uzenet_network_mask);
   uzenet_active=1;
   return true;
}
/* Every console presents the same setup UI, driven only by the first human's
 * shared pad. This reuses the existing input lane and requires no server or
 * firmware settings extension. Remote physical pads cannot edit host rules. */
static inline bool UzeNetSetupHost(void){ return true; }
bool UzeNetWaitPending(u8 *map){ if(map) *map=0; return true; }
bool UzeNetReady(u8 map,u8 *out_map){
#ifdef MB_RESIDENT_PROTOTYPE
   *out_map=map;
#else
   (void)map;
   *out_map=0;
#endif
   return MbNetFence(1);
}
void UzeNetHandoff(void){
#ifdef MB_RESIDENT_PROTOTYPE
   /* The ESP session survives overlay replacement. Preserve only the next
      transaction tag, never pointers into the old overlay's .data/.bss. */
   um_flow(&mb_net,0);
#ifdef MEGABOMBER_ADPCM
   MbAdpcmSuspendForSpi();
#endif
#ifndef MEGABOMBER_ADPCM
   StopSong(); /* no music ISR may borrow SPI while preserving the tag */
#endif
   SpiRamWriteU8(1,0xd020,mb_net.tag);
#ifdef MEGABOMBER_ADPCM
   MbAdpcmResumeAfterSpi();
#endif
   SetUserPreVsyncCallback(0); /* old overlay code is about to disappear */
#else
   MbNetFail(247);
#endif
}
bool UzeNetResume(void){
#ifdef MB_RESIDENT_PROTOTYPE
   UCSR0B=0; UBRR0H=0; UBRR0L=30;
   uart_rx_tail=uart_rx_head;
   um_start(&mb_net,0,13,2);
   mb_net.phase=UM_READY;
#ifdef MEGABOMBER_ADPCM
   MbAdpcmSuspendForSpi();
#endif
   mb_net.tag=SpiRamReadU8(1,0xd020);
#ifdef MEGABOMBER_ADPCM
   MbAdpcmResumeAfterSpi();
#endif
   mb_net_frame=1;
   SetUserPreVsyncCallback(MbNetTick);
   UCSR0B=_BV(RXEN0)|_BV(TXEN0);
   mb_net_request[2]=UM_POLL;
   if(MbNetTransaction(mb_net_request,0)!=10) return false;
   u8 *r=mb_net.rx.data;
   if(r[3]!=uzenet_local_mask || !(r[4]&r[3]) || r[4]>15 || r[5]!=MB_NET_WIDTH) return false;
   uzenet_network_mask=r[4];
   return true;
#else
   return false;
#endif
}
bool UzeNetGameLoaded(void){ return !mb_net_error; }
static bool MbNetExchange(u8 pad);
static void MbNetLoaded(void){
#if MB_NET_DISTRIBUTED
   mb_net_bot_mask=0;
   /* Ready-start always has four active logical slots: humans plus CPU fill. */
   for(u8 s=0;s<4;s++)
      if(!(uzenet_network_mask&(1U<<s)) && (uzenet_local_mask&(1U<<MbNetSlotOwner(uzenet_network_mask,s))))
         mb_net_bot_mask|=1U<<s;
   memset(mb_net_bot_pad,0,sizeof mb_net_bot_pad);
   mb_net_bot_rng=prng ^ ((u16)uzenet_local_mask<<8);
#endif
   if(!MbNetFence(2)){ MbNetFaultScreen(); return; }
   {
      /* Two-frame input delay also applies to every menu phase. Consume the queued
         START samples before the next round can interpret one as PAUSE. */
      mb_net_result_stream=2;
      if(!MbNetExchange(0) || !MbNetExchange(0)){ MbNetFaultScreen(); return; }
      mb_net_result_stream=0;
   }
   memset(padstate,0,sizeof padstate); memset(oldpadstate,0,sizeof oldpadstate);
   memset(uzenet_frame_pad,0,sizeof uzenet_frame_pad);
   const u32 initial_hash=2166136261UL;
   memcpy(mb_net.rx.data+22,&initial_hash,4);
}
/* Each occupied sender owns at most two logical slots when peers exist.
 * Its first unowned column carries a rotating byte of the shared rolling hash.
 * Compare echoed local and remote bytes, so the input delay needs no hash FIFO. */
static u8 MbNetHashColumn(u8 sender){
   for(u8 slot=0;slot<4;slot++)
      if(MbNetSlotOwner(uzenet_network_mask,slot)!=sender) return slot;
   return 4;
}
static inline __attribute__((always_inline)) void MbNetBuildExchange(u8 pad){
   mb_net_request[2]=UM_EXCHANGE;
#if MB_NET_DISTRIBUTED
   for(u8 s=0,local=uzenet_local_mask,owned=mb_net_bot_mask;s<4;s++,local>>=1,owned>>=1){
      u8 value=0;
      if(local&1U) value=pad;
      else if(!guistate && !mb_net_result_stream && (owned&1U)) value=mb_net_bot_pad[s];
      mb_net_request[3+s]=value;
   }
   u8 sender=0,local_mask=uzenet_local_mask;
   while(!(local_mask&1U)){local_mask>>=1;++sender;}
   u8 hash_slot=MbNetHashColumn(sender);
   if(hash_slot<4) mb_net_request[3+hash_slot]=mb_net.rx.data[22+(mb_net_frame&3)];
#else
   mb_net_request[3]=pad;
#endif
}
static bool MbNetExchange(u8 pad){
   if(!mb_net.pending) MbNetBuildExchange(pad);
   if(MbNetTransaction(mb_net_request,MB_NET_WIDTH)!=(3+4*MB_NET_WIDTH)){ if(!mb_net_error) MbNetFail(248); return false; }
   u8 reference=0,seen=0;
   for(u8 sender=0,mask=uzenet_network_mask;sender<4;sender++,mask>>=1){
      if(!(mask&1U)) continue;
      u8 column=MbNetHashColumn(sender);
      if(column==4) continue;
      u8 check=mb_net.rx.data[3+sender*4+column];
      if(seen && check!=reference){ MbNetFail(6); return false; }
      reference=check;seen=1;
   }
   for(u8 s=0;s<4;s++){
#if MB_NET_DISTRIBUTED
      u8 owner=MbNetSlotOwner(uzenet_network_mask,s);
      uzenet_frame_pad[s]=mb_net.rx.data[3+owner*4+s];
#else
      uzenet_frame_pad[s]=mb_net.rx.data[3+s];
#endif
   }
   ++mb_net_frame;
   return true;
}
static u16 MbNetMenuPad(void){
   u8 mask=uzenet_network_mask,host=0;
   while(!(mask&1U)){ mask>>=1; ++host; }
   /* GUI code may overwrite padstate. Edges belong to the shared timeline. */
   oldpadstate[0]=UzeNetUnpackPad(uzenet_frame_pad[host]);
   MbReadControllers();
   if(!MbNetExchange(MbReadPackedPad(0))){ MbNetFaultScreen(); return 0; }
   return UzeNetUnpackPad(uzenet_frame_pad[host]);
}
static inline __attribute__((always_inline)) u8 MbNetSampleFrame(void){
   if(mb_net_error){ MbNetFaultScreen(); return false; }
#if MB_NET_DISTRIBUTED
   MbNetPlanBots();
   MB_NET_STAGE(3);
#endif
   MbReadControllers();
   return MbReadPackedPad(0);
}
static void MbNetSendAsync(u8 nargs){
   if(!um_request(&mb_net,mb_net_request,nargs)){ MbNetFail(243); return; }
   while(mb_net.length){
      um_flow(&mb_net,UART_RX_BUFFER_SIZE-UartUnreadCount());
      um_poll(&mb_net,MbNetNow(),8);
   }
   um_flow(&mb_net,UART_RX_BUFFER_SIZE-UartUnreadCount());
}
bool UzeNetFrameStep(void){
   u8 pad=mb_net.pending?0:MbNetSampleFrame();
   if(mb_net_error || !MbNetExchange(pad)) return false;
   return !mb_net_error;
}
static __attribute__((noinline,noclone)) void MbNetQueueFrame(void){
   if(!uzenet_active || guistate || !gamestate || (gamestate&STARTMATCH)) return;
   u32 hash=MbNetStateHash();
   memcpy(mb_net.rx.data+22,&hash,4);
   u8 pad=MbNetSampleFrame();
   if(mb_net_error) return;
   MbNetBuildExchange(pad);
   MbNetSendAsync(MB_NET_WIDTH);
}
/* Results use the same shared input timeline, without gameplay state hashes:
 * GUI FillPad() is deliberately local and must never enter a simulation hash.
 * Any peer's START is delivered to everybody before leaving this phase. */
void UzeNetResultBegin(void){ mb_net_result_stream=1; (void)MbNetFence(4); }
bool UzeNetResultInput(void){
   MbReadControllers();
   if(!MbNetExchange(MbReadPackedPad(0))) { MbNetFaultScreen(); return false; }
   u8 pressed=0;
   u8 mask=uzenet_network_mask;
   for(u8 i=0;i<4;i++,mask>>=1) if(mask&1U) pressed|=uzenet_frame_pad[i];
   return (pressed&8U)!=0;
}
void UzeNetResultDismiss(void){ (void)MbNetFence(5); }
bool UzeNetGetPlayerName(u8 slot,char *dst,u8 width){
   if(!width || slot>=4) return false;
   if(width>13) width=13;
   dst[0]=0;
   u16 started=MbNetTicks();
   do{
      mb_net_request[2]=UM_NAME_GET;
      mb_net_request[3]=slot; mb_net_request[4]=0; mb_net_request[5]=width;
      u8 n=MbNetTransaction(mb_net_request,3);
      if(!n) return false;
      if(n==3){ if(!uzenet_active)return false; WaitVsync(1); continue; }
      u8 *r=mb_net.rx.data;
      if(n<6 || r[3]!=slot || r[4]>24 || r[5]!=0) return false;
      u8 count=r[4]<width?r[4]:width;
      if(n!=(u8)(6+count)) return false;
      for(u8 i=0;i<count;i++){
         u8 c=r[6+i];
         if(c>='a' && c<='z') c-='a'-'A';
         dst[i]=((c>='A' && c<='Z') || (c>='0' && c<='9'))?c:' ';
      }
      while(count && dst[count-1]==' ') count--;
      dst[count]=0;
      return count!=0;
   }while((u16)(MbNetTicks()-started)<120U);
   return false;
}
bool UzeNetMatchDoneWait(void){ return MbNetFence(3); }
void UzeNetMatchDone(void){ (void)UzeNetMatchDoneWait(); }
void UzeNetLeave(void){
   u16 cancel_ms=0;
   if(UM_CANCEL_WAIT(&mb_net,(u8)(UART_RX_BUFFER_SIZE-UartUnreadCount()),UartReadChar(),cancel_ms,do{WaitVsync(1);cancel_ms+=17u;}while(0))){UCSR0B=0;uzenet_active=0;uzenet_join_mask=0;return;}
   um_abort(&mb_net); UCSR0B=0;
   uzenet_active=0; uzenet_join_mask=0;
   /* Reset ESP so a later join performs a fresh PA7 handshake. */
   PORTD&=~_BV(PD3); DDRD|=_BV(PD3); WaitVsync(2); DDRD&=~_BV(PD3);
}
