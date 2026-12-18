/* Pass 223 fixed-point car physics. See car_physics.h for the NES routine map. */
#include <avr/pgmspace.h>
#include "car_physics.h"
#include "assets/track_surface.h"
#include "rcproam_spimap.h"
#ifndef RCP_PHYSICS_ASM
#define RCP_PHYSICS_ASM 1
#endif
#if defined(__AVR__) && RCP_PHYSICS_ASM
#define RCP_MATH_LINKAGE
#else
#define RCP_MATH_LINKAGE static
#endif
#if defined(__AVR__) && RCP_PHYSICS_ASM && !defined(RCP_HOST_FLAT_ROAD)
#include <stddef.h>
#include "rcp_physics_layout.h"
_Static_assert(RCP_MAP_W==128u && RCP_MAP_H==128u,"assembly surface bounds");
_Static_assert(offsetof(RcpCar,map_ox)==RCP_CAR_MAP_OX &&
               offsetof(RcpCar,map_oy)==RCP_CAR_MAP_OY &&
               offsetof(RcpCar,map_cache)==RCP_CAR_MAP_CACHE &&
               sizeof(RcpCar)==RCP_CAR_BYTES,"assembly surface car layout");
#endif

/* VectorComponentMagnitude_FC00: row = magnitude (speed*2 & 0xF0),
 * column = 16 angle phases inside a quadrant. */
static const uint8_t vec_fc00[256] PROGMEM={
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x01,0x02,0x03,0x04,0x05,0x05,0x06,0x06,0x07,0x07,0x08,0x08,0x08,0x08,
    0x00,0x01,0x03,0x05,0x06,0x08,0x0A,0x0B,0x0C,0x0D,0x0E,0x0F,0x10,0x10,0x10,0x11,
    0x00,0x02,0x05,0x07,0x0A,0x0C,0x0F,0x11,0x13,0x14,0x16,0x17,0x18,0x19,0x19,0x19,
    0x00,0x03,0x07,0x0A,0x0D,0x11,0x14,0x16,0x19,0x1B,0x1D,0x1F,0x20,0x21,0x21,0x22,
    0x00,0x04,0x08,0x0D,0x11,0x15,0x19,0x1C,0x1F,0x22,0x24,0x26,0x28,0x29,0x2A,0x2A,
    0x00,0x05,0x0A,0x0F,0x14,0x19,0x1E,0x22,0x26,0x29,0x2C,0x2E,0x30,0x32,0x32,0x33,
    0x00,0x06,0x0C,0x12,0x18,0x1D,0x23,0x27,0x2C,0x30,0x33,0x36,0x38,0x3A,0x3B,0x3B,
    0x00,0x07,0x0E,0x15,0x1B,0x22,0x28,0x2D,0x32,0x37,0x3B,0x3E,0x40,0x42,0x43,0x44,
    0x00,0x08,0x0F,0x17,0x1F,0x26,0x2D,0x33,0x39,0x3E,0x42,0x46,0x49,0x4B,0x4C,0x4C,
    0x00,0x08,0x11,0x1A,0x22,0x2A,0x32,0x39,0x3F,0x45,0x49,0x4D,0x51,0x53,0x54,0x55,
    0x00,0x09,0x13,0x1D,0x26,0x2E,0x37,0x3E,0x45,0x4B,0x51,0x55,0x59,0x5B,0x5D,0x5D,
    0x00,0x0A,0x15,0x1F,0x29,0x33,0x3C,0x44,0x4E,0x52,0x58,0x60,0x61,0x64,0x65,0x66,
    0x00,0x0B,0x17,0x22,0x2D,0x37,0x41,0x4A,0x52,0x59,0x60,0x65,0x69,0x6C,0x6E,0x6E,
    0x00,0x0C,0x18,0x24,0x30,0x3B,0x46,0x4F,0x58,0x60,0x67,0x6D,0x71,0x74,0x76,0x77,
    0x00,0x0D,0x1A,0x27,0x34,0x3F,0x4B,0x55,0x5F,0x67,0x6E,0x74,0x79,0x7D,0x7F,0x7F,
};
RCP_MATH_LINKAGE const uint8_t tire_coef[5] PROGMEM __attribute__((used))={0xFF,0xC0,0x80,0x40,0x00};  /* B8C5 */
#if RCP_NES_HANDLING
RCP_MATH_LINKAGE const uint8_t accel_coef[5] PROGMEM __attribute__((used))={0x30,0x44,0x58,0x6C,0x7F};  /* B8CA */
#else
/* Gentler launch; upgrades converge on the original maximum acceleration. */
RCP_MATH_LINKAGE const uint8_t accel_coef[5] PROGMEM __attribute__((used))={0x24,0x38,0x50,0x68,0x7F};
#endif
RCP_MATH_LINKAGE const uint16_t top_speed[15] PROGMEM __attribute__((used))={ /* B8CF */
    0x0511,0x0533,0x0555,0x0577,0x0599,
    0x05BB,0x05DD,0x0600,0x0622,0x0644,
    0x0666,0x0688,0x06AA,0x06CC,0x06EE,
};
/* 9E9A alternates one/two units; derive it from frame parity. */

