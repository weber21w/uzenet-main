/* AVR integration uses real UART/endpoint code and authenticated datagrams.
 * Room matchmaking/membership is separately covered by test_live_e2e.py. */
#include "un_endpoint.h"
#include <string.h>
#include <assert.h>
static UnEndpoint ep[4];static UrClient client[4];static UrGame game[4];static UnRx rx[4];
static unsigned active,count,head[4],tail[4],started[4],hold_until;
static uint8_t out[4][256],mask,host,phase;static uint16_t epoch;static uint32_t sequence[4];
void un_put(uint8_t b){out[active][head[active]++&255]=b;}
int us_profile_read(uint8_t local,uint8_t text[24]){(void)local;(void)text;return 0;}
static void roster(void){
 for(unsigned i=0;i<count;i++)if(started[i]){
  uint8_t data[8]={mask,0,phase,0,epoch,epoch>>8,0,host},p[48];
  assert(ur_seal(p,client[i].key,1,client[i].match,i,UR_ROSTER,++sequence[i],client[i].lobby.request,0,2,data));
  assert(uc_receive(client+i,p,48,client[i].last_rx));
 }
}
uint8_t ue_start(const uint8_t cfg[19],uint32_t now){
 if(cfg[16]!=1||cfg[17]!=4||cfg[18]!=34)return UE_BAD_REQUEST;
 UrClient *c=client+active;ur_history_init(&c->history,15,1<<active,2);
 c->peer=active;c->protocol=UR_PROFILE_LIVE;c->match[0]=1;c->state=UC_READY;c->last_rx=now;
 started[active]=1;mask|=1<<active;epoch++;roster();return 0;
}
void fixture_reset(unsigned players){
 count=players;mask=host=phase=0;epoch=0;hold_until=0;
 memset(head,0,sizeof head);memset(tail,0,sizeof tail);memset(started,0,sizeof started);memset(sequence,0,sizeof sequence);memset(rx,0,sizeof rx);
 for(unsigned i=0;i<4;i++){ue_reset(ep+i);uc_reset(client+i);ug_reset(game+i);}
}
void fixture_byte(unsigned i,uint8_t b,uint32_t now){active=i;unsigned n=un_receive(rx+i,b);if(n&&rx[i].data[0]==UE_REQUEST)ue_command(ep+i,game+i,client+i,rx[i].data+1,n-1,now);}
void fixture_hold(unsigned until){hold_until=until;}
void fixture_leave(unsigned i){started[i]=0;mask&=~(1<<i);if(!(mask&(1<<host))){host=0;while(mask&&!(mask&(1<<host)))host++;}epoch++;roster();}
void fixture_poll(uint32_t now){
 for(unsigned i=0;i<count;i++)if(started[i]){
  active=i;UrClient *c=client+i;c->last_rx=now;
  if(c->lobby.waiting){phase=1;c->lobby.waiting=0;roster();}
  uint8_t p[48];
  if(uc_next(c,now,p)&&p[4]==UR_INPUT&&now>=hold_until){
   for(unsigned j=0;j<count;j++)if(j!=i&&started[j]){
    uint8_t v[48];assert(ur_seal(v,client[j].key,1,client[j].match,j,UR_FRAME,++sequence[j],ur_get32(p+18),p[22],2,p+24));
    assert(uc_receive(client+j,v,48,now));
   }
  }
  ue_service(ep+i,game+i,c,now);
 }
}
int fixture_take(unsigned i){if(tail[i]==head[i])return -1;return out[i][tail[i]++&255];}
