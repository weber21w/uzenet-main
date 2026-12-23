/* Execute the actual MegaBomber policy + portable v4 transport against a
 * bounded UART/ESP model. Firmware endpoint tests run separately. */
#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <setjmp.h>
#define MAP 0
#define MB_NET_STAGE(v) ((void)0)
#define PROGMEM
#define memcpy_P memcpy
#define pgm_read_byte(p) (*(const unsigned char *)(p))
#define PSTR(s) (s)
#define UART_RX_BUFFER_SIZE 64
#define UART_TX_BUFFER_SIZE 8
#define _BV(n) (1u<<(n))
#define TXC0 6
#define U2X0 1
#define RXEN0 4
#define TXEN0 3
#define UCSZ01 2
#define UCSZ00 1
#define PD1 1
#define PD3 3
#define BTN_START 8
#define STARTMATCH 16
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
static u8 UCSR0A=64,UCSR0B,UCSR0C,PORTD,DDRD;
static u8 UBRR0H,UBRR0L;
static unsigned esp_divisor=372,at_stage,baud_requests,status_queries,low_ack_drops;
static bool at_mode,baud_pending,fail_baud,fallback_err,fallback_timeout,no_status,warm_reuse_test;
static unsigned pending_divisor;
static char last_status[64];
static unsigned bad_room;
static unsigned name_queries;
static bool names_missing,hash_mismatch;
static jmp_buf fault;
static volatile u8 uart_rx_head,uart_rx_tail,uart_tx_head,uart_tx_tail;
static u8 uart_rx_buf[64],uart_tx_buf[8];
static u8 uzenet_active,uzenet_seed,uzenet_join_mask,uzenet_local_mask,uzenet_network_mask;
static u8 uzenet_frame_pad[4],gameoptions,playerslots,playerteams,cpu_difficulty;
static u16 padstate[4],oldpadstate[4],prng __attribute__((unused));
static u8 guistate __attribute__((unused)),gamestate __attribute__((unused))=2,manual_sprite_processing;
static void (*tick_callback)(void);
static void SetUserPreVsyncCallback(void (*cb)(void)){ tick_callback=cb; }
static void board_step(void);
static u8 UartUnreadCount(void){board_step();return (u8)(uart_rx_head-uart_rx_tail);}
static u8 UartReadChar(void){return uart_rx_buf[uart_rx_tail++&63];}
static u8 UartWriteChar(u8 b){
   board_step();
   if((u8)(uart_tx_head-uart_tx_tail)==8)return 0;
   UCSR0A&=(u8)~_BV(TXC0);
   uart_tx_buf[uart_tx_head++&7]=b;return 1;
}
static void WaitVsync(u8 n){while(n--)for(unsigned i=0;i<17;i++)board_step();}
static unsigned frame,seat,reads;
static unsigned humans=15,lobby_polls,ready_votes;
static u16 MbReadJoypad(u8 i){assert(!i);return BTN_START;}
static u8 UzeNetSlotsFromMask(u8 m){u8 slots=0;for(u8 i=0;i<4;i++)if(!(m&(1u<<i)))slots|=1u<<(i*2);return slots;}
static u16 UzeNetUnpackPad(u8 p){return (u16)((p&0xf9U)|((u16)(p&6U)<<7));}
static u32 state_hash;
static u8 pattern(unsigned f,unsigned s){return (u8)(f*31+s*79);}
static void MbReadControllers(void){++reads;}
static u8 MbReadPackedPad(u8 i){assert(!i);return pattern(frame,seat);}
#include "../network/v4/un_minimal.h"
static void host_poll(UnMinimal *s,u16 now,u8 budget){um_poll(s,now,budget);board_step();}
#define um_poll host_poll
#if MB_NET_PIPELINE
#include "../network/pipeline_client.h"
#else
#include "../network/test_client.h"
#endif
#undef um_poll
#if MB_NET_DISTRIBUTED
static void MbNetPlanBots(void){
   for(u8 p=0;p<4;p++) if(mb_net_bot_mask&(1U<<p)) mb_net_bot_pad[p]=pattern(frame,p);
}
#endif
static u32 MbNetStateHash(void){return state_hash;}
static void MbNetFaultScreen(void){assert(fail_baud || bad_room);longjmp(fault,1);}
static void MbNetConnectScreen(void){}
static void MbNetStatusScreen(char *status){strncpy(last_status,status,sizeof last_status-1);last_status[sizeof last_status-1]=0;}
static void MbNetLobbyScreen(u8 ready){assert((ready&~humans)==0);}
static void MbNetRosterScreen(void){}

