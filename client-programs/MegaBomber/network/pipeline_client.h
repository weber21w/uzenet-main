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
#ifdef MEGABOMBER_COPROC
#include "../coproc/coproc_chat.h"
#endif
#if MB_NET_DISTRIBUTED
#include "bot_ownership.h"
static u8 mb_net_bot_pad[4],mb_net_bot_mask;
static u16 mb_net_bot_rng;
static void MbNetPlanBots(void);
#define MB_NET_WIDTH 4
#ifdef MEGABOMBER_COPROC
#define MB_NET_BUILD 1
#elif defined(MB_RESIDENT_MIDI)
#define MB_NET_BUILD 32
#else
#define MB_NET_BUILD 8
#endif
#else
#define MB_NET_WIDTH 1
#define MB_NET_BUILD 5
#endif
#define MB_NET_UBRR_9600   0u
#define MB_NET_UBRR_149148 23u
#define MB_NET_UBRR_115200 30u
#define MB_NET_STATUS_COLS 26u
#define MB_NET_STATUS_ROWS 2u
#define MB_NET_STATUS_MAX  53u
#if !defined(MB_RESIDENT_PROTOTYPE) || (!defined(MB_RESIDENT_MIDI) && MAP == 0) || defined(MB_RESIDENT_FRONTEND)
#define MB_NET_HAS_STATUS_UI 1
#else
#define MB_NET_HAS_STATUS_UI 0
#endif
#ifdef MB_RESIDENT_PROTOTYPE
#include "../kernel/spiram.h"
#endif
static UnMinimal mb_net;
static u8 mb_net_request[8];
static u8 mb_net_frame;
#define mb_net_result_stream uzenet_join_mask /* no late joins in Ready-start */
static u8 mb_net_error;
#if MB_NET_HAS_STATUS_UI
static u8 mb_net_no_status;
#endif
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
#if MB_NET_HAS_STATUS_UI
static void MbNetStatusScreen(char *status);
#endif
static void MbNetRosterScreen(void);
static void MbNetLobbyScreen(u8 ready);

u8 um_write(u8 b){ return UartWriteChar(b); }
static u16 __attribute__((noinline,noclone)) MbNetNow(void){ return (u16)(MbNetTicks()*17U); }
static void MbNetFail(u8 code){
   mb_net_error=code?code:255;
   um_flow(&mb_net,0);
}
static void __attribute__((noinline)) MbNetTxIdle(void){
   /* Hold PD1 (AVR TX) idle-high before disabling USART0 so the ESP never
    * sees a low break during PA7 entry, baud switch, or overlay reload. */
   PORTD|=_BV(PD1); DDRD|=_BV(PD1); UCSR0B=0;
}
static void __attribute__((noinline)) MbNetUartCfg(u8 ubrr,u8 enable_rxtx){
   MbNetTxIdle();
   UCSR0A=_BV(U2X0);
   if(!ubrr){ UBRR0H=1; UBRR0L=116; }
   else{ UBRR0H=0; UBRR0L=ubrr; }
   UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
   uart_rx_head=uart_rx_tail=uart_tx_head=uart_tx_tail=0;
   if(enable_rxtx) UCSR0B=_BV(RXEN0)|_BV(TXEN0);
}
static void __attribute__((noinline)) MbNetStartCold(void){
   MbNetUartCfg(MB_NET_UBRR_9600,0u);
   um_start(&mb_net,MbNetNow(),13,2);
}
/* Enter binary PA7 session at 9600 (with cold-boot UM_LOW_ACK retries), switch
 * live baud via UN_SET_BAUD (0x09) to 149148 bps (max_batch=12) with automatic
 * fallback to 5-byte 115200 bps, and leave mb_net in UM_READY at game baud. */
