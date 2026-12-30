#include "TennisPlay.h"
#include "TennisData.h"
#include "TennisPhysics.h"
#include "TennisProfiles.h"
#include "TennisInput.h"

#define STROKE_ARM_FRAMES 12
#define STROKE_COOLDOWN_FRAMES 10
#define STROKE_ANIM_FRAMES 10
#define STRETCH_ANIM_FRAMES 13
#define DIVE_ANIM_FRAMES 22
#define DIVE_RECOVERY_FRAMES 34
#define REACH_X_Q3 FT_CM(145)
#define REACH_Z_Q3 FT_CM(165)
#define STRETCH_X_Q3 FT_CM(105)
#define STRETCH_Z_MIN_Q3 FT_CM(185)
#define STRETCH_Z_MAX_Q3 FT_CM(375)
#define DIVE_X_MIN_Q3 FT_CM(145)
#define DIVE_X_MAX_Q3 FT_CM(340)
#define DIVE_Z_Q3 FT_CM(105)
#define ATTACK_ZONE_Q3 FT_CM(700)
#define SERVE_HAND_Y_Q3 FT_CM(105)
#define SERVE_CONTACT_Y_Q3 FT_CM(250)
#define SERVE_TOSS_APEX_Q3 FT_CM(310)
#define SERVE_TOSS_RISE_FRAMES 18
#define SERVE_TOSS_CONTACT_FRAME 24
#define SERVE_BASELINE_EXTRA_Q3 FT_CM(50)
#define POINT_DELAY_FRAMES 55
#define CPU_SERVE_DELAY 36

/* aim_flags packs a 5-wide x target and a 3-deep z target into one byte.
 * This gives the CPU 15 useful landing zones without adding any SRAM.
 * Human input keeps the simple shoulder/depth controls, with D-pad left/right
 * plus the matching shoulder reaching closer to the sideline. */
#define AIM_H_MASK      0x07
#define AIM_H_FAR_LEFT  0
#define AIM_H_LEFT      1
#define AIM_H_CENTER    2
#define AIM_H_RIGHT     3
#define AIM_H_FAR_RIGHT 4
#define AIM_D_SHIFT     3
#define AIM_D_MASK      0x18
#define AIM_D_SHORT     0
#define AIM_D_NORMAL    1
#define AIM_D_DEEP      2

#define NO_HITTER 0xFF

static s16 abs16(s16 v){ return v < 0 ? (s16)-v : v; }

static u16 approxDistQ3(s16 ax,s16 az){
    u16 x=(u16)abs16(ax),z=(u16)abs16(az);
    u16 hi=x>z?x:z,lo=x>z?z:x;
    return (u16)(hi+(lo>>1));
}

/* Free Tennis computes the maximum usable racket power as the player's own
 * maximum plus 0.3x the incoming longitudinal ball speed.  Volley and
 * stretch/dive contacts attenuate that available power.  The desktop solver
 * then rejects trajectories that need more than this amount.  Our fixed-time
 * trajectory builder represents the same constraint by lengthening flight
 * time as available power falls. */
static u16 availablePowerCMS(const TennisBall *b,const TennisPlayer *p,
                             TennisShotKind kind,TennisReachKind reach,u8 quality){
    u16 incoming=(u16)(((s32)abs16(b->vel.z)*60L)>>FT_SHIFT);
    u16 power=(u16)(TennisProfile_MaxShotPowerCMS(p->profile)+
                    (((u32)incoming*TennisProfile_ExploitPowerQ8(p->profile))>>8));
    if(kind==TENNIS_SHOT_VOLLEY)
        power=(u16)(((u32)power*141u)>>8); /* source 0.55 */
    if(reach!=TENNIS_REACH_NORMAL)
        power=(u16)(((u32)power*128u)>>8); /* source 0.50 */
    power=(u16)(((u32)power*quality)>>8);
    if(power<760u) power=760u;
    return power;
}

static u8 preparationQualityQ8(const TennisStrokeState *s,u8 cpuControlled){
    u8 age;
    if(cpuControlled) return 255;
    age=(u8)(STROKE_ARM_FRAMES-(s->arm_frames>STROKE_ARM_FRAMES?
                                STROKE_ARM_FRAMES:s->arm_frames));
    /* Pressing exactly at contact is legal but gives less preparation.  A
     * stroke opened 2-8 frames before contact gets the full racket.  Very old
     * armed strokes lose a little precision rather than becoming unusable. */
    if(age==0) return 218;
    if(age==1) return 238;
    if(age<=8) return 255;
    if(age<=10) return 246;
    return 232;
}

