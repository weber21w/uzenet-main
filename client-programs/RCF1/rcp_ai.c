/* Pass 225 opponent drivers. See rcp_ai.h. */
#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
#include "rcp_ai.h"
#include "assets/ai_line.h"
#if defined(__AVR__) || defined(RCP_TRACK_HOST)
#include "rcp_tracks.h"
#include "rcproam_spimap.h"
_Static_assert(RCP_LINE_MAX_COMPONENT<=127u,"AI projection requires bounded track tangents");
/* Progress and tangent probes visit neighboring points. Fetch one bounded
 * three-point run instead of opening a new gated SPI transaction per point. */
static uint8_t line_cached=255u,line_point[15];
void RcpLineInvalidate(void){ line_cached=255u; }
static uint8_t lb(uint8_t i,uint8_t f){
    if(line_cached==255u || (uint8_t)(i-line_cached)>=3u){
        line_cached=i?(uint8_t)(i-1u):0u;
        if(line_cached>RCP_LINE_N-3u)line_cached=RCP_LINE_N-3u;
        RcpTrackRead(RCP_TRACK_LINE_OFFSET+(uint16_t)line_cached*5u,15,line_point);
    }
    return line_point[(uint8_t)(i-line_cached)*5u+f];
}
#else
static uint8_t lb(uint8_t i,uint8_t f){ return pgm_read_byte(&rcp_ai_line[i][f]); }
#endif

typedef struct {
    uint8_t top;     /* straight-line speed cap (NES speed units) */
    uint8_t pace;    /* corner speed, /256 of the line's vmax */
    uint8_t look;    /* aim this many line points ahead (+ speed/16) */
    uint8_t dead;    /* steering dead band, heading units */
    uint8_t react;   /* frames a decision is held */
    uint8_t catch_;  /* slide correction, /16 of slip */
    uint8_t wander;  /* lateral wander, /256 of the room each side */
    uint8_t err;     /* mistake chance per decision, /4096 */
    uint8_t aggro;   /* 1 = pulls out to pass, 0 = waits */
    uint8_t lift;    /* lifts off when the aim error exceeds this */
    uint8_t gain;    /* steering estimate, /16: <16 under-corrects, >16 overshoots */
} AiPers;

typedef struct {
    uint8_t react;       /* base frames between steering decisions */
    uint8_t pace_scale;  /* /256 */
    uint8_t top_cut;     /* subtract from personality speed cap */
    uint8_t dead_add;    /* steering dead band increase */
    uint8_t band_scale;  /* rubber-band strength /256 */
    uint8_t err_scale;   /* mistake probability multiplier */
    uint8_t mistake_scale; /* mistake duration /256 */
} AiSkill;

