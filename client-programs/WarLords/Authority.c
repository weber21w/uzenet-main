#include <string.h>
#include <stddef.h>
#include <limits.h>
#include <spiram.h>
#include "WarLords.h"
#include "Authority.h"
#include "Uzenet.h"
#include "Flight.h"
#include "Controls.h"
#define frame wl.tick
#define balls wl.balls
#define players wl.players
#define QA_DEATH 0x3600
#define QA_DEATH_VALID 0x3640
#define QA_TERMINAL 0x3660
#define QA_RX_MASK 0x3680
#define QA_TERMINAL_TICK 0x36b0
#define QA_REACH_ORIGIN 0x36c0
#define QA_SENT_MASK 0x3700
#define QA_BASE 0x2000
#define QA_PENDING 0x2200
#define QA_CLOCK 0x2300
#define QA_PLAYER 0x2400
#define QA_OFFER_BASE 0x2600
#define QA_HISTORY 0x2800
#define QA_REACH 0x3500
#define QA_TRAVEL 0x3540
#define QA_OFFER_TRAVEL 0x3544
#define QA_PROTOCOL 9
#define QA_REACH_LIMIT 0x3720
#define QA_HISTORY_FULL 0x3730
#define QA_REACH_SCAN 0x3740
#define QA_NORMAL 0
#define QA_OFFER 1
#define QA_AWAIT 2
#define QA_NONE 255
#define QA_PACKED __attribute__((packed))
typedef struct QA_PACKED {
    uint8_t version,players_count,ball_count,win;
    uint16_t tick;
    uint8_t echo_seat;
    uint16_t echo_sent,echo_received,ack[4];
    uint8_t sound_seq,sound_id,death_count,death_ack,confirmed,flags;
} QHeader;
typedef struct QA_PACKED {uint8_t seat,axis,lives;} QPlayerWire;
typedef struct QA_PACKED {
    uint8_t id,mode;uint16_t epoch;uint8_t owner,target;
    uint16_t x,y;int16_t vx,vy;uint16_t tick,timer;uint8_t last;
} QBallWire;
typedef struct QA_PACKED {
    uint16_t epoch,stamp,state_tick;
    uint8_t owner,target,mode,acks;
    uint16_t offer_tick;
    int16_t path_vx,path_vy;
    uint16_t relay_epoch,relay_tick;uint8_t relay,relay_owner,relay_target,relay_acks;
} QBallMeta;
typedef struct QA_PACKED {uint8_t valid,source;QBallWire wire;} QPending;
typedef struct QA_PACKED {uint16_t sent,received,best; int16_t offset;uint8_t valid;uint16_t synced;uint8_t seen;} QClock;
typedef struct QA_PACKED {uint16_t tick,arrival;uint8_t axis,target,valid,heard;} QPeer;
typedef struct QA_PACKED {uint16_t tick;uint8_t axis[4];} QHistory;
typedef struct QA_PACKED {uint16_t epoch,travel;uint8_t owner,axis;} QReach;
typedef struct QA_PACKED {uint16_t epoch,next,last;uint8_t min,max,active;} QReachScan;

