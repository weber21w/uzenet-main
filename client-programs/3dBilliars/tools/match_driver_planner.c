/* Host-only shot search for controller-driven integration tests. The actual
 * cartridge is unchanged; all AVR changes happen through joypad inputs. */
#include <string.h>
#include <math.h>
#include <stdlib.h>
#define main PoolHostGameMain
#include "../billiards_game.c"
#undef main

static Ball baseline[16];
static Match baseline_match;
static int evaluations;
static int force_early_eight;

/* Reward a legal safety that frees a rail-bound object when no immediate pot
 * exists. Without this, a one-ply search can repeat the same harmless nudge
 * forever. This is host controller search only, never cartridge logic. */
static int table_potential(const Ball *balls,const Match *match){
    int value=0,group=match->group[match->player],remaining=0;
    for(int i=1;i<16;i++)if(!balls[i].pocketed && balls[i].kind==group)remaining++;
    for(int i=1;i<16;i++){
        if(balls[i].pocketed || (group?balls[i].kind!=(remaining?group:BALL_EIGHT):balls[i].kind==BALL_EIGHT))continue;
        double x=balls[i].x/65536.0,y=balls[i].y/65536.0;
        int best=10000;
        for(int p=0;p<6;p++){
            s16 px,py;CpuPocketCenter(p,&px,&py);
            double dx=px-x,dy=py-y,len=hypot(dx,dy);if(len<1)continue;
            double gx=x-dx/len*BALL_DIAM,gy=y-dy/len*BALL_DIAM;
            double outside=fmax(0,BALL_RADIUS-gx)+fmax(0,gx-(TABLE_W-BALL_RADIUS))+
                fmax(0,BALL_RADIUS-gy)+fmax(0,gy-(TABLE_H-BALL_RADIUS));
            int cost=(int)(len+outside*24);
            if(cost<best)best=cost;
        }
        value-=best;
    }
    return value;
}

/* Test another normal rack-ending rule after a complete legal clearance. */
void DriverGoal(int early_eight){force_early_eight=early_eight;}

static int placement_clear(int x,int y){
    if(!PositionAllowedForCue(x,y,gM.place_mode))return 0;
    for(int p=0;p<6;p++){
        s16 px,py;CpuPocketCenter(p,&px,&py);
        if((x-px)*(x-px)+(y-py)*(y-py)<20*20)return 0;
    }
    return 1;
}

static u16 word(const u8 *p){return (u16)p[0]|((u16)p[1]<<8);}
void DriverLoad(const u8 *balls,const u8 *match){
    for(int i=0;i<16;i++){
        const u8 *p=balls+54*i;Ball *b=&gBall[i];
        memcpy(b,p,40);
        b->active=p[40];b->pocketed=p[41];b->kind=p[42];b->drop_t=p[43];
        b->drop_pk=p[44];b->id=p[45];b->number=p[46];b->orient_renorm=p[47];
        b->z_q8=(s16)word(p+48);b->vz_q8=(s16)word(p+50);
        b->masse_strength=p[52];b->masse_t=p[53];
    }
    memset(&gM,0,sizeof gM);
    gM.player=match[0];gM.group[0]=word(match+1);gM.group[1]=word(match+3);
    gM.break_done=match[5];gM.cue_ball_idx=match[6];gM.angle_deg=word(match+7);
    gM.power=match[9];gM.ex=(s8)match[10];gM.ey=(s8)match[11];
    gM.elevation_deg=match[12];gM.called_pocket=match[13];
    gM.turn_hit_any=match[14];gM.turn_pocket_any=match[15];
    gM.ball_in_hand=match[16];gM.place_mode=word(match+17);
    gVsCpu=0;gRaceIndex=0;
}

