#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../Authority.c"
#include "../Assets.h"
#undef balls
#undef players
#undef frame
extern uint8_t spi[65536];
static uint8_t selected;
uint8_t Uzenet_LocalMask(void){return selected;}
uint8_t *Uzenet_Workspace(void){static uint8_t body[25];return body;}
void Uzenet_Seal(void){}
void Uzenet_Resume(void){}
void Uzenet_TxWrite(uint8_t at,const void *p,uint8_t n){assert((unsigned)at+n<=128);memcpy(spi+QN_TX_BASE+at,p,n);}
void Uzenet_RxRead(uint8_t at,void *p,uint8_t n){assert((unsigned)at+n<=128);memcpy(p,spi+QN_RX_BASE+at,n);}
typedef struct {WLGame game;uint8_t memory[65536],g[14];} Peer;
static Peer peers[4];static uint8_t current,masks[4],nodes;
static void save(void){
 peers[current].game=wl;memcpy(peers[current].memory,spi,sizeof spi);
 uint8_t a[]={authority_mask,authority_bad,authority_echo,authority_win,authority_confirmed,authority_forecasts,authority_deaths,authority_final,ball_cursor,sound_seq,sound_id,remote_sound,wn_online,authority_dirty};memcpy(peers[current].g,a,sizeof a);
}
static void choose(uint8_t p){
 save();current=p;wl=peers[p].game;memcpy(spi,peers[p].memory,sizeof spi);uint8_t *a=peers[p].g;
 authority_mask=a[0];authority_bad=a[1];authority_echo=a[2];authority_win=a[3];authority_confirmed=a[4];authority_forecasts=a[5];authority_deaths=a[6];authority_final=a[7];ball_cursor=a[8];sound_seq=a[9];sound_id=a[10];remote_sound=a[11];wn_online=a[12];authority_dirty=a[13];selected=authority_mask;
}
static void init(uint8_t count,const uint8_t *mask){
 memset(peers,0,sizeof peers);nodes=count;memcpy(masks,mask,count);current=0;
 for(uint8_t p=0;p<count;p++){current=p;selected=mask[p];memset(spi,0,sizeof spi);WL_Begin((uint8_t[4]){4,4,4,4},17,0);WN_Reset();for(uint8_t s=0;s<4;s++){QClock c={0,0,1,0,1,0,1};SpiRamWriteFrom(0,QA_CLOCK+s*sizeof c,&c,sizeof c);}save();}
 choose(0);Controls_Init();
}
static uint8_t packet(uint8_t source,uint8_t bytes[128]){choose(source);uint8_t n=WarlordsNetBuild();assert(n<=128);memcpy(bytes,spi+QN_TX_BASE,n);return n;}
static void receive(uint8_t source,uint8_t dest,const uint8_t *bytes,uint8_t n){choose(dest);memcpy(spi+QN_RX_BASE,bytes,n);WarlordsNetReceive(masks[source],n);if(authority_bad)fprintf(stderr,"bad packet %u -> %u tick %u\n",source,dest,wl.tick);assert(!authority_bad);}
static void deliver(uint8_t a,uint8_t b){uint8_t bytes[128],n=packet(a,bytes);receive(a,b,bytes,n);}
static void broadcast(void){for(uint8_t a=0;a<nodes;a++)for(uint8_t b=0;b<nodes;b++)if(a!=b)deliver(a,b);}
static void setup_ball(uint8_t owner,uint16_t x,uint16_t y,int16_t vx,int16_t vy){
 for(uint8_t p=0;p<nodes;p++){choose(p);wl.phase=WL_PLAY;wl.ready=0;wl.next_ball=4;memset(wl.balls,0,sizeof wl.balls);wl.balls[0]=(WLBall){x*256u,y*256u,vx,vy,1,255};QBallMeta m;Authority_Read(0,&m);m.owner=owner;Authority_Write(0,&m);}
}
static void handoff(void){
 const uint8_t mask[]={1,2,4,8};
 for(uint8_t target=0;target<4;target++){
  init(4,mask);uint8_t owner=target?0:1;setup_ball(owner,104,104,target==1?-576:target==2?576:0,target==0?-576:target==3?576:0);
  choose(owner);Authority_Retarget(0);QBallMeta m;Authority_Read(0,&m);assert(m.mode==QA_OFFER && m.target==target);
  uint8_t old[128],n=packet(owner,old);receive(owner,target,old,n);assert(WN_Owns(0));
  int16_t x,y;WL_ShieldAt(target,72,&x,&y,0);
  wl.balls[0].x=(x+(target==1?6:target==2?-6:0))*256u;wl.balls[0].y=(y+(target==0?6:target==3?-6:0))*256u;
  WL_AdvanceBall(0,1);assert(wl.balls[0].last==target);WLBall saved=wl.balls[0];
  receive(owner,target,old,n);assert(!memcmp(&saved,&wl.balls[0],sizeof saved));
  for(uint8_t i=0;i<12;i++)broadcast();
  for(uint8_t p=0;p<4;p++){choose(p);Authority_Read(0,&m);assert(m.owner==target && m.epoch==1);}
 }
 puts("PASS handoff: all four trajectory targets own their approaching ball; stale offers cannot undo a saved ball; epochs converge");
}
static void fort_union(void){
 const uint8_t mask[]={1,2,4,8};init(4,mask);uint8_t old[128],oldn=packet(0,old);uint8_t expected[19]={0};
 for(uint8_t p=0;p<4;p++){choose(p);uint8_t used=0;for(uint8_t bit=0;bit<152 && used<6;bit++){
  uint16_t at=WL_DamageTile(bit);uint8_t tile=WL_MapTile(at);if(WL_TileOwner(tile)==p){assert(WL_BreakTile(at,1));expected[bit>>3]|=1u<<(bit&7);used++;}
 }}
 for(uint16_t i=0;i<180;i++){uint8_t a=i%4,b=(i*7+1)%4;if(a!=b && i%5){deliver(a,b);if(i%7==0)deliver(a,b);}}
 for(uint8_t i=0;i<12;i++)broadcast();
 for(uint8_t p=0;p<4;p++){choose(p);assert(!memcmp(wl.damage,expected,19));}
 receive(0,1,old,oldn);assert(!memcmp(wl.damage,expected,19));
 puts("PASS fort convergence: concurrent brick hits, delayed/lost/repeated old masks converge on the same 152-bit union without restoring bricks");
}
static void movement(uint8_t p,int8_t delta){
 uint8_t port=Authority_Port(p);if(WL_Reverse(p))delta=-delta;
 if(p&1){uint8_t v=(delta<0?128:0)|(delta<0?-delta:delta);Controls_Decode(port,0x8000,WL_Horizontal(p)?v:(uint16_t)v<<8);}
 else Controls_Decode(port,delta<0?(WL_Horizontal(p)?BTN_LEFT:BTN_UP):delta>0?(WL_Horizontal(p)?BTN_RIGHT:BTN_DOWN):0,0);
}
static void late_reach(void){
 const uint8_t mask[]={1,2,4,8};
 for(uint8_t target=0;target<4;target++)for(uint8_t close=0;close<2;close++)for(int8_t offset=-16;offset<=16;offset+=16)for(uint8_t wrap=0;wrap<2;wrap++)for(uint8_t slow=0;slow<2;slow++){
  init(4,mask);uint8_t owner=target?0:1;setup_ball(owner,target==1?86:target==2?122:104,target==0?86:target==3?122:104,target==1?-1024:target==2?1024:0,target==0?-1024:target==3?1024:0);
  choose(target);wl.players[target].position=close?64:0;
  uint16_t start=wrap?65520:0;
  if(wrap){wl.tick=start-192;SpiRamWriteU8(0,QA_HISTORY_FULL,1);for(uint8_t t=0;t<192;t++){Authority_History();wl.tick++;}}
  Authority_History();
  /* Delayed viewing time cannot become extra allowed shield travel. */
  for(uint8_t t=0;t<30;t++){movement(target,wl.players[target].position<72?4:0);WN_Tick();}
  QClock clock={0,0,slow?220:40,offset,1,0,1};SpiRamWriteFrom(0,QA_CLOCK+owner*sizeof clock,&clock,sizeof clock);
  QBallWire w={0,QA_OFFER,1,owner,target,(target==1?86u:target==2?122u:104u)*256u,(target==0?86u:target==3?122u:104u)*256u,target==1?-1024:target==2?1024:0,target==0?-1024:target==3?1024:0,start,0x8002,255};
  Authority_Ball(mask[owner],&w,0);assert(WN_Owns(0));uint8_t saved=0;
  for(uint8_t i=0;i<24;i++){movement(target,0);WN_Tick();saved|=wl.balls[0].last==target;}
  if(saved!=close){QReach r;SpiRamReadInto(0,QA_REACH,&r,sizeof r);fprintf(stderr,"late target %u close %u offset %d saved %u reach %u limits %u..%u\n",target,close,offset,saved,r.axis,SpiRamReadU8(0,QA_REACH_LIMIT),SpiRamReadU8(0,QA_REACH_LIMIT+1));}
  assert(saved==close);
 }
 puts("PASS late joypad/mouse approaches: nearby shields save across asymmetric clock uncertainty and tick wrap; delayed viewing cannot manufacture unreachable saves");
}
static void two_local(void){
 const uint8_t mask[]={5,10};init(2,mask);choose(0);uint8_t before0=wl.players[0].position,before2=wl.players[2].position;
 Controls_Decode(0,BTN_RIGHT,0);Controls_Decode(1,0x8000,wl_arena==WL_CLASSIC?3:3u<<8);WN_Tick();assert(wl.players[0].position==before0+4 && wl.players[2].position==before2+3);
 setup_ball(0,104,104,wl_arena==WL_CLASSIC?-576:576,wl_arena==WL_CLASSIC?576:0);choose(0);Authority_Retarget(0);QBallMeta m;Authority_Read(0,&m);assert(m.owner==2 && m.mode==QA_NORMAL);deliver(0,1);Authority_Read(0,&m);assert(m.owner==2);
 puts("PASS two-local consoles: immediate independent analog/joypad axes, shared-capsule ownership and local-seat handoff");
}
static void terminal(void){
 const uint8_t mask[]={1,2,4,8};init(4,mask);
 for(uint8_t p=1;p<4;p++){choose(p);wl.phase=WL_PLAY;wl.alive&=~(1u<<p);WN_RecordDeath(p,0);deliver(p,0);}
 choose(0);wl.phase=WL_PLAY;WN_Tick();assert(authority_win==1 && authority_confirmed==1);
 uint8_t old[128],n=packet(0,old);receive(0,1,old,n);uint8_t old_ack[128],an=packet(1,old_ack);
 choose(3);WL_BreakTile(WL_DamageTile(151),1);receive(0,3,old,n);choose(3);uint8_t bytes[128],size=packet(3,bytes);QHeader h;memcpy(&h,bytes,sizeof h);assert(!h.win);
 receive(3,0,bytes,size);assert(authority_confirmed==1 && !WN_CanFinish());receive(1,0,old_ack,an);assert(authority_confirmed==1);
 for(uint8_t i=0;i<30;i++)broadcast();
 uint8_t damage[19];choose(0);memcpy(damage,wl.damage,19);
 for(uint8_t p=0;p<4;p++){choose(p);assert(wl.phase==WL_OVER && wl.winner==0 && wl.wins[0]==1 && WN_CanFinish() && !memcmp(wl.damage,damage,19));}
 receive(0,3,old,n);assert(WN_CanFinish() && !memcmp(wl.damage,damage,19));
 puts("PASS terminal commit: last in-flight damage invalidates old winner ACKs; all clients agree on final bricks and winner before closing");
}
static void history_budget(void){
 const uint8_t mask[]={1,2,4,8};init(4,mask);choose(1);wl.players[1].position=64;
 for(uint16_t t=64;t<=300;t++){wl.tick=t;Authority_History();}wl.tick=300;
 QClock c={0,0,240,0,1,300,1};SpiRamWriteFrom(0,QA_CLOCK,&c,sizeof c);
 QBallMeta m;Authority_Read(0,&m);m.epoch=7;m.owner=1;Authority_Write(0,&m);
 QReach r={7,2,1,255};SpiRamWriteFrom(0,QA_REACH,&r,sizeof r);SpiRamWriteU16(0,QA_REACH_ORIGIN,200);SpiRamWriteU8(0,QA_REACH_ORIGIN+2,0);SpiRamWriteU8(0,QA_REACH_SCAN+offsetof(QReachScan,active),0);
 authority_forecasts=1;refresh_reach(0,&r);QReachScan scan;SpiRamReadInto(0,QA_REACH_SCAN,&scan,sizeof scan);assert(r.axis==255 && scan.next==95 && scan.last==300);
 refresh_reach(0,&r);QReachScan again;SpiRamReadInto(0,QA_REACH_SCAN,&again,sizeof again);assert(again.next==scan.next);
 for(uint8_t i=0;i<16 && r.axis==255;i++){wl.tick++;authority_forecasts=1;refresh_reach(0,&r);}
 assert(r.axis==0 && SpiRamReadU8(0,QA_REACH_LIMIT)==46 && SpiRamReadU8(0,QA_REACH_LIMIT+1)==82);
 wl.players[1].position=83;assert(!WN_Contact(0,1));wl.players[1].position=72;assert(WN_Contact(0,1));
 puts("PASS history work bound: long-RTT range scans advance at most 16 positions per field without expanding the original reach window");
}
static void classic_network(void){
 WL_SelectArena(WL_CLASSIC);const uint8_t mask[]={1,2,4,8};
 for(uint8_t target=0;target<4;target++)for(uint8_t close=0;close<2;close++){
  init(4,mask);uint8_t owner=target?0:1;
  setup_ball(owner,target&1?112:96,target&2?112:96,target&1?724:-724,target&2?724:-724);
  choose(target);wl.players[target].position=close?64:0;Authority_History();
  for(uint8_t t=0;t<30;t++){movement(target,wl.players[target].position<72?4:0);WN_Tick();}
  QClock c={0,0,40,0,1,0,1};SpiRamWriteFrom(0,QA_CLOCK+owner*sizeof c,&c,sizeof c);
  QBallWire w={0,QA_OFFER,1,owner,target,(target&1?112u:96u)*256,(target&2?112u:96u)*256,target&1?724:-724,target&2?724:-724,0,0x8003,255};
  Authority_Ball(mask[owner],&w,0);uint8_t saved=0;
  for(uint8_t t=0;t<16;t++){movement(target,0);WN_Tick();saved|=wl.balls[0].last==target;}if(saved!=close){QReach r;SpiRamReadInto(0,QA_REACH,&r,sizeof r);fprintf(stderr,"Classic p=%u close=%u saved=%u pos=%u ball=%u,%u last=%u reach=%u range=%u..%u\n",target,close,saved,wl.players[target].position,wl.balls[0].x>>8,wl.balls[0].y>>8,wl.balls[0].last,r.axis,SpiRamReadU8(0,QA_REACH_LIMIT),SpiRamReadU8(0,QA_REACH_LIMIT+1));}assert(saved==close);
 }
 fort_union();two_local();terminal();
 init(4,mask);uint8_t bytes[128],n=packet(0,bytes);choose(1);WL_SelectArena(WL_NEO);memcpy(spi+QN_RX_BASE,bytes,n);WarlordsNetReceive(1,n);assert(authority_bad);
 WL_SelectArena(WL_CLASSIC);puts("PASS Classic networking: four corner defenders, delayed reachable/unreachable saves, damage union, two-local seats, terminal commit and cross-arena rejection");
}
int main(void){setvbuf(stdout,0,_IONBF,0);handoff();fort_union();two_local();late_reach();terminal();history_budget();classic_network();return 0;}