static UnRx esp_rx;
static u8 low,ack,entered,last_tag,last_body[26],last_n;
static u8 output[128];
static unsigned out_head,out_tail,steps,ack_until,release_at,retries,checks,barriers,peak,exchanges;
static u8 samples[1024][4],cache[24],cache_n,damage;
static bool held_once,failed;
void un_put(u8 b){assert(out_head-out_tail<sizeof output);output[out_head++%sizeof output]=b;}
void um_drive(u8 drive){
   if(low && !drive && !entered && mb_net.phase==UM_LOW_ACK){
      assert(esp_divisor==372);
      assert((PORTD&_BV(PD1)) && (DDRD&_BV(PD1)));
      if(low_ack_drops){ --low_ack_drops; low=drive; return; }
      ack=1;ack_until=steps+40;
   }
   low=drive;
}
u8 um_pin(void){return !low && !ack;}
static void respond(void){
   unsigned begin=out_head;
   assert(un_send(UM_REPLY,cache,cache_n));
   if(damage){output[(out_head-2)%sizeof output]^=1;damage=0;}
   assert(out_head-begin<=2*(unsigned)(cache_n+2)+2);
}
static void command(u8 *p,u8 n){
   if(p[0]==UN_CANCEL){
      assert(n==1);
      u8 rep[1]={1};
      assert(un_send(UN_CANCEL_REPLY,rep,1));
      last_n=0;last_tag=0;lobby_polls=0;ready_votes=0;
      return;
   }
   if(p[0]==UN_SET_BAUD){
      assert(esp_divisor==372);
      ++baud_requests;
      u32 want=(u32)p[1]|((u32)p[2]<<8)|((u32)p[3]<<16)|((u32)p[4]<<24);
      if(want==149148UL){
         assert(n==6 && p[5]==12u);
         if(fallback_timeout) return; /* simulate older emulator ignoring 6-byte UN_SET_BAUD */
         if(fail_baud || fallback_err){
            u8 err[2]={UN_SET_BAUD,1};
            assert(un_send(UN_ERROR,err,2));
            return;
         }
         at_stage=4;baud_pending=true;pending_divisor=23;
         u8 rep[5]={p[1],p[2],p[3],p[4],12};
         assert(un_send(UN_SET_BAUD_REPLY,rep,5));
         return;
      }
      assert(want==115200UL && n==5);
      if(fail_baud){
         u8 err[2]={UN_SET_BAUD,1};
         assert(un_send(UN_ERROR,err,2));
         return;
      }
      at_stage=4;baud_pending=true;pending_divisor=30;
      u8 rep[5]={0x00,0xc2,0x01,0x00,12};
      assert(un_send(UN_SET_BAUD_REPLY,rep,5));
      return;
   }
   assert(p[0]==UM_REQUEST);
   if(last_n && p[1]==last_tag){
      assert(n==last_n && !memcmp(last_body,p,n));++retries;
      if(!out_head || out_head==out_tail)respond();
      return;
   }
   last_n=n;last_tag=p[1];memcpy(last_body,p,n);
   cache[0]=p[1];cache[1]=UM_OK;cache_n=2;
   switch(p[2]){
   case UM_STATUS_TEXT:{
      static const char msg[]="WAITING FOR\nPLAYERS IN ROOM";
      assert(n==7 && p[3]==MB_NET_STATUS_COLS && p[4]==MB_NET_STATUS_ROWS);
      ++status_queries;
      if(no_status){ cache[1]=UM_ERROR; cache[2]=1; cache_n=3; break; }
      u8 total=(u8)strlen(msg),off=p[6];
      assert(off<=total);
      u8 chunk=(u8)(total-off); if(chunk>18u) chunk=18u;
      cache[2]=UM_ICON_WAIT; cache[3]=UM_SEV_WAIT|(UM_ACT_WAIT<<4);
      cache[4]=total; cache[5]=off;
      memcpy(cache+6,msg+off,chunk);
      cache_n=(u8)(6u+chunk);
      break;
   }
   case UM_START:
      assert(n==24);
#ifdef MEGABOMBER_ADPCM
      assert(!memcmp(p+3,"MB4ADPC0",8));
#else
      assert(!memcmp(p+3,"MB4MIDI0",8));
#endif
      assert(p[11]==MB_NET_BUILD && !p[12] && !p[13] && !p[14]);
      assert(p[19]==1 && p[20]==4 && p[21]==(0x70|MB_NET_WIDTH) && p[22]==2 && !p[23]);
      cache[1]=0;break;
   case UM_LOBBY:
      assert(n==6);++lobby_polls;
      if(p[3]){assert(p[3]==2 && p[4]==1 && !p[5]);++ready_votes;}
      cache[2]=humans;cache[3]=0;cache[4]=ready_votes?2:0;cache[5]=ready_votes?humans:0;
      cache[6]=1;cache[7]=0;cache[8]=1u<<seat;cache_n=9;break;
   case UM_POLL:
      assert(ready_votes && lobby_polls>=2);
      cache[2]=1u<<seat;cache[3]=humans;cache[4]=MB_NET_WIDTH;
      if(bad_room==1)cache[2]=0;
      if(bad_room==2)cache[2]=3;
      if(bad_room==3)cache[2]=16;
      if(bad_room==4)cache[3]=0;
      if(bad_room==5)cache[4]=2;
      cache[5]=0x7e;cache[6]=0x7d;cache[7]=1;cache[8]=2;cache_n=9;break;
   case UM_BARRIER:assert(n==4);++barriers;break;
   case UM_NAME_GET:{
      static const char *names[]={"alice","Bob_42","","abcdefghijklmnopqrstuvwx"};
      assert(n==6 && p[3]<4 && p[4]==0 && p[5]<=13);
      /* The first metadata lookup is not ready; a fresh transaction must poll. */
      if(!name_queries++ || names_missing){cache[1]=0;break;}
      unsigned length=strlen(names[p[3]]),count=length<p[5]?length:p[5];
      cache[2]=p[3];cache[3]=length;cache[4]=0;
      memcpy(cache+5,names[p[3]],count);cache_n=5+count;break;
   }
   case UM_CHECK:assert(n==7 && ((1+exchanges)&63)==0);++checks;break;
   case UM_EXCHANGE:
      ++exchanges;
#if MB_NET_DISTRIBUTED
      assert(n==7);
      for(unsigned s=0;s<4;s++){
         unsigned owner=MbNetSlotOwner(humans,s);
         u8 expected=0;
         if(s==seat) expected=mb_net_result_stream==2?0:pattern(frame,seat);
         else if(owner==seat && !guistate && !mb_net_result_stream) expected=pattern(frame,s);
#if MB_NET_PIPELINE
         if(s==MbNetHashColumn(seat)) expected=mb_net.rx.data[22+(mb_net_frame&3)];
#endif
         assert(p[3+s]==expected);
      }
#else
      assert(n==4 && p[3]==(mb_net_result_stream==2?0:pattern(frame,seat)));
#endif
      if(frame==600){cache[1]=UM_ERROR;cache[2]=6;cache_n=3;failed=true;break;}
      for(unsigned s=0;s<4;s++){
         samples[frame][s]=s==seat?p[3]:pattern(frame,s);
#if MB_NET_DISTRIBUTED
         samples[frame][s]=(!(humans&(1U<<s)) && (guistate || mb_net_result_stream))?0:pattern(frame,s);
         if(s==seat && mb_net_result_stream==2) samples[frame][s]=0;
         for(unsigned sender=0;sender<4;sender++)
            cache[2+sender*4+s]=(sender==MbNetSlotOwner(humans,s) && frame>=2)?samples[frame-2][s]:0;
#else
         cache[2+s]=frame<2?0:samples[frame-2][s];
#endif
      }
#if MB_NET_PIPELINE
      {u8 local_column=MbNetHashColumn(seat);
       u8 check=local_column<4?p[3+local_column]:0;
       for(u8 sender=0;sender<4;sender++) if(humans&(1u<<sender)){
          u8 col=MbNetHashColumn(sender);
          if(col<4) cache[2+sender*4+col]=check;
       }
       if(hash_mismatch && frame==5){
          u8 other=seat==0?1:0,col=other==0?1:0;
          cache[2+other*4+col]^=128;
       }
      }
#endif
      cache_n=2+4*MB_NET_WIDTH;
      if(frame==7 && !held_once){damage=1;held_once=true;}
      if(frame==20)release_at=steps+350;
      break;
   default:assert(!"unexpected opcode");
   }
   respond();
}
static void board_step(void){
   if(entered && mb_net.pending) assert(manual_sprite_processing==1);
   assert(++steps<1000000);
   if(steps%17==0 && tick_callback)tick_callback();
   if(ack && steps>=ack_until){
      ack=0;entered=1;
      u8 entry[10]={'U','N',4,2,255,1,0,2,1,40};
      assert(un_send(0x80,entry,10));
   }
   if(out_head==out_tail && uart_tx_head!=uart_tx_tail){
      assert((((unsigned)UBRR0H<<8)|UBRR0L)==esp_divisor);
      u8 b=uart_tx_buf[uart_tx_tail++&7];
      if(uart_tx_head==uart_tx_tail) UCSR0A|=_BV(TXC0);
      assert(entered);
      {u8 n=un_receive(&esp_rx,b);if(n)command(esp_rx.data,n);}
   }
   if((low || !entered) && steps>=release_at && out_head!=out_tail){
      assert((((unsigned)UBRR0H<<8)|UBRR0L)==esp_divisor);
      assert((u8)(uart_rx_head-uart_rx_tail)<64);
      uart_rx_buf[uart_rx_head++&63]=output[out_tail++%sizeof output];
      unsigned used=(u8)(uart_rx_head-uart_rx_tail);if(used>peak)peak=used;
      if(out_head==out_tail && baud_pending){esp_divisor=pending_divisor;baud_pending=false;}
   }
}
int main(int argc,char **argv){
   seat=argc>1?(unsigned)(argv[1][0]-'0'):0;assert(seat<4);
   fail_baud=argc>2 && !strcmp(argv[2],"fail");
   fallback_err=argc>2 && !strcmp(argv[2],"fallback-err");
   fallback_timeout=argc>2 && !strcmp(argv[2],"fallback-timeout");
   no_status=argc>2 && !strcmp(argv[2],"no-status");
   warm_reuse_test=argc>2 && !strcmp(argv[2],"warm-reuse");
   if(argc>2 && !strcmp(argv[2],"low-ack-retry")) low_ack_drops=2;
   at_mode=argc>2 && !strcmp(argv[2],"command");
   hash_mismatch=argc>2 && !strcmp(argv[2],"hash-mismatch");
   names_missing=argc>2 && !strcmp(argv[2],"missing-name");
   if(argc>2 && !strncmp(argv[2],"humans",6))humans=(1u<<(argv[2][6]-'0'))-1;
   if(argc>2 && !strcmp(argv[2],"menu-host2"))humans=12;
   assert(humans&(1u<<seat));
   if(argc>2 && !strncmp(argv[2],"bad",3))bad_room=(unsigned)(argv[2][3]-'0');
   if(setjmp(fault)){
      if(bad_room){assert(mb_net_error==246);puts("PASS: incompatible START seat/mask/width rejected");return 0;}
      assert(fail_baud && mb_net_error==250 && esp_divisor==372);
      puts("PASS: rejected UN_SET_BAUD stops startup cleanly at 9600");return 0;
   }
   assert(UzeNetConnect(1));
   if(warm_reuse_test){
      assert(esp_divisor==23 && !UBRR0H && UBRR0L==23 && baud_requests==1);
      assert(!strcmp(last_status,"WAITING FOR\nPLAYERS IN ROOM"));
      UzeNetLeave();
      assert(um_session_reusable && !UBRR0H && UBRR0L==23 && (PORTD&_BV(PD1)) && (DDRD&_BV(PD1)));
      last_status[0]=0;
      assert(UzeNetConnect(1));
      assert(esp_divisor==23 && !UBRR0H && UBRR0L==23 && baud_requests==1);
      assert(!strcmp(last_status,"WAITING FOR\nPLAYERS IN ROOM"));
      puts("PASS: warm cancel + reconnect reuses 149148 session without renegotiation");
      return 0;
   }
   if(fallback_err || fallback_timeout){
      assert(esp_divisor==30 && !UBRR0H && UBRR0L==30 && baud_requests>=2);
      assert(!strcmp(last_status,"WAITING FOR\nPLAYERS IN ROOM"));
      printf("PASS: %s fell back cleanly to 115200 bps\n",argv[2]);
      return 0;
   }
   if(no_status){
      assert(esp_divisor==23 && status_queries==1 && mb_net_no_status==1 && !last_status[0]);
      puts("PASS: unsupported UM_STATUS_TEXT gracefully falls back after 1 probe");
      return 0;
   }
   if(argc>2 && !strcmp(argv[2],"low-ack-retry")){
      assert(low_ack_drops==0 && esp_divisor==23 && !UBRR0H && UBRR0L==23);
      puts("PASS: cold-boot UM_LOW_ACK retries recover cleanly to 149148 bps");
      return 0;
   }
#if MB_NET_PIPELINE
   {u8 zero[4]={0,0,0,0}; assert(!memcmp(mb_net.rx.data+22,zero,4));}
   {u8 sentinel[4]={18,52,86,120},bad[25];memset(bad,0x55,sizeof bad);memcpy(mb_net.rx.data+22,sentinel,4);
    un_send(UM_REPLY,bad,sizeof bad);
    while(out_head!=out_tail || uart_rx_head!=uart_rx_tail) (void)MbNetPump();
    assert(!memcmp(mb_net.rx.data+22,sentinel,4));}
#endif
   assert(!fail_baud && !bad_room && at_stage==4 && esp_divisor==23 && !UBRR0H && UBRR0L==23);
   assert(!strcmp(last_status,"WAITING FOR\nPLAYERS IN ROOM"));
   gameoptions=0xdb; playerteams=0x0c; cpu_difficulty=3;
   u8 map=28;assert(UzeNetReady(28,&map) && !map && playerslots==UzeNetSlotsFromMask(humans));
   assert(gameoptions==0xdb && playerteams==0x0c && cpu_difficulty==3);
   if(argc>2 && (!strcmp(argv[2],"menu") || !strcmp(argv[2],"menu-host2"))){
      guistate=8;
      for(frame=0;frame<32;frame++){
         u8 host=0;while(!(humans&(1u<<host)))++host;
         padstate[0]=0xffff; oldpadstate[0]=0xbeef; /* local GUI scratch */
         assert(MbNetMenuPad()==UzeNetUnpackPad(frame<2?0:pattern(frame-2,host)));
         assert(oldpadstate[0]==UzeNetUnpackPad(frame<3?0:pattern(frame-3,host)));
      }
      assert(checks==0 && UzeNetSetupHost());
      puts("PASS: host-only shared menu pad, unchanged rules/teams/difficulty, no GUI hashes");return 0;
   }
   if(argc>2 && !strcmp(argv[2],"results")){
      UzeNetResultBegin();
      for(frame=0;frame<32;frame++){
         u8 expected=0;
         for(unsigned s=0;s<4;s++)if((humans&(1u<<s)) && frame>=2)expected|=pattern(frame-2,s);
         assert(UzeNetResultInput()==!!(expected&BTN_START));
      }
      UzeNetResultDismiss();
      assert(checks==0 && barriers==3 && !mb_net_error);
      MbNetLoaded();
      assert(!mb_net_result_stream && barriers==4 && !mb_net_error);
      for(u8 i=0;i<4;i++)assert(!padstate[i] && !oldpadstate[i] && !uzenet_frame_pad[i]);
      puts("PASS: shared result START, input delay, no GUI state hashes, entry/dismiss barriers");return 0;
   }
   char name[14];
   if(names_missing){
      u16 before=MbNetTicks();
      assert(!UzeNetGetPlayerName(0,name,13) && !name[0] && !mb_net_error);
      assert((u16)(MbNetTicks()-before)>=120 && (u16)(MbNetTicks()-before)<150);
      puts("PASS: unavailable name times out to fallback without failing gameplay");return 0;
   }
   assert(UzeNetGetPlayerName(0,name,13) && !strcmp(name,"ALICE"));
   assert(UzeNetGetPlayerName(1,name,13) && !strcmp(name,"BOB 42"));
   assert(!UzeNetGetPlayerName(2,name,13) && !name[0]);
   assert(UzeNetGetPlayerName(3,name,13) && !strcmp(name,"ABCDEFGHIJKLM"));
   assert(!UzeNetGetPlayerName(4,name,13));
   MbNetRosterScreen(); /* UI is exercised by the cartridge, not this model. */
   MbNetLoaded();
#if MB_NET_PIPELINE
   frame=0;manual_sprite_processing=1;MbNetQueueFrame();manual_sprite_processing=0;
#endif
   for(frame=0;frame<600;frame++){
      unsigned before=reads;
#if MB_NET_PIPELINE
      manual_sprite_processing=1;
#endif
      if(!UzeNetFrameStep()){if(hash_mismatch){assert(frame==5 && mb_net_error==6);puts("PASS corrupted peer checksum stops the shared input timeline");return 0;}fprintf(stderr,"frame=%u error=%u steps=%u\n",frame,mb_net_error,steps);return 1;}
#if MB_NET_PIPELINE
      manual_sprite_processing=0;
      assert(reads==before);
#else
      assert(reads==before+1);
#endif
      for(unsigned s=0;s<4;s++)assert(uzenet_frame_pad[s]==(frame<2?0:pattern(frame-2,s)));
      for(unsigned s=0;s<4;s++)state_hash=state_hash*33+uzenet_frame_pad[s];
#if MB_NET_PIPELINE
      if(frame<599){++frame;manual_sprite_processing=1;MbNetQueueFrame();manual_sprite_processing=0;--frame;}
#endif
   }
   assert(UzeNetMatchDoneWait());
   assert(!UzeNetFrameStep() && mb_net_error==6 && failed);
#if MB_NET_PIPELINE
   assert(!checks); /* Checksums travel in unused record columns. */
#else
   assert(checks>=9);
#endif
   assert(retries>=2 && barriers==3 && peak<64);
   printf("PASS seat %u: 600 steps, two-frame delay, %u retries, %u checks, tag wrap, barriers, peer fault; hash %08x\n",seat,retries,checks,state_hash);
}