static u8 contactQualityQ8(const TennisBall *b,const TennisPlayer *p,
                           const TennisStrokeState *s,TennisShotKind kind,
                           TennisReachKind reach,u8 cpuControlled){
    s16 direction=(p->player_no==0)?-1:1;
    u8 forehand=(u8)((p->player_no==0)?(b->pos.x>=p->pos.x):(b->pos.x<=p->pos.x));
    s16 idealX,idealZ;
    u16 errCm;
    s16 run;
    u16 q;

    if(kind==TENNIS_SHOT_SMASH){
        idealX=p->pos.x;
    }else{
        s16 side=(p->player_no==0)?(forehand?1:-1):(forehand?-1:1);
        idealX=(s16)(p->pos.x+side*FT_CM(110));
    }
    idealZ=(s16)(p->pos.z+direction*FT_CM(80));
    errCm=(u16)((approxDistQ3((s16)(b->pos.x-idealX),
                              (s16)(b->pos.z-idealZ))+4u)>>FT_SHIFT);

    /* Geometry is the main timing signal: an armed stroke fires at the first
     * legal contact, so opening too early tends to meet the ball on the edge
     * of reach while opening too late loses preparation. */
    q=255u;
    if(errCm>18u){
        u16 penalty=(u16)((errCm-18u)*3u/5u);
        if(penalty>92u) penalty=92u;
        q=(u16)(q-penalty);
    }

    /* Free Tennis impact research prefers lower run speed at contact.  Keep a
     * smaller version of that preference for humans and emergency CPU hits. */
    run=abs16(p->vel_x);
    if(abs16(p->vel_z)>run) run=abs16(p->vel_z);
    if(run>0){
        s16 normal=TennisInput_NormalStepQ3(p);
        u16 penalty=normal>0?(u16)(((u32)run*34u)/(u16)normal):34u;
        if(penalty>42u) penalty=42u;
        q=(q>penalty)?(u16)(q-penalty):(u16)128u;
    }

    if(reach==TENNIS_REACH_STRETCH && q>230u) q=230u;
    if(reach==TENNIS_REACH_DIVE && q>218u) q=218u;
    q=(u16)(((u32)q*preparationQualityQ8(s,cpuControlled))>>8);
    if(q<128u) q=128u;
    if(q>255u) q=255u;
    return (u8)q;
}

static void softenAimForQuality(s16 *tx,s16 *tz,s16 direction,u8 quality){
    s16 safeZ=(s16)(direction*FT_CM(875));
    if(quality>=250u) return;
    *tx=(s16)(((s32)(*tx)*quality)>>8);
    *tz=(s16)(safeZ+(((s32)(*tz-safeZ)*quality)>>8));
}

static u8 travelFramesForPower(const TennisBall *b,s16 tx,s16 tz,
                               u16 power,TennisShotKind kind){
    u16 distCm=(u16)((approxDistQ3((s16)(tx-b->pos.x),(s16)(tz-b->pos.z))+4u)>>FT_SHIFT);
    u32 f;
    u8 lo,hi;
    if(kind==TENNIS_SHOT_LOB) return 68;
    f=((u32)distCm*56u + power/2u)/power;
    switch(kind){
        default:
        case TENNIS_SHOT_TOPSPIN: lo=31; hi=66; break;
        case TENNIS_SHOT_SLICE:   lo=47; hi=78; break;
        case TENNIS_SHOT_VOLLEY:  lo=24; hi=60; break;
        case TENNIS_SHOT_SMASH:   lo=20; hi=42; break;
        case TENNIS_SHOT_LOB:     lo=60; hi=82; break;
    }
    if(f<lo) f=lo;
    if(f>hi) f=hi;
    return (u8)f;
}

static u8 otherPlayer(u8 p){ return (u8)(1-p); }

static u8 pointParity(const TennisScore *s){
    if(s->flags & TENNIS_SCORE_TIEBREAK)
        return (u8)((s->tie_points[0] + s->tie_points[1]) & 1);
    return (u8)((s->points[0] + s->points[1]) & 1);
}

static void clearBall(TennisBall *b){
    b->vel.x=b->vel.y=b->vel.z=0;
    b->spin.x=b->spin.y=b->spin.z=0;
    b->accel_rem.x=b->accel_rem.y=b->accel_rem.z=0;
    b->bounces=0;
    b->flags=TENNIS_BALL_STOPPED;
}

static void positionServerBall(TennisBall *b, const TennisPlayState *s,
                               const TennisPlayer players[2]){
    u8 server=s->score.server;
    s16 dir=(server==0)?1:-1;
    b->pos.x=players[server].pos.x;
    b->pos.y=SERVE_HAND_Y_Q3;
    b->pos.z=(s16)(dir*(COURT_HALF_L_Q3+SERVE_BASELINE_EXTRA_Q3));
    clearBall(b);
}

static void positionForServe(TennisBall *b, TennisPlayState *s,
                             TennisPlayer players[2]){
    u8 server=s->score.server;
    u8 receiver=otherPlayer(server);
    s16 dir=(server==0)?1:-1;
    u8 right=(u8)(pointParity(&s->score)==0);
    s16 serverX=(s16)(dir*(right?FT_CM(160):FT_CM(-160)));

    players[server].pos.x=serverX;
    players[server].pos.z=(s16)(dir*(COURT_HALF_L_Q3+SERVE_BASELINE_EXTRA_Q3));
    /* Only reset the receiver if they have wandered outside a sensible return
     * position. This still allows a human receiver to shift before service. */
    if(abs16(players[receiver].pos.z) < FT_CM(760))
        players[receiver].pos.z=(receiver==0)?FT_CM(1040):FT_CM(-1040);
    positionServerBall(b,s,players);
}