static int simulate(int angle,int power,int pocket,int *ticks){
    memcpy(gBall,baseline,sizeof baseline);gM=baseline_match;
    gRackWins[0]=gRackWins[1]=0;gMatchFlags=0;
    gM.angle_deg=angle;gM.power=power;gM.called_pocket=pocket;
    gM.ex=gM.ey=gM.elevation_deg=0;FireShot();
    if(gState!=GS_PHYSICS)return -999999;
    int frame;
    for(frame=0;frame<1800;frame++){
        Billiards_StepWithPockets(gBall,16,&gP,0,6);
        for(int i=0;i<16;i++){
            Ball *b=&gBall[i];
            if(b->pocketed==BALL_OFF_TABLE_EVENT){
                gTurnFlags|=TURN_OFF_ANY;
                if(b->kind==BALL_CUE)gTurnFlags|=TURN_OFF_CUE;
                else if(b->kind==BALL_EIGHT)gTurnFlags|=TURN_OFF_EIGHT;
                b->pocketed=BALL_POCKETED;
            }
            if(b->pocketed && b->drop_t==18){
                gM.turn_pocket_any=1;
                gTurnFlags|=b->kind==BALL_CUE?TURN_POCKET_CUE:
                    b->kind==BALL_EIGHT?TURN_POCKET_EIGHT:
                    b->kind==BALL_SOLID?TURN_POCKET_SOLID:TURN_POCKET_STRIPE;
            }
            if(b->drop_t)b->drop_t--;
        }
        if(_uze_turn_hit_any)gM.turn_hit_any=1;
        if(!Billiards_IsActiveAny(gBall,16) && !any_drop_anim())break;
    }
    *ticks=frame+1;evaluations++;
    if(frame==1800)return -99999;
    u8 first_hit=_uze_turn_first_hit_kind;
    ResolveTurn();
    if(gState==GS_GAME_OVER){
        int goal=force_early_eight?
            (gWinner!=baseline_match.player):
            (gWinner==baseline_match.player);
        return goal?100000-frame:-100000;
    }
    if(force_early_eight){
        /* An immediate pot is not always available. Move the eight out of
         * congestion through an actual wrong-first-hit foul, then use the
         * normal ball-in-hand handoff to try the loss scenario again. */
        if(first_hit==BALL_EIGHT){
            int distance=0;
            for(int i=1;i<16;i++)if(baseline[i].kind==BALL_EIGHT)
                distance=abs((gBall[i].x-baseline[i].x)>>16)+abs((gBall[i].y-baseline[i].y)>>16);
            return 1000+distance*10-frame/8;
        }
        return -20000-frame/8;
    }
    int score=0;
    if(gLastFoul)score-=10000;
    for(int i=1;i<16;i++)if(!baseline[i].pocketed && gBall[i].pocketed){
        int group=baseline_match.group[baseline_match.player];
        score+=(!group || group==gBall[i].kind)?3000:100;
    }
    if(gM.player==baseline_match.player)score+=100;
    if(!gLastFoul)score+=4*(table_potential(gBall,&baseline_match)-table_potential(baseline,&baseline_match));
    return score-frame/8;
}

/* Evaluate the exact controller-selected power without touching the AVR. */
int DriverScore(int angle,int power,int pocket){
    memcpy(baseline,gBall,sizeof baseline);baseline_match=gM;
    int ticks,score=simulate(angle,power,pocket,&ticks);
    memcpy(gBall,baseline,sizeof baseline);gM=baseline_match;
    return score;
}

/* out: cue x/y, angle, power, called pocket, search score, predicted ticks,
 * candidate count. This function never touches the emulator or network. */