static bool MbNetSetGameBaud(void){
#ifdef MEGABOMBER_COPROC
   if(!MbCoprocPa7Active()) return false;
   uart_rx_head=uart_rx_tail=uart_tx_head=uart_tx_tail=0;
   um_start(&mb_net,MbNetNow(),13,2);
   mb_net.phase=UM_READY;
   return true;
#else
   u8 previous_sprites=manual_sprite_processing;
   manual_sprite_processing=1;
   um_abort(&mb_net);
   MbNetStartCold();
   u16 started=MbNetTicks();
   u8 last_phase=mb_net.phase,retries=0;
   bool ok=false;
   while(mb_net.phase!=UM_READY){
      if((u16)(MbNetTicks()-started)>=600u) goto done;
      if(mb_net.phase>=UM_ENTRY) UCSR0B=_BV(RXEN0)|_BV(TXEN0);
      u16 now=MbNetNow();
      u8 used=(u8)(uart_rx_head-uart_rx_tail);
      if(used>UART_RX_BUFFER_SIZE) goto done;
      um_flow(&mb_net,(u8)(UART_RX_BUFFER_SIZE-used));
      um_poll(&mb_net,now,8);
      if(mb_net.phase==UM_FAULT){
         if(last_phase==UM_LOW_ACK && retries<5u){
            retries++;
            MbNetStartCold();
            last_phase=mb_net.phase;
            WaitVsync(1);
            continue;
         }
         goto done;
      }
      last_phase=mb_net.phase;
      while(UartUnreadCount()) (void)um_byte(&mb_net,UartReadChar());
      WaitVsync(1);
   }
   for(u8 attempt=0;attempt<2u;attempt++){
      mb_net.pending=0; mb_net.length=0;
      if(!um_set_baud_cap(&mb_net,mb_net_request,
                          attempt?115200UL:149148UL,attempt?0u:12u)) goto done;
      u16 limit=attempt?120u:45u;
      u16 begin=MbNetTicks(),sent=MbNetNow();
      u8 got=0;
      while((u16)(MbNetTicks()-begin)<limit){
         u16 now=MbNetNow();
         u8 used=(u8)(uart_rx_head-uart_rx_tail);
         if(used>UART_RX_BUFFER_SIZE) goto done;
         um_flow(&mb_net,(u8)(UART_RX_BUFFER_SIZE-used));
         um_poll(&mb_net,now,8);
         if(mb_net.phase==UM_FAULT) goto done;
         while(UartUnreadCount()){
            u8 n=um_byte(&mb_net,UartReadChar());
            if(n){ got=n; break; }
         }
         if(got) break;
         if(mb_net.pending && (u16)(now-sent)>=250u){
            if(um_retry(&mb_net)) sent=now;
         }
         WaitVsync(1);
      }
      while(mb_net.length || uart_tx_head!=uart_tx_tail || !(UCSR0A&_BV(TXC0))){
         um_poll(&mb_net,MbNetNow(),8);
         if((u16)(MbNetTicks()-begin)>=240u) goto done;
      }
      if(got==6u && mb_net.rx.data[0]==UN_SET_BAUD_REPLY){
         um_flow(&mb_net,0);
         MbNetTxIdle();
         WaitVsync(2);
         MbNetUartCfg(attempt?MB_NET_UBRR_115200:MB_NET_UBRR_149148,1u);
         ok=true;
         goto done;
      }
      if(attempt || (got && (mb_net.rx.data[0]!=UN_ERROR || mb_net.rx.data[1]!=UN_SET_BAUD))){
         goto done;
      }
   }
done:
   manual_sprite_processing=previous_sprites;
   return ok;
#endif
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
#ifdef MEGABOMBER_COPROC
   /* Wait for VBlank before pulsing PA7 low at 894,886 bps, and flush the full
    * outgoing 0x7E frame atomically so MbAdpcmService() never splits a 0x7E TX. */
   MbCoprocWaitVblankSafe();
   um_flow(&mb_net,(u8)(UART_RX_BUFFER_SIZE-used));
   do{
      um_poll(&mb_net,now,8);
   }while(mb_net.length);
   if(mb_net.phase==UM_FAULT){ MbNetFail(242); return 0; }
   for(u16 spin=0;spin<1850u;spin++){
      if(!UartUnreadCount()) continue;
      spin=0;
      do{
         u8 byte=UartReadChar();
#if MB_NET_HAS_STATUS_UI
         if(mb_net_request[2]!=UM_STATUS_TEXT && mb_net.rx.count>=22 && byte!=UN_DELIM) mb_net.rx.flags|=4;
#else
         if(mb_net.rx.count>=22 && byte!=UN_DELIM) mb_net.rx.flags|=4;
#endif
         u8 n=um_byte(&mb_net,byte);
         if(n && mb_net.rx.data[0]==UM_REPLY){
            um_flow(&mb_net,0);
            return n;
         }
      }while(UartUnreadCount());
   }
   um_flow(&mb_net,0);
#else
   um_flow(&mb_net,(u8)(UART_RX_BUFFER_SIZE-used));
   um_poll(&mb_net,now,8);
   if(mb_net.phase==UM_FAULT){ MbNetFail(242); return 0; }
   while(UartUnreadCount()){
      u8 byte=UartReadChar();
      /* Gameplay replies are at most 20 decoded bytes; reserve rx.data[22..25]
         for the rolling hash except during UM_STATUS_TEXT (up to 25 bytes). */
#if MB_NET_HAS_STATUS_UI
      if(mb_net_request[2]!=UM_STATUS_TEXT && mb_net.rx.count>=22 && byte!=UN_DELIM) mb_net.rx.flags|=4;
#else
      if(mb_net.rx.count>=22 && byte!=UN_DELIM) mb_net.rx.flags|=4;
#endif
      u8 n=um_byte(&mb_net,byte);
      if(n && mb_net.rx.data[0]==UM_REPLY){
         um_flow(&mb_net,0);
         return n;
      }
   }
#endif
   return 0;
}
#if MB_NET_HAS_STATUS_UI || defined(MEGABOMBER_COPROC)
static u8 __attribute__((noinline)) MbNetTransactionTimeout(u8 *request,u8 nargs,u16 limit){
#else
static u8 MbNetTransaction(u8 *request,u8 nargs){
   const u16 limit=7200U;
#endif
   u8 n=0,previous_sprites=manual_sprite_processing;
   manual_sprite_processing=1;
   u16 started=MbNetTicks(),retry=MbNetNow();
   if(!mb_net.pending && !um_request(&mb_net,request,nargs)){ MbNetFail(243); goto finished; }
   while(!mb_net_error){
      n=MbNetPump();
      if(n) break;
#ifdef MEGABOMBER_COPROC
      /* Only service audio inside a network wait if a new VSync elapsed while
       * waiting (lobby/stall); never collide with an in-flight same-frame reply! */
      if(GetVsyncFlag()){ ClearVsyncFlag(); MbAdpcmService(); }
#endif
      if((u16)(MbNetNow()-retry)>=250U){
         um_retry(&mb_net); retry=MbNetNow();
      }
      if((u16)(MbNetTicks()-started)>=limit){ MbNetFail(244); break; }
   }
   /* A response may race an in-flight retry. Keep its borrowed buffer valid
    * until the encoder and physical UART have finished sending that retry.
    * PA7 remains paused so its cached reply cannot overwrite this response. */
   while(!mb_net_error && (mb_net.length || uart_tx_head!=uart_tx_tail || !(UCSR0A&_BV(TXC0)))){
      um_poll(&mb_net,MbNetNow(),8);
      if((u16)(MbNetTicks()-started)>=limit) MbNetFail(244);
   }
   if(mb_net_error) goto finished;
   /* NAME_GET uses explicit WAIT: retry with a fresh tag to refresh the
    * metadata snapshot. Transport retries still retain their original tag. */
#ifdef MEGABOMBER_COPROC
   {
      u8 st=mb_net.rx.data[2];
      if(n && (st&UM_OOB)) mb_chat_rx_pending=1u;
      st&=(u8)~UM_OOB;
      if(n && st!=(u8)UM_OK &&
         !((request[2]==UM_NAME_GET || request[2]==UM_START || request[2]==UM_LOBBY ||
            request[2]==UM_CHAT_BEGIN || request[2]==UM_CHAT_READ) && n==3 && st==0)){
         MbNetFail(n>3?mb_net.rx.data[3]:245); goto finished;
      }
   }
#else
   if(n && mb_net.rx.data[2]!=(u8)UM_OK &&
      !((request[2]==UM_NAME_GET || request[2]==UM_START || request[2]==UM_LOBBY) && n==3 && mb_net.rx.data[2]==0)){
      MbNetFail(n>3?mb_net.rx.data[3]:245); goto finished;
   }
#endif
finished:
   manual_sprite_processing=previous_sprites;
   return mb_net_error?0:n;
}
#if MB_NET_HAS_STATUS_UI || defined(MEGABOMBER_COPROC)
static u8 MbNetTransaction(u8 *request,u8 nargs){
   return MbNetTransactionTimeout(request,nargs,7200U);
}
#endif
#if MB_NET_HAS_STATUS_UI
/* Query firmware-formatted UM_STATUS_TEXT v2 during connecting, lobby, or fault
 * screens (never while the rolling gameplay hash in rx.data[22..25] is live). */
static bool __attribute__((noinline)) MbNetFetchStatus(char *buf,u8 max_len,u8 flags){
   if(mb_net_no_status || UBRR0H || (UBRR0L!=MB_NET_UBRR_149148 && UBRR0L!=MB_NET_UBRR_115200) ||
      mb_net.phase!=UM_READY || mb_net.length) return false;
   u8 saved_err=mb_net_error;
   mb_net_error=0;
   mb_net.pending=0;
   u8 off=0;
   bool ok=false;
   for(u8 chunks=0;chunks<4u;chunks++){
      mb_net_request[2]=UM_STATUS_TEXT;
      mb_net_request[3]=MB_NET_STATUS_COLS;
      mb_net_request[4]=MB_NET_STATUS_ROWS;
      mb_net_request[5]=flags;
      mb_net_request[6]=off;
      u8 len=MbNetTransactionTimeout(mb_net_request,4u,24u);
      u8 *v=mb_net.rx.data;
      if(!len || len<7u || v[6]!=off){
         mb_net.pending=0; mb_net.length=0;
         if(mb_net_error && mb_net_error!=244u) mb_net_no_status=1;
         break;
      }
      u8 total=v[5]>max_len?max_len:v[5];
      u8 chunk=(u8)(len-7u);
      for(u8 i=0;i<chunk && off<total;i++){
         char c=(char)v[7u+i];
         if(c>='a' && c<='z') c=(char)(c-32);
         buf[off++]=c;
      }
      buf[off]=0;
      if(!chunk || off>=total){ ok=(buf[0]!=0); break; }
   }
   mb_net_error=saved_err;
   mb_net_request[2]=0;
   /* UM_STATUS_TEXT replies can reach 25 bytes; clear the rolling-hash tail
      so SetupMenu exchanges start with identical zeroed hash bytes on all peers. */
   memset(mb_net.rx.data+22,0,4);
   return ok;
}
#endif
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
#ifdef MEGABOMBER_COPROC
      'M','B','4','C','P','R','C','0',MB_NET_BUILD,0,0,0,
#elif defined(MEGABOMBER_ADPCM)
      'M','B','4','A','D','P','C','0',MB_NET_BUILD,0,0,0,
#else
      'M','B','4','M','I','D','I','0',MB_NET_BUILD,0,0,0,
#endif
      0,0,0,0,1,4,(0x70|MB_NET_WIDTH),2,0,0};
   u8 setup[25];
   memcpy_P(setup,config,sizeof setup);
   uzenet_active=0; mb_net_error=0; mb_net_frame=1;