static void startServeReady(TennisBall *b, TennisPlayState *s,
                            TennisPlayer players[2], u8 keepFault){
    u8 i;
    s->phase=TENNIS_PHASE_SERVE_READY;
    s->serve_live=0;
    s->last_hitter=NO_HITTER;
    s->last_bounces=0;
    s->serve_timer=0;
    s->rally_hits=0;
    if(!keepFault) s->serve_faults=0;
    for(i=0;i<2;i++){
        if(!keepFault) TennisInput_ResetMovement(&players[i]);
        else TennisInput_StopPlayer(&players[i]);
        s->strokes[i].arm_frames=0;
        s->strokes[i].cooldown=0;
        s->strokes[i].anim_frames=0;
        s->strokes[i].reach_kind=TENNIS_REACH_NORMAL;
        s->strokes[i].recovery_frames=0;
    }
    positionForServe(b,s,players);
}

static void winSet(TennisPlayState *s, u8 winner){
    u8 sets_needed = (s->match_format == FT_FORMAT_3SET) ? 2u : 1u;
    s->score.sets[winner]++;
    s->score.games[0]=s->score.games[1]=0;
    s->score.points[0]=s->score.points[1]=0;
    s->score.tie_points[0]=s->score.tie_points[1]=0;
    s->score.flags &= (u8)~TENNIS_SCORE_TIEBREAK;
    s->last_callout = FT_CALL_SET;
    if(s->score.sets[winner]>=sets_needed){
        s->score.flags |= TENNIS_SCORE_MATCH_OVER;
        s->phase=TENNIS_PHASE_MATCH_OVER;
        s->last_callout = FT_CALL_MATCH;
    }
}

static void winGame(TennisPlayState *s, u8 winner){
    u8 loser=otherPlayer(winner);
    s->score.games[winner]++;
    s->score.points[0]=s->score.points[1]=0;
    /* Service alternates every completed game, including the last game of a set. */
    s->score.server=otherPlayer(s->score.server);
    s->last_callout = FT_CALL_GAME;

    if(s->score.games[winner]>=6 &&
       s->score.games[winner]>=s->score.games[loser]+2){
        winSet(s,winner);
    }else if(s->score.games[0]==6 && s->score.games[1]==6){
        s->score.flags |= TENNIS_SCORE_TIEBREAK;
        s->score.tie_points[0]=s->score.tie_points[1]=0;
        s->score.tiebreak_first_server=s->score.server;
    }
}

static void scorePointRaw(TennisPlayState *s, u8 winner){
    u8 loser=otherPlayer(winner);
    if(s->score.flags & TENNIS_SCORE_TIEBREAK){
        u8 total;
        s->score.tie_points[winner]++;
        if(s->score.tie_points[winner]>=7 &&
           s->score.tie_points[winner]>=s->score.tie_points[loser]+2){
            /* A won tiebreak records a 7-6 set. The player who served the first
             * tiebreak point receives in the first game of the next set. */
            s->score.games[winner]=7;
            s->score.games[loser]=6;
            s->score.server=otherPlayer(s->score.tiebreak_first_server);
            winSet(s,winner);
            return;
        }
        total=(u8)(s->score.tie_points[0]+s->score.tie_points[1]);
        if(total & 1) s->score.server=otherPlayer(s->score.server);
        return;
    }

    if(s->score.points[winner]==4){
        winGame(s,winner);                 /* advantage -> game */
    }else if(s->score.points[loser]==4){
        s->score.points[loser]=3;          /* opponent advantage -> deuce */
    }else if(s->score.points[winner]==3){
        if(s->score.points[loser]<3) winGame(s,winner);
        else s->score.points[winner]=4;    /* deuce -> advantage */
    }else{
        s->score.points[winner]++;
    }
}

static void finishPoint(TennisBall *b, TennisPlayState *s, u8 winner, u8 callout){
    clearBall(b);
    s->last_point_winner=winner;
    s->point_serial++;
    s->events |= FT_EVT_POINT_WON;
    s->last_callout = callout;
    if(callout == FT_CALL_ACE && winner < 2u && s->aces[winner] < 255u) s->aces[winner]++;
    else if(callout == FT_CALL_POINT && winner < 2u && s->winners[winner] < 255u) s->winners[winner]++;
    scorePointRaw(s,winner);
    if(s->score.flags & TENNIS_SCORE_MATCH_OVER){
        s->phase=TENNIS_PHASE_MATCH_OVER;
        return;
    }
    s->phase=TENNIS_PHASE_POINT_DELAY;
    s->delay_frames=POINT_DELAY_FRAMES;
    s->serve_live=0;
    s->serve_faults=0;
}