/* ------------------------------------------------------------------ */
/* Surface model (new). Per surface:                                   */
/*   cut   : target-speed reduction per off-road side, /256            */
/*   grip  : slip-decay multiplier, /16 (16 = NES road)                */
/*   drag  : extra 8.8 speed loss per frame per side while above target */
/*   bias  : differential slip input at full speed, in 1/64 of speed.  */
/*           It affects tire slip only; it never rotates the body.     */
/* ------------------------------------------------------------------ */
typedef struct { uint8_t cut, grip, drag, bias; } SurfParam;
static const SurfParam surf_param[5] PROGMEM={
    /* road  */ {  0, 16,  0, 0 },
    /* kerb  */ {  6, 15,  4, 0 },   /* mild rumble/rolling resistance */
    /* Pass237: grass mostly caps top speed (cut 48/side: about 62% of road
     * speed with both sides on grass); its drag only acts above that cap.
     * Sand slows twice as hard as grass (cut and drag doubled: about 25%). */
    /* sand  */ { 96,  6, 28, 3 },
    /* grass */ { 48, 12, 14, 2 },  /* slow, but one tire does not yaw the body */
    /* wall  */ {  0, 16,  0, 0 },   /* never sampled as a resting surface */
};

#if defined(__AVR__) && RCP_PHYSICS_ASM && !defined(RCP_HOST_FLAT_ROAD)
/* Same two-byte pointer as the C path; assembly needs a linkable name. */
const RcpCar *rcp_surface_car __attribute__((used));
#define g_car rcp_surface_car
#else
static const RcpCar *g_car;       /* car whose map window is in use */
#endif

/* Pass224: re-read the car's 4x4 tile window when it moves to a new origin.
 * The window starts 12 px up/left of the centre, so every probe this frame
 * (side +-6 px, motion <= 6 px) lands inside it. Pass225: one 16-byte SPI
 * transaction from the quad copy of the map (column-major window). */
static void refresh_map(RcpCar *c){
    uint8_t ox=(uint8_t)(c->x>=12u?(c->x-12u)>>3:0u);
    uint8_t oy=(uint8_t)(c->y>=12u?(c->y-12u)>>3:0u);
    if(ox>RCP_MAP_W-4u) ox=RCP_MAP_W-4u;
    if(oy>RCP_MAP_H-4u) oy=RCP_MAP_H-4u;
    if(c->map_ok && ox==c->map_ox && oy==c->map_oy) return;
    RcpMapReadWindow(ox,oy,c->map_cache);
    c->map_ox=ox; c->map_oy=oy; c->map_ok=1u;
}