#if MB_NET_HAS_STATUS_UI
   mb_net_no_status=0;
#endif
   SetUserPreVsyncCallback(MbNetTick);
   uzenet_join_mask=0;
   memset(uzenet_frame_pad,0,sizeof uzenet_frame_pad);
   if(um_session_reusable && !UBRR0H &&
      (UBRR0L==MB_NET_UBRR_149148 || UBRR0L==MB_NET_UBRR_115200)){
      MbNetUartCfg(UBRR0L,1u);
      um_reconnect(&mb_net,MbNetNow(),13,2);
   }else{
      um_session_reusable=0;
      if(!MbNetSetGameBaud()){
         MbNetFail(250); MbNetFaultScreen(); return false;
      }
   }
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
      if(n==10 || (n==14 && mb_net.rx.data[5]==2)){
         u8 *r=mb_net.rx.data;
         if(!r[3] || r[3]>15 || r[4] || (r[5]!=0 && r[5]!=2) ||
            (r[6]&~r[3]) || !r[9] || (r[9]&(r[9]-1)) || !(r[9]&r[3])){
            MbNetFail(246);MbNetFaultScreen();return false;
         }
         uzenet_network_mask=r[3];uzenet_local_mask=r[9];epoch=r[7]|((u16)r[8]<<8);
         if(r[5]==2)break;
         MbNetLobbyScreen(r[6]);
#if MB_NET_HAS_STATUS_UI
         {
            char status[MB_NET_STATUS_MAX+1];
            if(MbNetFetchStatus(status,MB_NET_STATUS_MAX,(u8)(UM_TXT_WAIT_PLAYER|UM_TXT_PREFER_NAME)))
               MbNetStatusScreen(status);
         }
#endif
         MbReadControllers();u8 down=!!(MbReadJoypad(0)&BTN_START);
         if(down && !pressed)action=2;
         pressed=down;
      }else if(n==3){
#if MB_NET_HAS_STATUS_UI
         char status[MB_NET_STATUS_MAX+1];
         if(MbNetFetchStatus(status,MB_NET_STATUS_MAX,(u8)(UM_TXT_WAIT_PLAYER|UM_TXT_PREFER_NAME)))
            MbNetStatusScreen(status);
#endif
      }else{MbNetFail(246);MbNetFaultScreen();return false;}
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
#ifdef MEGABOMBER_COPROC
   {
      u8 seat=0,lm=uzenet_local_mask;
      while(lm>1u){ lm>>=1; seat++; }
      MbCoprocVoiceOpen(seat);
      MbChatSetLocalSeat(seat);
      for(u8 s=0;s<4u;s++){
         if(!(uzenet_network_mask&(1u<<s))) continue;
         u8 req[7]={0,0,UM_NAME_GET,s,0,16,0};
         u8 n=MbNetTransactionTimeout(req,3u,30u);
         u8 *v=mb_net.rx.data;
         if(n>=6u && (v[2]&UM_OK) && v[3]==s && v[5]==0u){
            u8 cnt=(u8)(n-6u);
            if(cnt>v[4]) cnt=v[4];
            MbChatSetSeatName(s,(const char *)(v+6),cnt);
         }else{
            MbChatSetSeatName(s,"",0u);
         }
         mb_net_error=0;
      }
   }
