/* Actual game + UART codec + module endpoint + reliable owner snapshots. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "rcf1_netplay.h"
#include "un_endpoint.h"
#include "un_snapshot.h"
RcpCar phys[4];RcpProgress race_prog[4];RcpResults results;RcpFrontend ui;uint8_t human_mask;
typedef struct {RcpCar car[4];RcpProgress progress[4];RcpResults result;RcpFrontend front;RcpSeries series;uint8_t humans;} Game;
static Game states[4];static RcpOnline net[4];static UnEndpoint ep[4];static UrClient client[4];static UrGame game[4];static UnRx rx[4];
static uint8_t bytes[4][256],names[4][32];static unsigned head[4],tail[4],started[4];
static unsigned active,players,now,drop,dropped,phase,epoch,ready,finished,roster_seq[4];
static unsigned resets,blackout,reorder_roster,roster_after,reordered_config;
static unsigned snapshot_uploads;
static void load(unsigned i){active=i;memcpy(phys,states[i].car,sizeof phys);memcpy(race_prog,states[i].progress,sizeof race_prog);results=states[i].result;ui=states[i].front;rcp_series=states[i].series;human_mask=states[i].humans;}
static void save(unsigned i){memcpy(states[i].car,phys,sizeof phys);memcpy(states[i].progress,race_prog,sizeof race_prog);states[i].result=results;states[i].front=ui;states[i].series=rcp_series;states[i].humans=human_mask;}
void um_drive(uint8_t low){(void)low;}uint8_t um_pin(void){return 1;}void RcpOnlineUartStart(void){}
void RcpOnlineUartReset(void){resets++;}
uint16_t RcpOnlineTime(void){return now;}uint8_t RcpOnlineFree(void){return 31;}
int16_t RcpOnlineRead(void){return head[active]==tail[active]?-1:bytes[active][tail[active]++&255u];}
void RcpSpiWrite(uint32_t at,uint16_t count,const uint8_t *p){assert(at>=RCP_NAMES_SPI && at+count<=RCP_NAMES_SPI+32);memcpy(names[active]+at-RCP_NAMES_SPI,p,count);}
void un_put(uint8_t b){if(drop || blackout)return;assert(head[active]-tail[active]<256);bytes[active][head[active]++&255u]=b;}
int us_profile_read(uint8_t local,uint8_t text[24]){(void)local;memcpy(text,"RACER",5);return 5;}
uint8_t ue_start(const uint8_t cfg[19],uint32_t at){
 (void)at;assert(cfg[16]==1 && cfg[17]==4 && cfg[18]==33);started[active]=1;
 UrClient *c=client+active;ur_history_init(&c->history,15,1u<<active,1);c->protocol=8;c->state=UC_READY;c->peer=active;
 memcpy(c->config,cfg,19);
 c->lobby.active=(1u<<players)-1;c->lease_ms=3600000;
 for(unsigned i=0;i<4;i++){c->oob.peer[i].mask=c->service.peer[i].mask=1u<<i;if(i!=active && i<players){UrPeer *p=c->peers+i;p->known=p->active=1;p->mask=1u<<i;p->address[0]=127;p->address[3]=1;p->address[4]=10+i;memcpy(p->candidate,p->address,6);}}
 return 0;
}
uint8_t um_write(uint8_t b){
 unsigned n=un_receive(rx+active,b);if(n){unsigned op=rx[active].data[2];assert(op!=UE_EXCHANGE && op!=UE_REPLAY_READ);
 if(!active && !dropped && op==UE_SNAPSHOT){drop=dropped=1;}
 if(rx[active].data[0]==UN_SNAPSHOT_WRITE){snapshot_uploads++;ue_snapshot_write(ep+active,client+active,rx[active].data+1,n-1,now);}
 else ue_command(ep+active,game+active,client+active,rx[active].data+1,n-1,now);
 drop=0;}
 return 1;
}
static void poll(void){
 for(unsigned i=0;i<players;i++)if(started[i]){
  active=i;UrClient *c=client+i;
  if(c->lobby.waiting){
   unsigned a=c->lobby.action;assert(c->lobby.expected==epoch);
   if(a==1){assert(!i && !phase);phase=1;epoch++;ready=finished=0;if(reorder_roster)roster_after=now+350;}
   else if(a==2){ready|=1u<<i;if(ready==(1u<<players)-1)phase=2;}
   else if(a==3){finished|=1u<<i;if(finished==(1u<<players)-1)phase=0;}
  }
  unsigned late=reorder_roster && i==1 && now<roster_after;
  unsigned visible_epoch=late?0:epoch;
  uint8_t body[8]={(1u<<players)-1,0,late?0:phase,phase==1?ready:finished,visible_epoch,visible_epoch>>8,0,0},wire[72];
  assert(ur_seal(wire,c->key,1,c->match,i,UR_ROSTER,++roster_seq[i],c->lobby.waiting?c->lobby.request:0,0,1,body));
  assert(uc_receive(c,wire,48,now));
  if(late && (uo_pending(c)&1u) && c->oob.peer[0].data[2]==RCP_NET_CONFIG)reordered_config++;
  ue_tick(ep+i,c,now);uint8_t dst[6],from[6]={127,0,0,1,10+i,0};
  for(unsigned j=0;j<players;j++)c->peers[j].last_ok=now;
  if(uo_next(c,now,wire,dst))assert(ud_receive(client+dst[4]-10,wire,UR_SIZE(wire),from,now));
  if(head[i]==tail[i])ue_service(ep+i,game+i,c,now);
 }
}
static void run(unsigned count){
 players=count;now=drop=dropped=phase=epoch=ready=finished=0;
 memset(states,0,sizeof states);memset(head,0,sizeof head);memset(tail,0,sizeof tail);memset(started,0,sizeof started);memset(rx,0,sizeof rx);memset(roster_seq,0,sizeof roster_seq);
 for(unsigned i=0;i<players;i++){uc_reset(client+i);ue_reset(ep+i);ug_reset(game+i);load(i);ui.mode=RCP_MODE_NET;ui.screen=RCP_UI_WAIT;RcpOnlineBegin(net+i,4);net[i].serial.phase=UM_READY;save(i);}
 unsigned racing[4]={0};
 for(unsigned tick=0;tick<9000;tick++){
  now+=17;poll();
  for(unsigned i=0;i<players;i++){
   load(i);RcpOnline *s=net+i;
   assert(s->stage!=RCP_NET_ERROR);
   if(!i && s->stage==RCP_NET_LOBBY && !s->ready){s->track=64;RcpOnlineReady(s,2);}
   if(ui.screen==RCP_UI_CAR && s->seen==15 && tick>350){
    uint8_t out[4];assert(RcpOnlineTick(s,0,out));
    if(!(rcp_series.ready&(1u<<i))){assert(RcpSeriesApply(i,32u<<(i%3)));assert(RcpSeriesApply(i,8));}
    if(rcp_series.ready==15 && RcpOnlineLoaded(s)){ui.screen=RCP_UI_RACE;racing[i]=1;RcpResultsStart(&results);}
   }
   if(racing[i]){
    uint8_t pads[4];assert(RcpOnlineTick(s,4,pads));assert(pads[i]==4);
   }
   if(racing[i] && tick<7000)for(unsigned car=0;car<4;car++)if(RcpOnlineOwned(s)&(1u<<car)){
    phys[car].x=100+(tick+100*car)%700;phys[car].y=100+100*car;phys[car].speed=45;phys[car].heading=64*car;race_prog[car].wp=tick%237;race_prog[car].lap=2;
   }
   if(!(i==1 && tick>=1800 && tick<1812)){
    unsigned before=snapshot_uploads;
    RcpOnlineService(s);
    if(racing[i]){RcpOnlineService(s);RcpOnlineService(s);}
    assert(snapshot_uploads-before<=1); /* idle pumping never duplicates a capture */
   }
   assert(s->stage!=RCP_NET_ERROR);save(i);
  }
 }
 assert(!reorder_roster || reordered_config);
 if(!dropped || phase!=2)for(unsigned j=0;j<players;j++)fprintf(stderr,"run ended players=%u peer=%u dropped=%u phase=%u stage=%u ui=%u ready=%u fence=%u seen=%u car_ready=%u sync=%u pending=%u op=%u epoch=%u cfg=%u/%u/%u\n",players,j,dropped,phase,net[j].stage,states[j].front.screen,net[j].ready,net[j].fence,net[j].seen,states[j].series.ready,net[j].sync,net[j].serial.pending,net[j].op,net[j].epoch,net[j].track,net[j].round,net[j].difficulty);
 assert(dropped && phase==2);
 for(unsigned i=0;i<players;i++){
  assert(racing[i]);for(unsigned car=0;car<4;car++){
   unsigned owner=car<players?car:0;
   if(states[i].car[car].x!=states[owner].car[car].x)fprintf(stderr,"snapshot mismatch players=%u receiver=%u car=%u got=%u expected=%u unread=%x received=%u phase=%u pending=%u\n",players,i,car,states[i].car[car].x,states[owner].car[car].x,client[i].snapshots.unread,client[i].snapshots.received[car],client[i].lobby.phase,client[owner].snapshots.pending[car]);
   assert(states[i].car[car].x==states[owner].car[car].x);
   assert(states[i].series.car[car].engine_level==states[owner].series.car[car].engine_level);
  }
 }
 puts(count==1?"PASS solo online start with three CPUs":"PASS owner snapshots, setup inheritance, readiness, lost-reply retry and slow receiver");
}
static void waiting(void){
 active=0;ui.mode=RCP_MODE_NET;ui.screen=RCP_UI_WAIT;now=resets=0;
 RcpOnlineBegin(net,4);
 /* No module attached: repeated entry failures must remain cancellable WAIT,
  * including after the 16-bit transport clock wraps. */
 for(now=0;now<70000;now+=17){RcpOnlineService(net);assert(net->stage==RCP_NET_CONNECT);}
 assert(resets>15);
 /* An entered module which loses every reply for over five seconds recovers
  * using a new session once delivery resumes. */
 players=1;now=0;head[0]=tail[0]=0;memset(rx,0,sizeof rx);
 uc_reset(client);ue_reset(ep);ug_reset(game);blackout=1;
 RcpOnlineBegin(net,4);net->serial.phase=UM_READY;
 for(now=0;now<12000;now+=17){
  if(now>8000)blackout=0;
  RcpOnlineService(net);
  /* Entry pin timing is exercised by the AVR harness; emulate its completion. */
  if(net->serial.phase==UM_HIGH)net->serial.phase=UM_READY;
  assert(net->stage!=RCP_NET_ERROR);
 }
 assert(net->stage==RCP_NET_LOBBY && net->local==1);
 /* Next GP round keeps earned state; a fresh round-zero configuration clears
  * it even when received directly from the previous analysis screen. */
 net->local=1;net->mask=15;ui.screen=RCP_UI_ANALYSIS;
 memset(&rcp_series,0,sizeof rcp_series);rcp_series.credit[0]=25;
 assert(RcpSeriesApply(0,32));results.points[0]=42;
 uint8_t config[14]={RCP_NET_CONFIG,0,1,64,1};
 RcpOnlineApply(net,config);
 assert(rcp_series.credit[0]==23 && RcpSeriesLevel(0,0)==1 && results.points[0]==42);
 ui.screen=RCP_UI_POSTMENU;config[4]=2;RcpOnlineApply(net,config);
 assert(rcp_series.credit[0]==23 && RcpSeriesLevel(0,0)==1 && results.points[0]==42);
 ui.screen=RCP_UI_ANALYSIS;config[4]=0;RcpOnlineApply(net,config);
 assert(rcp_series.credit[0]==2 && !RcpSeriesLevel(0,0) && !results.points[0]);
 /* Once a race has started, a real transport failure is still reported. */
 ui.screen=RCP_UI_RACE;net->serial.phase=UM_HIGH;net->serial.started=now-2001;
 RcpOnlineService(net);assert(net->stage==RCP_NET_ERROR);
 puts("PASS persistent lobby waiting, clock wrap, lost-response reconnect, later recovery and in-race errors");
}
static void menu_packets(void){
 RcpOnline s={0};s.serial.phase=UM_HIGH;assert(RcpOnlineWaitState(&s)==0);
 s.serial.phase=UM_FAULT;assert(RcpOnlineWaitState(&s)==5);
 s.serial.phase=UM_READY;assert(RcpOnlineWaitState(&s)==6);
 s.stage=RCP_NET_LOBBY;s.local=1;assert(RcpOnlineWaitState(&s)==1);
 s.local=2;assert(RcpOnlineWaitState(&s)==2);
 s.phase=2;assert(RcpOnlineWaitState(&s)==3);s.phase=1;assert(RcpOnlineWaitState(&s)==4);
 memset(&rcp_series,0,sizeof rcp_series);ui.screen=RCP_UI_CAR;ui.dirty=0;
 uint8_t v[14]={RCP_NET_SETUP,0,0,0,0,2};
 RcpOnlineApply(&s,v);assert(ui.dirty==RCP_UI_DIRTY_DATA);
 ui.dirty=0;RcpOnlineApply(&s,v);assert(!ui.dirty);
 v[13]=128;RcpOnlineApply(&s,v);assert(ui.dirty==RCP_UI_DIRTY_DATA);
 ui.dirty=0;RcpOnlineApply(&s,v);assert(!ui.dirty);
 v[0]|=1;v[5]=7;RcpOnlineApply(&s,v);assert(!ui.dirty);
 /* A replayed CONFIG cannot blank the menu/reset its cursor or readiness. */
 s.stage=RCP_NET_PLAY;s.round=0;s.track=64;s.difficulty=2;
 ui.screen=RCP_UI_CAR;ui.cursor=2;ui.dirty=0;s.seen=15;s.fence=2;
 uint8_t config[14]={RCP_NET_CONFIG,0,2,64,0};
 RcpOnlineApply(&s,config);assert(!ui.dirty && ui.cursor==2 && s.seen==15 && s.fence==2);
 /* Once inherited, local setup is authoritative even if a stale echo comes
  * back after a purchase. All batch transmissions include the local car. */
 rcp_series.local=1;s.local=2;rcp_series.credit[1]=0;v[0]=RCP_NET_SYNC|1;v[5]=2;
 RcpOnlineApply(&s,v);assert(!ui.dirty && !rcp_series.credit[1]);
 ui.screen=RCP_UI_RACE;uint8_t batch[22];assert(RcpOnlineCapture(&s,batch)==11 && (batch[0]&3u)==1);
 s.local=1;s.mask=3;rcp_series.local=0;
 for(unsigned i=0;i<16;i++)assert(RcpOnlineCapture(&s,batch)==22 && (batch[0]&3u)==0 && (batch[11]&3u)>=2);
 puts("PASS actual connection/host/race wait states and duplicate/remote setup packets do not redraw local menu");
}
static void race_timestamps(void){
 RcpOnline s={0};s.local=1;s.mask=15;rcp_series.local=0;
 memset(&results,0,sizeof results);RcpResultsStart(&results);
 ui.screen=RCP_UI_RACE;results.clock=200;results.start[0]=150;results.best[0]=60;
 uint8_t batch[22],record[14];uint16_t total;
 assert(RcpOnlineCapture(&s,batch)==11 && un_snapshot_unpack(record,batch));
 memcpy(&total,record+10,2);assert(!total); /* lap start is never a finish */
 results.done=1;results.total[0]=234;
 assert(RcpOnlineCapture(&s,batch)==11 && un_snapshot_unpack(record,batch));
 memcpy(&total,record+10,2);assert(total==234);
 results.done=0;results.start[0]=150;record[10]=record[11]=0;
 RcpOnlineApply(&s,record);assert(!results.done && results.start[0]==150);
 record[10]=234;RcpOnlineApply(&s,record);assert(results.done==1 && results.total[0]==234);
 puts("PASS shared lap/finish storage never transmits an unfinished lap as a finish");
}
int main(void){race_timestamps();menu_packets();waiting();run(1);reorder_roster=1;run(2);reorder_roster=0;run(3);run(4);return 0;}