static void serviceFault(TennisBall *b, TennisPlayState *s,
                         TennisPlayer players[2]){
    if(s->serve_faults==0){
        s->serve_faults=1;
        s->events |= FT_EVT_FAULT;
        s->last_callout = FT_CALL_FAULT;
        startServeReady(b,s,players,1);
    }else{
        s->events |= FT_EVT_DOUBLE_FAULT;
        finishPoint(b,s,otherPlayer(s->score.server),FT_CALL_DOUBLE);
    }
}

static u8 incomingToPlayer(const TennisBall *b, const TennisPlayer *p){
    if(p->player_no==0) return (u8)(b->pos.z>0 && b->vel.z>0);
    return (u8)(b->pos.z<0 && b->vel.z<0);
}

static u8 inReachKind(const TennisBall *b,const TennisPlayer *p,
                      TennisShotKind kind,TennisReachKind reach){
    s16 maxY=TennisProfile_MaxShotHeightQ3(p->profile);
    s16 dx,dz,forward;
    if(kind==TENNIS_SHOT_SMASH) maxY=TennisProfile_MaxSmashHeightQ3(p->profile);
    if(!incomingToPlayer(b,p)) return 0;
    if(b->pos.y<FT_CM(8) || b->pos.y>maxY) return 0;
    dx=abs16((s16)(b->pos.x-p->pos.x));
    dz=abs16((s16)(b->pos.z-p->pos.z));

    if(reach==TENNIS_REACH_NORMAL)
        return (u8)(dx<=REACH_X_Q3 && dz<=REACH_Z_Q3);

    /* A smash is an ordinary overhead contact, never a stretch/dive pose. */
    if(kind==TENNIS_SHOT_SMASH) return 0;

    if(reach==TENNIS_REACH_STRETCH){
        /* Source foot/contact geometry is 50 cm sideways, 301 cm toward the
         * incoming ball. Require the ball to genuinely be in front. */
        forward=(p->player_no==0)?(s16)(p->pos.z-b->pos.z):
                                  (s16)(b->pos.z-p->pos.z);
        return (u8)(dx<=STRETCH_X_Q3 &&
                    forward>=STRETCH_Z_MIN_Q3 && forward<=STRETCH_Z_MAX_Q3);
    }

    /* Dive is primarily a lateral emergency save: source geometry is about
     * 271 cm sideways and only 20 cm in Z. Do not allow it when an ordinary
     * contact would have been sufficient. */
    return (u8)(dx>=DIVE_X_MIN_Q3 && dx<=DIVE_X_MAX_Q3 && dz<=DIVE_Z_Q3);
}

static u8 captureAim(u16 pad){
    u8 h=AIM_H_CENTER;
    u8 d=AIM_D_NORMAL;

    if((pad&(BTN_SL|BTN_SR))==(BTN_SL|BTN_SR)){
        /* Both shoulders are the explicit human dive modifier. Keep a useful
         * emergency aim: D-pad left/right selects the wide passing target. */
        if(pad&BTN_LEFT) h=AIM_H_FAR_LEFT;
        else if(pad&BTN_RIGHT) h=AIM_H_FAR_RIGHT;
    }else if(pad&BTN_SL)
        h=(pad&BTN_LEFT)?AIM_H_FAR_LEFT:AIM_H_LEFT;
    else if(pad&BTN_SR)
        h=(pad&BTN_RIGHT)?AIM_H_FAR_RIGHT:AIM_H_RIGHT;

    if((pad&BTN_DOWN) && !(pad&BTN_UP)) d=AIM_D_SHORT;
    else if((pad&BTN_UP) && !(pad&BTN_DOWN)) d=AIM_D_DEEP;

    return (u8)(h | (d<<AIM_D_SHIFT));
}

static s16 aimTargetX(u8 aim){
    switch(aim&AIM_H_MASK){
        case AIM_H_FAR_LEFT:  return FT_CM(-375);
        case AIM_H_LEFT:      return FT_CM(-265);
        case AIM_H_RIGHT:     return FT_CM(265);
        case AIM_H_FAR_RIGHT: return FT_CM(375);
        default:              return 0;
    }
}

static s16 aimTargetZ(u8 aim,s16 direction){
    switch((aim&AIM_D_MASK)>>AIM_D_SHIFT){
        case AIM_D_SHORT: return (s16)(direction*FT_CM(610));
        case AIM_D_DEEP:  return (s16)(direction*FT_CM(1095));
        default:          return (s16)(direction*FT_CM(920));
    }
}

static TennisShotKind contextualShot(const TennisBall *b,
                                     const TennisPlayer *p,
                                     TennisShotKind requested){
    if(requested==TENNIS_SHOT_LOB) return requested;
    /* Free Tennis allows an overhead from anywhere it can be reached, not only
     * after the player has already entered the net attack zone.  This also
     * lets the CPU's impact research deliberately set up a ground smash. */
    if(b->pos.y>=TennisProfile_MinSmashHeightQ3(p->profile) &&
       b->pos.y<=TennisProfile_MaxSmashHeightQ3(p->profile))
        return TENNIS_SHOT_SMASH;
    if(abs16(p->pos.z)<ATTACK_ZONE_Q3) return TENNIS_SHOT_VOLLEY;
    return requested;
}