#endif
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
   /* The ESP session survives overlay replacement. Preserve the next
      transaction tag and active UBRR, never pointers into the old overlay. */
   um_flow(&mb_net,0);
   MbNetTxIdle();
#ifdef MEGABOMBER_ADPCM
   MbAdpcmSuspendForSpi();
#endif
#ifndef MEGABOMBER_ADPCM
   StopSong(); /* no music ISR may borrow SPI while preserving the tag */
#endif
   SpiRamWriteU8(1,0xd020,mb_net.tag);
   SpiRamWriteU8(1,0xd021,UBRR0L);
#ifdef MEGABOMBER_COPROC
   MbCoprocSaveState();
#endif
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
   MbNetTxIdle();
#ifdef MEGABOMBER_ADPCM
   MbAdpcmSuspendForSpi();
#endif
   u8 saved_tag=SpiRamReadU8(1,0xd020);
   u8 saved_ubrr=SpiRamReadU8(1,0xd021);
#ifdef MEGABOMBER_ADPCM
   MbAdpcmResumeAfterSpi();
#endif
#ifdef MEGABOMBER_COPROC
   UBRR0H=0; UBRR0L=(saved_ubrr==MB_CP_UBRR_1790K || saved_ubrr==MB_CP_UBRR_895K ||
                     saved_ubrr==MB_CP_UBRR_149148 || saved_ubrr==MB_CP_UBRR_115200)
                    ?saved_ubrr:MB_CP_UBRR_895K;
