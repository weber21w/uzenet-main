#include <stddef.h>
/* Per-ball ownership and immutable handoff baselines. All history and protocol
 * bookkeeping live in SPI RAM; the current visible world stays in GameState. */
#include "Flight.h"
#include "Controls.h"
#define QA_BASE 0x2000
#define QA_PENDING 0x2200
#define QA_CLOCK 0x2300
#define QA_PLAYER 0x2400
#define QA_OFFER_BASE 0x2600
#define QA_HISTORY 0x2800
#define QA_REACH 0x3500
#define QA_TRAVEL 0x3540
#define QA_OFFER_TRAVEL 0x3544
#define QA_PROTOCOL 4
#define QA_NORMAL 0
#define QA_OFFER 1
#define QA_AWAIT 2
#define QA_NONE 255
#define QA_PACKED __attribute__((packed))
typedef struct QA_PACKED {
    u8 version,players_count,ball_count,win;
    u16 tick;
    u8 echo_seat;
    u16 echo_sent,echo_received,ack[4];
    u8 sound_seq,sound_id;
} QHeader;
typedef struct QA_PACKED {u8 seat,axis,lives;} QPlayerWire;
typedef struct QA_PACKED {
    u8 id,mode;u16 epoch;u8 owner,target;
    u16 x,y;s16 vx,vy;u16 tick,timer;
} QBallWire;
typedef struct QA_PACKED {
    u16 epoch,stamp,state_tick;
    u8 owner,target,mode,acks;
    u16 offer_tick;
    s16 path_vx,path_vy;
    u16 relay_epoch,relay_tick;u8 relay,relay_owner,relay_target,relay_acks;
} QBallMeta;
typedef struct QA_PACKED {u8 valid,source;QBallWire wire;} QPending;
typedef struct QA_PACKED {u16 sent,received,best; s16 offset;u8 valid;u16 synced;u8 seen;} QClock;
typedef struct QA_PACKED {u16 tick,arrival;u8 axis,target,valid,heard;} QPeer;
typedef struct QA_PACKED {u16 tick;u8 axis[4];} QHistory;
typedef struct QA_PACKED {u16 epoch,travel;u8 owner,axis;} QReach;
typedef char qa_message_fits[(sizeof(QHeader)+2*sizeof(QPlayerWire)+4*sizeof(QBallWire)<=128)?1:-1];
static u8 authority_mask,authority_bad,authority_echo,authority_win,authority_confirmed,authority_forecasts;
static void AdvanceBall(u8 b,u8 authoritative);
static void Authority_Read(u8 b,QBallMeta *m){SpiRamReadInto(0,QA_BASE+b*sizeof *m,m,sizeof *m);}
static void Authority_Write(u8 b,const QBallMeta *m){SpiRamWriteFrom(0,QA_BASE+b*sizeof *m,(void*)m,sizeof *m);}
static u8 Authority_Alive(void){u8 m=0;for(u8 p=0;p<4;p++)if(players[p].type)m|=1u<<p;return m;}
static u8 Authority_Local(u8 p){return !net_game || (authority_mask&(1u<<p));}
static u8 Authority_Owns(u8 b){
    if(!net_game)return 1;
    u8 fields[3];SpiRamReadInto(0,QA_BASE+b*sizeof(QBallMeta)+offsetof(QBallMeta,owner),fields,3);
    return fields[2]==QA_NORMAL && Authority_Local(fields[0]);
}
static u8 Authority_Port(u8 p){u8 port=0;for(u8 i=0;i<p;i++)if(authority_mask&(1u<<i))port++;return port;}
static void Authority_History(void){
    QHistory h;h.tick=frame;
    for(u8 p=0;p<4;p++)h.axis[p]=(p<2?players[p].y:players[p].x)>>8;
    SpiRamWriteFrom(0,QA_HISTORY+(frame&511u)*sizeof h,&h,sizeof h);
}
/* A delayed handoff may offer two ticks of approach, but must not turn the
 * carrier delay into extra travel time for a paddle that began far away. */
