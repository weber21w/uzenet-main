#include "TennisAI.h"
#include "TennisData.h"
#include "TennisProfiles.h"
#include "TennisPhysics.h"
#include "TennisInput.h"

/* This is intentionally a small integer translation of the ideas in Free
 * Tennis's computer-player research, not a literal port of its hundreds of
 * floating-point trajectory candidates.  The original judges impact quality,
 * opponent displacement, pace/depth, passing shots, approach shots and
 * volleys.  We keep those priorities while selecting among 15 guaranteed-safe
 * landing zones that TennisPlay encodes in the virtual joypad. */

#define AI_STEP_TOL_Q3       FT_CM(18)
#define AI_BASELINE_Z_Q3     FT_CM(-1035)
#define AI_APPROACH_Z_Q3     FT_CM(-560)
#define AI_CENTER_X_Q3       FT_CM(0)
#define AI_ATTACK_Z_Q3       FT_CM(695)  /* source: courtHt4 + about 101 cm */
#define AI_NO_MANS_NEAR_Q3   FT_CM(756)
#define AI_DECENTER_BIT_Q3   FT_CM(330)
#define AI_DECENTER_LITTLE_Q3 FT_CM(230)
#define AI_DECENTER_BIG_Q3   FT_CM(382)

#define AI_H_FAR_LEFT  0
#define AI_H_LEFT      1
#define AI_H_CENTER    2
#define AI_H_RIGHT     3
#define AI_H_FAR_RIGHT 4
#define AI_D_SHORT     0
#define AI_D_NORMAL    1
#define AI_D_DEEP      2

/* Impact research: Free Tennis judges ~180 points between the ball entering a
 * player's side and the second bounce.  On AVR we run the *real fixed-point
 * ball physics once per incoming shot and judge every third future frame.
 * This preserves bounce/spin/surface behavior without paying that cost every
 * display frame. */
#define AI_RESEARCH_MAX_FRAMES  84
#define AI_RESEARCH_SAMPLE_STEP 3
#define AI_RESEARCH_MIN_FRAMES  3
#define AI_IMPACT_X_OFFSET_Q3   FT_CM(110)
#define AI_IMPACT_Z_OFFSET_Q3   FT_CM(80)
/* Original Free Tennis emergency-contact geometry. */
#define AI_STRETCH_X_OFFSET_Q3  FT_CM(50)
#define AI_STRETCH_Z_OFFSET_Q3  FT_CM(301)
#define AI_DIVE_X_OFFSET_Q3     FT_CM(271)
#define AI_DIVE_Z_OFFSET_Q3     FT_CM(20)
#define AI_IMPACT_SIDE_Q3       FT_CM(50)
#define AI_OPENING_MARGIN_NORMAL  2
#define AI_OPENING_MARGIN_STRETCH 5
#define AI_OPENING_MARGIN_DIVE    7

#define AI_PLAN_NONE      0
#define AI_PLAN_NORMAL    1
#define AI_PLAN_STRETCH   2
#define AI_PLAN_DIVE      3
#define AI_PLAN_FALLBACK  4

static s16 abs16(s16 v){ return v<0?(s16)-v:v; }
static s16 clamp16(s16 v,s16 lo,s16 hi){ return v<lo?lo:(v>hi?hi:v); }

void TennisAI_Init(TennisAIState *ai){
    ai->target_x=0;
    ai->target_z=AI_BASELINE_Z_Q3;
    ai->impact_x=0;
    ai->impact_z=0;
    ai->plan_valid=0;
    ai->stroke_latched=0;
    ai->seen_point_serial=0;
    ai->attack_won=0;
    ai->attack_lost=0;
    ai->stay_won=0;
    ai->stay_lost=0;
}

static u8 isAttacking(const TennisPlayer *p){
    return (u8)(abs16(p->pos.z)<AI_ATTACK_Z_Q3);
}

static u8 isNoMansLand(const TennisPlayer *p){
    s16 z=abs16(p->pos.z);
    return (u8)(z>=AI_NO_MANS_NEAR_Q3 && z<=FT_CM(1210));
}

static void satInc(u8 *v){ if(*v!=255) (*v)++; }