static void strike(TennisBall *b, TennisPlayState *play,
                   const TennisPlayer *p, TennisStrokeState *s,
                   TennisShotKind kind,TennisReachKind reach){
    s16 tx,tz;
    s16 direction=(p->player_no==0)?-1:1;
    s16 spinY,spinZ;
    u8 frames,quality;
    u16 power;
    u8 cpuControlled=(u8)((p->player_no==0 && play->cpu_p1) ||
                          (p->player_no==1 && play->cpu_p2));

    tx=aimTargetX(s->aim_flags);
    tz=aimTargetZ(s->aim_flags,direction);
    s->forehand=(u8)((p->player_no==0)?(b->pos.x>=p->pos.x):(b->pos.x<=p->pos.x));
    quality=contactQualityQ8(b,p,s,kind,reach,cpuControlled);
    softenAimForQuality(&tx,&tz,direction,quality);

    switch(kind){
        default:
        case TENNIS_SHOT_TOPSPIN:
            spinY=TennisProfile_TopSpin(p->profile);
            spinZ=(s16)(direction*spinY);
            break;
        case TENNIS_SHOT_SLICE:
            spinY=TennisProfile_BackSpin(p->profile);
            spinZ=(s16)(-direction*((-spinY*4)/5));
            break;
        case TENNIS_SHOT_LOB:
            spinY=0; spinZ=0; break;
        case TENNIS_SHOT_VOLLEY:
            spinY=-80; spinZ=0;
            if(((s->aim_flags&AIM_D_MASK)>>AIM_D_SHIFT)!=AIM_D_DEEP)
                tz=(s16)(direction*FT_CM(760));
            break;
        case TENNIS_SHOT_SMASH:
            spinY=250; spinZ=(s16)(direction*250);
            tz=(s16)(direction*FT_CM(1060));
            break;
    }

    /* The original desktop AI is not perfectly deterministic in practice:
     * difficult/risky contacts sometimes miss.  Our AVR candidate set was
     * previously guaranteed safe, which made CPU-vs-CPU rallies effectively
     * endless and made the CPU unnaturally hard for a human to score against.
     * Add a small deterministic pressure-error model: emergency contacts can
     * miss occasionally, and otherwise one risky line is attempted after a
     * sustained rally.  The miss is only ~35-45 cm wide/long, never random. */
    if(cpuControlled){
        u8 miss=0;
        if(reach!=TENNIS_REACH_NORMAL &&
           ((play->point_serial+play->rally_hits+p->player_no)&3u)==0)
            miss=1;
        else if(play->rally_hits>=8 &&
                ((play->point_serial+play->rally_hits+p->player_no)%9u)==0)
            miss=1;
        if(miss){
            if(tx<0) tx=(s16)(-COURT_HALF_W_Q3-FT_CM(35));
            else if(tx>0) tx=(s16)(COURT_HALF_W_Q3+FT_CM(35));
            else tz=(s16)(direction*(COURT_HALF_L_Q3+FT_CM(45)));
        }
    }

    power=availablePowerCMS(b,p,kind,reach,quality);
    frames=travelFramesForPower(b,tx,tz,power,kind);

    /* Lobs intentionally stay high/slow. Emergency contacts inherit the
     * source's 0.5 power attenuation above; force volley-like spin as well. */
    if(reach!=TENNIS_REACH_NORMAL){
        spinY=-80;
        spinZ=0;
        if(frames<44) frames=44;
        if(reach==TENNIS_REACH_DIVE && frames<50) frames=50;
    }

    TennisPhysics_StrikeToTarget(b,tx,tz,frames,spinY,spinZ);
    play->events |= (kind == TENNIS_SHOT_SMASH) ? FT_EVT_HIT_HARD : FT_EVT_HIT_NORM;
    play->last_hitter=p->player_no;
    play->last_bounces=0;
    play->serve_live=0;
    if(play->rally_hits!=255) play->rally_hits++;
    s->reach_kind=(u8)reach;
    if(reach==TENNIS_REACH_DIVE){
        s->anim_frames=DIVE_ANIM_FRAMES;
        s->recovery_frames=DIVE_RECOVERY_FRAMES;
    }else if(reach==TENNIS_REACH_STRETCH){
        s->anim_frames=STRETCH_ANIM_FRAMES;
    }else{
        s->anim_frames=STROKE_ANIM_FRAMES;
    }
}

