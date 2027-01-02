#ifndef MEGABOMBER_UZENET_H
#define MEGABOMBER_UZENET_H

/* Pass 225 tiny-client contract:
 * - ESP owns saved Wi-Fi/TLS and certificate login. One certificate identifies
 *   one physical Uzebox; several certificates may belong to the same account.
 * - Room automatically advertises only !M + network_mask + local_mask.
 * - SET_LOCAL_COUNT is optional before ROM identification; default is one.
 * - MegaBomber uses one byte per player and four fixed slots in both directions.
 * - STATE is a fixed snapshot; optional INFO/!I is never requested by MB.
 * - No RSVP id, singular seat number, GAME_GO wait, or gameplay FIFO exists on AVR. */
#define UN_ROM0 'M'
#define UN_ROM1 'E'
#define UN_ROM2 'G'
#define UN_ROM3 'A'
#define UN_ROM4 'B'
#define UN_ROM5 'M'
#define UN_ROM6 'B'
#define UN_ROM7 'R'

#define UN_CMD_ROM_IDENTIFY      0x20
#define UN_CMD_PLAYER_NAME       0x22
#define UN_CMD_SET_AUTO_FILTER   0x26
#define UN_CMD_MATCH_READY_EX    0x28
#define UN_CMD_SET_INPUT_FORMAT  0x29
#define UN_CMD_GAME_HANDOFF      0x2a
#define UN_CMD_STATE_ACK         0x2b
#define UN_CMD_SET_LOCAL_COUNT   0x2c
#define UN_CMD_LEAVE_ROOM        0x32
#define UN_CMD_CHECK_RSVP        0x35
#define UN_CMD_PAD_DATA          0x3e
#define UN_CMD_GAME_LOADED       0x3f
#define UN_EVT_STATE             0x43
#define UN_EVT_FRAME_DATA        0x45
#define UN_CMD_SYNC              0x46
#define UN_EVT_ROOM_LEFT         0x80

#define UN_FRAME_FIXED_SLOTS     0
#define UN_SYNC_ALLOW_JOIN       0x01
/* net wanted + min 1 + max 4 + TCP gameplay + create public if missing.
   A lone human starts immediately with three deterministic replaceable bots. */
#define UN_PROBE_MEGABOMBER      0xb9

u8 uzenet_active;
u8 uzenet_seed;
u8 uzenet_network_mask;
u8 uzenet_local_mask;     /* seats physically controlled by this Uzebox */
u8 uzenet_epoch;
u8 uzenet_frame_pad[4];
u8 uzenet_join_mask;      /* seats added at the most recent sync barrier */

/* Expand network seats 0..3 into playerslots' two-bit fields.  This helper is
   transport-independent: keep it available even when UART/UzeNet is compiled
   out (the MIDI backend still contains shared setup code that references it). */
static inline u8 UzeNetSlotsFromMask(u8 m){
   m&=0x0fU;
   m=(u8)((m|(m<<2))&0x33U);
   m=(u8)((m|(m<<1))&0x55U);
   return (u8)(0x55U&~m);
}

/* Pad packing is likewise just a bit permutation and is useful to shared input
   code regardless of whether the UART transport itself is present. */
static inline u8 UzeNetPackPad(u16 p){
   return (u8)(((u8)p & 0xf9U) | ((u8)(p>>7) & 0x06U));
}
static inline u16 UzeNetUnpackPad(u8 p){
   return (u16)((u16)(p & 0xf9U) | ((u16)(p & 0x06U)<<7));
}

#if MB_NET_TEST
#if MB_NET_PIPELINE
#include "network/pipeline_client.h"
#else
#include "network/test_client.h"
#endif
#elif UART
static void UnFlushRx(void){ while(UartUnreadCount()) (void)UartReadChar(); }
static void UnPut(u8 b){ while(!UartWriteChar(b)) WaitVsync(1); }
static int16_t UnGet(void){ return UartUnreadCount() ? (int16_t)UartReadChar() : -1; }

/* Scan, do not assume byte alignment. Repeated !M beacons let a freshly
   started AVR discard stale UART bytes and rediscover both human membership
   and the seats physically owned by this certificate/device. */