static void updatePointMemory(TennisAIState *ai,const TennisPlayState *play,
                              const TennisPlayer *me){
    if(ai->seen_point_serial==play->point_serial) return;
    ai->seen_point_serial=play->point_serial;
    if(play->last_point_winner>1) return;
    if(isAttacking(me)){
        if(play->last_point_winner==1) satInc(&ai->attack_won);
        else satInc(&ai->attack_lost);
    }else{
        if(play->last_point_winner==1) satInc(&ai->stay_won);
        else satInc(&ai->stay_lost);
    }
}

static u8 shouldAttack(const TennisAIState *ai,const TennisPlayer *me){
    u16 total=(u16)ai->attack_won+ai->attack_lost+ai->stay_won+ai->stay_lost;
    if(total){
        s16 attackScore=(s16)ai->attack_won-(s16)ai->attack_lost;
        s16 stayScore=(s16)ai->stay_won-(s16)ai->stay_lost;
        return (u8)(attackScore>stayScore);
    }
    return (u8)((TennisProfile_Flags(me->profile)&TENNIS_PROFILE_PREFERS_VOLLEY)!=0);
}

static u16 max16u(u16 a,u16 b){ return a>b?a:b; }

static u8 validP2FootTarget(s16 x,s16 z){
    return (u8)(x>=-PLAYER_X_LIMIT_Q3 && x<=PLAYER_X_LIMIT_Q3 &&
                z<=-FT_CM(45) && z>=-PLAYER_Z_LIMIT_Q3);
}

/* Score one future contact point.  This is a fixed-point translation of the
 * original judgeImpactPoint priorities: attacking players prefer a high ball,
 * closeness to the net and low required run speed; stay-back players prefer a
 * contact around 170 cm and avoid drifting too far behind the baseline.  We
 * additionally include post-contact recovery so two equally reachable impacts
 * do not leave the CPU needlessly stranded. */
static s16 impactVote(const TennisPlayer *opp,
                      const TennisVec3 *impact,s16 footX,s16 footZ,
                      u16 runDist,u8 frames,u8 isVolley,u8 isSmash,
                      u8 wantsAttack,u8 forehand,u8 reachKind){
    s16 score=0;
    s16 h=(s16)(impact->y>>4);
    s16 run=(s16)(runDist>>4);
    s16 recoveryX=(s16)(opp->pos.x/5);
    s16 recoveryZ=wantsAttack?AI_APPROACH_Z_Q3:AI_BASELINE_Z_Q3;
    s16 recover=(s16)((abs16((s16)(footX-recoveryX))+
                       abs16((s16)(footZ-recoveryZ)))>>5);

    if(wantsAttack){
        /* Higher contact and a position nearer the net dominate, like the
         * source's 0.2 height / 0.7 net-closeness / 0.1 run-speed vote. */
        score+=(s16)(h*2);
        score+=(s16)((PLAYER_Z_LIMIT_Q3-abs16(footZ))>>4);
        score-=(s16)(run*2);
    }else{
        s16 ideal=FT_CM(170);
        score-=(s16)(abs16((s16)(impact->y-ideal))>>3);
        if(abs16(footZ)>COURT_HALF_L_Q3)
            score-=(s16)((abs16(footZ)-COURT_HALF_L_Q3)>>3);
        score-=run;
    }

    /* Preserve the source's category preference: smash-volley first, then a
     * normal volley close to the net, then ordinary ground contacts. */
    if(isVolley && isSmash) score+=700;
    else if(isVolley && abs16(impact->z)<FT_CM(600)) score+=420;
    else if(isVolley) score+=220;
    else if(isSmash) score+=110;
    else score+=180;

    score-=recover;
    score-=(s16)frames; /* small bias toward an earlier equally-good contact */
    if(forehand) score+=18;
    /* Free Tennis treats stretch/dive as lower-quality emergency research.
     * The hierarchy below already prefers normal > stretch > dive; these
     * small penalties choose the cleaner contact within a tied category. */
    if(reachKind==TENNIS_REACH_STRETCH) score-=190;
    else if(reachKind==TENNIS_REACH_DIVE) score-=380;
    return score;
}