#else
   UBRR0H=0; UBRR0L=(saved_ubrr==MB_NET_UBRR_149148)?MB_NET_UBRR_149148:MB_NET_UBRR_115200;
#endif
   uart_rx_tail=uart_rx_head;
   um_start(&mb_net,0,13,2);
   mb_net.phase=UM_READY;
   mb_net.tag=saved_tag;
   mb_net_frame=1;
   SetUserPreVsyncCallback(MbNetTick);
   UCSR0B=_BV(RXEN0)|_BV(TXEN0);
   mb_net_request[2]=UM_POLL;
   if(MbNetTransaction(mb_net_request,0)!=10) return false;
   u8 *r=mb_net.rx.data;
   if(r[3]!=uzenet_local_mask || !r[4] || (r[3] && !(r[4]&r[3])) || r[4]>15 || r[5]!=MB_NET_WIDTH) return false;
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
static void __attribute__((noinline)) MbNetBuildExchange(u8 pad){
   mb_net_request[2]=UM_EXCHANGE;
#if MB_NET_DISTRIBUTED
   for(u8 s=0,local=uzenet_local_mask,owned=mb_net_bot_mask;s<4;s++,local>>=1,owned>>=1){
      u8 value=0;
      if(local&1U) value=pad;
      else if(!guistate && !mb_net_result_stream && (owned&1U)) value=mb_net_bot_pad[s];
      mb_net_request[3+s]=value;
   }
   u8 sender=0,local_mask=uzenet_local_mask;
   if(local_mask){
      while(!(local_mask&1U)){local_mask>>=1;++sender;}
      u8 hash_slot=MbNetHashColumn(sender);
      if(hash_slot<4) mb_net_request[3+hash_slot]=mb_net.rx.data[22+(mb_net_frame&3)];
   }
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
#ifdef MEGABOMBER_COPROC
/* Non-blocking UzeNet v4 OOB room chat pump (1 step/frame between lockstep exchanges).
 * Never clobbers rx.data[22..25] (rolling state hash) or aborts gameplay on timeout. */
static void __attribute__((noinline)) MbNetChatStep(void){
   if(!uzenet_active || mb_net.pending || mb_net_error || mb_net.phase!=UM_READY) return;
   u8 *req=mb_net_request;
   u8 *v=mb_net.rx.data;
   u8 argn=0u, next_st=0u, next_off=0u, is_rx=mb_chat_rx_pending;
   if(is_rx){
      req[2]=(is_rx==2u)?UM_CHAT_NEXT:UM_CHAT_READ;
   }else{
      u8 st=mb_chat_tx_state;
      if(!st) return;
      u8 dest=(u8)(uzenet_network_mask & (u8)~uzenet_local_mask);
      if(!dest){ mb_chat_tx_state=0u; return; }
      u8 tot=mb_chat_tx_len;
      next_st=2u;
      if(st==1u){
         req[2]=UM_CHAT_BEGIN; req[3]=dest; req[4]=MB_CHAT_CHANNEL; req[5]=tot;
         argn=3u;
      }else{
         u8 off=mb_chat_tx_off;
         argn=(u8)(tot-off);
         if(argn>16u) argn=16u;
         req[2]=UM_CHAT_WRITE;
         MbCoprocSpiXfer((u16)(MB_CHAT_SPI_TXBUF+off),req+3,argn,2u);
         next_off=(u8)(off+argn);
         if(next_off>=tot) next_st=0u;
      }
   }
   u8 n=MbNetTransactionTimeout(req,argn,15u);
   if(is_rx){
      if(n>=8u && (v[2]&UM_OK)){
         if(v[5]==MB_CHAT_CHANNEL) MbChatRxChunk(v[3],v[6],v[7],v+8,(u8)(n-8u));
         mb_chat_rx_pending=2u;
      }else if(n==3u && (!(v[2]&UM_OK) || !(v[2]&UM_OOB))){
         mb_chat_rx_pending=0u;
      }
   }else if(n>=3u && (v[2]&UM_OK)){
      mb_chat_tx_state=next_st;
      mb_chat_tx_off=next_off;
   }
   mb_net.pending=0; mb_net.length=0; mb_net_error=0;
}
#endif
static u16 MbNetMenuPad(void){
   u8 mask=uzenet_network_mask,host=0;
   while(!(mask&1U)){ mask>>=1; ++host; }
   /* GUI code may overwrite padstate. Edges belong to the shared timeline. */
   oldpadstate[0]=UzeNetUnpackPad(uzenet_frame_pad[host]);
   MbReadControllers();
   if(!MbNetExchange(MbReadPackedPad(0))){ MbNetFaultScreen(); return 0; }
#ifdef MEGABOMBER_COPROC
   MbNetChatStep();
#endif
   return UzeNetUnpackPad(uzenet_frame_pad[host]);
}
static u8 __attribute__((noinline)) MbNetSampleFrame(void){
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
#ifdef MEGABOMBER_COPROC
   /* Keep PA7 HIGH while transmitting during active video so 1.79 Mbaud 0x7E
    * replies stay buffered in the ESP until VBlank MbNetPump() pulls PA7 low. */
   um_flow(&mb_net,0);
   while(mb_net.length){
      um_poll(&mb_net,MbNetNow(),8);
   }
#else
   while(mb_net.length){
      um_flow(&mb_net,UART_RX_BUFFER_SIZE-UartUnreadCount());
      um_poll(&mb_net,MbNetNow(),8);
   }
   um_flow(&mb_net,UART_RX_BUFFER_SIZE-UartUnreadCount());
#endif
}
bool UzeNetFrameStep(void){
   u8 pad=mb_net.pending?0:MbNetSampleFrame();
   if(mb_net_error || !MbNetExchange(pad)) return false;
#ifdef MEGABOMBER_COPROC
   MbNetChatStep();
#endif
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
#ifdef MEGABOMBER_COPROC
   MbNetChatStep();
#endif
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
   manual_sprite_processing=1;
#ifdef MEGABOMBER_COPROC
   MbCoprocVoiceClose();
#endif
   u8 ok=UM_CANCEL_WAIT(&mb_net,(u8)(UART_RX_BUFFER_SIZE-UartUnreadCount()),(UartUnreadCount()?(int16_t)UartReadChar():-1),cancel_ms,do{WaitVsync(1);cancel_ms+=17u;}while(0));
#ifdef MEGABOMBER_COPROC
   um_flow(&mb_net,0);
   uzenet_active=0; uzenet_join_mask=0;
   manual_sprite_processing=0;
   (void)ok;
   return;
#else
   MbNetTxIdle();
   uzenet_active=0; uzenet_join_mask=0;
   manual_sprite_processing=0;
   if(ok) return;
   /* Reset ESP so a later join performs a fresh PA7 handshake. */
   PORTD&=~_BV(PD3); DDRD|=_BV(PD3); WaitVsync(2); DDRD&=~_BV(PD3);
#endif
}
