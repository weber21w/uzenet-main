/* Pass 225 car-to-car contact. See rcp_contact.h. */
#include <stdint.h>
#include "rcp_contact.h"

#define C_OFS   48     /* circle centre offset along heading: 3 px in 1/16 px */
#define C_RAD   64     /* circle radius: 4 px */
#define C_DIA   (2*C_RAD)
#define C_BOX   240    /* bounding reject: 15 px */
#define KICK_SHIFT 6   /* yaw kick = (r x J) >> KICK_SHIFT */
#define KICK_MAX 12
/* Pass237: less bounce. Sideways shove 1.5 (was 2) per unit of lateral dv,
 * capped at ~13 px (was ~17); restitution e = 1/4 (was 1/2). */
#define LAT_GAIN_X2 3  /* sideways shove x2: recoil magnitude per unit of lateral dv */
#define LAT_MAX  0x40  /* ~13 px of shove at most */

static uint8_t isqrt16(uint16_t v){
    uint16_t r=0, bit=1u<<14;
    while(bit>v) bit>>=2;
    while(bit){
        if(v>=r+bit){ v-=r+bit; r=(r>>1)+bit; }
        else r>>=1;
        bit>>=2;
    }
    return (uint8_t)r;
}

static int16_t pos16(uint16_t p,uint8_t frac){ return (int16_t)((p<<4)|(frac>>4)); }

static int8_t clamp8(int16_t v,int8_t lim){
    if(v>lim) return lim;
    if(v<-lim) return (int8_t)-lim;
    return (int8_t)v;
}

/* Apply a velocity change (NES vector units) acting at r (1/16 px from the
 * car centre). */
/* Car body: a capsule, spine +-3 px along the heading, radius 4 px. */
static void apply_dv(RcpCar *c,int16_t dvx,int16_t dvy,int16_t rx,int16_t ry){
    int8_t tx,ty;
    int16_t fwd,lx,ly,sp;
    RcpPolar((uint8_t)(c->heading-(uint8_t)c->slip),&tx,&ty);
    fwd=(int16_t)(((int32_t)dvx*tx+(int32_t)dvy*ty)>>7);
    sp=(int16_t)c->speed+fwd;
    if(sp<0) sp=0;
    if(sp>120) sp=120;
    c->speed=(uint8_t)sp;
    lx=(int16_t)(dvx-(int16_t)(((int32_t)fwd*tx)>>7));
    ly=(int16_t)(dvy-(int16_t)(((int32_t)fwd*ty)>>7));
    {
        uint16_t ax=(uint16_t)(lx<0?-lx:lx), ay=(uint16_t)(ly<0?-ly:ly);
        uint16_t m=(ax>ay)?(uint16_t)(ax+(ay>>1)):(uint16_t)(ay+(ax>>1));
        m=(uint16_t)((m*LAT_GAIN_X2)>>1);
        if(m>=8u){
            if(m>LAT_MAX) m=LAT_MAX;
            if((uint8_t)m>c->recoil_mag){
                c->recoil_mag=(uint8_t)m;
                c->recoil_angle=RcpAtan2(lx,ly);
            }
        }
    }
    {
        int32_t tq=(int32_t)rx*dvy-(int32_t)ry*dvx;
        int8_t k=clamp8((int16_t)(tq>>KICK_SHIFT),KICK_MAX);
        if(k){
            int8_t lim=(int8_t)(c->speed>>1);
            c->kick=clamp8((int16_t)c->kick+k,KICK_MAX);
            /* the body yaws but momentum keeps going: the turn becomes slip */
            c->slip=clamp8((int16_t)c->slip+(int16_t)k*2,lim);
        }
    }
}

static int8_t spine(const RcpCar *c,int8_t *oy){
    int8_t fx,fy;
    RcpPolar(c->heading,&fx,&fy);
    *oy=(int8_t)(((int16_t)fy*3)>>3);
    return (int8_t)(((int16_t)fx*3)>>3);
}

typedef struct {
    int16_t ddx,ddy;     /* B centre - A centre, 1/16 px */
    int16_t cx,cy;       /* shortest A-spine -> B-spine vector */
    int16_t pax,pay;     /* its start on A's spine, rel. to A's centre */
    uint8_t dist;
} Contact;

/* Geometry only (no calls into the map/physics), so its frame is gone
 * before the deep nudge path below runs. Returns 0 if the pair is apart. */