static void judgeImpactOption(const TennisPlayer *me,const TennisPlayer *opp,
                              const TennisVec3 *impact,u8 frames,u8 isVolley,
                              u8 isSmash,u8 wantsAttack,u8 forehand,u8 reachKind,
                              u16 normalStep,u16 sprintStep,u16 sprintBudgetFrames,
                              s16 *bestVote,s16 *bestX,s16 *bestZ,
                              s16 *bestImpactX,s16 *bestImpactZ,u8 *bestReach,
                              u8 *found){
    s16 footX,footZ;
    u16 dx,dz,runDist,maxReach;
    s16 vote;
    u8 usableFrames,openingMargin;

    if(isSmash){
        footX=impact->x;
        footZ=(s16)(impact->z-AI_IMPACT_Z_OFFSET_Q3);
        reachKind=TENNIS_REACH_NORMAL;
    }else if(reachKind==TENNIS_REACH_STRETCH){
        footX=(s16)(impact->x+(forehand?AI_STRETCH_X_OFFSET_Q3:-AI_STRETCH_X_OFFSET_Q3));
        footZ=(s16)(impact->z-AI_STRETCH_Z_OFFSET_Q3);
    }else if(reachKind==TENNIS_REACH_DIVE){
        footX=(s16)(impact->x+(forehand?AI_DIVE_X_OFFSET_Q3:-AI_DIVE_X_OFFSET_Q3));
        footZ=(s16)(impact->z-AI_DIVE_Z_OFFSET_Q3);
    }else{
        footX=(s16)(impact->x+(forehand?AI_IMPACT_X_OFFSET_Q3:-AI_IMPACT_X_OFFSET_Q3));
        footZ=(s16)(impact->z-AI_IMPACT_Z_OFFSET_Q3);
    }
    if(!validP2FootTarget(footX,footZ)) return;

    dx=(u16)abs16((s16)(footX-me->pos.x));
    dz=(u16)abs16((s16)(footZ-me->pos.z));
    runDist=max16u(dx,dz);
    openingMargin=(reachKind==TENNIS_REACH_DIVE)?AI_OPENING_MARGIN_DIVE:
                  (reachKind==TENNIS_REACH_STRETCH)?AI_OPENING_MARGIN_STRETCH:
                  AI_OPENING_MARGIN_NORMAL;
    usableFrames=frames>openingMargin?(u8)(frames-openingMargin):0;
    {
        u16 sprintFrames=usableFrames;
        if(sprintFrames>sprintBudgetFrames) sprintFrames=sprintBudgetFrames;
        maxReach=(u16)(sprintStep*sprintFrames +
                 normalStep*(u16)(usableFrames-sprintFrames));
    }
    if(runDist>maxReach) return;

    /* Emergency contacts are legal candidates, but impactVote penalizes their
     * reduced power so an ordinary stroke wins whenever it is comparably good.
     * This matters because an early stretch can be better tennis than waiting
     * for a much later normal contact after the bounce. */
    vote=impactVote(opp,impact,footX,footZ,runDist,frames,isVolley,
                    isSmash,wantsAttack,forehand,reachKind);
    if(!*found || vote>*bestVote){
        *bestVote=vote;
        *bestX=footX;
        *bestZ=footZ;
        *bestImpactX=impact->x;
        *bestImpactZ=impact->z;
        *bestReach=reachKind;
        *found=1;
    }
}

/* Research a reachable impact using the same ball integrator as gameplay.
 * The copy is stack-local and this is called once per opponent shot, so there
 * is no persistent SRAM cost and no per-frame trajectory-search burden. */