static __attribute__((noinline)) bool UnWaitMask(u8 want_local,u8 *network,u8 *local,u16 frames){
   u8 state=0,nm=0;
   while(frames--){
      int16_t c;
      while((c=UnGet())>=0){
         u8 b=(u8)c;
         if(!state && b==UN_EVT_ROOM_LEFT){ uzenet_active=0; return false; }
         if(state==0){ if(b=='!') state=1; }
         else if(state==1){
            if(b=='M') state=2;
            else state=(b=='!')?1:0;
         }else if(state==2){ nm=b; state=3; }
         else{
            state=0;
            if((want_local && b) || (!want_local && !b)){
               *network=(u8)(nm&0x0fU); *local=(u8)(b&0x0fU);
               return true;
            }
         }
      }
      WaitVsync(1);
   }
   return false;
}

static bool UnReadNAfter(u8 event,u8 *dst,u8 n,u16 frames){
   while(frames--){
      int16_t c;
      while((c=UnGet())>=0){
         u8 b=(u8)c;
         if(b==UN_EVT_ROOM_LEFT){ uzenet_active=0; return false; }
         if(b!=event) continue;
         for(u8 i=0;i<n;i++){
            u16 left=120;
            while(!UartUnreadCount() && left--) WaitVsync(1);
            if(!UartUnreadCount()) return false;
            dst[i]=UartReadChar();
         }
         return true;
      }
      WaitVsync(1);
   }
   return false;
}

static __attribute__((noinline)) void UzeNetSendFormat(void){
   UnPut(UN_CMD_SET_INPUT_FORMAT);
   UnPut(1);                         /* input_bytes */
   UnPut(4);                         /* max_players */
   UnPut(UN_FRAME_FIXED_SLOTS);
}

/* STATE payload: epoch, network mask, input bytes, max players, seed,
   options, player slots, teams, CPU difficulty, map. */
static __attribute__((noinline)) bool UzeNetReadState(u8 *out_map,u16 frames){
   u8 r[10];
   if(!UnReadNAfter(UN_EVT_STATE,r,10,frames)) return false;
   if(r[2]!=1 || r[3]!=4 || r[8]<1 || r[8]>3 || r[9]>28) return false;
   if(!uzenet_local_mask || (uzenet_local_mask & (u8)~r[1])) return false;
   uzenet_epoch=r[0];
   {
      u8 newmask=(u8)(r[1]&0x0fU);
      uzenet_join_mask |= (u8)(newmask & (u8)~uzenet_network_mask);
      uzenet_network_mask=newmask;
   }
   uzenet_seed=r[4]?r[4]:1;
   gameoptions=r[5]; playerteams=r[7]; cpu_difficulty=r[8];
   /* Online MegaBomber is always four active bombers. Human ownership comes
      from Room; every unclaimed seat is a replaceable deterministic CPU. */
   playerslots=UzeNetSlotsFromMask(uzenet_network_mask);
   if(out_map) *out_map=r[9];
   /* Stop STATE repetition on this ROM. GAME_HANDOFF deliberately clears the
      server-side ACK so a freshly flashed child can rediscover the same state. */
   UnPut(UN_CMD_STATE_ACK); UnPut(uzenet_epoch);
   return true;
}

#if MAP == 0
bool UzeNetConnect(u8 local_count){
   static const u8 rid[8]={UN_ROM0,UN_ROM1,UN_ROM2,UN_ROM3,UN_ROM4,UN_ROM5,UN_ROM6,UN_ROM7};
   u8 nm=0,lm=0;
   if(local_count<1) local_count=1;
   if(local_count>4) local_count=4;
   uzenet_active=0; uzenet_seed=1; uzenet_epoch=0; uzenet_network_mask=0; uzenet_local_mask=0;
   uzenet_join_mask=0;
   UnFlushRx();

   /* !M 00 00 means Wi-Fi/TLS/certificate/Identity/Room are already ready.
      Room repeats it, so AVR boot can happen long after the ESP connected. */
   if(!UnWaitMask(0,&nm,&lm,1800)) return false;

   /* Optional and idempotent: clients that omit this command remain one local
      player. Room uses it to reserve the whole couch group atomically. */
   UnPut(UN_CMD_SET_LOCAL_COUNT); UnPut(local_count);

   UnPut(UN_CMD_ROM_IDENTIFY);
   for(u8 i=0;i<8;i++) UnPut(rid[i]);
   UnPut(UN_CMD_SET_AUTO_FILTER); UnPut(0); UnPut(0);
   UnPut(UN_CMD_CHECK_RSVP); UnPut(UN_PROBE_MEGABOMBER);
   if(!UnWaitMask(1,&uzenet_network_mask,&uzenet_local_mask,600)) return false;

   uzenet_active=1;
   UzeNetSendFormat();
   return true;
}

