/* Exercise the actual minimal-client encoder/parser and game_request lifetime.
 * The fake endpoint replies only to a complete escaped request. */
#define RIG_BINARY_HOST_TEST 1
#include "rig.h"
#include "un_minimal.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define TICKS_MS (28636363UL/8/1000)
RigResult rig_result;
volatile uint8_t uart_rx_pause_level;
static uint32_t ticks,reply_at;
static uint8_t output[128],head,tail,attempts,waits,reads,writes,mode,wait_advances,armed;
static uint8_t first[26],first_n;
static UnRx incoming;
static UnMinimal *current;
static uint32_t binary_clock(void){ticks+=TICKS_MS/32;return ticks;}
void um_drive(uint8_t low){(void)low;}
uint8_t um_pin(void){return 1;}
uint8_t RigGameQueued(void){return tail-head;}
void un_put(uint8_t b){assert(tail<sizeof output);output[tail++]=b;}
void RigGameWait(uint8_t frames){
 assert(frames==1 && current && !current->length && current->pending==1);
 assert(attempts==1 && reads==0);waits++;
 /* This callback borrows the live request pointer across the yield. */
 assert(current->tx[0]==UM_REQUEST && !memcmp(current->tx,first,first_n));
 if(wait_advances)ticks+=28636363UL/8/60;
}
static int16_t read_byte(void){
 if(head==tail || (int32_t)(ticks-reply_at)<0)return -1;
 if(armed)assert(waits==1);
 reads++;
 return output[head++];
}
#include "../game_bench.inc"

uint8_t um_write(uint8_t b){
 /* Queue pressure splits even the escaped request over multiple polls. */
 if((++writes&3)==0)return 0;
 uint8_t n=un_receive(&incoming,b);if(!n)return 1;
 assert(n==21 && incoming.data[0]==UM_REQUEST && incoming.data[2]==UM_CHAT_WRITE);
 if(!attempts){memcpy(first,incoming.data,n);first_n=n;}
 else assert(n==first_n && !memcmp(first,incoming.data,n));
 attempts++;
 if(mode==3 || (mode==1 && attempts==1))return 1;
 uint8_t reply[3]={incoming.data[1],mode==2?UM_ERROR:UM_OK,4};
 un_send(UM_REPLY,reply,mode==2?3:2);
 reply_at=ticks+(mode==4?40*TICKS_MS:0);return 1;
}

static uint8_t run(uint8_t overlap,uint8_t fault,uint8_t pending_vsync){
 memset(&rig_result,0,sizeof rig_result);memset(&incoming,0,sizeof incoming);
 ticks=reply_at=0;head=tail=attempts=waits=reads=writes=first_n=0;
 mode=fault;wait_advances=!pending_vsync;armed=overlap;
 UnMinimal s={0};s.phase=UM_READY;s.reserve=27;current=&s;
 uint8_t payload[18];for(unsigned i=0;i<sizeof payload;i++)payload[i]=i&1?0x7d:0x7e;
 game_message_yield=overlap;
 uint8_t n=game_request(&s,UM_CHAT_WRITE,payload,sizeof payload);
 assert(waits==overlap && !game_message_yield && !s.length);
 assert(rig_game.retries==(fault==1?1:fault==3?3:0));
 if(n)assert(n==3 && !s.pending && game_reply[2]==UM_OK);
 current=NULL;return n;
}
int main(void){
 (void)game_exchanges; /* Full game/message workloads have separate tests. */
 for(uint8_t pending=0;pending<2;pending++)for(uint8_t overlap=0;overlap<2;overlap++){
  for(uint8_t fault=0;fault<5;fault++){
   rig_game.retries=0;
   assert(!!run(overlap,fault,pending)==(fault!=2 && fault!=3));
  }
 }
 puts("PASS overlap request: complete escaped TX before exactly one optional wait; live borrowed buffer, delayed reply, identical retry, errors/timeouts, and already-pending VSync");
}