static u8 researchImpact(TennisAIState *ai,const TennisBall *ball,
                         const TennisPlayState *play,
                         const TennisPlayer players[2],u8 wantsAttack){
    TennisBall sim=*ball;
    const TennisPlayer *me=&players[1];
    const TennisPlayer *opp=&players[0];
    s16 bestVote=-32767,bestX=AI_CENTER_X_Q3,bestZ=AI_BASELINE_Z_Q3;
    s16 bestImpactX=0,bestImpactZ=0;
    u8 found=0,frame,bestReach=TENNIS_REACH_DIVE;
    s16 maxShot=TennisProfile_MaxShotHeightQ3(me->profile);
    s16 minSmash=TennisProfile_MinSmashHeightQ3(me->profile);
    s16 maxSmash=TennisProfile_MaxSmashHeightQ3(me->profile);
    u16 normalStep=(u16)TennisInput_NormalStepQ3(me);
    u16 sprintStep=(u16)TennisInput_MaxSprintStepQ3(me);
    u16 sprintBudgetFrames=0;
    if(sprintStep>normalStep && me->sprint_left_cm){
        u16 cmPerFrame=(u16)((sprintStep+FT_ONE-1)>>FT_SHIFT);
        if(cmPerFrame) sprintBudgetFrames=(u16)(me->sprint_left_cm/cmPerFrame);
    }

    for(frame=1;frame<=AI_RESEARCH_MAX_FRAMES;frame++){
        TennisPhysics_UpdateBall(&sim);
        if(sim.flags&TENNIS_BALL_STOPPED) break;
        if(sim.bounces>1) break;
        if(frame<AI_RESEARCH_MIN_FRAMES || (frame%AI_RESEARCH_SAMPLE_STEP)!=0) continue;
        if(sim.pos.z>-AI_IMPACT_SIDE_Q3) continue;
        if(sim.pos.y<FT_CM(8)) continue;

        if(play->serve_live && sim.bounces==0) continue;

        if(sim.pos.y<=maxShot){
            u8 isVolley=(u8)(sim.bounces==0);
            /* Normal first, then the source's 50/301 cm forward stretch, then
             * the 271/20 cm lateral dive. The hierarchy keeps a dive truly
             * exceptional instead of making it a superior generic reach. */
            judgeImpactOption(me,opp,&sim.pos,frame,isVolley,0,wantsAttack,1,TENNIS_REACH_NORMAL,normalStep,sprintStep,sprintBudgetFrames,
                              &bestVote,&bestX,&bestZ,&bestImpactX,&bestImpactZ,&bestReach,&found);
            judgeImpactOption(me,opp,&sim.pos,frame,isVolley,0,wantsAttack,0,TENNIS_REACH_NORMAL,normalStep,sprintStep,sprintBudgetFrames,
                              &bestVote,&bestX,&bestZ,&bestImpactX,&bestImpactZ,&bestReach,&found);
            judgeImpactOption(me,opp,&sim.pos,frame,isVolley,0,wantsAttack,1,TENNIS_REACH_STRETCH,normalStep,sprintStep,sprintBudgetFrames,
                              &bestVote,&bestX,&bestZ,&bestImpactX,&bestImpactZ,&bestReach,&found);
            judgeImpactOption(me,opp,&sim.pos,frame,isVolley,0,wantsAttack,0,TENNIS_REACH_STRETCH,normalStep,sprintStep,sprintBudgetFrames,
                              &bestVote,&bestX,&bestZ,&bestImpactX,&bestImpactZ,&bestReach,&found);
            judgeImpactOption(me,opp,&sim.pos,frame,isVolley,0,wantsAttack,1,TENNIS_REACH_DIVE,normalStep,sprintStep,sprintBudgetFrames,
                              &bestVote,&bestX,&bestZ,&bestImpactX,&bestImpactZ,&bestReach,&found);
            judgeImpactOption(me,opp,&sim.pos,frame,isVolley,0,wantsAttack,0,TENNIS_REACH_DIVE,normalStep,sprintStep,sprintBudgetFrames,
                              &bestVote,&bestX,&bestZ,&bestImpactX,&bestImpactZ,&bestReach,&found);
        }
        if(sim.pos.y>=minSmash && sim.pos.y<=maxSmash){
            judgeImpactOption(me,opp,&sim.pos,frame,(u8)(sim.bounces==0),1,
                              wantsAttack,1,TENNIS_REACH_NORMAL,normalStep,sprintStep,sprintBudgetFrames,
                              &bestVote,&bestX,&bestZ,
                              &bestImpactX,&bestImpactZ,&bestReach,&found);
        }
    }

    if(found){
        ai->target_x=bestX;
        ai->target_z=bestZ;
        ai->impact_x=bestImpactX;
        ai->impact_z=bestImpactZ;
        return (u8)(bestReach+AI_PLAN_NORMAL);
    }
    return AI_PLAN_NONE;
}