#ifdef RCP_HOST_TEST
AiSkill skill_tab[RCP_AI_DIFFICULTIES]={
#else
static const AiSkill skill_tab[RCP_AI_DIFFICULTIES] PROGMEM={
#endif
    /* Pass232: windows are 3-6 frames (decision + one tap/hold each). With
     * reversal hysteresis that is ~6-9 taps/s and 0.5-2 left<->right swaps/s
     * -- tapping, never flicking. Host lap (alone): Easy ~31.5 s, Normal
     * ~29.5 s, Hard ~28.7 s (Pass225 best line pace ~28.3 s). */
    /* Easy: a beat slower to react, ~6% off the pace, more mistakes. */
    {  5,240, 3,1, 96,4,224 },
    /* Normal: near full pace. */
    {  4,246, 2,0,160,2,208 },
    /* Hard: full pace, quickest reactions, fewest mistakes. */
    {  3,255, 0,0,240,1,192 },
};
static uint8_t g_difficulty=RCP_AI_DIFFICULTY_EASY;

static const AiPers pers_tab[RCP_AI_PERSONALITIES] PROGMEM={
    /* steady:  tidy, a touch slower, never dives up the inside */
    { 71, 240, 1, 3, 1, 16,  80, 1, 0, 24, 15 },
    /* hothead: flat out, untidy, wanders and sends it */
    { 75, 255, 2, 4, 1, 12, 140, 4, 1, 40, 21 },
    /* smooth:  quick reactions, holds the line, precise */
    { 74, 250, 1, 2, 0, 16,  48, 1, 1, 24, 16 },
};

void RcpAiSetDifficulty(uint8_t difficulty){
    if(difficulty>=RCP_AI_DIFFICULTIES) difficulty=RCP_AI_DIFFICULTY_EASY;
    g_difficulty=difficulty;
}
uint8_t RcpAiGetDifficulty(void){ return g_difficulty; }

#ifdef RCP_HOST_TEST
AiPers rcp_ai_override; uint8_t rcp_ai_use_override;
#endif
static uint16_t rng=0xACE1u;
void RcpAiSeed(uint16_t seed){ rng=seed?seed:0xACE1u; }
static uint16_t rnd(void){
    rng^=(uint16_t)(rng<<7); rng^=(uint16_t)(rng>>9); rng^=(uint16_t)(rng<<8);
    return rng;
}

static uint8_t wrap(int16_t i){
    while(i<0) i+=RCP_LINE_N;
    while(i>=(int16_t)RCP_LINE_N) i-=RCP_LINE_N;
    return (uint8_t)i;
}
static int16_t lx(uint8_t i){ return (int16_t)(lb(i,RCP_LINE_X4)<<2); }
static int16_t ly(uint8_t i){ return (int16_t)(lb(i,RCP_LINE_Y4)<<2); }

static uint32_t d2(const RcpCar *c,uint8_t i){
    int16_t dx=(int16_t)(c->x-lx(i)), dy=(int16_t)(c->y-ly(i));
    return (uint32_t)((int32_t)dx*dx)+(uint32_t)((int32_t)dy*dy);
}

/* Line direction at i (not normalised, |t| ~ 42 px) */
static void tangent(uint8_t i,int16_t *tx,int16_t *ty){
    uint8_t n=wrap((int16_t)i+1), p=wrap((int16_t)i-1);
    *tx=(int16_t)(lx(n)-lx(p)); *ty=(int16_t)(ly(n)-ly(p));
}
static uint8_t approx_len(int16_t x,int16_t y){
    uint16_t ax=(uint16_t)(x<0?-x:x), ay=(uint16_t)(y<0?-y:y);
    uint16_t m=(ax>ay)?(uint16_t)(ax+(ay>>1)-(ay>>3)):(uint16_t)(ay+(ax>>1)-(ax>>3));
    return (uint8_t)(m?(m>255u?255u:m):1u);
}

void RcpProgressInit(RcpProgress *p,const RcpCar *c){
    uint32_t best=0xFFFFFFFFul;
    for(uint8_t i=0;i<RCP_LINE_N;i++){
        uint32_t d=d2(c,i);
        if(d<best){ best=d; p->wp=i; }
    }
    p->lap=(uint8_t)(p->wp>RCP_LINE_N/2u?0u:1u);
}

void RcpProgressUpdate(RcpProgress *p,const RcpCar *c){
    uint32_t here=d2(c,p->wp);
    for(uint8_t k=0;k<4u;k++){
        uint8_t n=wrap((int16_t)p->wp+1);
        uint32_t dn=d2(c,n);
        if(dn>here) break;
        p->wp=n; here=dn;
        if(!n) p->lap++;
    }
    {
        uint8_t b=wrap((int16_t)p->wp-1);
        if(d2(c,b)<here){
            if(!p->wp && p->lap) p->lap--;
            p->wp=b;
        }
    }
}

int16_t RcpProgressValue(const RcpProgress *p){
    return (int16_t)((int16_t)p->lap*(int16_t)RCP_LINE_N+p->wp);
}

void RcpAiInit(RcpAi *ai,uint8_t personality){
    memset(ai,0,sizeof *ai);ai->pers=personality;ai->idle=255u;
    /* Offset steering decisions so the two equal-period drivers never do
     * their expensive aim/route calculation on the same gameplay update.
     * Deferred decisions retain start-line throttle; physics runs every tick. */
    ai->think=personality;ai->input=RCP_IN_THROTTLE;
    ai->timer=(uint8_t)(30u+personality*17u); ai->mistake=0; ai->stuck=0; ai->last_wp=0xFFu;
}

void RcpLineAhead(const RcpProgress *p,uint8_t ahead,int16_t *x,int16_t *y){
    uint8_t i=wrap((int16_t)p->wp+ahead);
    *x=lx(i); *y=ly(i);
}

void RcpAiRespawn(RcpAi *ai,RcpProgress *pr,RcpCar *c){
    uint8_t i=wrap((int16_t)pr->wp+1);
    int16_t tx,ty;
    tangent(i,&tx,&ty);
    RcpCarInit(c,(uint16_t)lx(i),(uint16_t)ly(i),RcpAtan2(tx,ty));
    pr->wp=i; ai->last_wp=i; ai->offset=0; ai->goal=0; ai->stuck=0; ai->mistake=0;
}

#ifndef RCP_AI_REVERSE_EXTRA
#define RCP_AI_REVERSE_EXTRA 6
#endif
#define P(f) pgm_read_byte(&pt->f)
#define D(f) pgm_read_byte(&skill_tab[g_difficulty].f)

uint8_t RcpAiDrive(RcpAi *ai,RcpCar *cars,RcpProgress *prog,uint8_t self,
                   uint8_t ncars,int16_t player_value){
    RcpCar *c=&cars[self];
    const AiPers *pt=&pers_tab[ai->pers];
    uint8_t wp=prog[self].wp;
    int16_t me=RcpProgressValue(&prog[self]);
#ifdef RCP_HOST_TEST
    if(rcp_ai_use_override) pt=&rcp_ai_override;
#endif

    /* Stuck (nosed into a wall, beached, wedged against a car): no new
     * line point for 2.5 s -- a moving car passes one every ~6 frames --
     * puts it back on the line. */
    if(wp!=ai->last_wp){ ai->last_wp=wp; ai->stuck=0; }
    else if(++ai->stuck>=150u){ RcpAiRespawn(ai,&prog[self],c); return 0; }

    /* drift toward the wander goal, 1 px every 4 frames */
    if(!(ai->timer&3u)){
        if(ai->offset<ai->goal) ai->offset++;
        else if(ai->offset>ai->goal) ai->offset--;
    }
    if(!--ai->timer){
        uint8_t rl=lb(wp,RCP_LINE_ROOM_L), rr=lb(wp,RCP_LINE_ROOM_R);
        uint16_t r=rnd();
        int16_t span=(int16_t)rl+rr;                     /* px/2 */
        int16_t g=(int16_t)((((uint16_t)(r&0xFFu)*(uint16_t)span)>>8)-rr);  /* in [-rr, rl] */
        ai->goal=(int8_t)(((int16_t)g*2*P(wander))>>8);
        ai->timer=(uint8_t)(64u+((r>>8)&127u));
    }
    if(ai->mistake) ai->mistake--;

    /* Pass232: human steering. Decisions are made once per steering
     * window (6-10 frames by difficulty/personality, i.e. 6-10 Hz) from what
     * the driver sees at that moment, then executed as ONE press of n
     * frames inside the window (a tap or a hold), never as frame-by-frame
     * flicking. Opposite directions are separated by a neutral gap, so a
     * left can never be followed straight away by a right. Misjudged press
     * lengths (personality gain) give natural under/over-correction; the
     * window latency gives natural overshoot. */
    if(ai->think){ ai->think--; goto press; }
    {
        uint8_t win=(uint8_t)(D(react)+P(react));
        ai->think=(uint8_t)(win-1u);
        ai->press_n=0; ai->press_at=0; ai->dir=0;
        uint8_t look=wrap((int16_t)wp+P(look)+(c->speed>>5));
        int16_t tx,ty,ax,ay,cap,band,top;
        uint8_t h,dead=P(dead),catch_=P(catch_),in=0,tl;
        int8_t e;
        /* aim point: the line ahead, shifted sideways by our offset */
        tangent(look,&tx,&ty);
        tl=approx_len(tx,ty);
        ax=(int16_t)(lx(look)+(int16_t)((ty*ai->offset)/tl));
        ay=(int16_t)(ly(look)-(int16_t)((tx*ai->offset)/tl));
        /* Anticipate: judge from where the car will be halfway through the
         * window (motion is vx*11/256 px per frame), the way a driver leads
         * a corner instead of reacting to where the car already is. */
        {
            int16_t k=(int16_t)(win>>1);
            int16_t px=(int16_t)((int16_t)c->x+(int16_t)(((int16_t)c->vx*11*k)>>8));
            int16_t py=(int16_t)((int16_t)c->y+(int16_t)(((int16_t)c->vy*11*k)>>8));
            h=RcpAtan2((int16_t)(ax-px),(int16_t)(ay-py));
        }
        /* Error of the direction of TRAVEL (heading - slip). With the NES
         * slip model a steering impulse adds to heading and slip alike, so
         * travel only turns once slip is at its limit (speed/2): turning is
         * done by holding the slide at the limit, straightening by winding
         * the slide back out. So steer the slip toward a wanted slip that is
         * proportional to the travel error, past the limit when the error
         * is big. */
        e=(int8_t)(uint8_t)(h-c->heading+(uint8_t)c->slip);

        /* rubber band: a few units of pace either way, from the race gap */
        band=(int16_t)((player_value-me)>>2);
        if(band>4) band=4;
        if(band<-6) band=-6;
        band=(int16_t)(((int16_t)band*D(band_scale))>>8);

        /* the occasional mistake */
        if(!ai->mistake && (rnd()&4095u)<(uint16_t)(P(err)*D(err_scale))){
            uint16_t duration=(uint16_t)(((uint16_t)(40u+(rnd()&31u))*D(mistake_scale))>>8);
            ai->mistake=(uint8_t)(duration?duration:1u);
        }
        if(ai->mistake){
            /* a lazy, late correction: the car runs wide or clips a kerb */
            dead=(uint8_t)(dead*4u);
            catch_>>=1;
        }
        dead=(uint8_t)(dead+D(dead_add));

        {
            int16_t lim=(int16_t)(c->speed>>1)+8;
            int16_t want=(int16_t)(((int16_t)e*catch_)>>2);
            int16_t gap,mag;
            if(want>lim) want=lim;
            if(want<-lim) want=(int16_t)-lim;
            gap=(int16_t)(want-(int16_t)c->slip);      /* + = needs RIGHT */
            mag=(int16_t)((gap<0?-gap:gap)-(int16_t)dead);
            /* Reversing costs more conviction than continuing: a driver lets
             * a small opposite error ride (slip decays on its own) instead of
             * counter-tapping, which is what made the bots wiggle. */
            if(ai->last_dir && (gap>0?1:-1)!=ai->last_dir) mag=(int16_t)(mag-RCP_AI_REVERSE_EXTRA);
            if(mag>0){
                /* a held button moves slip ~3 units/frame */
                uint16_t n=(uint16_t)(((uint16_t)mag*P(gain)+24u)/48u);
                int8_t d=(int8_t)(gap>0?1:-1);
                uint8_t at=0;
                if(!n) n=1;
                /* reversing: let go first (>= 4 frames of neutral) */
                if(ai->last_dir && d!=ai->last_dir && ai->idle<4u) at=(uint8_t)(4u-ai->idle);
                if(n>(uint16_t)(win-at)) n=(uint16_t)(win-at);
                ai->dir=d; ai->press_at=at; ai->press_n=(uint8_t)n;
            }
        }
        {
            uint8_t v1=lb(wrap((int16_t)wp+1),RCP_LINE_VMAX), v2=lb(look,RCP_LINE_VMAX);
            uint16_t pace=(uint16_t)(((uint16_t)P(pace)*D(pace_scale))>>8);
            cap=(int16_t)((((uint16_t)(v1<v2?v1:v2))*pace)>>8);
        }
        cap=(int16_t)(cap+band);
        { uint8_t t=P(top); top=(int16_t)((t>D(top_cut)?t-D(top_cut):0u)+band); }
        if(cap>top) cap=top;

        /* racecraft: the car just ahead of us */
        for(uint8_t o=0;o<ncars;o++){
            int16_t rel,dx,dy,lat,fwd;
            if(o==self) continue;
            rel=(int16_t)(RcpProgressValue(&prog[o])-me);
            if(rel<0 || rel>3) continue;
            dx=(int16_t)(cars[o].x-c->x); dy=(int16_t)(cars[o].y-c->y);
            /* A passing target projects to <=48 forward and <=12 sideways;
             * it cannot be 128 pixels away on either axis. Bound products
             * before projecting: 2*127*MAX_COMPONENT fits signed 16 bits. */
            if(dx<-127 || dx>127 || dy<-127 || dy>127) continue;
            tangent(wp,&tx,&ty);
            tl=approx_len(tx,ty);
            fwd=(int16_t)((dx*tx+dy*ty)/tl);
            lat=(int16_t)((dx*ty-dy*tx)/tl);   /* + = left */
            if(fwd<=0 || fwd>48 || lat>12 || lat<-12) continue;
            if(P(aggro) && c->speed+2u>cars[o].speed){
                /* pull out on the side with room, then come back */
                uint8_t rl=lb(wp,RCP_LINE_ROOM_L), rr=lb(wp,RCP_LINE_ROOM_R);
                ai->goal=(int8_t)((lat>0)?-(int8_t)(rr*2u-2u):(int8_t)(rl*2u-2u));
                if(ai->goal>24) ai->goal=24;
                if(ai->goal<-24) ai->goal=-24;
                ai->timer=90;
            }else if(fwd<24){
                cap=(int16_t)(cars[o].speed-2);              /* tuck in behind */
            }
        }

        if(c->speed<(uint8_t)(cap<0?0:cap) && (e<(int8_t)P(lift) && e>-(int8_t)P(lift)))
            in|=RCP_IN_THROTTLE;
        ai->input=in;
    }
press:
    {
        uint8_t f=(uint8_t)(D(react)+P(react)-1u-ai->think);   /* frame in window */
        uint8_t in=(uint8_t)(ai->input&RCP_IN_THROTTLE);
        if(ai->dir && f>=ai->press_at && f<(uint8_t)(ai->press_at+ai->press_n)){
            in|=(ai->dir>0)?RCP_IN_RIGHT:RCP_IN_LEFT;
            ai->last_dir=ai->dir; ai->idle=0;
        }else if(ai->idle<255u) ai->idle++;
        return in;
    }
}
#undef D
#undef P