static u8 Authority_Reach(u8 b,u8 p){
    if(!net_game)return 1;
    QReach r;SpiRamReadInto(0,QA_REACH+b*sizeof r,&r,sizeof r);
    if(r.owner!=p || r.epoch!=SpiRamReadU16(0,QA_BASE+b*sizeof(QBallMeta)))return 1;
    if(!r.axis)return 0; /* Original input history expired: never invent reach. */
    if(r.travel>=32)return 1;
    s16 distance=(r.travel+QP_CONTACT_GRACE)*QP_PADDLE_SPEED;
    s16 at=(p<2?balls[b].y:balls[b].x)>>8;
    return at+BALL_H>r.axis-QP_CONTACT_SLOP-distance && at<r.axis+PADDLE_LENGTH+QP_CONTACT_SLOP+distance;
}
static u8 Authority_Contact(u8 b,u8 p){
    if(!Authority_Local(p) || !Authority_Reach(b,p))return 0;
    s16 axis=(p<2?players[p].y:players[p].x)>>8;
    s16 at=(p<2?balls[b].y:balls[b].x)>>8;
    if(at+BALL_H<=axis-QP_CONTACT_SLOP || at>=axis+PADDLE_LENGTH+QP_CONTACT_SLOP)return 0;
    if(net_game)SpiRamWriteU8(0,QA_REACH+b*sizeof(QReach)+offsetof(QReach,owner),255);
    return 1;
}
static u8 Authority_Threat(u8 b){
    QFlight f={balls[b].x,balls[b].y,balls[b].vx,balls[b].vy};u16 ticks=32;
    u8 target=Flight_Arrival(f,Authority_Alive(),&ticks);
    SpiRamWriteU8(0,QA_TRAVEL+b,ticks>32?32:ticks);return target;
}
static __attribute__((noinline)) void Authority_Reset(void){
    authority_mask=Uzenet_LocalMask();authority_bad=authority_echo=authority_win=authority_confirmed=0;
    authority_forecasts=4;
    for(u16 at=0;at<512u*sizeof(QHistory);at++)SpiRamWriteU8(0,QA_HISTORY+at,0);
    for(u8 at=0;at<4*sizeof(QReach);at++)SpiRamWriteU8(0,QA_REACH+at,255);
    Authority_History();
    for(u8 p=0;p<4;p++){
        QClock c;memset(&c,0,sizeof c);c.best=65535;
        SpiRamWriteFrom(0,QA_CLOCK+p*sizeof c,&c,sizeof c);
        QPeer peer;memset(&peer,0,sizeof peer);peer.axis=p<2?P12_START_Y:P34_START_X;peer.target=peer.axis;
        SpiRamWriteFrom(0,QA_PLAYER+p*sizeof peer,&peer,sizeof peer);
    }
    for(u8 b=0;b<4;b++){
        QBallMeta m;memset(&m,0,sizeof m);m.owner=0;m.target=QA_NONE;m.acks=15;m.path_vx=INT16_MIN;
        Authority_Write(b,&m);
        QPending pending;memset(&pending,0,sizeof pending);
        SpiRamWriteFrom(0,QA_PENDING+b*sizeof pending,&pending,sizeof pending);
    }
}
static u16 Authority_Age(u8 source,u16 tick){
    QClock c;SpiRamReadInto(0,QA_CLOCK+source*sizeof c,&c,sizeof c);
    if(!c.valid)return 0;
    s16 age=(s16)(frame-(u16)(tick-c.offset));
    return age<0?0:age>120?120:(u16)age;
}
static void Authority_Clock(u8 source,const QHeader *h){
    QClock c;SpiRamReadInto(0,QA_CLOCK+source*sizeof c,&c,sizeof c);
    c.sent=h->tick;c.received=frame;c.seen=1;
    if((u16)(frame-c.synced)>120)c.best=65535;
    if(h->echo_seat<4 && Authority_Local(h->echo_seat)){
        s16 rtt=(s16)(frame-h->echo_sent)-(s16)(h->tick-h->echo_received);
        if(rtt>=0 && rtt<=120 && (!c.valid || (u16)rtt<=c.best)){
            c.offset=((s16)(h->echo_received-h->echo_sent)+(s16)(h->tick-frame))/2;
            c.best=rtt;c.valid=1;c.synced=frame;
        }
    }
    SpiRamWriteFrom(0,QA_CLOCK+source*sizeof c,&c,sizeof c);
}
static __attribute__((noinline)) void Authority_Retarget(u8 b){
    QBallMeta m;Authority_Read(b,&m);
    if(m.mode!=QA_NORMAL || !Authority_Local(m.owner) || m.state_tick!=frame)return;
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
    if(m.target<4 && m.target!=m.owner && m.acks==15 && !m.relay){
        if(Authority_Local(m.target)){m.owner=m.target;m.epoch++;m.acks=authority_mask;m.stamp=frame;}
        else{m.mode=QA_OFFER;m.relay=1;m.relay_epoch=m.epoch+1;m.relay_owner=m.owner;m.relay_target=m.target;m.relay_tick=frame;m.relay_acks=authority_mask;SpiRamWriteU8(0,QA_OFFER_TRAVEL+b,SpiRamReadU8(0,QA_TRAVEL+b));SpiRamWriteFrom(0,QA_OFFER_BASE+b*sizeof(ball_t),&balls[b],sizeof(ball_t));m.offer_tick=frame;m.acks=authority_mask;}
    }
    Authority_Write(b,&m);
}
static u8 Authority_Guard(u8 b){
    if(!net_game)return 0;
    u8 target=SpiRamReadU8(0,QA_BASE+b*sizeof(QBallMeta)+offsetof(QBallMeta,target));
    if(target>=4 || Authority_Local(target))return 0;
    u16 x=balls[b].x>>8,y=balls[b].y>>8;
    /* An unacknowledged transfer may hold this ball before another player's
     * contact plane. It never freezes a controller or invents a remote miss. */
    return (target==0 && x<=32)||(target==1 && x>=216)||
           (target==2 && y<=32)||(target==3 && y>=152);
}
static u8 Authority_Ready(u8 b);
static u8 Authority_ApproachHold(u8 b){
    ball_t *ball=&balls[b];
    /* A previously unseen flight is never fast-forwarded through a local
     * contact. Keep at most two velocity ticks of approach in front of the
     * contact plane, so a far-away paddle still cannot make an impossible save. */
    for(u8 p=0;p<4;p++)if(Authority_Local(p) && players[p].type){
        if(p==0 && ball->vx<0 && ball->x<=24u*256u+(u16)(-ball->vx)*QP_CONTACT_GRACE){ball->x=24u*256u+(u16)(-ball->vx)*QP_CONTACT_GRACE;return 1;}
        if(p==1 && ball->vx>0 && ball->x>=224u*256u-(u16)ball->vx*QP_CONTACT_GRACE){ball->x=224u*256u-(u16)ball->vx*QP_CONTACT_GRACE;return 1;}
        if(p==2 && ball->vy<0 && ball->y<=24u*256u+(u16)(-ball->vy)*QP_CONTACT_GRACE){ball->y=24u*256u+(u16)(-ball->vy)*QP_CONTACT_GRACE;return 1;}
        if(p==3 && ball->vy>0 && ball->y>=160u*256u-(u16)ball->vy*QP_CONTACT_GRACE){ball->y=160u*256u-(u16)ball->vy*QP_CONTACT_GRACE;return 1;}
    }
    return 0;
}
/* A fixed foreground budget keeps correction work from delaying local input.
 * Each ball retains the timestamp of its simulated position; no catch-up step
 * may resolve an old paddle contact or invent a remote goal. */