static __attribute__((noinline)) uint8_t find_contact(const RcpCar *A,const RcpCar *B,Contact *k_){
    int16_t ddx=(int16_t)(pos16(B->x,B->x_frac)-pos16(A->x,A->x_frac));
    int16_t ddy=(int16_t)(pos16(B->y,B->y_frac)-pos16(A->y,A->y_frac));
    int8_t oax,oay,obx,oby;
    uint16_t best=0xFFFFu;
    if(ddx>C_BOX || ddx<-C_BOX || ddy>C_BOX || ddy<-C_BOX) return 0;
    oax=spine(A,&oay); obx=spine(B,&oby);
    k_->ddx=ddx; k_->ddy=ddy;
    /* Capsule vs capsule: each end of one spine against the other spine
     * (A's centre at the origin, B's at ddx,ddy); keep the shortest vector
     * from a point on A's spine to a point on B's spine. */
    for(uint8_t k=0;k<4u;k++){
        int8_t sx=(k&2u)?obx:oax, sy=(k&2u)?oby:oay;      /* end owner's spine */
        int8_t tx_=(k&2u)?oax:obx, ty_=(k&2u)?oay:oby;    /* other spine */
        int16_t qx=(k&1u)?sx:(int16_t)-sx, qy=(k&1u)?sy:(int16_t)-sy;
        int16_t ex,ey,px_,py_,x,y;
        int16_t proj,oo=(int16_t)tx_*tx_+(int16_t)ty_*ty_;
        if(k&2u){ ex=(int16_t)(qx+ddx); ey=(int16_t)(qy+ddy); }
        else    { ex=(int16_t)(qx-ddx); ey=(int16_t)(qy-ddy); }
        proj=ex*tx_+ey*ty_;
        if(proj>oo) proj=oo;
        if(proj<-oo) proj=-oo;
        {   /* t = proj/oo in 1/256 (|t| <= 256); one divide instead of two */
            /* Exact signed fraction, without the 32-bit division runtime.
             * Spine components <=48; remainder < oo <=4608. */
            uint16_t rem=proj<0?-proj:proj, q=0;
            if(rem==(uint16_t)oo) q=256;
            else for(uint8_t bit=0;bit<8u;bit++){
                rem<<=1; q<<=1;
                if(rem>=(uint16_t)oo){ rem-=oo; q++; }
            }
            int16_t t=proj<0?-(int16_t)q:(int16_t)q;
            px_=(int16_t)(((int16_t)tx_*t)>>8);
            py_=(int16_t)(((int16_t)ty_*t)>>8);
        }
        if(k&2u){ x=(int16_t)(ex-px_); y=(int16_t)(ey-py_); }
        else    { x=(int16_t)(px_-ex); y=(int16_t)(py_-ey); px_=qx; py_=qy; }
        if(x>=C_DIA || x<=-C_DIA || y>=C_DIA || y<=-C_DIA) continue;
        {
            uint16_t d2=(uint16_t)(x*x+y*y);
            if(d2<best){ best=d2; k_->cx=x; k_->cy=y; k_->pax=px_; k_->pay=py_; }
        }
    }
    if(best>=(uint16_t)C_DIA*C_DIA) return 0;
    k_->dist=isqrt16(best);
    if(!k_->dist){ k_->cx=1; k_->cy=0; k_->dist=1; }
    return 1;
}

/* Separation + impulse for a touching pair. Returns the closing speed. */
/* v * n / 128 (n: unit-normal component scaled by 128) */
static __attribute__((noinline)) int16_t mul_n(int16_t v,int16_t n){
    return (int16_t)(((int32_t)v*n)>>7);
}

static __attribute__((noinline)) uint8_t resolve(RcpCar *A,RcpCar *B,const Contact *k,uint8_t owned){
    /* Pass237: unit normal (x128) from two divides instead of seven */
    int16_t nx=(int16_t)(((int16_t)k->cx<<7)/(int16_t)k->dist);
    int16_t ny=(int16_t)(((int16_t)k->cy<<7)/(int16_t)k->dist);
    /* closing speed along the normal (A toward B) */
    int16_t vn=(int16_t)(mul_n((int16_t)(A->vx-B->vx),nx)+mul_n((int16_t)(A->vy-B->vy),ny));
    {
        /* separate: half the penetration each, in 8.8 px (+0.5 px slack) */
        int16_t push=(int16_t)((C_DIA-k->dist)*8+128);
        int16_t mx=mul_n(push,nx), my=mul_n(push,ny);
        if(owned&1u)RcpCarNudge(A,(int16_t)-mx,(int16_t)-my);
        if(owned&2u)RcpCarNudge(B,mx,my);
    }
    if(vn<=0) return 0;
    {
        int16_t j=(int16_t)((vn*5+4)>>3);              /* (1+e)/2, e = 1/4 */
        int16_t dvx=mul_n(j,nx), dvy=mul_n(j,ny);
        /* contact point on A's surface toward B; lever arms are taken from
         * each car's own centre */
        int16_t rx=(int16_t)(k->pax+(int16_t)((C_RAD*nx)>>7));
        int16_t ry=(int16_t)(k->pay+(int16_t)((C_RAD*ny)>>7));
        if(owned&1u){apply_dv(A,(int16_t)-dvx,(int16_t)-dvy,rx,ry);

        /* keep the stored motion consistent for a later pair */
        A->vx=clamp8((int16_t)(A->vx-dvx),127); A->vy=clamp8((int16_t)(A->vy-dvy),127);}
        if(owned&2u){apply_dv(B,dvx,dvy,(int16_t)(rx-k->ddx),(int16_t)(ry-k->ddy));
        B->vx=clamp8((int16_t)(B->vx+dvx),127); B->vy=clamp8((int16_t)(B->vy+dvy),127);}
    }
    return (uint8_t)(vn>255?255:vn);
}

uint8_t RcpCarsCollideOwned(RcpCar *cars,uint8_t n,uint8_t *hit_mask,uint8_t owned){
    uint8_t strongest=0,mask=0;
    Contact k;
    for(uint8_t a=0;a<n;a++) for(uint8_t b=(uint8_t)(a+1u);b<n;b++){
        uint8_t move=(uint8_t)(((owned>>a)&1u)|(((owned>>b)&1u)<<1));
        if(!move)continue;
        if(!find_contact(&cars[a],&cars[b],&k)) continue;
        mask|=(uint8_t)((1u<<a)|(1u<<b));
        {
            uint8_t v=resolve(&cars[a],&cars[b],&k,move);
            if(v>strongest) strongest=v;
        }
    }
    *hit_mask=mask;
    return strongest;
}

uint8_t RcpCarsCollide(RcpCar *cars,uint8_t n,uint8_t *hit_mask){return RcpCarsCollideOwned(cars,n,hit_mask,15u);}
