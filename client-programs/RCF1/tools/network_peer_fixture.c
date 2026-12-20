/* Real module endpoint and OOB transport; Room state is simulated here.
 * Authenticated live Room behavior is covered by test_lobby_e2e.py. */
#include "un_endpoint.h"
#include <assert.h>
#include <string.h>
static UnEndpoint ep[4];static UrClient client[4];static UrGame game[4];static UnRx rx[4];
static uint8_t bytes[4][256];static unsigned head[4],tail[4],started[4];
static unsigned active,players=2,now,phase,epoch,ready,finished,roster_seq[4];
void un_put(uint8_t b){assert(head[active]-tail[active]<256);bytes[active][head[active]++&255u]=b;}
int us_profile_read(uint8_t local,uint8_t text[24]){(void)local;const char *name=active?"PLAYER TWO":"LEE WEBER";unsigned n=strlen(name);memcpy(text,name,n);return n;}
uint8_t ue_start(const uint8_t cfg[19],uint32_t at){
 (void)at;assert(cfg[16]==1 && cfg[17]==4 && cfg[18]==33);started[active]=1;
 UrClient *c=client+active;ur_history_init(&c->history,15,1u<<active,1);c->protocol=8;c->state=UC_READY;c->peer=active;
 memcpy(c->config,cfg,19);
 c->lobby.active=(1u<<players)-1;c->lease_ms=3600000;
 for(unsigned i=0;i<4;i++){c->oob.peer[i].mask=c->service.peer[i].mask=1u<<i;if(i!=active && i<players){UrPeer *p=c->peers+i;p->known=p->active=1;p->mask=1u<<i;p->address[0]=127;p->address[3]=1;p->address[4]=10+i;memcpy(p->candidate,p->address,6);}}
 return 0;
}
void fixture_poll(uint32_t time){
 now=time;for(unsigned i=0;i<players;i++)if(started[i]){
  active=i;UrClient *c=client+i;
  if(c->lobby.waiting){
   unsigned a=c->lobby.action;assert(c->lobby.expected==epoch);
   if(a==1){assert(!i && !phase);phase=1;epoch++;ready=finished=0;}
   else if(a==2){ready|=1u<<i;if(ready==(1u<<players)-1)phase=2;}
   else if(a==3){finished|=1u<<i;if(finished==(1u<<players)-1)phase=0;}
  }
  uint8_t body[8]={(1u<<players)-1,0,phase,phase==1?ready:finished,epoch,epoch>>8,0,0},wire[72];
  assert(ur_seal(wire,c->key,1,c->match,i,UR_ROSTER,++roster_seq[i],c->lobby.waiting?c->lobby.request:0,0,1,body));
  assert(uc_receive(c,wire,48,now));
  ue_tick(ep+i,c,now);uint8_t dst[6],from[6]={127,0,0,1,10+i,0};
  for(unsigned j=0;j<players;j++)c->peers[j].last_ok=now;
  if(uo_next(c,now,wire,dst))assert(ud_receive(client+dst[4]-10,wire,UR_SIZE(wire),from,now));
  if(head[i]==tail[i])ue_service(ep+i,game+i,c,now);
 }
}

void fixture_reset(void){
 memset(head,0,sizeof head);memset(tail,0,sizeof tail);memset(started,0,sizeof started);memset(rx,0,sizeof rx);memset(roster_seq,0,sizeof roster_seq);
 now=phase=epoch=ready=finished=0;for(unsigned i=0;i<4;i++){uc_reset(client+i);ue_reset(ep+i);ug_reset(game+i);}
}
void fixture_byte(unsigned i,uint8_t byte,uint32_t time){active=i;unsigned n=un_receive(rx+i,byte);if(n && rx[i].data[0]==UE_REQUEST)ue_command(ep+i,game+i,client+i,rx[i].data+1,n-1,time);else if(n && rx[i].data[0]==UN_SNAPSHOT_WRITE)ue_snapshot_write(ep+i,client+i,rx[i].data+1,n-1,time);}
int fixture_take(unsigned i){return tail[i]==head[i]?-1:bytes[i][tail[i]++&255u];}
unsigned fixture_state(unsigned i){return client[i].state;}

void fixture_players(unsigned n){assert(n>=1 && n<=4);players=n;}
