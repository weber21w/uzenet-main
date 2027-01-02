/* Four real AVR UART links terminate in the production firmware endpoint.
 * Only Room membership and the UDP carrier are deterministic local fixtures. */
#include "un_endpoint.h"
#include "un_oob.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static UnEndpoint ep[4];static UrClient client[4];static UrGame game[4];static UnRx rx[4];
static unsigned active,head[4],tail[4],started[4];
static unsigned delay_ms,jitter_ms,loss_percent,hold_until,packets,dropped,delivered,duplicates,reordered;
static uint8_t out[4][4096];static uint32_t sequence[4],rng;
static unsigned saved[4],late_offer_consumed;
typedef struct {unsigned due,to,n,used;uint8_t data[72];} Packet;
static Packet queue[2048];
static uint32_t random32(void){rng=rng*1664525u+1013904223u;return rng;}
void un_put(uint8_t b){assert(head[active]-tail[active]<4096);out[active][head[active]++&4095]=b;}
int us_profile_read(uint8_t local,uint8_t text[24]){(void)local;(void)text;return 0;}
uint8_t ue_start(const uint8_t cfg[19],uint32_t now){
 assert(!memcmp(cfg,"WARLORD2",8) && cfg[16]==1 && cfg[17]==4 && cfg[18]==2);
 UrClient *c=client+active;assert(ur_history_init(&c->history,15,1<<active,2));
 c->peer=active;c->protocol=UR_PROFILE;c->match[0]=71;c->state=UC_READY;c->last_rx=now;c->seed[0]=17;
 memcpy(c->config,cfg,19);
 for(unsigned j=0;j<4;j++)if(j!=active){c->peers[j].known=1;c->peers[j].mask=1<<j;}
 started[active]=1;return 0;
}
uint8_t ue_stop(UrClient *c,uint8_t begin,uint32_t now){(void)now;if(begin){uc_restart(c);started[active]=0;}return 1;}
void fixture_reset(unsigned delay,unsigned jitter,unsigned loss){
 memset(ep,0,sizeof ep);memset(client,0,sizeof client);memset(game,0,sizeof game);memset(rx,0,sizeof rx);
 memset(head,0,sizeof head);memset(tail,0,sizeof tail);memset(started,0,sizeof started);memset(sequence,0,sizeof sequence);memset(queue,0,sizeof queue);
 memset(saved,0,sizeof saved);late_offer_consumed=0;
 delay_ms=delay;jitter_ms=jitter;loss_percent=loss;hold_until=packets=dropped=delivered=duplicates=reordered=0;rng=0x514e4554;
 for(unsigned i=0;i<4;i++){ue_reset(ep+i);uc_reset(client+i);ug_reset(game+i);}
}
void fixture_byte(unsigned i,uint8_t b,uint32_t now){
 active=i;unsigned n=un_receive(rx+i,b);
 if(n){
  if(n==1 && rx[i].data[0]==UN_CANCEL){ue_cancel_control(ep+i,game+i,client+i,now);return;}
  if(rx[i].data[0]!=UE_REQUEST){fprintf(stderr,"Unexpected UART record node=%u now=%u kind=%u size=%u\n",i,now,rx[i].data[0],n);return;}
  /* NEXT releases a complete capsule only after the real ROM accepted it.
   * Count old incoming offers consumed after that ROM's local reflection. */
  UnEndpoint *e=ep+i;
  if(saved[i] && rx[i].data[1]==(uint8_t)(e->tag+1) && rx[i].data[2]==UE_CHAT_NEXT && e->read_peer<4){
   UoPeer *p=&client[i].oob.peer[e->read_peer];
   if(e->read_offset+e->read_count==p->rx_total && p->rx_total>=35){
    unsigned at=25+(p->data[24]?19:0)+3*p->data[1];
    for(unsigned b=0;b<p->data[2] && at+19<=p->rx_total;b++,at+=19)
     if(p->data[at]==0 && p->data[at+1]==1 && p->data[at+4]!=i && p->data[at+5]==i &&
        p->data[at+2]==1 && !p->data[at+3])late_offer_consumed++;
   }
  }
  ue_command(ep+i,game+i,client+i,rx[i].data+1,n-1,now);
 }
}
void fixture_saved(unsigned seat){assert(seat<4);saved[seat]=1;}
void fixture_hold(unsigned until){hold_until=until;}
static void enqueue(unsigned to,const uint8_t *data,unsigned n,unsigned due){
 unsigned slot=0;while(slot<2048 && queue[slot].used)slot++;assert(slot<2048);
 queue[slot]=(Packet){.due=due,.to=to,.n=n,.used=1};memcpy(queue[slot].data,data,n);
}
void fixture_poll(uint32_t now){
 for(unsigned i=0;i<4;i++)if(started[i]){
  active=i;client[i].last_rx=now;uint8_t p[72],dest[6];
  if(uo_next(client+i,now,p,dest)){
   unsigned to=0;while(to<4 && p[22]!=(1u<<to))to++;assert(to<4 && to!=i);
   UrReplay check={0};assert(ur_open(p,UR_SIZE(p),client[i].key,6,client[i].match,&check));
   uint8_t v[72];unsigned type=p[4]==UR_OOB?UR_OOB_FROM:UR_OOB_ACK_FROM;
   assert(ur_seal(v,client[to].key,7,client[to].match,to,type,++sequence[to],ur_get32(p+18),(i<<4)|(1u<<i),p[23],p+24));
   packets++;
   if(now<hold_until || random32()%100<loss_percent)dropped++;
   else{
    unsigned due=now+delay_ms+(jitter_ms?random32()%(jitter_ms+1):0);
    enqueue(to,v,UR_SIZE(v),due);
    if(packets%19==0){enqueue(to,v,UR_SIZE(v),due+37);duplicates++;}
   }
  }
  ue_service(ep+i,game+i,client+i,now);
 }
 for(unsigned slot=0;slot<2048;slot++)if(queue[slot].used && queue[slot].due<=now){
  Packet *p=queue+slot;for(unsigned s=0;s<2048;s++)if(queue[s].used && queue[s].to==p->to &&
    (int32_t)(ur_get32(p->data+14)-ur_get32(queue[s].data+14))>0 && queue[s].due>now){reordered++;break;}
  (void)uc_receive(client+p->to,p->data,p->n,now);p->used=0;delivered++;
 }
}
int fixture_take(unsigned i){if(tail[i]==head[i])return -1;return out[i][tail[i]++&4095];}
unsigned fixture_stat(unsigned i){unsigned stats[]={packets,dropped,delivered,duplicates,reordered,late_offer_consumed};assert(i<6);return stats[i];}