static s16 predictXAtFarContact(const TennisBall *b){
    s16 targetZ=FT_CM(-900);
    s32 frames;
    s32 x;
    if(b->vel.z>=-1) return b->pos.x;
    frames=((s32)b->pos.z-targetZ)/(-(s32)b->vel.z);
    if(frames<0) frames=0;
    if(frames>80) frames=80;
    x=(s32)b->pos.x+(s32)b->vel.x*frames;
    return clamp16((s16)x,-PLAYER_X_LIMIT_Q3,PLAYER_X_LIMIT_Q3);
}

static u8 ballComingToP2(const TennisBall *b){
    return (u8)(b->vel.z<0 && b->pos.z<FT_CM(650));
}

static u16 movementToward(const TennisPlayer *p,s16 tx,s16 tz,u8 urgency){
    u16 pad=0;
    u16 dx=(u16)abs16((s16)(p->pos.x-tx));
    u16 dz=(u16)abs16((s16)(p->pos.z-tz));
    u16 far=dx>dz?dx:dz;
    if(p->pos.x<tx-AI_STEP_TOL_Q3) pad|=BTN_RIGHT;
    else if(p->pos.x>tx+AI_STEP_TOL_Q3) pad|=BTN_LEFT;
    if(p->pos.z<tz-AI_STEP_TOL_Q3) pad|=BTN_DOWN;
    else if(p->pos.z>tz+AI_STEP_TOL_Q3) pad|=BTN_UP;

    /* Preserve sprint for actual interception.  On recovery, use it only when
     * badly displaced and enough of the 800 cm point budget remains. */
    if(p->sprint_left_cm>FT_CM(0)){
        if(urgency>=2){
            if(far>FT_CM(120)) pad|=BTN_X;
        }else if(urgency==1){
            if(far>FT_CM(220) && p->sprint_left_cm>100u) pad|=BTN_X;
        }else if(far>FT_CM(340) && p->sprint_left_cm>350u){
            pad|=BTN_X;
        }
    }
    return pad;
}

/* Recovery position shades toward the likely reply rather than blindly
 * returning to x=0.  While our shot travels toward P1, ball X is a cheap proxy
 * for the open angle; opponent X adds the hitter's likely contact geometry. */
static s16 recoveryX(const TennisBall *ball,const TennisPlayer *opp){
    s32 x=(s32)ball->pos.x*2L + opp->pos.x;
    x/=5L;
    return clamp16((s16)x,FT_CM(-260),FT_CM(260));
}

static s16 targetXForIndex(u8 h){
    switch(h){
        case AI_H_FAR_LEFT:  return FT_CM(-375);
        case AI_H_LEFT:      return FT_CM(-265);
        case AI_H_RIGHT:     return FT_CM(265);
        case AI_H_FAR_RIGHT: return FT_CM(375);
        default:             return 0;
    }
}

static u16 aimPadFor(u8 h,u8 d){
    u16 pad=0;
    switch(h){
        case AI_H_FAR_LEFT:  pad|=BTN_SL|BTN_LEFT; break;
        case AI_H_LEFT:      pad|=BTN_SL; break;
        case AI_H_RIGHT:     pad|=BTN_SR; break;
        case AI_H_FAR_RIGHT: pad|=BTN_SR|BTN_RIGHT; break;
        default: break;
    }
    if(d==AI_D_SHORT) pad|=BTN_DOWN;
    else if(d==AI_D_DEEP) pad|=BTN_UP;
    return pad;
}

static s16 paceProxy(const TennisBall *ball,s16 tx,u8 d){
    /* With a fixed flight-time solver, longer horizontal/depth displacement
     * means a faster shot.  This is the integer equivalent of the source
     * voteSpeed term and is cheap enough to evaluate 15 times at contact. */
    s16 p=(s16)(abs16((s16)(tx-ball->pos.x))>>4);
    if(d==AI_D_DEEP) p+=180;
    else if(d==AI_D_NORMAL) p+=105;
    else p+=45;
    return p;
}

static s16 distanceProxy(const TennisPlayer *opp,s16 tx){
    return (s16)(abs16((s16)(tx-opp->pos.x))>>4);
}