#if !defined(__AVR__) || !RCP_PHYSICS_ASM || defined(RCP_HOST_FLAT_ROAD)
uint8_t RcpTrackSurface(uint16_t x,uint16_t y){
#ifdef RCP_HOST_FLAT_ROAD
    (void)x;(void)y; return RCP_SURF_ROAD;   /* host equivalence tests only */
#endif
    if(x>=RCP_MAP_W*8u || y>=RCP_MAP_H*8u) return RCP_SURF_WALL;
    uint8_t tx=(uint8_t)(x>>3), ty=(uint8_t)(y>>3), tid;
    uint8_t dx=(uint8_t)(tx-g_car->map_ox), dy=(uint8_t)(ty-g_car->map_oy);
    if(dx<4u && dy<4u) tid=g_car->map_cache[(uint8_t)(dx*4u+dy)];
    else tid=RcpMapReadU8(tx,ty);
#ifdef __AVR__
    uint8_t code=pgm_read_byte(rcp_surface_codes+tid);
    code=(y&4u)?code>>4:code&15u;
    uint8_t b=pgm_read_byte(rcp_surface_pairs+code);
#else
    uint8_t b=pgm_read_byte(&rcproam_track_surface[(uint16_t)tid*2u+((y>>2)&1u)]);
#endif
    return (x&4u)?(uint8_t)(b>>4):(uint8_t)(b&15u);
}
#endif

/* Math_DecaySignedTowardZero_BB49 */
static int8_t decay_toward_zero(int8_t v,uint8_t step){
    if(v>=0){ int16_t r=(int16_t)v-step; return (int8_t)(r<0?0:r); }
    { int16_t r=(int16_t)v+step; return (int8_t)(r>0?0:r); }
}

/* CarMotion_AddPolarVector_B95D, including its quirks: in two quadrants a
 * component is assigned rather than accumulated. dx/dy are signed bytes. */
static void add_polar(uint8_t angle,uint8_t row,int8_t *dx,int8_t *dy){
    uint8_t y=(uint8_t)(((angle>>2)&0x0Fu)|row);
    uint8_t a=pgm_read_byte(&vec_fc00[y]);
    uint8_t b=pgm_read_byte(&vec_fc00[y^0x0Fu]);
    if(angle<0x40u){        *dx=(int8_t)(0u-a);   *dy=(int8_t)(*dy+b); }
    else if(angle<0x80u){   *dy=(int8_t)(0u-a);   *dx=(int8_t)(0u-b); }
    else if(angle<0xC0u){   *dx=(int8_t)(*dx+a);  *dy=(int8_t)(0u-b); }
    else {                  *dy=(int8_t)(*dy+a);  *dx=(int8_t)(*dx+b); }
}

void RcpPolar(uint8_t angle,int8_t *dx,int8_t *dy){
    *dx=0; *dy=0;
    add_polar(angle,0xF0u,dx,dy);
}

/* atan(i/32) in heading units (256 = full turn), i = 0..32. */
RCP_MATH_LINKAGE const uint8_t atan_tab[33] PROGMEM __attribute__((used))={
     0, 1, 3, 4, 5, 6, 8, 9,10,11,12,13,15,16,17,18,
    19,20,21,22,23,24,25,25,26,27,28,29,29,30,31,31,32
};

/* Heading convention: v = (-sin h, cos h). h = atan2(-dx, dy). */
#if !defined(__AVR__) || !RCP_PHYSICS_ASM
uint8_t RcpAtan2(int16_t dx,int16_t dy){
    uint16_t u=(uint16_t)(dx<0?-dx:dx), w=(uint16_t)(dy<0?-dy:dy);
    uint8_t phi;
    while(u>=1024u || w>=1024u){ u>>=1; w>>=1; }
    if(!u && !w) return 0;
    if(u<=w) phi=pgm_read_byte(&atan_tab[(uint8_t)((u*32u)/w)]);
    else     phi=(uint8_t)(64u-pgm_read_byte(&atan_tab[(uint8_t)((w*32u)/u)]));
    /* phi: angle from +Y toward -X (first NES quadrant) */
    if(dx<=0) return (dy>=0)?phi:(uint8_t)(128u-phi);
    return (dy<0)?(uint8_t)(128u+phi):(uint8_t)(0u-phi);
}
#endif

__attribute__((noinline)) void RcpCarInit(RcpCar *c,uint16_t x,uint16_t y,uint8_t heading){
    uint8_t *p=(uint8_t*)c;
    for(uint8_t i=0;i<sizeof(*c);i++) p[i]=0;
    c->x=x; c->y=y; c->heading=heading;
    c->x_frac=0x80; c->y_frac=0x80;
}