static u8 updateStroke(TennisBall *ball, TennisPlayState *play,
                       const TennisPlayer *player, TennisStrokeState *stroke,
                       u16 pad, u16 pressed){
    TennisShotKind kind;
    if(stroke->cooldown) stroke->cooldown--;
    if(stroke->arm_frames) stroke->arm_frames--;
    if(stroke->anim_frames) stroke->anim_frames--;
    if(stroke->recovery_frames){
        stroke->recovery_frames--;
        return 0;
    }

    if(pressed&BTN_A){
        stroke->shot_kind=TENNIS_SHOT_TOPSPIN;
        stroke->aim_flags=captureAim(pad);
        stroke->forehand=(u8)((player->player_no==0)?(ball->pos.x>=player->pos.x):(ball->pos.x<=player->pos.x));
        stroke->arm_frames=STROKE_ARM_FRAMES;
    }else if(pressed&BTN_B){
        stroke->shot_kind=TENNIS_SHOT_SLICE;
        stroke->aim_flags=captureAim(pad);
        stroke->forehand=(u8)((player->player_no==0)?(ball->pos.x>=player->pos.x):(ball->pos.x<=player->pos.x));
        stroke->arm_frames=STROKE_ARM_FRAMES;
    }else if(pressed&BTN_Y){
        stroke->shot_kind=TENNIS_SHOT_LOB;
        stroke->aim_flags=captureAim(pad);
        stroke->forehand=(u8)((player->player_no==0)?(ball->pos.x>=player->pos.x):(ball->pos.x<=player->pos.x));
        stroke->arm_frames=STROKE_ARM_FRAMES;
    }

    if(!stroke->arm_frames || stroke->cooldown) return 0;
    /* The receiver must allow a service to bounce before returning it. */
    if(play->serve_live && ball->bounces==0 &&
       player->player_no!=play->last_hitter) return 0;

    kind=contextualShot(ball,player,(TennisShotKind)stroke->shot_kind);
    {
        TennisReachKind reach=TENNIS_REACH_NORMAL;
        u8 explicitDive=(u8)((pad&BTN_SELECT)!=0 ||
                            (pad&(BTN_SL|BTN_SR))==(BTN_SL|BTN_SR));
        if(!inReachKind(ball,player,kind,TENNIS_REACH_NORMAL)){
            if(inReachKind(ball,player,kind,TENNIS_REACH_STRETCH))
                reach=TENNIS_REACH_STRETCH;
            else if(explicitDive && inReachKind(ball,player,kind,TENNIS_REACH_DIVE))
                reach=TENNIS_REACH_DIVE;
            else
                return 0;
        }
        strike(ball,play,player,stroke,kind,reach);
        stroke->shot_kind=(u8)kind;
        stroke->arm_frames=0;
        stroke->cooldown=STROKE_COOLDOWN_FRAMES;
        return 1;
    }
}

static u8 serveTargetIsRight(const TennisPlayState *s){
    return (u8)(pointParity(&s->score)==0);
}

static void beginServeToss(TennisBall *b,TennisPlayState *s,
                           const TennisPlayer players[2],TennisShotKind kind){
    u8 server=s->score.server;
    s->phase=TENNIS_PHASE_SERVE_TOSS;
    s->serve_timer=0;
    s->strokes[server].shot_kind=(u8)kind;
    s->strokes[server].forehand=1;
    s->strokes[server].anim_frames=STROKE_ANIM_FRAMES;
    b->pos.x=players[server].pos.x;
    b->pos.y=SERVE_HAND_Y_Q3;
    b->pos.z=players[server].pos.z;
    clearBall(b);
}

static void updateServeTossBall(TennisBall *b,const TennisPlayState *s,
                                const TennisPlayer players[2]){
    u8 server=s->score.server;
    u8 t=s->serve_timer;
    s32 y;
    b->pos.x=players[server].pos.x;
    b->pos.z=players[server].pos.z;
    if(t<=SERVE_TOSS_RISE_FRAMES){
        y=SERVE_HAND_Y_Q3 + ((s32)(SERVE_TOSS_APEX_Q3-SERVE_HAND_Y_Q3)*t)/SERVE_TOSS_RISE_FRAMES;
    }else{
        u8 fall=(u8)(t-SERVE_TOSS_RISE_FRAMES);
        y=SERVE_TOSS_APEX_Q3 - ((s32)(SERVE_TOSS_APEX_Q3-SERVE_CONTACT_Y_Q3)*fall)/
                                  (SERVE_TOSS_CONTACT_FRAME-SERVE_TOSS_RISE_FRAMES);
    }
    b->pos.y=(s16)y;
}