static s16 candidateVote(const TennisBall *ball,const TennisPlayer *me,
                         const TennisPlayer *opp,TennisShotKind kind,u8 wantsAttack,
                         u8 h,u8 d){
    s16 tx=targetXForIndex(h);
    s16 dist=distanceProxy(opp,tx);
    s16 pace=paceProxy(ball,tx,d);
    s16 depth=(d==AI_D_DEEP)?160:(d==AI_D_NORMAL?95:35);
    s16 score=0;
    s16 mx=me->pos.x, ox=opp->pos.x;
    u8 oppAttack=isAttacking(opp);
    u8 meAttack=isAttacking(me);
    u8 profile=me->profile;

    if(kind==TENNIS_SHOT_SLICE && d==AI_D_SHORT && h!=AI_H_CENTER){
        /* The low backspin arc can clip the net on the sharpest short angle.
         * The desktop trajectory builder rejects those candidates; penalize
         * them here instead of spending runtime on an exact net solve. */
        return -1200;
    }

    if(kind==TENNIS_SHOT_LOB){
        score=(s16)(dist*2 + depth*3);
        if(d==AI_D_SHORT) score-=240;
        if(h==AI_H_CENTER && abs16(ox)<AI_DECENTER_LITTLE_Q3) score-=40;
        return score;
    }

    if(kind==TENNIS_SHOT_SMASH){
        score=(s16)(pace*3 + dist*2 + depth);
        if(d==AI_D_SHORT) score-=120;
        return score;
    }

    if(kind==TENNIS_SHOT_VOLLEY){
        /* Source volleys value a low/decisive ball and opponent displacement.
         * If the opponent is stranded in no-man's-land, keep it deeper. */
        score=(s16)(dist*3 + pace);
        if(isNoMansLand(opp)) score+=(s16)(depth*2);
        else if(d==AI_D_SHORT) score+=100;
        if(h==AI_H_CENTER) score-=35;
        return score;
    }

    if(oppAttack){
        /* Passing shot: the desktop AI overwhelmingly weights pace, with a
         * smaller displacement term.  Avoid drop shots unless lobbing. */
        score=(s16)(pace*4 + dist*2 + depth);
        if(d==AI_D_SHORT) score-=180;
        if(h==AI_H_CENTER) score-=100;
        return score;
    }

    if(meAttack){
        /* Approach/power shot blend: move the opponent, keep reasonable depth,
         * and do not always blast the ball as hard as a baseline exchange. */
        score=(s16)(dist*3 + depth*2 + pace);
        if(d==AI_D_SHORT && abs16(opp->pos.z)>FT_CM(930)) score+=80;
        return score;
    }

    if(wantsAttack){
        /* Free Tennis's AttackApproach vote favors displacement and length but
         * deliberately avoids maximum pace, buying time to close the net. */
        s16 mediumPacePenalty=abs16((s16)(pace-225));
        score=(s16)(dist*3 + depth*3 - mediumPacePenalty);
        if(d==AI_D_SHORT) score-=80;
        return score;
    }

    /* Baseline rally.  These weights mirror the source personalities:
     * Pete is pace-heavy, Ivan especially so on clay, Mats balances placement
     * and pace. */
    if(profile==TENNIS_PLAYER_PETE)
        score=(s16)(dist + pace*4 + depth*2);
    else if(profile==TENNIS_PLAYER_IVAN){
        if(TennisPhysics_GetSurface()==TENNIS_SURFACE_CLAY)
            score=(s16)(dist + pace*5 + depth*2);
        else
            score=(s16)(dist*2 + pace*4 + depth*2);
    }else
        score=(s16)(dist*3 + pace*3 + depth*2);

    if(d==AI_D_SHORT) score-=120;

    /* When decentered, Free Tennis strongly prefers a long cross-court ball to
     * buy recovery time unless the opponent has already vacated the line. */
    if(abs16(mx)>AI_DECENTER_BIT_Q3){
        u8 targetOpposite=(u8)((mx<0 && tx>0) || (mx>0 && tx<0));
        u8 oppOpposite=(u8)((mx<0 && ox>AI_DECENTER_BIG_Q3) ||
                            (mx>0 && ox<-AI_DECENTER_BIG_Q3));
        if(oppOpposite){
            if((mx<0 && tx<0) || (mx>0 && tx>0)) score+=170; /* down line */
        }else if(targetOpposite){
            score+=190; /* long diagonal */
            if(d==AI_D_DEEP) score+=80;
        }
    }else if(abs16(ox)>AI_DECENTER_LITTLE_Q3){
        /* Centered hitter: lean into the open court. */
        if((ox<0 && tx>0) || (ox>0 && tx<0)) score+=150;
    }

    return score;
}