/* PlayerCar_UpdateSpeed_B81C (+ surface target cut / drag). */
#if defined(__AVR__) && RCP_PHYSICS_ASM
void RcpUpdateSpeed(RcpCar *,const RcpCarSetup *,uint8_t,uint8_t,uint8_t);
#define update_speed RcpUpdateSpeed
#else
static void update_speed(RcpCar *c,const RcpCarSetup *s,uint8_t throttle,
                         uint8_t cut,uint8_t drag){
    if(!throttle){                                  /* CarSpeed_Coast_B809 */
        int16_t v=(int16_t)c->speed-2-(drag>>4);
        if(v<0) v=0;
        c->speed=(uint8_t)v; c->speed_frac=(uint8_t)v;  /* sic: NES writes both */
        return;
    }
    /* 4-step shift/add of the class x engine constant by throttle 0xF0. */
    uint16_t acc=0xF000u;
    uint16_t k=pgm_read_word(&top_speed[(uint8_t)(s->vehicle_class*5u+s->engine_level)]);
    for(uint8_t i=0;i<4;i++){
        uint8_t carry=(uint8_t)(acc>>15);
        acc<<=1;
        if(carry) acc+=k;
    }
    uint8_t target=(uint8_t)(acc>>8);
    uint8_t aslip=(uint8_t)(c->slip<0?-c->slip:c->slip)>>2;
    target=(target>=aslip)?(uint8_t)(target-aslip):0u;
    if(cut) target=(uint8_t)(target-(uint8_t)(((uint16_t)target*cut)>>8));
    c->target_speed=target;

    uint8_t diff=(uint8_t)(target-c->speed);
    int16_t delta;
    if(!(diff&0x80u)){
        uint16_t prod=(uint16_t)diff*pgm_read_byte(&accel_coef[s->accel_level]);
        delta=(int16_t)(prod>>4);
    }else{
        delta=(int16_t)((int16_t)(int8_t)diff*4);   /* PlayerCar_UpdateSpeed_Path4 */
        delta=(int16_t)(delta-(int16_t)drag);       /* off-road scrub */
    }
    {
        uint16_t sp=(uint16_t)((uint16_t)c->speed<<8|c->speed_frac);
        int32_t n=(int32_t)sp+delta;
        if(n<0) n=0;
        c->speed=(uint8_t)(n>>8); c->speed_frac=(uint8_t)n;
    }
}
#endif

/* PlayerCar_SlipSetup_B6FE + CarSlip_UpdateCore_B731. grip16 scales the
 * decay (16 = NES). impulse = this frame's steering impulse. */
#if defined(__AVR__) && RCP_PHYSICS_ASM
void RcpUpdateSlip(RcpCar *,const RcpCarSetup *,int8_t,uint8_t);
#define update_slip RcpUpdateSlip
#else
static void update_slip(RcpCar *c,const RcpCarSetup *s,int8_t impulse,uint8_t grip16){
#if !RCP_NES_HANDLING
    /* Base grip is 12/16; each tire upgrade restores another sixteenth.
     * Apply to every surface so grass and sand keep their relative penalty. */
    grip16=(uint8_t)(((uint16_t)grip16*(12u+s->tire_level))>>4);
#endif
    uint16_t prod=(uint16_t)((uint8_t)(c->speed<<1))*pgm_read_byte(&tire_coef[s->tire_level]);
    uint16_t dec=(uint8_t)~(uint8_t)(prod>>8);            /* $16 = ~hi, $17 = 0 */
    if(s->vehicle_class==0) dec>>=1;
    else if(s->vehicle_class==2) dec<<=1;
    dec=(uint16_t)(((uint32_t)dec*grip16)>>4);

    uint8_t limit=c->speed>>1;                             /* $18 */
    uint8_t dlo=(uint8_t)dec, dhi=(uint8_t)(dec>>8);       /* $16 / $17 */
    uint8_t cand=(uint8_t)((uint8_t)impulse+(uint8_t)c->slip);   /* $19 */
    /* Byte-exact CarSlip_UpdateCore_B731 (carry/borrow semantics kept: e.g.
     * the negative branch can leave a small positive slip at low speed). */
    if(!(cand&0x80u)){
        uint8_t v=(cand>=limit)?limit:cand;
        uint8_t f=c->slip_frac;
        uint8_t borrow=(uint8_t)(f<dlo);
        uint16_t t=(uint16_t)v-dhi-borrow;
        if(t&0x8000u){ c->slip_frac=0; c->slip=0; }
        else { c->slip_frac=(uint8_t)(f-dlo); c->slip=(int8_t)(uint8_t)t; }
    }else{
        uint8_t mag=(uint8_t)(0u-cand);
        uint8_t v=(mag<limit)?cand:(uint8_t)(0u-limit);
        uint16_t f=(uint16_t)c->slip_frac+dlo;
        uint16_t t=(uint16_t)v+dhi+(f>>8);
        if(t&0x100u){ c->slip_frac=0; c->slip=0; }
        else { c->slip_frac=(uint8_t)f; c->slip=(int8_t)(uint8_t)t; }
    }
    {
        uint8_t a=(uint8_t)(c->slip<0?-c->slip:c->slip);
        c->skid=(a>=0x18u);
    }
}
#endif