static void launchServe(TennisBall *b, TennisPlayState *s,
                        const TennisPlayer players[2], TennisShotKind kind){
    u8 server=s->score.server;
    s16 dir=(server==0)?-1:1; /* outgoing ball direction */
    s16 side=(server==0)?1:-1;
    u8 right=serveTargetIsRight(s);
    s16 targetX;
    s16 spinY,spinZ;
    u8 frames;

    /* Free Tennis uses ~192 km/h first serves and ~145 km/h second serves,
     * with much more spin on the second delivery. Keep that distinction in
     * the deterministic solver. B remains the optional slice variant. */
    if(s->serve_faults){
        frames=39;
        spinY=(kind==TENNIS_SHOT_SLICE)?-180:500;
        spinZ=(s16)(dir*((kind==TENNIS_SHOT_SLICE)?420:500));
    }else{
        frames=(kind==TENNIS_SHOT_SLICE)?37:33;
        spinY=(kind==TENNIS_SHOT_SLICE)?-120:0;
        spinZ=(s16)(dir*((kind==TENNIS_SHOT_SLICE)?300:0));
    }

    /* Diagonal service box. Near/right -> far/left and vice versa. */
    targetX=(s16)((right?-1:1)*side*FT_CM(220));
    b->pos.x=players[server].pos.x;
    b->pos.y=SERVE_CONTACT_Y_Q3;
    b->pos.z=players[server].pos.z;
    TennisPhysics_StrikeToTarget(b,targetX,(s16)(dir*FT_CM(430)),frames,spinY,spinZ);
    s->events |= s->serve_faults ? FT_EVT_HIT_NORM : FT_EVT_HIT_HARD;
    s->phase=TENNIS_PHASE_RALLY;
    s->serve_live=1;
    s->last_hitter=server;
    s->last_bounces=0;
}

static u8 inSinglesCourt(const TennisBall *b){
    return (u8)(abs16(b->pos.x)<=COURT_HALF_W_Q3 &&
                abs16(b->pos.z)<=COURT_HALF_L_Q3);
}

static u8 inOpponentHalf(const TennisBall *b, u8 hitter){
    if(!inSinglesCourt(b)) return 0;
    return (u8)((hitter==0)?(b->pos.z<0):(b->pos.z>0));
}

static u8 inCorrectServiceBox(const TennisBall *b, const TennisPlayState *s){
    u8 server=s->score.server;
    u8 right=serveTargetIsRight(s);
    if(abs16(b->pos.x)>COURT_HALF_W_Q3) return 0;
    if(server==0){
        if(b->pos.z>=0 || b->pos.z < -COURT_SERVICE_Z_Q3) return 0;
        return right ? (u8)(b->pos.x<=0) : (u8)(b->pos.x>=0);
    }
    if(b->pos.z<=0 || b->pos.z > COURT_SERVICE_Z_Q3) return 0;
    return right ? (u8)(b->pos.x>=0) : (u8)(b->pos.x<=0);
}

void TennisPlay_RestartMatch(TennisBall *ball, TennisPlayState *s,
                             TennisPlayer players[2]){
    u8 i;
    s->score.points[0]=s->score.points[1]=0;
    s->score.games[0]=s->score.games[1]=0;
    s->score.sets[0]=s->score.sets[1]=0;
    s->score.tie_points[0]=s->score.tie_points[1]=0;
    s->score.flags=(s->match_format == FT_FORMAT_TIEBREAK) ? TENNIS_SCORE_TIEBREAK : 0u;
    s->score.server=0;
    s->score.tiebreak_first_server=0;
    s->last_hitter=NO_HITTER;
    s->point_serial=0;
    s->last_point_winner=NO_HITTER;
    s->events=0;
    s->last_callout=FT_CALL_NONE;
    s->aces[0]=s->aces[1]=0;
    s->winners[0]=s->winners[1]=0;
    for(i=0;i<2;i++){
        s->strokes[i].arm_frames=0;
        s->strokes[i].shot_kind=TENNIS_SHOT_TOPSPIN;
        s->strokes[i].aim_flags=0;
        s->strokes[i].cooldown=0;
        s->strokes[i].forehand=1;
        s->strokes[i].anim_frames=0;
        s->strokes[i].reach_kind=TENNIS_REACH_NORMAL;
        s->strokes[i].recovery_frames=0;
    }
    players[0].player_no=0;
    players[1].player_no=1;
    players[0].pos.x=0; players[0].pos.z=FT_CM(1040);
    players[1].pos.x=0; players[1].pos.z=FT_CM(-1040);
    startServeReady(ball,s,players,0);
}

void TennisPlay_Init(TennisBall *ball, TennisPlayState *s,
                     TennisPlayer players[2]){
    players[0].profile=TENNIS_PLAYER_MATS;
    players[1].profile=TENNIS_PLAYER_PETE;
    s->match_format=FT_FORMAT_1SET;
    s->cpu_p1=0;
    s->cpu_p2=1;
    TennisPlay_RestartMatch(ball,s,players);
}

void TennisPlay_SetFormat(TennisPlayState *s, u8 format){
    s->match_format = (format < FT_FORMAT_COUNT) ? format : FT_FORMAT_1SET;
}

void TennisPlay_CyclePlayer(TennisBall *ball,TennisPlayState *s,
                            TennisPlayer players[2],u8 player_no){
    if(player_no>1) return;
    players[player_no].profile=TennisProfile_Next(players[player_no].profile);
    TennisPlay_RestartMatch(ball,s,players);
}