static u16 chooseAimPad(const TennisBall *ball,const TennisPlayer *me,
                        const TennisPlayer *opp,TennisShotKind kind,u8 wantsAttack){
    s16 best=-32767;
    u8 bestH=AI_H_CENTER,bestD=AI_D_DEEP;
    u8 h,d;
    for(d=0;d<3;d++){
        for(h=0;h<5;h++){
            s16 v=candidateVote(ball,me,opp,kind,wantsAttack,h,d);
            if(v>best){ best=v; bestH=h; bestD=d; }
        }
    }
    return aimPadFor(bestH,bestD);
}

static TennisShotKind chooseShotKind(const TennisBall *ball,
                                     const TennisPlayer *me,
                                     const TennisPlayer *opp){
    u8 pf=TennisProfile_Flags(me->profile);
    if(isAttacking(me)){
        if(ball->pos.y>=TennisProfile_MinSmashHeightQ3(me->profile))
            return TENNIS_SHOT_SMASH;
        return TENNIS_SHOT_VOLLEY;
    }

    if(isAttacking(opp)){
        /* Don't lob every net rush.  Use the lob mainly when defending a low
         * ball against a close/centered opponent; otherwise hit a passing shot. */
        if(abs16(opp->pos.z)<FT_CM(470) && abs16(opp->pos.x)<FT_CM(270) &&
           ball->pos.y<FT_CM(145))
            return TENNIS_SHOT_LOB;
        return TENNIS_SHOT_TOPSPIN;
    }

    if(ball->pos.y<FT_CM(72) && abs16(me->pos.z)>FT_CM(760) &&
       !(pf&TENNIS_PROFILE_PREFERS_VOLLEY))
        return TENNIS_SHOT_SLICE;
    return TENNIS_SHOT_TOPSPIN;
}

static u16 buttonForShot(TennisShotKind kind){
    if(kind==TENNIS_SHOT_SLICE) return BTN_B;
    if(kind==TENNIS_SHOT_LOB) return BTN_Y;
    return BTN_A; /* contextualShot turns A into volley/smash near the net */
}

u16 TennisAI_UpdateP2(TennisAIState *ai, const TennisBall *ball,
                      const TennisPlayState *play,
                      const TennisPlayer players[2], u16 *pressed_out){
    const TennisPlayer *me=&players[1];
    const TennisPlayer *opp=&players[0];
    u16 pad=0;
    u16 press=0;
    u8 wantsAttack;

    *pressed_out=0;
    if(!play->cpu_p2) return 0;
    updatePointMemory(ai,play,me);
    wantsAttack=shouldAttack(ai,me);
    if(play->phase==TENNIS_PHASE_POINT_DELAY || play->phase==TENNIS_PHASE_MATCH_OVER ||
       play->phase==TENNIS_PHASE_SERVE_TOSS) return 0;
    if(play->phase==TENNIS_PHASE_SERVE_READY){
        ai->plan_valid=0;
        if(play->score.server==1) return 0;
        ai->target_x=(s16)(opp->pos.x/5); /* shade toward the server */
        ai->target_z=AI_BASELINE_Z_Q3;
        return movementToward(me,ai->target_x,ai->target_z,0);
    }

    if(ballComingToP2(ball)){
        if(!ai->plan_valid){
            u8 pf=TennisProfile_Flags(me->profile);
            u8 plan=researchImpact(ai,ball,play,players,wantsAttack);
            if(plan){
                ai->plan_valid=plan;
            }else{
                /* Emergency fallback if no sampled contact is reachable. Mark
                 * it as attempted so an impossible ball does not rerun the
                 * 84-frame research on every display frame. */
                ai->plan_valid=AI_PLAN_FALLBACK;
                ai->target_x=predictXAtFarContact(ball);
                if(pf&TENNIS_PROFILE_ANTICIPATES){
                    s16 lead=(s16)(ball->vel.x*2);
                    ai->target_x=clamp16((s16)(ai->target_x+lead),
                                         -PLAYER_X_LIMIT_Q3,PLAYER_X_LIMIT_Q3);
                }
                ai->target_z=AI_BASELINE_Z_Q3;
            }
        }
    }else{
        ai->plan_valid=0;
        /* Source players recover toward center after striking.  The
         * attack/stay-back memory decides whether to keep closing the net. */
        ai->target_x=recoveryX(ball,opp);
        if(wantsAttack && ball->vel.z>0 && abs16(me->pos.z)<FT_CM(1080))
            ai->target_z=AI_APPROACH_Z_Q3;
        else
            ai->target_z=AI_BASELINE_Z_Q3;
    }
    pad|=movementToward(me,ai->target_x,ai->target_z,
                        ballComingToP2(ball)?2:(wantsAttack?1:0));

    if(ballComingToP2(ball) && ball->pos.y>FT_CM(12) && ball->pos.y<FT_CM(350) &&
       ((ai->plan_valid==AI_PLAN_FALLBACK &&
         abs16((s16)(ball->pos.x-me->pos.x))<FT_CM(155) &&
         abs16((s16)(ball->pos.z-me->pos.z))<FT_CM(175)) ||
        (ai->plan_valid!=AI_PLAN_FALLBACK && ai->plan_valid!=AI_PLAN_NONE &&
         abs16((s16)(ball->pos.x-ai->impact_x))<FT_CM(85) &&
         abs16((s16)(ball->pos.z-ai->impact_z))<FT_CM(85)))){
        if(!ai->stroke_latched){
            TennisShotKind kind=chooseShotKind(ball,me,opp);
            u16 shot=buttonForShot(kind);
            pad|=shot;
            pad|=chooseAimPad(ball,me,opp,kind,wantsAttack);
            /* BTN_SELECT is an internal virtual-pad modifier here; only raw
             * joypad SELECT reaches the menu handling in FreeTennis.c. */
            if(ai->plan_valid==AI_PLAN_DIVE) pad|=BTN_SELECT;
            press|=shot;
            ai->stroke_latched=1;
        }
    }else{
        ai->stroke_latched=0;
    }
    *pressed_out=press;
    return pad;
}