/* TrackCollision_ResolveImpact_A247 (normal car state, no protection) and
 * TrackCollision_HardImpact_A2F9. angle = contact normal, side = $040A. */
static void resolve_impact(RcpCar *c,uint8_t angle,uint8_t side){
    uint8_t rel=(uint8_t)(c->heading-angle);
    uint8_t t=(uint8_t)((side&0x80u)+0x40u+rel);
    uint8_t glancing_sign;
    c->contact=1;
    if((rel&0x7Fu)<0x40u){
        if(!(t&0x80u) && c->speed>=8u && (t&0x3Fu)<0x10u) goto hard;
        glancing_sign=0;
    }else{
        if(!(t&0x80u) && c->speed>=8u && (t&0x3Fu)>=0x30u) goto hard;
        glancing_sign=1;
    }
    {   /* TrackCollision_ApplySteeringKickAndBrake_A2AC */
        uint8_t k=(uint8_t)((c->speed>>4)+1u);
        c->kick=(int8_t)(glancing_sign?(uint8_t)~(uint8_t)(c->speed>>4):k);
        c->slip=0; c->slip_frac=0;
        c->speed=(uint8_t)decay_toward_zero((int8_t)c->speed,(uint8_t)(c->speed>>4));
        return;
    }
hard:
    c->hard_hit=1;
    c->recoil_mag=(uint8_t)(c->speed&0xF0u);
    c->recoil_angle=(uint8_t)(c->heading+0x80u);
    c->speed=0; c->speed_frac=0; c->x_frac=0;
}

/* Probe offset to the car's RIGHT side, ~6 px from centre. Heading grows
 * clockwise on screen, so heading+0x40 is the driver's right. */
static void side_offsets(uint8_t heading,int8_t *lx,int8_t *ly){
    int8_t dx=0,dy=0;
    add_polar((uint8_t)(heading+0x40u),0xF0u,&dx,&dy);   /* unit ~127 */
    *lx=(int8_t)(((int16_t)dx*3)>>6);
    *ly=(int8_t)(((int16_t)dy*3)>>6);
}

/* Wall overlap of the car body: centre plus both side probes. */
static uint8_t wall_count(uint16_t x,uint16_t y,int8_t lx,int8_t ly){
    uint8_t n=0;
    if(RcpTrackSurface(x,y)==RCP_SURF_WALL) n+=4u;      /* centre is decisive */
    if(RcpTrackSurface((uint16_t)(x+lx),(uint16_t)(y+ly))==RCP_SURF_WALL) n++;
    if(RcpTrackSurface((uint16_t)(x-lx),(uint16_t)(y-ly))==RCP_SURF_WALL) n++;
    return n;
}

/* A move is legal if it does not increase the overlap: a car that rotated a
 * side into the wall can still slide along it or pull away, but can never
 * push further in (the NES clamps to the boundary for the same effect). */
static uint8_t move_ok(uint16_t x,uint16_t y,int8_t lx,int8_t ly,uint8_t base){
    uint8_t n=wall_count(x,y,lx,ly);
    return (uint8_t)(n==0u || (n<4u && n<=base));
}