static void plan_core(int placement,int32_t out[8]){
    memcpy(baseline,gBall,sizeof baseline);baseline_match=gM;evaluations=0;
    int x=FX_TO_INT(gBall[0].x),y=FX_TO_INT(gBall[0].y);
    if(placement){
        x=(gM.place_mode==PLACE_KITCHEN)?50:88;y=40;
        if(!placement_clear(x,y)){
            for(y=12;y<=TABLE_H-8;y+=8){
                for(x=8;x<=TABLE_W-8;x+=8)if(placement_clear(x,y))goto placed;
            }
        }
placed:
        if(gM.break_done){
            int best=99999,bx=x,by=y;
            for(int i=1;i<16;i++)if(force_early_eight?
                (!gBall[i].pocketed && gBall[i].kind==BALL_EIGHT):CpuBallLegal(i))for(int p=0;p<6;p++){
                s16 px,py;CpuPocketCenter(p,&px,&py);
                double tx=(double)gBall[i].x/65536,ty=(double)gBall[i].y/65536;
                double dx=px-tx,dy=py-ty,len=hypot(dx,dy);
                if(len<1)continue;
                for(int gap=20;gap<=44;gap+=12){
                    int cx=(int)lround((tx-dx/len*gap)/2)*2;
                    int cy=(int)lround((ty-dy/len*gap)/2)*2;
                    if(!placement_clear(cx,cy))continue;
                    if(CpuLanePenalty(cx,cy,(s16)tx,(s16)ty,0,i))continue;
                    int cost=(int)len+gap;
                    if(cost<best){best=cost;bx=cx;by=cy;}
                }
            }
            x=bx;y=by;
        }
        Billiards_InitBall(&gBall[0],x,y,0,0,0,0,0);
        gBall[0].kind=BALL_CUE;gBall[0].number=gBall[0].id=0;
        SeedBallVisualOrientation(&gBall[0]);
        memcpy(baseline,gBall,sizeof baseline);gM.ball_in_hand=0;baseline_match=gM;
    }
    CpuPlanShot();
    int ba=gM.angle_deg,bp=(gM.power+1)&~1,bpk=gM.called_pocket;
    int ticks=0,best=simulate(ba,bp,bpk,&ticks),bt=ticks;
    if(!baseline_match.break_done)goto done;
    /* Search clear direct-pot lanes, then verify angles/powers through the
     * actual host physics and rules. Keep all cartridge input quantization. */
    for(int i=1;i<16;i++){
        memcpy(gBall,baseline,sizeof baseline);gM=baseline_match;
        if(force_early_eight? (baseline[i].pocketed || baseline[i].kind!=BALL_EIGHT):!CpuBallLegal(i))continue;
        for(int p=0;p<6;p++){
            s16 px,py;CpuPocketCenter(p,&px,&py);
            double tx=(double)baseline[i].x/65536,ty=(double)baseline[i].y/65536;
            double cx=(double)baseline[0].x/65536,cy=(double)baseline[0].y/65536;
            double dx=px-tx,dy=py-ty,len=hypot(dx,dy);if(len<1)continue;
            double gx=tx-dx/len*BALL_DIAM,gy=ty-dy/len*BALL_DIAM;
            memcpy(gBall,baseline,sizeof baseline);gM=baseline_match;
            if(CpuLanePenalty((s16)cx,(s16)cy,(s16)gx,(s16)gy,0,i) ||
               CpuLanePenalty((s16)tx,(s16)ty,px,py,i,0))continue;
            /* The game's sine is cos(a+90), so positive angles go upward. */
            int angle=((int)lround(-atan2(gy-cy,gx-cx)*180/3.141592653589793)+360)%360;
            for(int delta=-2;delta<=2;delta++)for(int strength=44;strength<=260;strength+=24){
                int power=strength>250?250:strength;
                int a=(angle+delta+360)%360;
                int on_eight=PlayerOnEight(baseline_match.player);
                int pk=baseline[i].kind==BALL_EIGHT && (!force_early_eight || on_eight)?
                    (force_early_eight?(p+1)%6:p):255;
                int score=simulate(a,power,pk,&ticks);
                int da=abs(a-baseline_match.angle_deg);if(da>180)da=360-da;
                score-=da/4;
                if(score>best){best=score;ba=a;bp=power;bpk=pk;bt=ticks;}
            }
        }
    }
    /* A controller test must be able to clear obstructed tables too. The
     * host has enough CPU to search banks/combinations beyond the compact
     * cartridge CPU heuristic; candidates still use the same real physics. */
    if(best<2500){
        int remaining=0;
        int group=baseline_match.group[baseline_match.player];
        for(int i=1;i<16;i++)if(!baseline[i].pocketed && baseline[i].kind==group)remaining++;
        int on_eight=group && !remaining;
        for(int a=0;a<360;a++)for(int strength=44;strength<=260;strength+=24){
            int power=strength>250?250:strength;
            int pk=on_eight?0:255;
            int score=simulate(a,power,pk,&ticks);
            if(on_eight && !force_early_eight && gState==GS_GAME_OVER && gLastFoul==FOUL_EIGHT_WRONG_POCKET){
                pk=PocketedEightPocket();score=simulate(a,power,pk,&ticks);
            }
            if(on_eight && force_early_eight && gState==GS_GAME_OVER && gWinner==baseline_match.player)
                score=simulate(a,power,1,&ticks);
            int da=abs(a-baseline_match.angle_deg);if(da>180)da=360-da;
            score-=da/4;
            if(score>best){best=score;ba=a;bp=power;bpk=pk;bt=ticks;}
        }
    }
done:
    memcpy(gBall,baseline,sizeof baseline);gM=baseline_match;
    out[0]=x;out[1]=y;out[2]=ba;out[3]=bp;out[4]=bpk;
    out[5]=best;out[6]=bt;out[7]=evaluations;
}

