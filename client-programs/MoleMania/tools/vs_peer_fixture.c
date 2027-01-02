/* Private two-console fixture using real UzeNet v4 endpoint/services/client
 * code. Input delivery is deterministic in-process; no live sockets or TLS.
 * Adapted from SFA2's endpoint fixture (GPL-3.0). */
#include "un_endpoint.h"
#include <assert.h>
#include <string.h>
static UnEndpoint ep[2];
static UrClient client[2];
static UrGame game[2];
static UnRx rx[2];
static unsigned active,head[2],tail[2],started[2],checks[2],barriers[2],cancels[2],forced_wait;
static uint8_t out[2][256],first_config[19];
void un_put(uint8_t b){assert(head[active]-tail[active]<256);out[active][head[active]++&255]=b;}
uint8_t ue_start(const uint8_t cfg[19],uint32_t now){
 (void)now;
 if(cfg[16]!=1 || cfg[17]!=2 || cfg[18]!=(UR_REDUNDANT|2))return UE_BAD_REQUEST;
 if(started[active^1] && memcmp(cfg,first_config,19))return UE_BAD_REQUEST;
 memcpy(first_config,cfg,19);started[active]=1;
 ur_history_init(&client[active].history,3,1<<active,2);
 client[active].peer=active;client[active].protocol=UR_PROFILE_REDUNDANT;client[active].match[0]=1;
 UrPeer *p=&client[active].peers[active^1];p->known=p->active=1;p->mask=1<<(active^1);
 p->address[0]=127;p->address[3]=1;p->address[4]=10+(active^1);memcpy(p->candidate,p->address,6);
 client[active].state=UC_TICKET;return 0;
}
void fixture_reset(void){
 memset(head,0,sizeof head);memset(tail,0,sizeof tail);memset(started,0,sizeof started);
 memset(rx,0,sizeof rx);memset(checks,0,sizeof checks);memset(barriers,0,sizeof barriers);memset(cancels,0,sizeof cancels);forced_wait=0;
 for(unsigned i=0;i<2;i++){ue_reset(ep+i);uc_reset(client+i);ug_reset(game+i);}
}
void fixture_byte(unsigned i,uint8_t b,uint32_t now){
 active=i;unsigned n=un_receive(rx+i,b);
 if(n==1 && rx[i].data[0]==UN_CANCEL){
  ue_reset(ep+i);uc_reset(client+i);ug_reset(game+i);started[i]=0;cancels[i]++;
  head[i]=tail[i]=0;uint8_t ok=1;un_send(UN_CANCEL_REPLY,&ok,1);return;
 }
 if(n && rx[i].data[0]==UN_INPUT_SLIM_WRITE){ue_input_slim_write(ep+i,client+i,rx[i].data+1,n-1,now);return;}
 if(n && rx[i].data[0]==UN_CHECK_WRITE){checks[i]++;ue_check_write(ep+i,client+i,rx[i].data+1,n-1);return;}
 if(!n || rx[i].data[0]!=UE_REQUEST)return;
 unsigned fresh=rx[i].data[1]!=(uint8_t)ep[i].tag;
 if(fresh && rx[i].data[2]==UE_CHECK){assert(n==11);checks[i]++;}
 if(fresh && rx[i].data[2]==UE_BARRIER)barriers[i]++;
 if(fresh && rx[i].data[2]==UE_CHECK && !forced_wait){
  /* Force a genuine busy CHECK response, including the endpoint's cached
   * WAIT. A new tag must resubmit the unchanged hash before another RUN. */
  UsCheck saved[US_CHECK_SLOTS];memcpy(saved,client[i].services.check,sizeof saved);
  for(unsigned k=0;k<US_CHECK_SLOTS;k++){UsCheck *s=&client[i].services.check[k];s->frame=2000+k;s->mask=1;s->send=0;}
  ue_command(ep+i,game+i,client+i,rx[i].data+1,n-1,now);assert(ep[i].reply[1]==0);forced_wait=1;
  memcpy(client[i].services.check,saved,sizeof saved);
 }else ue_command(ep+i,game+i,client+i,rx[i].data+1,n-1,now);
}
void fixture_poll(uint32_t now){
 if(started[0]&&started[1])for(unsigned i=0;i<2;i++)client[i].state=UC_READY;
 for(unsigned i=0;i<2;i++){
  unsigned j=i^1;active=i;ue_tick(ep+i,client+i,now);
  if(client[i].state==UC_READY){
   client[i].peers[j].last_ok=now;client[i].pace.peer[j].mask=1<<j;client[i].pace.peer[j].seen_at=now;
   client[i].pace.peer[j].samples=4;client[i].pace.peer[j].rtt=50;
  }
  if(ep[i].running){
   client[i].pace.peer[j].mask=1<<j;client[i].pace.peer[j].seen_at=now;client[i].pace.peer[j].frame=ep[j].frame;
   uint32_t floor=client[i].released<client[j].released?client[i].released:client[j].released;
   client[i].history.floor=client[i].acked=floor;
   for(uint32_t f=client[i].released;f<client[j].next;f++){
    UrFrame *v=ur_frame(&client[j].history,f,0);
    if(v && (v->mask&(1<<j))){uint8_t pads[8]={0};memcpy(pads+2*j,v->pads+2*j,2);assert(ur_merge(&client[i].history,f,1<<j,pads));}
   }
  }
  active=i;ue_service(ep+i,game+i,client+i,now);
  uint8_t packet[256],dst[6],from[6]={127,0,0,1,10+i,0};
  int size=uo_next(client+i,now,packet,dst);if(size>0){assert(dst[4]==10+j);(void)ud_receive(client+j,packet,(unsigned)size,from,now);}
 }
}
int fixture_take(unsigned i){if(tail[i]==head[i])return -1;return out[i][tail[i]++&255];}
unsigned fixture_frame(unsigned i){return ep[i].frame;}
unsigned fixture_opcode(unsigned i){return ep[i].request[1];}
unsigned fixture_checks(unsigned i){return checks[i];}
unsigned fixture_desync(unsigned i){return client[i].services.desync;}
unsigned fixture_barriers(unsigned i){return barriers[i];}
unsigned fixture_cancels(unsigned i){return cancels[i];}
unsigned fixture_forced_wait(void){return forced_wait;}