/* Move by one signed 8.8 step per axis, axis-separated against walls. */
static void move_step(RcpCar *c,int16_t ddx,int16_t ddy,int8_t lx,int8_t ly){
    /* Half-step deltas are bounded by half the scaled signed-byte motion vector.
     * Carry the fractional sum into pixels instead of building 32-bit positions. */
    int16_t nx=(int16_t)c->x_frac+ddx,ny=(int16_t)c->y_frac+ddy;
    uint16_t px=(uint16_t)(c->x+(nx>>8)),py=(uint16_t)(c->y+(ny>>8));
    /* A zero target overlap is always legal, regardless of the old overlap.
     * Probe it once before computing the old overlap or trying slide axes. */
    if(wall_count(px,py,lx,ly)==0u){
        c->x=px; c->x_frac=(uint8_t)nx; c->y=py; c->y_frac=(uint8_t)ny;
        return;
    }
    uint8_t base=wall_count(c->x,c->y,lx,ly);
    if(ddx && move_ok(px,c->y,lx,ly,base)){    /* X free, Y blocked */
        c->x=px; c->x_frac=(uint8_t)nx;
        resolve_impact(c,0x80u,ddy>0?0xFFu:0x00u);  /* VerticalBoundary */
        return;
    }
    if(ddy && move_ok(c->x,py,lx,ly,base)){    /* Y free, X blocked */
        c->y=py; c->y_frac=(uint8_t)ny;
        resolve_impact(c,0x40u,ddx>0?0xFFu:0x00u);  /* HorizontalBoundary */
        return;
    }
    {
        int16_t ax=ddx<0?-ddx:ddx, ay=ddy<0?-ddy:ddy;
        if(ax>=ay) resolve_impact(c,0x40u,ddx>0?0xFFu:0x00u);
        else       resolve_impact(c,0x80u,ddy>0?0xFFu:0x00u);
    }
}

void RcpCarNudge(RcpCar *c,int16_t ddx,int16_t ddy){
    int8_t lx,ly;
    uint32_t nx,ny;
    uint8_t base;
    refresh_map(c);
    g_car=c;
    side_offsets(c->heading,&lx,&ly);
    nx=((uint32_t)c->x<<8|c->x_frac)+(int32_t)ddx;
    ny=((uint32_t)c->y<<8|c->y_frac)+(int32_t)ddy;
    base=wall_count(c->x,c->y,lx,ly);
    if(move_ok((uint16_t)(nx>>8),c->y,lx,ly,base)){ c->x=(uint16_t)(nx>>8); c->x_frac=(uint8_t)nx; }
    if(move_ok(c->x,(uint16_t)(ny>>8),lx,ly,base)){ c->y=(uint16_t)(ny>>8); c->y_frac=(uint8_t)ny; }
}