/* The lowest currently-networked seat owns setup/map selection.  Normally this
   is P1, but it also handles a prearranged RSVP whose first occupied seat is
   later.  Multi-local consoles are authoritative if any local seat owns that
   lowest bit. */
#endif /* MAP == 0: connection bootstrap */

static inline bool UzeNetSetupHost(void){
   u8 m=uzenet_network_mask;
   u8 authority=(u8)(m & (u8)(0u-m));
   return authority && (uzenet_local_mask & authority);
}

/* A player that attaches to a running public match owns reserved seats but must
   not enter the old simulation.  Room withholds STATE until the current clients
   reach ALLOW_JOIN; the first STATE this client can consume is therefore the
   post-barrier snapshot that admits its local_mask. */
#if MAP == 0
bool UzeNetWaitPending(u8 *out_map){
   if(!uzenet_active || !(uzenet_local_mask & (u8)~uzenet_network_mask)) return true;
   return UzeNetReadState(out_map,65535U);
}

#endif /* MAP == 0: pending-join bootstrap */

bool UzeNetReady(u8 map,u8 *out_map){
   if(!uzenet_active) return false;
   /* Setup may have accumulated harmless !M beacons. Flush them immediately
      before an idempotent format/READY transaction. */
   UnFlushRx();
   UzeNetSendFormat();
   UnPut(UN_CMD_MATCH_READY_EX);
   UnPut(gameoptions); UnPut(playerslots); UnPut(playerteams); UnPut(cpu_difficulty); UnPut(map);
   return UzeNetReadState(out_map,65535U);
}

/* Parent ROM announces a same-game chainload. Room preserves UID/device-seat-mask/RSVP and
   resumes !M + STATE advertising while the AVR flash is being rewritten. */
void UzeNetHandoff(void){
   if(!uzenet_active) return;
   UnPut(UN_CMD_GAME_HANDOFF); UnPut(uzenet_epoch);
}

/* A child ROM does not trust stale SRAM-era network metadata. It flushes UART
   and reconstructs seat + authoritative state from Room. */
bool UzeNetResume(void){
   u8 map,nm=0,lm=0;
   if(!uzenet_active) return true;
   UnFlushRx();
   if(!UnWaitMask(1,&nm,&lm,1800)) return false;
   uzenet_network_mask=nm; uzenet_local_mask=lm;
   UzeNetSendFormat();
   if(!UzeNetReadState(&map,1800)) return false;
   return map==MAP;
}

static u8 uzenet_rx_pos;
static u8 uzenet_in_flight;
static u16 uzenet_stall_frames;
void UzeNetLeave(void);

/* No GAME_GO wait. The client may begin presenting PAD_DATA immediately; Room
   emits a frame only after every current network seat has loaded and supplied
   one input, so the first gameplay frame is itself the barrier. */
bool UzeNetGameLoaded(void){
   if(!uzenet_active) return true;
   /* STATE is repeated until ACK. Discard any duplicate snapshot/beacon bytes
      already queued before declaring this ROM gameplay-ready; Room cannot send
      FRAME_DATA until it receives GAME_LOADED. */
   UnFlushRx();
   uzenet_rx_pos=0;
   uzenet_in_flight=0;
   uzenet_stall_frames=0;
   UnPut(UN_CMD_GAME_LOADED); UnPut(uzenet_epoch);
   return true;
}

/* Both directions use fixed four-slot records. This Uzebox fills only seats in
   local_mask; Room ignores every unowned byte. MbReadControllers() supports
   two ordinary SNES pads or four NES pads through an auto-detected Four Score,
   so the same wire format covers 1..4 local players without a protocol change. */