void TennisPlay_CycleSurfaceAndRestart(TennisBall *ball, TennisPlayState *s,
                                       TennisPlayer players[2]){
    TennisPhysics_CycleSurface();
    TennisPlay_RestartMatch(ball,s,players);
}

void TennisPlay_ToggleCpuP1(TennisPlayState *s){ s->cpu_p1^=1; }
void TennisPlay_ToggleCpuP2(TennisPlayState *s){ s->cpu_p2^=1; }

u8 TennisPlay_IsMovementEnabled(const TennisPlayState *s, u8 player_no){
    if(player_no<2 && s->strokes[player_no].recovery_frames) return 0;
    if(s->phase==TENNIS_PHASE_RALLY) return 1;
    if(s->phase==TENNIS_PHASE_SERVE_READY)
        return (u8)(player_no!=s->score.server);
    return 0;
}

u8 TennisPlay_BeforePhysics(TennisBall *ball, TennisPlayState *s,
                            TennisPlayer players[2],
                            const u16 pads[2], const u16 pressed[2]){
    u8 server;
    if(s->phase==TENNIS_PHASE_MATCH_OVER){
        if(pressed[0]&BTN_START) TennisPlay_RestartMatch(ball,s,players);
        return 0;
    }
    if(s->phase==TENNIS_PHASE_POINT_DELAY){
        if(s->delay_frames) s->delay_frames--;
        else startServeReady(ball,s,players,0);
        return 0;
    }
    if(s->phase==TENNIS_PHASE_SERVE_READY){
        TennisShotKind kind=TENNIS_SHOT_TOPSPIN;
        server=s->score.server;
        positionForServe(ball,s,players);
        if(s->serve_timer<255) s->serve_timer++;
        if(pressed[server]&BTN_B) kind=TENNIS_SHOT_SLICE;
        if((pressed[server]&(BTN_A|BTN_B|BTN_Y)) ||
           (((server==0 && s->cpu_p1) || (server==1 && s->cpu_p2)) &&
            s->serve_timer>=CPU_SERVE_DELAY)){
            beginServeToss(ball,s,players,kind);
        }
        return 0;
    }
    if(s->phase==TENNIS_PHASE_SERVE_TOSS){
        server=s->score.server;
        if(s->serve_timer<SERVE_TOSS_CONTACT_FRAME) s->serve_timer++;
        updateServeTossBall(ball,s,players);
        if(s->strokes[server].anim_frames) s->strokes[server].anim_frames--;
        if(s->serve_timer>=SERVE_TOSS_CONTACT_FRAME){
            launchServe(ball,s,players,(TennisShotKind)s->strokes[server].shot_kind);
            return 1;
        }
        return 0;
    }

    updateStroke(ball,s,&players[0],&s->strokes[0],pads[0],pressed[0]);
    updateStroke(ball,s,&players[1],&s->strokes[1],pads[1],pressed[1]);
    return 1;
}

void TennisPlay_AfterPhysics(TennisBall *ball, TennisPlayState *s,
                             TennisPlayer players[2]){
    if(s->phase!=TENNIS_PHASE_RALLY) return;

    if(s->serve_live && (ball->flags&TENNIS_BALL_HIT_NET)){
        s->events |= FT_EVT_NET;
        s->last_callout = FT_CALL_LET;
        startServeReady(ball,s,players,1);
        return;
    }
    if(ball->flags&TENNIS_BALL_HIT_NET){
        s->events |= FT_EVT_NET;
        ball->flags &= (u8)~TENNIS_BALL_HIT_NET;
    }

    if(ball->bounces!=s->last_bounces){
        s->last_bounces=ball->bounces;
        s->events |= FT_EVT_BOUNCE;
        if(ball->bounces==1){
            if(s->serve_live){
                if(!inCorrectServiceBox(ball,s)){
                    serviceFault(ball,s,players);
                    return;
                }
                s->serve_live=0;
            }else if(s->last_hitter!=NO_HITTER &&
                     !inOpponentHalf(ball,s->last_hitter)){
                s->events |= FT_EVT_OUT;
                finishPoint(ball,s,otherPlayer(s->last_hitter),FT_CALL_OUT);
                return;
            }
        }else if(ball->bounces>=2 && s->last_hitter!=NO_HITTER){
            u8 call = (s->rally_hits == 0u && s->last_hitter == s->score.server) ? FT_CALL_ACE : FT_CALL_POINT;
            finishPoint(ball,s,s->last_hitter,call);
            return;
        }
    }

    if((ball->flags&TENNIS_BALL_STOPPED) && s->last_hitter!=NO_HITTER){
        finishPoint(ball,s,otherPlayer(s->last_hitter),FT_CALL_OUT);
        return;
    }
    if((ball->pos.x<-WORLD_X_LIMIT_Q3 || ball->pos.x>WORLD_X_LIMIT_Q3) &&
       s->last_hitter!=NO_HITTER){
        s->events |= FT_EVT_OUT;
        finishPoint(ball,s,otherPlayer(s->last_hitter),FT_CALL_OUT);
    }
}