static __attribute__((noinline)) void Authority_Catchup(void){
    u8 budget=4;
    for(u8 i=0;i<4;i++){
        u8 b=(frame+i)&3;
        u16 base=QA_BASE+b*sizeof(QBallMeta),at=base+offsetof(QBallMeta,state_tick);
        u16 stamp=SpiRamReadU16(0,at);
        if(balls[b].timer!=1){SpiRamWriteU16(0,at,frame);continue;}
        if((u16)(frame-stamp)>120)stamp=frame-120;
        while(stamp!=frame && budget){
            if(Authority_Owns(b) && Authority_ApproachHold(b)){stamp=frame;break;}
            AdvanceBall(b,0);stamp++;budget--;
        }
        SpiRamWriteU16(0,at,stamp);
    }
}
static u8 Authority_Ready(u8 b){
    return !net_game || SpiRamReadU16(0,QA_BASE+b*sizeof(QBallMeta)+offsetof(QBallMeta,state_tick))==frame;
}
static u8 Authority_ValidBall(const QBallWire *w){
    return w->id<4 && w->owner<4 && (w->target<4 || w->target==QA_NONE) &&
        w->mode<=QA_OFFER && w->y<=184u*256u && w->x<=248u*256u &&
        (!(w->timer&0x8000u) || (w->mode==QA_OFFER && (w->timer&0x7fffu)<=32)) &&
        (!(w->mode==QA_OFFER && (w->vx||w->vy)) || (w->timer&0x8000u)) &&
        w->vx>=-BALL_VMAX_88 && w->vx<=BALL_VMAX_88 && w->vy>=-BALL_VMAX_88 && w->vy<=BALL_VMAX_88;
}
static __attribute__((noinline)) void Authority_ReceiveReach(const QBallWire *w){
    if(!Authority_Local(w->target))return;
    QReach r={w->epoch,(w->timer&0x8000u)?w->timer&0x7fffu:32,w->target,0};
    u16 clock=QA_CLOCK+w->owner*sizeof(QClock);
    u16 origin=w->tick-(SpiRamReadU8(0,clock+offsetof(QClock,valid))?(s16)SpiRamReadU16(0,clock+offsetof(QClock,offset)):0);
    if((s16)(frame-origin)<=0)r.axis=(w->target<2?players[w->target].y:players[w->target].x)>>8;
    else if((u16)(frame-origin)<512){
        u16 at=QA_HISTORY+(origin&511u)*sizeof(QHistory);
        if(SpiRamReadU16(0,at)==origin)r.axis=SpiRamReadU8(0,at+2+w->target);
    }
    SpiRamWriteFrom(0,QA_REACH+w->id*sizeof r,&r,sizeof r);
}
static void Authority_Ball(u8 source_mask,const QBallWire *w,u8 staged){
    if(!Authority_ValidBall(w) || !(source_mask&(1u<<w->owner))){authority_bad=1;return;}
    QBallMeta m;Authority_Read(w->id,&m);u8 source=w->owner;
    if(w->mode==QA_OFFER){
        if(m.mode==QA_OFFER && w->owner==m.target && (u16)(w->epoch-m.epoch)==2){m.epoch++;m.owner=m.target;m.mode=QA_AWAIT;}
        if(w->target>=4 || w->target==w->owner){authority_bad=1;return;}
        if(m.owner!=w->owner || m.mode==QA_OFFER || (u16)(w->epoch-m.epoch)!=1)return;
        Authority_ReceiveReach(w);
        m.epoch=w->epoch;m.owner=w->target;m.target=QA_NONE;m.mode=Authority_Local(m.owner)?QA_NORMAL:QA_AWAIT;
        m.acks=authority_mask|source_mask;m.stamp=w->tick;m.path_vx=w->vx;m.path_vy=w->vy;
    }else{
        u16 expected=m.mode==QA_OFFER?m.epoch+1:m.epoch;
        u8 owner=m.mode==QA_OFFER?m.target:m.owner;
        if(w->epoch!=expected || w->owner!=owner){
            /* A two-seat console can switch its own seat without a distributed
             * handoff. The authenticated source must own both old and new. */
            if(m.mode==QA_NORMAL && (u16)(w->epoch-m.epoch)==1 &&
                (source_mask&(1u<<m.owner))){m.epoch=w->epoch;m.owner=w->owner;m.acks=authority_mask|source_mask;}
            else{
                if(!staged && (u16)(w->epoch-m.epoch)==1){u16 at=QA_PENDING+w->id*sizeof(QPending);SpiRamWriteU8(0,at,1);SpiRamWriteU8(0,at+1,source_mask);SpiRamWriteFrom(0,at+2,(void*)w,sizeof *w);}
                return;
            }
        }else if(m.mode==QA_NORMAL && (s16)(w->tick-m.stamp)<=0)return;
        else{m.epoch=expected;m.owner=owner;}
        m.mode=QA_NORMAL;m.target=w->target;m.stamp=w->tick;m.acks|=authority_mask|source_mask;
    }
    ball_t *ball=&balls[w->id];ball->x=w->x;ball->y=w->y;ball->vx=w->vx;ball->vy=w->vy;ball->timer=(w->timer&0x8000u)?1:w->timer;
    u16 age=Authority_Age(source,w->tick);m.state_tick=frame-age;
    if(Authority_Local(m.owner) && Authority_ApproachHold(w->id))m.state_tick=frame;
    Authority_Write(w->id,&m);

}
uint8_t QuadraNetBuild(void){
    QHeader *h=(QHeader*)Uzenet_Workspace();memset(h,0,sizeof *h);h->version=QA_PROTOCOL;h->tick=frame;
    h->echo_seat=QA_NONE;h->win=authority_win;h->sound_seq=sound_event_serial;h->sound_id=sound_event_id;
    for(u8 i=0;i<4;i++){u8 p=(authority_echo+i)&3;if(!Authority_Local(p)){
        QClock c;SpiRamReadInto(0,QA_CLOCK+p*sizeof c,&c,sizeof c);
        if(!c.seen)continue; /* Zero-filled storage is not a received echo. */
        h->echo_seat=p;h->echo_sent=c.sent;h->echo_received=c.received;authority_echo=(p+1)&3;break;
    }}
    for(u8 b=0;b<4;b++){
        QBallMeta m;Authority_Read(b,&m);h->ack[b]=m.epoch+(m.mode==QA_OFFER);
        if(m.relay || (Authority_Local(m.owner) && m.mode!=QA_AWAIT))h->ball_count++;
    }
    for(u8 p=0;p<4;p++)if(Authority_Local(p))h->players_count++;
    Uzenet_TxWrite(0,h,sizeof *h);u8 at=sizeof *h;
    for(u8 p=0;p<4;p++)if(Authority_Local(p)){
        *((QPlayerWire*)Uzenet_Workspace())=(QPlayerWire){p,(u8)((p<2?players[p].y:players[p].x)>>8),players[p].lives};
        Uzenet_TxWrite(at,Uzenet_Workspace(),sizeof(QPlayerWire));at+=sizeof(QPlayerWire);
    }
    for(u8 b=0;b<4;b++){
        QBallMeta m;Authority_Read(b,&m);
        if(!m.relay && (!Authority_Local(m.owner) || m.mode==QA_AWAIT))continue;
        ball_t offer;
        if(m.relay)SpiRamReadInto(0,QA_OFFER_BASE+b*sizeof offer,&offer,sizeof offer);
        ball_t *s=m.relay?&offer:&balls[b];
        u16 timer=m.relay && s->timer==1 && (s->vx||s->vy)?0x8000u|SpiRamReadU8(0,QA_OFFER_TRAVEL+b):s->timer;
        *((QBallWire*)Uzenet_Workspace())=(QBallWire){b,m.relay?QA_OFFER:QA_NORMAL,m.relay?m.relay_epoch:m.epoch,m.relay?m.relay_owner:m.owner,m.relay?m.relay_target:m.target,s->x,s->y,s->vx,s->vy,m.relay?m.relay_tick:m.state_tick,timer};
        Uzenet_TxWrite(at,Uzenet_Workspace(),sizeof(QBallWire));at+=sizeof(QBallWire);
    }
    return at;
}
static __attribute__((noinline)) void Authority_Acks(u8 source_mask,const QHeader *h){
    for(u8 b=0;b<4;b++){
        QBallMeta m;Authority_Read(b,&m);u16 expected=m.epoch+(m.mode==QA_OFFER);
        if(h->ack[b]==expected)m.acks|=source_mask;
        if(m.relay && (s16)(h->ack[b]-m.relay_epoch)>=0){
            m.relay_acks|=source_mask;
            if(m.relay_acks==15){
                m.relay=0;
                if(m.mode==QA_OFFER){m.epoch++;m.owner=m.target;m.mode=QA_AWAIT;m.target=QA_NONE;}
            }
        }
        Authority_Write(b,&m);
    }
}
static __attribute__((noinline)) void Authority_Pending(u8 b){
    u16 at=QA_PENDING+b*sizeof(QPending);
    if(!SpiRamReadU8(0,at))return;
    u8 source=SpiRamReadU8(0,at+1);SpiRamWriteU8(0,at,0);
    QBallWire *w=(QBallWire*)Uzenet_Workspace();SpiRamReadInto(0,at+2,w,sizeof *w);
    Authority_Ball(source,w,1);
}
void QuadraNetReceive(u8 source_mask,u8 size){
    if(!net_game)return;
    if(!source_mask || (source_mask&0xf0) || (source_mask&authority_mask)){authority_bad=1;return;}
    QHeader *h=(QHeader*)Uzenet_Workspace();if(size<sizeof *h){authority_bad=1;return;}Uzenet_RxRead(0,h,sizeof *h);
    u8 count=0;for(u8 p=0;p<4;p++)if(source_mask&(1u<<p))count++;
    if(h->version!=QA_PROTOCOL || h->players_count!=count || h->ball_count>4 || h->win>5 || (h->sound_id>=SFX_COUNT && h->sound_id!=255) ||
        sizeof *h+h->players_count*sizeof(QPlayerWire)+h->ball_count*sizeof(QBallWire)!=size){authority_bad=1;return;}
    u8 source=0;while(!(source_mask&(1u<<source)))source++;
    for(u8 p=0;p<4;p++)if(source_mask&(1u<<p))Authority_Clock(p,h);
    Authority_Acks(source_mask,h);
    u16 tick=h->tick;u8 pcount=h->players_count,bcount=h->ball_count,win=h->win,sound_seq=h->sound_seq,sound_id=h->sound_id;
    u8 at=sizeof *h,seen=0;
    for(u8 i=0;i<pcount;i++){
        QPlayerWire *w=(QPlayerWire*)Uzenet_Workspace();Uzenet_RxRead(at,w,sizeof *w);at+=sizeof *w;
        if(w->seat>3 || !(source_mask&(1u<<w->seat)) || (seen&(1u<<w->seat)) || w->lives>11){authority_bad=1;return;}
        seen|=1u<<w->seat;
        u8 lo=w->seat<2?P12_MIN_Y:P34_MIN_X,hi=w->seat<2?P12_MAX_Y:P34_MAX_X;
        if(w->axis<lo || w->axis>hi){authority_bad=1;return;}
        QPeer peer;SpiRamReadInto(0,QA_PLAYER+w->seat*sizeof peer,&peer,sizeof peer);
        if(peer.valid && (s16)(tick-peer.tick)<=0)continue;
        if(peer.valid && (((u16)(tick-peer.tick)<64 && (u16)(w->axis>peer.axis?w->axis-peer.axis:peer.axis-w->axis)>(u16)(tick-peer.tick)*QP_PADDLE_SPEED) || w->lives>players[w->seat].lives)){authority_bad=1;return;}
        if(w->seat==source && sound_seq!=peer.heard && sound_id<SFX_COUNT)Sound_Remote(sound_id);
        peer.tick=tick;peer.arrival=frame;peer.axis=w->axis;peer.target=w->axis;peer.valid=1;peer.heard=sound_seq;
        SpiRamWriteFrom(0,QA_PLAYER+w->seat*sizeof peer,&peer,sizeof peer);
        players[w->seat].lives=w->lives;players[w->seat].type=w->lives?TYPE_NETWORK:TYPE_DISABLED;
    }
    seen=0;
    for(u8 i=0;i<bcount;i++){
        QBallWire *w=(QBallWire*)Uzenet_Workspace();Uzenet_RxRead(at,w,sizeof *w);at+=sizeof *w;
        if(w->id>3 || (seen&(1u<<w->id))){authority_bad=1;return;}seen|=1u<<w->id;
        Authority_Ball(source_mask,w,0);
        if(w->mode==QA_OFFER)Authority_Pending(w->id);
    }
    /* Seat zero coordinates terminal state. Other clients keep servicing the
     * reliable channel until that final batch is consumed everywhere. */
    if((source_mask&1) && win){authority_win=win;game_over=1;winner_player=win==5?255:win-1;}
    if(authority_win && win==authority_win)authority_confirmed|=source_mask;
}
static __attribute__((noinline)) void Authority_Tick(void){
    authority_forecasts=1;
    Authority_History();
    for(u8 p=0;p<4;p++){
        if(Authority_Local(p)){
            oldPad[p]=pad[p];u8 port=Authority_Port(p);pad[p]=Controls_Buttons(port);
            s16 axis=(p<2?players[p].y:players[p].x)>>8;
            if(players[p].type)axis+=Controls_Move(port,p>=2);else(void)Controls_Move(port,p>=2);
            axis=ClampS16(axis,p<2?P12_MIN_Y:P34_MIN_X,p<2?P12_MAX_Y:P34_MAX_X);
            if(p<2)players[p].y=(u16)axis*256u;else players[p].x=(u16)axis*256u;
        }else{
            QPeer peer;SpiRamReadInto(0,QA_PLAYER+p*sizeof peer,&peer,sizeof peer);
            s16 axis=(p<2?players[p].y:players[p].x)>>8,delta=(s16)peer.target-axis;
            axis+=Controls_Clamp(delta);
            if(p<2)players[p].y=(u16)axis*256u;else players[p].x=(u16)axis*256u;
            pad[p]=0;
            if((u16)(frame-peer.arrival)>600)authority_bad=1;
        }
    }
    if(!game_over){Authority_Catchup();UpdateBalls();for(u8 b=0;b<4;b++)Authority_Retarget((frame+b)&3);
        for(u8 b=0;b<4;b++){u16 at=QA_BASE+b*sizeof(QBallMeta)+offsetof(QBallMeta,state_tick);if(SpiRamReadU16(0,at)==frame)SpiRamWriteU16(0,at,frame+1);}
    }
    if(!game_over && (authority_mask&1) && CountAlivePlayers()<=1){game_over=1;for(u8 p=0;p<4;p++)if(players[p].type)winner_player=p;if(!CountAlivePlayers())winner_player=255;authority_win=winner_player==255?5:winner_player+1;authority_confirmed|=authority_mask;Sound_Emit(SFX_WINNER);}
    frame++;Sound_Service();
}