void DriverPlan(int placement,int32_t out[8]){
    Ball original[16];Match match=gM;
    if(placement && force_early_eight)memcpy(original,gBall,sizeof original);
    plan_core(placement,out);
    if(placement && force_early_eight && out[5]<90000){
        int32_t best[8];memcpy(best,out,sizeof best);
        for(int y=20;y<=60 && best[5]<90000;y+=20)
            for(int x=16;x<=160 && best[5]<90000;x+=24){
                memcpy(gBall,original,sizeof original);gM=match;
                if(!placement_clear(x,y))continue;
                Billiards_InitBall(&gBall[0],x,y,0,0,0,0,0);
                gBall[0].kind=BALL_CUE;gBall[0].id=gBall[0].number=0;
                SeedBallVisualOrientation(&gBall[0]);gM.ball_in_hand=0;
                int32_t trial[8];plan_core(0,trial);
                if(trial[5]>best[5]){memcpy(best,trial,sizeof best);best[0]=x;best[1]=y;}
            }
        memcpy(out,best,sizeof best);memcpy(gBall,original,sizeof original);gM=match;
        Billiards_InitBall(&gBall[0],out[0],out[1],0,0,0,0,0);
        gBall[0].kind=BALL_CUE;gBall[0].id=gBall[0].number=0;
        SeedBallVisualOrientation(&gBall[0]);gM.ball_in_hand=0;
        memcpy(baseline,gBall,sizeof baseline);baseline_match=gM;
    }
    if(!placement && force_early_eight && out[5]<900){
        /* Give the other controller a real ball-in-hand foul, then let its
         * deliberate miss return a verified placement for the loss scenario. */
        out[2]=match.angle_deg;out[3]=2;out[4]=255;
    }
}

static void putword(u8 *p,u16 value){p[0]=value;p[1]=value>>8;}
void DriverDump(u8 *balls,u8 *match){
    for(int i=0;i<16;i++){
        Ball *b=&gBall[i];u8 *p=balls+54*i;
        memcpy(p,b,40);p[40]=b->active;p[41]=b->pocketed;p[42]=b->kind;
        p[43]=b->drop_t;p[44]=b->drop_pk;p[45]=b->id;p[46]=b->number;
        p[47]=b->orient_renorm;putword(p+48,b->z_q8);putword(p+50,b->vz_q8);
        p[52]=b->masse_strength;p[53]=b->masse_t;
    }
    match[0]=gM.player;putword(match+1,gM.group[0]);putword(match+3,gM.group[1]);
    match[5]=gM.break_done;match[6]=gM.cue_ball_idx;putword(match+7,gM.angle_deg);
    match[9]=gM.power;match[10]=gM.ex;match[11]=gM.ey;match[12]=gM.elevation_deg;
    match[13]=gM.called_pocket;match[14]=gM.turn_hit_any;match[15]=gM.turn_pocket_any;
    match[16]=gM.ball_in_hand;putword(match+17,gM.place_mode);
}
void DriverRack(int breaker,u8 *balls,u8 *match){
    force_early_eight=0;gVsCpu=0;gRaceIndex=0;StartNewMatch();gM.player=breaker;
    DriverDump(balls,match);
}
int DriverCommit(int angle,int power,int pocket,u8 *balls,u8 *match,int32_t out[4]){
    int ticks=0;simulate(angle,power,pocket,&ticks);
    if(gState==GS_BREAK_OPTION)AcceptBreakOption();
    DriverDump(balls,match);
    out[0]=gState;out[1]=gWinner;out[2]=gLastFoul;out[3]=ticks;
    return gState;
}