bool UzeNetFrameStep(void){
   if(!uzenet_active) return true;

   /* Keep at most 2 inputs in flight so network stalls never build permanent
      FIFO lag or overflow the 9600-baud UART RX ring when frames burst back. */
   if(uzenet_in_flight<2U){
      MbReadControllers();
      u8 li=0;
      u8 lm=uzenet_local_mask;
      UnPut(UN_CMD_PAD_DATA);
      for(u8 slot=0;slot<4;slot++,lm>>=1){
         u8 p=0;
         if(lm&1U) p=MbReadPackedPad(li++);
         UnPut(p);
      }
      uzenet_in_flight++;
   }

   while(UartUnreadCount()){
      u8 b=UartReadChar();
      if(!uzenet_rx_pos){
         if(b==UN_EVT_FRAME_DATA) uzenet_rx_pos=1;
         else if(b==UN_EVT_ROOM_LEFT){
            uzenet_active=0; uzenet_in_flight=0; uzenet_stall_frames=0;
            return false;
         }
      }else{
         uzenet_frame_pad[uzenet_rx_pos-1]=b;
         if(++uzenet_rx_pos==5){
            uzenet_rx_pos=0;
            if(uzenet_in_flight) uzenet_in_flight--;
            uzenet_stall_frames=0;
            return true;
         }
      }
   }

   /* Bail cleanly after ~10 s without a complete frame so a peer drop never freezes. */
   if(++uzenet_stall_frames>=600U){
      UzeNetLeave();
      uzenet_in_flight=0;
      uzenet_stall_frames=0;
      uzenet_rx_pos=0;
   }
   return false;
}

/* Names are opt-in and bounded.  MegaBomber requests them only after a sync
   mask proves that a seat was newly admitted, so this parser never runs inside
   fixed FRAME_DATA gameplay.  Reply: !P, slot, width, exactly width chars. */
#if MAP == 0
bool UzeNetGetPlayerName(u8 slot,char *dst,u8 width){
   if(!uzenet_active || !dst || slot>=4) return false;
   if(width<1) width=1;
   if(width>13) width=13;
   UnFlushRx();
   UnPut(UN_CMD_PLAYER_NAME); UnPut(slot); UnPut(width);
   u8 state=0,rs=0,rw=0,pos=0;
   for(u16 frames=0;frames<600U;frames++){
      int16_t c;
      while((c=UnGet())>=0){
         u8 b=(u8)c;
         if(b==UN_EVT_ROOM_LEFT){ uzenet_active=0; return false; }
         if(state==0){ if(b=='!') state=1; }
         else if(state==1){ state=(b=='P')?2:((b=='!')?1:0); }
         else if(state==2){ rs=b; state=3; }
         else if(state==3){ rw=b; pos=0; if(rw<1 || rw>13) state=0; else state=4; }
         else{
            if(rs==slot && rw==width && pos<width) dst[pos]=b;
            if(++pos>=rw){
               if(rs==slot && rw==width){ dst[width]=0; return true; }
               state=0;
            }
         }
      }
      WaitVsync(1);
   }
   return false;
}

#endif /* MAP == 0: aliases are only shown by MAP0 */

/* A synchronization barrier is explicitly allowed to carry arbitrary data,
   but MegaBomber needs none: all volatile world state is discarded when the
   match returns to setup. ALLOW_JOIN tells Room this is a legal membership
   change point for future late-join support. */
bool UzeNetMatchDoneWait(void){
   u8 map;
   if(!uzenet_active) return true;
   uzenet_join_mask=0;
   UnPut(UN_CMD_SYNC); UnPut(UN_SYNC_ALLOW_JOIN); UnPut(0); UnPut(0);
   if(!UzeNetReadState(&map,65535U)) return false;
   return true;
}
void UzeNetMatchDone(void){ (void)UzeNetMatchDoneWait(); }
void UzeNetLeave(void){ if(uzenet_active){ UnPut(UN_CMD_LEAVE_ROOM); uzenet_active=0; } uzenet_join_mask=0; }
#else
#if MAP == 0
bool UzeNetConnect(u8 local_count){ (void)local_count; return false; }
bool UzeNetWaitPending(u8 *out_map){ (void)out_map; return false; }
bool UzeNetGetPlayerName(u8 slot,char *dst,u8 width){ (void)slot; (void)dst; (void)width; return false; }
#endif
static inline bool UzeNetSetupHost(void){ return true; }
bool UzeNetReady(u8 map,u8 *out_map){ (void)map; (void)out_map; return false; }
void UzeNetHandoff(void){}
bool UzeNetResume(void){ return false; }
bool UzeNetGameLoaded(void){ return false; }
bool UzeNetFrameStep(void){ return true; }
bool UzeNetMatchDoneWait(void){ return true; }
void UzeNetMatchDone(void){}
void UzeNetLeave(void){}
#endif

#endif