typedef struct QA_PACKED {uint8_t seat,ball;uint16_t x,y;int16_t vx,vy;} QDeath;
typedef char header_fits[(sizeof(QHeader)<=25)?1:-1];
typedef char batch_fits[(sizeof(QHeader)+19+2*sizeof(QPlayerWire)+4*sizeof(QBallWire)<=128)?1:-1];
uint8_t wn_online;
static uint8_t authority_mask,authority_bad,authority_echo,authority_win,authority_confirmed,authority_forecasts;
static uint8_t authority_deaths,authority_final,ball_cursor,sound_seq,sound_id,remote_sound,authority_dirty;
void WN_DamageChanged(void){authority_dirty=15;}
static void Authority_Read(uint8_t b,QBallMeta *m){SpiRamReadInto(0,QA_BASE+b*sizeof *m,m,sizeof *m);}
static void Authority_Write(uint8_t b,const QBallMeta *m){SpiRamWriteFrom(0,QA_BASE+b*sizeof *m,(void*)m,sizeof *m);}
uint8_t WN_Local(uint8_t p){return !wn_online || (authority_mask&(1u<<p));}
static uint8_t Authority_Local(uint8_t p){return WN_Local(p);}
static uint8_t Authority_Owns(uint8_t b){
 if(!wn_online)return 1;uint8_t f[3];SpiRamReadInto(0,QA_BASE+b*sizeof(QBallMeta)+offsetof(QBallMeta,owner),f,3);
 return f[2]==QA_NORMAL && WN_Local(f[0]);
}
uint8_t WN_Owns(uint8_t b){return Authority_Owns(b);}
static uint8_t Authority_Port(uint8_t p){uint8_t port=0;for(uint8_t i=0;i<p;i++)if(authority_mask&(1u<<i))port++;return port;}
static void Authority_History(void){QHistory h;h.tick=frame;for(uint8_t p=0;p<4;p++)h.axis[p]=players[p].position;SpiRamWriteFrom(0,QA_HISTORY+(frame&511u)*sizeof h,&h,sizeof h);if(frame==511)SpiRamWriteU8(0,QA_HISTORY_FULL,1);}
static void refresh_reach(uint8_t b,QReach *r){
 if(r->axis!=255)return;
 uint8_t lo=0,hi=WL_PATH_END;
 if(r->travel<36){
  QReachScan scan;uint16_t at=QA_REACH_SCAN+b*sizeof scan;
  SpiRamReadInto(0,at,&scan,sizeof scan);
  if(!scan.active || scan.epoch!=r->epoch){
   uint8_t source=SpiRamReadU8(0,QA_REACH_ORIGIN+b*3+2);QClock c;
   SpiRamReadInto(0,QA_CLOCK+source*sizeof c,&c,sizeof c);if(!c.valid || c.best>240)return;
   uint16_t origin=SpiRamReadU16(0,QA_REACH_ORIGIN+b*3)-c.offset,radius=(c.best+1)/2+1;
   scan.epoch=r->epoch;scan.next=origin-radius;scan.last=origin+radius;
   if((int16_t)(scan.last-frame)>0)scan.last=frame;
   if(frame<512 && !SpiRamReadU8(0,QA_HISTORY_FULL) && (int16_t)scan.next<0)scan.next=0;
   if((int16_t)(scan.last-scan.next)<0){r->axis=254;SpiRamWriteFrom(0,QA_REACH+b*sizeof *r,r,sizeof *r);return;}
   scan.min=WL_PATH_END;scan.max=0;scan.active=1;
  }
  if(!authority_forecasts)return;authority_forecasts--;
  /* A broad uncertainty interval must not monopolize foreground input.
   * Scan at most 16 historical positions per field, sharing the ray budget. */
  for(uint8_t budget=16;budget && (int16_t)(scan.last-scan.next)>=0;budget--,scan.next++){
   uint16_t tick=scan.next;int16_t age=(int16_t)(frame-tick);
   if(age<0 || (uint16_t)age>=512){r->axis=254;break;}
   QHistory h;SpiRamReadInto(0,QA_HISTORY+(tick&511u)*sizeof h,&h,sizeof h);
   uint8_t axis;
   if(h.tick==tick)axis=h.axis[r->owner];else if(tick==frame)axis=players[r->owner].position;else{r->axis=254;break;}
   if(axis<scan.min)scan.min=axis;if(axis>scan.max)scan.max=axis;
  }
  if(r->axis!=254 && (int16_t)(scan.last-scan.next)>=0){SpiRamWriteFrom(0,at,&scan,sizeof scan);return;}
  if(r->axis!=254){
   uint16_t reach=(r->travel+2)*WL_SPEED+2;
   lo=scan.max>reach?scan.max-reach:0;hi=scan.min+reach<WL_PATH_END?scan.min+reach:WL_PATH_END;r->axis=lo<=hi?0:254;
  }
  SpiRamWriteU8(0,at+offsetof(QReachScan,active),0);
 }else r->axis=0;
 SpiRamWriteU8(0,QA_REACH_LIMIT+b*2,lo);SpiRamWriteU8(0,QA_REACH_LIMIT+b*2+1,hi);
 SpiRamWriteFrom(0,QA_REACH+b*sizeof *r,r,sizeof *r);
}
static uint8_t Authority_Reach(uint8_t b,uint8_t p){
 QReach r;SpiRamReadInto(0,QA_REACH+b*sizeof r,&r,sizeof r);
 if(r.owner!=p || r.epoch!=SpiRamReadU16(0,QA_BASE+b*sizeof(QBallMeta)))return 1;
 refresh_reach(b,&r);if(r.axis>WL_PATH_END)return 0;
 uint8_t axis=players[p].position;return axis>=SpiRamReadU8(0,QA_REACH_LIMIT+b*2) && axis<=SpiRamReadU8(0,QA_REACH_LIMIT+b*2+1);
}
uint8_t WN_Contact(uint8_t b,uint8_t p){
 if(!WN_Local(p) || !Authority_Reach(b,p))return 0;
 SpiRamWriteU8(0,QA_REACH+b*sizeof(QReach)+offsetof(QReach,owner),255);return 1;
}
static uint8_t Authority_Threat(uint8_t b){
 WFlight f={balls[b].x,balls[b].y,balls[b].vx,balls[b].vy};uint16_t ticks=36;
 uint8_t p=Flight_Arrival(f,15,&ticks);SpiRamWriteU8(0,QA_TRAVEL+b,ticks>36?36:ticks);return p;
}
void WN_Reset(void){
 wn_online=1;authority_mask=Uzenet_LocalMask();authority_bad=authority_echo=authority_win=authority_confirmed=authority_deaths=authority_final=ball_cursor=sound_seq=sound_id=remote_sound=0;authority_forecasts=1;authority_dirty=15;
 for(uint16_t at=0;at<512u*sizeof(QHistory);at++)SpiRamWriteU8(0,QA_HISTORY+at,0);
 for(uint8_t at=0;at<4*sizeof(QReach);at++)SpiRamWriteU8(0,QA_REACH+at,255);
 for(uint8_t i=0;i<WL_DAMAGE_BYTES;i++)SpiRamWriteU8(0,QA_SENT_MASK+i,0);
 SpiRamWriteU8(0,QA_HISTORY_FULL,0);Authority_History();SpiRamWriteU8(0,QA_TERMINAL_TICK+2,0);
 for(uint8_t p=0;p<4;p++){
  QClock c;memset(&c,0,sizeof c);c.best=65535;SpiRamWriteFrom(0,QA_CLOCK+p*sizeof c,&c,sizeof c);
  QPeer peer;memset(&peer,0,sizeof peer);peer.axis=peer.target=72;SpiRamWriteFrom(0,QA_PLAYER+p*sizeof peer,&peer,sizeof peer);SpiRamWriteU8(0,QA_DEATH_VALID+p,0);
 }
 for(uint8_t b=0;b<4;b++){
  QBallMeta m;memset(&m,0,sizeof m);m.target=255;m.acks=15;m.path_vx=INT16_MIN;Authority_Write(b,&m);
  SpiRamWriteU8(0,QA_PENDING+b*sizeof(QPending),0);
 }
}
static uint16_t Authority_Age(uint8_t source,uint16_t tick){
    QClock c;SpiRamReadInto(0,QA_CLOCK+source*sizeof c,&c,sizeof c);
    if(!c.valid)return 0;
    int16_t age=(int16_t)(frame-(uint16_t)(tick-c.offset));
    return age<0?0:age>120?120:(uint16_t)age;
}
static void Authority_Clock(uint8_t source,const QHeader *h){
    QClock c;SpiRamReadInto(0,QA_CLOCK+source*sizeof c,&c,sizeof c);
    c.sent=h->tick;c.received=frame;c.seen=1;
    if((uint16_t)(frame-c.synced)>120)c.best=65535;
    if(h->echo_seat<4 && Authority_Local(h->echo_seat)){
        int16_t rtt=(int16_t)(frame-h->echo_sent)-(int16_t)(h->tick-h->echo_received);
        if(rtt>=0 && rtt<=240 && (!c.valid || (uint16_t)rtt<=c.best)){
            c.offset=((int16_t)(h->echo_received-h->echo_sent)+(int16_t)(h->tick-frame))/2;
            c.best=rtt;c.valid=1;c.synced=frame;
        }
    }
    SpiRamWriteFrom(0,QA_CLOCK+source*sizeof c,&c,sizeof c);
}
static __attribute__((noinline)) void Authority_Retarget(uint8_t b){
    QBallMeta m;Authority_Read(b,&m);
    if(m.mode!=QA_NORMAL || !Authority_Local(m.owner) || m.state_tick!=frame)return;
    if(authority_dirty&(1u<<b))m.path_vx=INT16_MIN;
    if(m.path_vx!=balls[b].vx || m.path_vy!=balls[b].vy || m.path_vx==INT16_MIN){
        /* Ray forecasts use divisions. Stagger simultaneous velocity changes
         * instead of allowing four forecasts to steal a controller field. */
        if(balls[b].vx || balls[b].vy){
            if(!authority_forecasts)return;
            authority_forecasts--;
        }
        m.path_vx=balls[b].vx;m.path_vy=balls[b].vy;
        m.target=balls[b].vx||balls[b].vy?Authority_Threat(b):0;
    }
    authority_dirty&=~(1u<<b);
    if(m.target<4 && m.target!=m.owner && m.acks==15 && !m.relay){
        if(Authority_Local(m.target)){m.owner=m.target;m.epoch++;m.acks=authority_mask;m.stamp=frame;}
        else{m.mode=QA_OFFER;m.relay=1;m.relay_epoch=m.epoch+1;m.relay_owner=m.owner;m.relay_target=m.target;m.relay_tick=frame;m.relay_acks=authority_mask;SpiRamWriteU8(0,QA_OFFER_TRAVEL+b,SpiRamReadU8(0,QA_TRAVEL+b));SpiRamWriteFrom(0,QA_OFFER_BASE+b*sizeof(WLBall),&balls[b],sizeof(WLBall));m.offer_tick=frame;m.acks=authority_mask;}
    }
    Authority_Write(b,&m);
}
static void demand(uint8_t b,uint8_t p){
 QBallMeta m;Authority_Read(b,&m);if(m.mode!=QA_NORMAL || !WN_Local(m.owner))return;
 m.target=p;m.path_vx=balls[b].vx;m.path_vy=balls[b].vy;Authority_Write(b,&m);SpiRamWriteU8(0,QA_TRAVEL+b,0);
 /* The imminent shield/tile guard already identified the defender. */
 authority_dirty&=~(1u<<b);Authority_Retarget(b);
}
uint8_t WN_Guard(uint8_t b){
 WFlight f={balls[b].x,balls[b].y,balls[b].vx,balls[b].vy};
 QReach r;SpiRamReadInto(0,QA_REACH+b*sizeof r,&r,sizeof r);
 if(r.owner<4 && WN_Local(r.owner) && r.epoch==SpiRamReadU16(0,QA_BASE+b*sizeof(QBallMeta)) && r.axis==255){
  refresh_reach(b,&r);if(r.axis==255 && (Flight_Zone(f,authority_mask,0)<4 || Flight_Zone(f,authority_mask,2)<4))return 1;
 }
 uint8_t p=Flight_Zone(f,15&~authority_mask,0);if(p==255)p=Flight_Zone(f,15&~authority_mask,3);
 if(p<4){demand(b,p);return 1;}return 0;
}
uint8_t WN_TileAllowed(uint8_t b,uint8_t p){if(WN_Local(p))return 1;demand(b,p);return 0;}
uint8_t WN_VisualGuard(uint8_t b){WFlight f={balls[b].x,balls[b].y,balls[b].vx,balls[b].vy};return Flight_Zone(f,15,0)<4 || Flight_Zone(f,15,1)<4;}
static uint8_t Authority_ApproachHold(uint8_t b){
 WLBall *ball=&balls[b];WFlight f={ball->x,ball->y,ball->vx,ball->vy};
 if(Flight_Zone(f,authority_mask,0)<4){
  int32_t x=(int32_t)ball->x-(int32_t)ball->vx*2,y=(int32_t)ball->y-(int32_t)ball->vy*2;
  ball->x=x<4L*256?4L*256:x>204L*256?204L*256:x;ball->y=y<4L*256?4L*256:y>204L*256?204L*256:y;return 1;
 }
 return Flight_Zone(f,authority_mask,2)<4;
}
static __attribute__((noinline)) void Authority_Catchup(void){
    uint8_t budget=4;
    for(uint8_t i=0;i<4;i++){
        uint8_t b=(frame+i)&3;
        uint16_t base=QA_BASE+b*sizeof(QBallMeta),at=base+offsetof(QBallMeta,state_tick);
        uint16_t stamp=SpiRamReadU16(0,at);
        if(balls[b].timer!=1){SpiRamWriteU16(0,at,frame);continue;}
        if((uint16_t)(frame-stamp)>120)stamp=frame-120;
        while(stamp!=frame && budget){
            if(Authority_Owns(b) && Authority_ApproachHold(b)){stamp=frame;break;}
            WL_AdvanceBall(b,0);stamp++;budget--;
        }
        SpiRamWriteU16(0,at,stamp);
    }
}
static uint8_t Authority_Ready(uint8_t b){
    return !wn_online || SpiRamReadU16(0,QA_BASE+b*sizeof(QBallMeta)+offsetof(QBallMeta,state_tick))==frame;
}
uint8_t WN_Ready(uint8_t b){return Authority_Ready(b);}
void WN_VisualTick(uint8_t b){uint16_t at=QA_BASE+b*sizeof(QBallMeta)+offsetof(QBallMeta,state_tick);SpiRamWriteU16(0,at,SpiRamReadU16(0,at)+1);}
static uint8_t Authority_ValidBall(const QBallWire *w){
 return w->id<4 && w->owner<4 && (w->target<4 || w->target==255) && w->mode<=QA_OFFER &&
 (!w->timer || (w->x>=4u*256 && w->y>=4u*256)) && w->x<=204u*256 && w->y<=204u*256 && (w->last<4 || w->last==255) &&
 (!(w->timer&0x8000u) || (w->mode==QA_OFFER && (w->timer&0x7fffu)<=36)) &&
 (!(w->mode==QA_OFFER && (w->vx||w->vy)) || (w->timer&0x8000u)) &&
 w->vx>=-WL_MAX_SPEED && w->vx<=WL_MAX_SPEED && w->vy>=-WL_MAX_SPEED && w->vy<=WL_MAX_SPEED;
}
static void Authority_ReceiveReach(const QBallWire *w){
 if(!WN_Local(w->target))return;QReach r={w->epoch,(w->timer&0x8000u)?w->timer&0x7fffu:36,w->target,255};
 SpiRamWriteU16(0,QA_REACH_ORIGIN+w->id*3,w->tick);SpiRamWriteU8(0,QA_REACH_ORIGIN+w->id*3+2,w->owner);
 SpiRamWriteFrom(0,QA_REACH+w->id*sizeof r,&r,sizeof r);SpiRamWriteU8(0,QA_REACH_SCAN+w->id*sizeof(QReachScan)+offsetof(QReachScan,active),0);refresh_reach(w->id,&r);
}
static void Authority_Ball(uint8_t source_mask,const QBallWire *w,uint8_t staged){
    if(!Authority_ValidBall(w) || !(source_mask&(1u<<w->owner))){authority_bad=1;return;}
    QBallMeta m;Authority_Read(w->id,&m);uint8_t source=w->owner;
    if(w->mode==QA_OFFER){
        if(m.mode==QA_OFFER && w->owner==m.target && (uint16_t)(w->epoch-m.epoch)==2){m.epoch++;m.owner=m.target;m.mode=QA_AWAIT;}
        if(w->target>=4 || w->target==w->owner){authority_bad=1;return;}
        if(m.owner!=w->owner || m.mode==QA_OFFER || (uint16_t)(w->epoch-m.epoch)!=1)return;
        Authority_ReceiveReach(w);
        m.epoch=w->epoch;m.owner=w->target;m.target=QA_NONE;m.mode=Authority_Local(m.owner)?QA_NORMAL:QA_AWAIT;
        m.acks=authority_mask|source_mask;m.stamp=w->tick;m.path_vx=w->vx;m.path_vy=w->vy;
    }else{
        uint16_t expected=m.mode==QA_OFFER?m.epoch+1:m.epoch;
        uint8_t owner=m.mode==QA_OFFER?m.target:m.owner;
        if(w->epoch!=expected || w->owner!=owner){
            /* A two-seat console can switch its own seat without a distributed
             * handoff. The authenticated source must own both old and new. */
            if(m.mode==QA_NORMAL && (uint16_t)(w->epoch-m.epoch)==1 &&
                (source_mask&(1u<<m.owner))){m.epoch=w->epoch;m.owner=w->owner;m.acks=authority_mask|source_mask;}
            else{
                if(!staged && (uint16_t)(w->epoch-m.epoch)==1){uint16_t at=QA_PENDING+w->id*sizeof(QPending);SpiRamWriteU8(0,at,1);SpiRamWriteU8(0,at+1,source_mask);SpiRamWriteFrom(0,at+2,(void*)w,sizeof *w);}
                return;
            }
        }else if(m.mode==QA_NORMAL && (int16_t)(w->tick-m.stamp)<=0)return;
        else{m.epoch=expected;m.owner=owner;}
        m.mode=QA_NORMAL;m.target=w->target;m.stamp=w->tick;m.acks|=authority_mask|source_mask;
    }
    WLBall *ball=&balls[w->id];ball->x=w->x;ball->y=w->y;ball->vx=w->vx;ball->vy=w->vy;ball->last=w->last;ball->timer=(w->timer&0x8000u)?1:w->timer;
    uint16_t age=Authority_Age(source,w->tick);m.state_tick=frame-age;
    if(Authority_Local(m.owner) && Authority_ApproachHold(w->id))m.state_tick=frame;
    Authority_Write(w->id,&m);

}
static __attribute__((noinline)) void Authority_Acks(uint8_t source_mask,const QHeader *h){
    for(uint8_t b=0;b<4;b++){
        QBallMeta m;Authority_Read(b,&m);uint16_t expected=m.epoch+(m.mode==QA_OFFER);
        if(h->ack[b]==expected)m.acks|=source_mask;
        if(m.relay && (int16_t)(h->ack[b]-m.relay_epoch)>=0){
            m.relay_acks|=source_mask;
            if(m.relay_acks==15){
                m.relay=0;
                if(m.mode==QA_OFFER){m.epoch++;m.owner=m.target;m.mode=QA_AWAIT;m.target=QA_NONE;}
            }
        }
        Authority_Write(b,&m);
    }
}
static __attribute__((noinline)) void Authority_Pending(uint8_t b){
    uint16_t at=QA_PENDING+b*sizeof(QPending);
    if(!SpiRamReadU8(0,at))return;
    uint8_t source=SpiRamReadU8(0,at+1);SpiRamWriteU8(0,at,0);
    QBallWire *w=(QBallWire*)Uzenet_Workspace();SpiRamReadInto(0,at+2,w,sizeof *w);
    Authority_Ball(source,w,1);
}
static uint8_t mask_equals(uint16_t at){for(uint8_t i=0;i<WL_DAMAGE_BYTES;i++)if(wl.damage[i]!=SpiRamReadU8(0,at+i))return 0;return 1;}
static void merge_damage(const uint8_t *bits){
 uint8_t changed=0;
 for(uint8_t i=0;i<WL_DAMAGE_BYTES;i++){
  uint8_t add=bits[i]&~wl.damage[i];if(add)changed=1;
  for(uint8_t bit=0;bit<8;bit++)if(add&(1u<<bit))WL_BreakTile(WL_DamageTile(i*8+bit),1);
 }
 if(changed && authority_win){authority_confirmed=authority_mask;authority_final=0;Uzenet_Resume();}
}
void WN_RecordDeath(uint8_t p,uint8_t b){
 if(!WN_Local(p))return;WLBall *ball=&balls[b];QDeath d={p,b,ball->x,ball->y,ball->vx,ball->vy};
 SpiRamWriteFrom(0,QA_DEATH+p*sizeof d,&d,sizeof d);SpiRamWriteU8(0,QA_DEATH_VALID+p,1);
}
void WN_NewSpawn(uint8_t b){QBallMeta m;Authority_Read(b,&m);m.path_vx=INT16_MIN;m.target=255;m.state_tick=frame;Authority_Write(b,&m);}
static void process_death(const QDeath *d){
 if(!(authority_mask&1) || (authority_deaths&(1u<<d->seat)))return;
 if(wl.alive&(1u<<d->seat))return;
 authority_deaths|=1u<<d->seat;
 if(WL_CountAlive()>1){WLBall impact={d->x,d->y,d->vx,d->vy,1,d->seat};WL_Revenge(d->seat,&impact);}
}
uint8_t WarlordsNetBuild(void){
 QHeader *h=(QHeader*)Uzenet_Workspace();memset(h,0,sizeof *h);h->version=QA_PROTOCOL|(wl_arena<<7);h->tick=frame;h->echo_seat=255;
 h->win=authority_win;if(!(authority_mask&1) && h->win && !mask_equals(QA_TERMINAL))h->win=0;
 if(h->win && ((authority_mask&1)?authority_confirmed==15:(authority_final&128))){
  h->confirmed|=16;authority_final|=authority_mask;Uzenet_Seal();
 }
 h->sound_seq=sound_seq;h->sound_id=sound_id;h->death_ack=authority_deaths;h->confirmed|=authority_mask&1?authority_confirmed:0;
 for(uint8_t i=0;i<4;i++){uint8_t p=(authority_echo+i)&3;if(!WN_Local(p)){
  QClock c;SpiRamReadInto(0,QA_CLOCK+p*sizeof c,&c,sizeof c);if(!c.seen)continue;
  h->echo_seat=p;h->echo_sent=c.sent;h->echo_received=c.received;authority_echo=(p+1)&3;break;
 }}
 for(uint8_t p=0;p<4;p++)if(WN_Local(p)){h->players_count++;if(!(authority_deaths&(1u<<p)) && SpiRamReadU8(0,QA_DEATH_VALID+p))h->death_count++;}
 uint8_t capacity=h->death_count?3:4,relay=0,nonzero=0;for(uint8_t i=0;i<WL_DAMAGE_BYTES;i++)nonzero|=wl.damage[i];
 for(uint8_t b=0;b<4;b++){
  QBallMeta m;Authority_Read(b,&m);h->ack[b]=m.epoch+(m.mode==QA_OFFER);
  if(m.relay)relay=1;
  if(m.relay || (WN_Local(m.owner) && m.mode!=QA_AWAIT && balls[b].timer && balls[b].timer<=61))if(h->ball_count<capacity)h->ball_count++;
 }
 h->flags=authority_win || h->death_count || (nonzero && (relay || !(ball_cursor&7) || !mask_equals(QA_SENT_MASK)));
 uint8_t bcount=h->ball_count,at=sizeof *h,flags=h->flags;
 Uzenet_TxWrite(0,h,sizeof *h);if(flags){Uzenet_TxWrite(at,wl.damage,WL_DAMAGE_BYTES);at+=WL_DAMAGE_BYTES;SpiRamWriteFrom(0,QA_SENT_MASK,wl.damage,WL_DAMAGE_BYTES);}
 for(uint8_t p=0;p<4;p++)if(WN_Local(p)){
  QPlayerWire *w=(QPlayerWire*)Uzenet_Workspace();*w=(QPlayerWire){p,players[p].position,(wl.alive>>p)&1};
  Uzenet_TxWrite(at,w,sizeof *w);at+=sizeof *w;
 }
 for(uint8_t i=0;i<4 && bcount;i++){
  uint8_t b=(ball_cursor+i)&3;QBallMeta m;Authority_Read(b,&m);
  if(!m.relay && (!WN_Local(m.owner) || m.mode==QA_AWAIT || !balls[b].timer || balls[b].timer>61))continue;
  WLBall offer;if(m.relay)SpiRamReadInto(0,QA_OFFER_BASE+b*sizeof offer,&offer,sizeof offer);
  WLBall *s=m.relay?&offer:&balls[b];
  uint16_t timer=m.relay && s->timer==1 && (s->vx||s->vy)?0x8000u|SpiRamReadU8(0,QA_OFFER_TRAVEL+b):s->timer;
  QBallWire *w=(QBallWire*)Uzenet_Workspace();*w=(QBallWire){b,m.relay?QA_OFFER:QA_NORMAL,m.relay?m.relay_epoch:m.epoch,m.relay?m.relay_owner:m.owner,m.relay?m.relay_target:m.target,s->x,s->y,s->vx,s->vy,m.relay?m.relay_tick:m.state_tick,timer,s->last};
  Uzenet_TxWrite(at,w,sizeof *w);at+=sizeof *w;bcount--;
 }
 ball_cursor++;
 for(uint8_t p=0;p<4;p++)if(WN_Local(p) && !(authority_deaths&(1u<<p)) && SpiRamReadU8(0,QA_DEATH_VALID+p)){
  SpiRamReadInto(0,QA_DEATH+p*sizeof(QDeath),Uzenet_Workspace(),sizeof(QDeath));Uzenet_TxWrite(at,Uzenet_Workspace(),sizeof(QDeath));at+=sizeof(QDeath);
 }
 return at;
}
void WarlordsNetReceive(uint8_t source_mask,uint8_t size){
 if(!wn_online)return;
 if(!source_mask || (source_mask&0xf0) || (source_mask&authority_mask) || size<sizeof(QHeader)){authority_bad=1;return;}
 QHeader *h=(QHeader*)Uzenet_Workspace();Uzenet_RxRead(0,h,sizeof *h);
 uint8_t count=0;for(uint8_t p=0;p<4;p++)if(source_mask&(1u<<p))count++;
 if(h->version!=(QA_PROTOCOL|(wl_arena<<7)) || h->players_count!=count || h->ball_count>4 || h->death_count>count || h->win>5 || (h->sound_id&~63) || (h->death_ack&0xf0) || (h->confirmed&0xe0) || (h->flags&~1) || ((h->win || (h->confirmed&16)) && !h->flags) ||
  sizeof *h+(h->flags?WL_DAMAGE_BYTES:0)+h->players_count*sizeof(QPlayerWire)+h->ball_count*sizeof(QBallWire)+h->death_count*sizeof(QDeath)!=size){authority_bad=1;return;}
 for(uint8_t p=0;p<4;p++)if(source_mask&(1u<<p))Authority_Clock(p,h);
 Authority_Acks(source_mask,h);
 uint16_t tick=h->tick;uint8_t pc=h->players_count,bc=h->ball_count,dc=h->death_count,win=h->win,dack=h->death_ack,confirmed=h->confirmed,sseq=h->sound_seq,sid=h->sound_id,flags=h->flags;
 uint8_t at=sizeof *h;if(flags){Uzenet_RxRead(at,Uzenet_Workspace(),WL_DAMAGE_BYTES);at+=WL_DAMAGE_BYTES;SpiRamWriteFrom(0,QA_RX_MASK,Uzenet_Workspace(),WL_DAMAGE_BYTES);merge_damage(Uzenet_Workspace());}
 uint8_t source=0;while(!(source_mask&(1u<<source)))source++;
 uint8_t seen=0;
 for(uint8_t i=0;i<pc;i++){
  QPlayerWire *w=(QPlayerWire*)Uzenet_Workspace();Uzenet_RxRead(at,w,sizeof *w);at+=sizeof *w;
  if(w->seat>3 || !(source_mask&(1u<<w->seat)) || (seen&(1u<<w->seat)) || w->lives>1 || w->axis>WL_PATH_END){authority_bad=1;return;}
  seen|=1u<<w->seat;QPeer peer;SpiRamReadInto(0,QA_PLAYER+w->seat*sizeof peer,&peer,sizeof peer);
  if(peer.valid && (int16_t)(tick-peer.tick)<=0)continue;
  uint16_t distance=w->axis>peer.axis?w->axis-peer.axis:peer.axis-w->axis;
  if(peer.valid && (((uint16_t)(tick-peer.tick)<64 && distance>(uint16_t)(tick-peer.tick)*WL_SPEED) || (w->lives && !(wl.alive&(1u<<w->seat))))){authority_bad=1;return;}
  if(w->seat==source && sseq!=peer.heard)remote_sound|=sid;
  peer.tick=tick;peer.arrival=frame;peer.axis=peer.target=w->axis;peer.valid=1;peer.heard=sseq;SpiRamWriteFrom(0,QA_PLAYER+w->seat*sizeof peer,&peer,sizeof peer);
  if(!w->lives)wl.alive&=~(1u<<w->seat);
 }
 seen=0;
 for(uint8_t i=0;i<bc;i++){
  QBallWire *w=(QBallWire*)Uzenet_Workspace();Uzenet_RxRead(at,w,sizeof *w);at+=sizeof *w;
  if(w->id>3 || (seen&(1u<<w->id))){authority_bad=1;return;}seen|=1u<<w->id;
  Authority_Ball(source_mask,w,0);if(w->mode==QA_OFFER)Authority_Pending(w->id);
 }
 seen=0;
 for(uint8_t i=0;i<dc;i++){
  QDeath *d=(QDeath*)Uzenet_Workspace();Uzenet_RxRead(at,d,sizeof *d);at+=sizeof *d;
  if(d->seat>3 || d->ball>3 || !(source_mask&(1u<<d->seat)) || (seen&(1u<<d->seat)) || (wl.alive&(1u<<d->seat)) || d->x<4u*256 || d->x>204u*256 || d->y<4u*256 || d->y>204u*256 || d->vx< -WL_MAX_SPEED || d->vx>WL_MAX_SPEED || d->vy< -WL_MAX_SPEED || d->vy>WL_MAX_SPEED){authority_bad=1;return;}
  seen|=1u<<d->seat;process_death(d);
 }
 if(source_mask&1){
  authority_deaths|=dack;
  if(win && (!SpiRamReadU8(0,QA_TERMINAL_TICK+2) || (int16_t)(tick-SpiRamReadU16(0,QA_TERMINAL_TICK))>=0)){SpiRamWriteU16(0,QA_TERMINAL_TICK,tick);SpiRamWriteU8(0,QA_TERMINAL_TICK+2,1);authority_win=win;SpiRamReadInto(0,QA_RX_MASK,Uzenet_Workspace(),WL_DAMAGE_BYTES);SpiRamWriteFrom(0,QA_TERMINAL,Uzenet_Workspace(),WL_DAMAGE_BYTES);WL_Finalize(win==5?255:win-1);
   if((confirmed&15)==15 && mask_equals(QA_TERMINAL))authority_final|=128;
  }
 }
 if(authority_win && win==authority_win && flags && mask_equals(QA_RX_MASK)){
  if(authority_mask&1)authority_confirmed|=source_mask;
  if(confirmed&16)authority_final|=source_mask;
 }
}
void WN_AfterPhysics(void){
 for(uint8_t b=0;b<4;b++)Authority_Retarget((frame+b)&3);
 for(uint8_t b=0;b<4;b++){uint16_t at=QA_BASE+b*sizeof(QBallMeta)+offsetof(QBallMeta,state_tick);if(SpiRamReadU16(0,at)==frame)SpiRamWriteU16(0,at,frame+1);}
 if(authority_mask&1){
  for(uint8_t p=0;p<4;p++)if(WN_Local(p) && !(authority_deaths&(1u<<p)) && SpiRamReadU8(0,QA_DEATH_VALID+p)){
   QDeath *d=(QDeath*)Uzenet_Workspace();SpiRamReadInto(0,QA_DEATH+p*sizeof *d,d,sizeof *d);process_death(d);
  }
  if(!authority_win && WL_CountAlive()<=1 && ((uint8_t)~wl.alive&15)==authority_deaths){
   uint8_t winner=255;for(uint8_t p=0;p<4;p++)if(wl.alive&(1u<<p))winner=p;
   authority_win=winner<4?winner+1:5;authority_confirmed=authority_mask;WL_Finalize(winner);
  }
 }
}
void WN_Tick(void){
 authority_forecasts=1;Authority_History();
 if(wl.phase==WL_OVER){wl.events=remote_sound;remote_sound=0;for(uint8_t i=0;i<4;i++)if(wl.bursts[i].life)wl.bursts[i].life--;frame++;return;}
 int8_t movement[4]={0,0,0,0};
 for(uint8_t p=0;p<4;p++){
  if(WN_Local(p)){
   uint8_t port=Authority_Port(p);int8_t d=Controls_Move(port,WL_Horizontal(p));if(WL_Reverse(p))d=-d;movement[p]=d;
  }else{
   QPeer peer;SpiRamReadInto(0,QA_PLAYER+p*sizeof peer,&peer,sizeof peer);
   int16_t d=(int16_t)peer.target-players[p].position;movement[p]=d>WL_SPEED?WL_SPEED:d< -WL_SPEED?-WL_SPEED:d;
   if((uint16_t)(frame-peer.arrival)>600)authority_bad=1;
  }
 }
 Authority_Catchup();WL_Step(movement);
 if(wl.events){sound_seq++;sound_id=wl.events;}
 wl.events|=remote_sound;remote_sound=0;
}
uint8_t WN_Error(void){return authority_bad;}
uint8_t WN_CanFinish(void){return authority_win && (authority_final&15)==15;}