/* The tactical/interception code above is written in the original camera's
 * far-side coordinate convention (P2 at negative Z).  For CPU P1, mirror the
 * complete simulation about the net and swap player roles on the stack.  This
 * avoids maintaining two subtly different AI implementations and keeps the
 * expensive research identical for both sides.
 *
 * Up/Down are mirrored only for movement.  On the actual stroke frame they are
 * placement modifiers (Up=deep, Down=short) and therefore remain unchanged;
 * accepting one frame of opposite-Z movement at impact is preferable to
 * reversing the intended shot depth. */
u16 TennisAI_UpdateP1(TennisAIState *ai, const TennisBall *ball,
                      const TennisPlayState *play,
                      const TennisPlayer players[2], u16 *pressed_out){
    TennisBall mb=*ball;
    TennisPlayer mp[2];
    TennisPlayState ms=*play;
    u16 pad,press;

    mp[1]=players[0];
    mp[0]=players[1];
    mp[1].player_no=1;
    mp[0].player_no=0;
    mp[1].pos.z=(s16)-mp[1].pos.z;
    mp[0].pos.z=(s16)-mp[0].pos.z;
    mp[1].vel_z=(s16)-mp[1].vel_z;
    mp[0].vel_z=(s16)-mp[0].vel_z;

    mb.pos.z=(s16)-mb.pos.z;
    mb.vel.z=(s16)-mb.vel.z;
    mb.spin.z=(s16)-mb.spin.z;
    mb.accel_rem.z=(s16)-mb.accel_rem.z;

    ms.cpu_p2=1;
    ms.score.server=(u8)(1-play->score.server);
    ms.score.tiebreak_first_server=(u8)(1-play->score.tiebreak_first_server);
    if(play->last_point_winner<=1) ms.last_point_winner=(u8)(1-play->last_point_winner);

    pad=TennisAI_UpdateP2(ai,&mb,&ms,mp,&press);
    if(!press){
        u16 ud=(u16)(pad&(BTN_UP|BTN_DOWN));
        pad&=(u16)~(BTN_UP|BTN_DOWN);
        if(ud&BTN_UP) pad|=BTN_DOWN;
        if(ud&BTN_DOWN) pad|=BTN_UP;
    }
    *pressed_out=press;
    return pad;
}