void RcpCarUpdate(RcpCar *c,const RcpCarSetup *s,uint8_t input,uint8_t frame){
    SurfParam pl,pr;
    int8_t impulse,surface_slip=0,dx=0,dy=0,lx,ly;

    c->contact=0; c->hard_hit=0;
    refresh_map(c);
    g_car=c;
    memcpy_P(&pl,&surf_param[c->surf_left],sizeof(pl));
    memcpy_P(&pr,&surf_param[c->surf_right],sizeof(pr));

    /* ReadControllers_9E30: steering phase ramp */
    {
#if RCP_NES_HANDLING
        uint8_t st=(uint8_t)(1u+(frame&1u));
#else
        /* 1,1,1,2 instead of 1,2: five phase steps per four updates. */
        uint8_t st=(uint8_t)(1u+((frame&3u)==3u));
#endif
        if(input&RCP_IN_RIGHT)      c->steer_phase=(uint8_t)((c->steer_phase+st)&15u);
        else if(input&RCP_IN_LEFT)  c->steer_phase=(uint8_t)((c->steer_phase-st)&15u);
    }

    update_speed(c,s,(uint8_t)(input&RCP_IN_THROTTLE),
                 (uint8_t)(pl.cut+pr.cut),(uint8_t)(pl.drag+pr.drag));

    /* PlayerSteering_UpdateImpulse_B8ED */
    {
        uint8_t d=(uint8_t)((c->steer_phase-c->prev_phase)&15u);
        c->prev_phase=c->steer_phase;
        if(d>=8u) d|=0xF0u;
        impulse=(int8_t)(d<<1);
    }
    /* Unequal tire grip creates a little lateral scrub, not a steering
     * command. Adding this to heading impulse yawed a car into the grass. */
    {
        int8_t bias=(int8_t)((int8_t)pr.bias-(int8_t)pl.bias);
        if(bias) surface_slip=(int8_t)(((int16_t)bias*(c->speed>>3))>>3);
    }
    /* CarHeading_ApplySteeringAndKick_B90A */
    c->heading=(uint8_t)(c->heading+impulse);
    c->heading=(uint8_t)(c->heading+c->kick);
    c->kick=decay_toward_zero(c->kick,2);

    update_slip(c,s,(int8_t)(impulse+surface_slip),
                (uint8_t)((pl.grip+pr.grip)>>1));

    /* CarMotion_BuildForwardVector_B948 + CarRecoil_ApplyVector_B92A */
    add_polar((uint8_t)(c->heading-(uint8_t)c->slip),(uint8_t)((uint8_t)(c->speed<<1)&0xF0u),&dx,&dy);
    if(c->recoil_mag){
        add_polar(c->recoil_angle,(uint8_t)((uint8_t)(c->recoil_mag<<1)&0xF0u),&dx,&dy);
        c->recoil_mag=(c->recoil_mag>=8u)?(uint8_t)(c->recoil_mag-8u):0u;
    }

    /* CarPosition_Integrate_B7A0, scaled to pixels and split into two
     * half-steps so a fast car cannot tunnel through a 4 px wall cell. */
    c->vx=dx; c->vy=dy;
    side_offsets(c->heading,&lx,&ly);
    {
        int16_t ddx=(int16_t)dx*RCP_MOTION_SCALE;
        int16_t ddy=(int16_t)dy*RCP_MOTION_SCALE;
        int16_t hx=ddx/2, hy=ddy/2;
        move_step(c,hx,hy,lx,ly);
        if(!c->contact) move_step(c,(int16_t)(ddx-hx),(int16_t)(ddy-hy),lx,ly);
    }

    /* Sample left/right side surfaces for next frame (walls read as grass:
     * the car is already held out of them). Entering a kerb gives a small
     * one-shot suspension/tire jolt. This is a force pulse, never a wall
     * contact: only RCP_SURF_WALL participates in move_step(). */
    {
        uint8_t r=RcpTrackSurface((uint16_t)(c->x+lx),(uint16_t)(c->y+ly));
        uint8_t l=RcpTrackSurface((uint16_t)(c->x-lx),(uint16_t)(c->y-ly));
        uint8_t next_left =(l==RCP_SURF_WALL)?RCP_SURF_GRASS:l;
        uint8_t next_right=(r==RCP_SURF_WALL)?RCP_SURF_GRASS:r;
        uint8_t hit_left=(uint8_t)(c->surf_left!=RCP_SURF_KERB &&
                                   next_left==RCP_SURF_KERB);
        uint8_t hit_right=(uint8_t)(c->surf_right!=RCP_SURF_KERB &&
                                    next_right==RCP_SURF_KERB);
        c->surf_left=next_left;
        c->surf_right=next_right;
        if(hit_left || hit_right){
            /* A kerb costs only a quarter speed unit on entry. If just one
             * side climbs it, nudge chassis heading and tire slip away from
             * that side; when both sides meet it together, keep the jolt
             * symmetric and avoid an arbitrary yaw. */
            if(c->speed_frac<0x40u){
                if(c->speed){
                    c->speed--;
                    c->speed_frac=(uint8_t)(c->speed_frac+0xC0u);
                }else c->speed_frac=0;
            }else c->speed_frac=(uint8_t)(c->speed_frac-0x40u);
            if(hit_left && !hit_right){
                c->kick=(int8_t)(c->kick+2);
                c->slip=(int8_t)(c->slip-2);
            }else if(hit_right && !hit_left){
                c->kick=(int8_t)(c->kick-2);
                c->slip=(int8_t)(c->slip+2);
            }
        }
    }
}

#ifdef RCP_HOST_TEST
void RcpTestResolveImpact(RcpCar *c,uint8_t angle,uint8_t side){ resolve_impact(c,angle,side); }
#endif
