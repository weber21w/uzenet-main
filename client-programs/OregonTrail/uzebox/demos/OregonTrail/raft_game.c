/* Logical translation of original Disk-2 FLOAT BASIC. Random draws share the
 * exact five-byte Applesoft stream; field cadence remains separately verified. */
#include <string.h>
#include "raft_game.h"
#include "oregon_random.h"
#include "oregon_float.h"
#ifdef OREGON_RAFT_LOSS_WORK
#include "raft_loss_work.h"

static OregonRaftLossWork *loss_work;
static uint8_t ones(uint8_t n){uint8_t count=0;while(n){n&=(uint8_t)(n-1u);count++;}return count;}
static void random_sample(OregonPartyState *p){
    if(loss_work)for(uint8_t i=1;i<5;i++)loss_work->before_ones+=ones(p->random_state[i]);
    (void)OregonPartyRandomRange(p,1u);
    if(loss_work){
        loss_work->random_calls++;loss_work->random_exponents+=p->random_state[0];
        for(uint8_t i=1;i<5;i++){loss_work->random_zero_bytes+=!p->random_state[i];loss_work->random_ones+=ones(p->random_state[i]);}
    }
}

#endif

static uint16_t random_value(OregonPartyState *p,uint16_t bound,uint8_t sample_fac,uint8_t plus_one){
    uint8_t n[5],sample[5];OregonNumberInteger(n,bound);
#ifdef OREGON_RAFT_LOSS_WORK
    random_sample(p);
#else
    (void)OregonPartyRandomRange(p,1u);
#endif
    OregonFloat f;
    OregonFloatLoad(&f,sample_fac?p->random_state:n);
    OregonFloatMultiply(&f,sample_fac?n:p->random_state);
    if(plus_one){
        /* The BASIC operator stack stores/rounds the product before +1. */
        OregonFloatStore(&f,sample);OregonFloatLoad(&f,sample);
        OregonNumberInteger(n,1);OregonFloatAdd(&f,n);
    }
#ifdef OREGON_RAFT_LOSS_WORK
    if(loss_work)loss_work->product_exponents+=f.exponent;
#endif
    return (uint16_t)OregonFloatFloor(&f);
}
static uint8_t roll(OregonPartyState *p,uint8_t percent){
    /* Applesoft's positive stored-float literals, rather than byte/modulo RNG.
     * 15/30/60 share the .3 mantissa; .5 is exact and .7 is ROM-rounded. */
    uint8_t exponent=percent==15u?126u:(percent==30u?127u:128u);
    uint32_t mantissa=percent==50u?0u:(percent==70u?0x33333333UL:0x1999999aUL);
#ifdef OREGON_RAFT_LOSS_WORK
    random_sample(p);
#else
    (void)OregonPartyRandomRange(p,1u);
#endif
    if(p->random_state[0]!=exponent) return p->random_state[0]<exponent;
    uint32_t value=0;
    for(uint8_t i=1;i<5u;i++) value=(value<<8)|p->random_state[i];
    return value<mantissa;
}
uint32_t OregonBarlowToll(const OregonPartyState *p){ return 100u+(uint32_t)(p->items[0]+!!(p->simulation_flags&OREGON_OX_HALF))*10u; }
uint8_t OregonBarlowPay(OregonPartyState *p){
    uint32_t toll=OregonBarlowToll(p);
    if(p->money<=toll) return 0; /* END.LIB 50020: strict MY>V */
    p->money=(uint16_t)(p->money-toll); p->barlow_paid=1; p->phase=OREGON_PHASE_TRAIL;
    return 1;
}
void OregonRaftInit(OregonRaftState *r){
    memset(r,0,sizeof(*r)); r->position=16; r->direction=-1;
}
void OregonRaftBegin(OregonPartyState *p){
    p->items[0]+=!!(p->simulation_flags&OREGON_OX_HALF);p->simulation_flags&=(uint8_t)~OREGON_OX_HALF;
    /* FLOAT is a fresh BASIC program: its H1 array starts empty. */
    memset(p->condition,0,sizeof(p->condition));memset(p->duration,0,sizeof(p->duration));
}
static uint8_t overlap(int16_t x1,int16_t y1,int16_t x2,int16_t y2,int16_t rx,int16_t ry){
    /* FLOAT 200 uses inclusive bounds, then 1120/1130 use the inner rock box. */
    return !(x2<rx+11 || x1>rx+31 || y1>ry+7 || y2<ry+1);
}
void OregonRaftPrepare(OregonRaftState *r,OregonPartyState *p){
    if(r->outcome) return;
    r->tick++; r->collision=0;
    for(uint8_t i=0;i<2u;i++){
        uint8_t spawn=random_value(p,100u,1u,1u)<=15u; /* BASIC AND evaluates RND for active rocks too. */
        if(!r->rock_active[i] && spawn){
            r->rock_active[i]=1;
            if(random_value(p,100u,1u,1u)<14u){ r->rock_y[i]=175; r->rock_x[i]=(int16_t)random_value(p,10u,1u,0u); }
            else { r->rock_x[i]=0; r->rock_y[i]=(int16_t)(50u+random_value(p,120u,1u,1u)); }
        }
        if(r->rock_active[i]){ r->rock_x[i]+=8; r->rock_y[i]-=4; }
    }
}
void OregonRaftSteer(OregonRaftState *r,int8_t key){
    if(r->outcome) return;
    if(key<0 && r->position>0 && r->direction>-1) r->direction--;
    if(key>0 && r->position<17 && r->direction<1) r->direction++;
    if(r->direction){
        r->moved=r->visible=1u; r->position+=r->direction;
        if(r->position<1 || r->position>16){ r->collision=1; r->direction=-r->direction; }
    }
    if(r->tick>205u && r->position==17){ r->outcome=OREGON_RAFT_LANDED; return; }
    if(r->tick>225u){ r->outcome=OREGON_RAFT_MISSED; return; }
    int16_t x=(int16_t)(84+8*r->position), y=(int16_t)(5*r->position-6);
    for(uint8_t i=0;i<2u;i++){
        if(!r->collision && r->rock_active[i] && overlap(x+(r->moved?6:0),y+(r->moved?18:0),x+(r->moved?26:35),y+25,r->rock_x[i],r->rock_y[i])){
            r->collision=(uint8_t)(2u+i);
        }
    }
    if(r->tick==97u || r->tick==157u) r->sign_active=0;
    if(r->tick==60u || r->tick==120u || r->tick==170u){ r->sign_active=1; r->sign_x=62; r->sign_y=189; }
    if(r->tick==175u){ r->trail_active=1; r->trail_x=-8; r->trail_y=218; }
    if(r->sign_active){ r->sign_x+=6; r->sign_y-=3; }
    if(r->trail_active){ r->trail_x+=6; r->trail_y-=3; }
    for(uint8_t i=0;i<2u;i++) if(r->rock_x[i]>=240 || r->rock_y[i]<=10) r->rock_active[i]=0;
}
void OregonRaftTick(OregonRaftState *r,OregonPartyState *p,int8_t key){
    OregonRaftPrepare(r,p);OregonRaftSteer(r,key);
}
#ifdef OREGON_RAFT_LOSS_WORK
void OregonRaftApplyLossWork(OregonPartyState *p,uint8_t type,OregonRaftLoss *loss,OregonRaftLossWork *work){
    loss_work=work;if(work)memset(work,0,sizeof(*work));
#else
void OregonRaftApplyLoss(OregonPartyState *p,uint8_t type,OregonRaftLoss *loss){
#endif
    memset(loss,0,sizeof(*loss));
    uint8_t records=0;
    if(type<2u){
        uint8_t count=0,leader=0xffu;
        for(uint8_t i=0;i<5u;i++) if(p->alive&(1u<<i)){ count++; if(leader==0xffu) leader=i; }
        for(uint8_t i=0;i<5u;i++){
            if(!(p->alive&(1u<<i)) || (count>1u && i==leader)) continue;
            if(roll(p,type?60u:15u)){
                loss->drowned|=(uint8_t)(1u<<i);
                p->condition[i]=-2; records++;
            }
        }
        for(uint16_t i=0;i<p->items[0];i++) if(roll(p,type?60u:30u)) loss->items[0]++;
        p->items[0]-=loss->items[0];
        if(loss->items[0]) records++;
    }
    for(uint8_t i=1;i<7u;i++){
        uint8_t selected=roll(p,type==1u?70u:50u);
        if(p->items[i] && selected){
            loss->items[i]=random_value(p,p->items[i],0u,1u);
            p->items[i]-=loss->items[i]; records++;
        }
    }
    if(records>9u){ loss->destroyed=1u; p->alive=0; }
#ifdef OREGON_RAFT_LOSS_WORK
    loss_work=0;
#endif
}
#ifdef OREGON_RAFT_LOSS_WORK
void OregonRaftApplyLoss(OregonPartyState *p,uint8_t type,OregonRaftLoss *loss){
    OregonRaftApplyLossWork(p,type,loss,0);
}
#endif
void OregonRaftFinishLoss(OregonPartyState *p){
    uint8_t count=0;
    for(uint8_t i=0;i<5u;i++) if(p->alive&(1u<<i)) count++;
    /* FLOAT 750 intentionally swaps names only and increments L after a swap.
     * Do not compact survivors with a different stable/filter algorithm. */
    uint8_t slots=count; /* BASIC FOR captures its upper bound at entry. */
    for(uint8_t i=0;i<slots;i++) if(p->condition[i]==-2){
        p->condition[i]=-1;count--;
        memcpy(p->names[i],p->names[count],sizeof(p->names[i]));
    }
    p->alive=(uint8_t)((1u<<count)-1u);
}
/* WIN130/140/625: final per-category points, after occupation scaling.
 * END50050 rounds half oxen before the shared-byte WIN handoff. */
uint32_t OregonArrivalQuantity(const OregonPartyState *p,uint8_t category){
    switch(category){
    case 0:{uint8_t count=0;for(uint8_t i=0;i<5u;i++)count+=!!(p->alive&(1u<<i));return count;}
    case 1:return 1u;
    case 2:return (uint32_t)p->items[0]+!!(p->simulation_flags&OREGON_OX_HALF);
    case 3:return (uint32_t)p->items[3]+p->items[4]+p->items[5];
    case 4:return p->items[1];
    case 5:return p->items[2];
    case 6:return p->items[6];
    case 7:return p->money;
    default:return 0;
    }
}
uint32_t OregonArrivalPointsScaled(const OregonPartyState *p,uint8_t category,uint8_t scale){
    uint32_t points=OregonArrivalQuantity(p,category);
    switch(category){
    case 0:points=(uint16_t)points*(uint16_t)(500u-100u*(p->health/35u));break;
    case 1:points*=50u;break;
    case 2:points*=4u;break;
    case 3:case 4:points*=2u;break;
    case 5:points/=50u;break;
    case 6:points/=25u;break;
    case 7:points/=100u;break;
    default:return 0;
    }
    return points*scale;
}
uint32_t OregonArrivalPoints(const OregonPartyState *p,uint8_t category){
    return OregonArrivalPointsScaled(p,category,p->occupation);
}
uint32_t OregonArrivalScore(const OregonPartyState *p){
    uint32_t score=0;
    for(uint8_t i=0;i<8u;i++)score+=OregonArrivalPoints(p,i);
    return score;
}
