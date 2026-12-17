/* OREGON TRAIL 3060/3160/3180 and 10000..11505; PART.LIB and LF.LIB.
 * Persistent graves and full FAC chance boundaries remain separate work. */
#include "journey_events.h"
#include <string.h>
#include "daily_sim.h"
#include "oregon_random.h"
#include "grave_game.h"
#include "oregon_float.h"
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define memcpy_P memcpy
#endif

static void notify(OregonPartyState *p,OregonEventNotice notice,uint8_t kind,
                   uint8_t subject,uint8_t value,const uint16_t *losses){
    if(notice && (notice(kind,subject,value,losses)&OREGON_NOTICE_RETURN) && !OregonDailyResting())
        p->simulation_flags|=OREGON_MENU_REQUEST;
}
uint8_t OregonJourneyCanTravel(OregonPartyState *p){
    if(!p->items[0] && !(p->simulation_flags&OREGON_OX_HALF))p->blocked_item=1;
    return !p->blocked_item;
}
void OregonJourneyResolveBlock(OregonPartyState *p){
    uint8_t item=p->blocked_item;
    if(!item)return;
    if(p->items[item-1u] || (item==1u && (p->simulation_flags&OREGON_OX_HALF))){
        if(item>1u)p->items[item-1u]--;
        p->blocked_item=0;
    }
}


static uint8_t probability(OregonPartyState *p,const uint8_t threshold[5]){
    (void)OregonPartyRandomRange(p,1u);
    return OregonNumberCompare(p->random_state,threshold)<0;
}
static uint8_t chance(OregonPartyState *p,uint16_t numerator,uint16_t denominator){
    uint8_t n[5],d[5];OregonNumberInteger(n,numerator);OregonNumberInteger(d,denominator);
    OregonNumberOperation(n,n,d,3);return probability(p,n);
}
static const uint8_t event_base[15][5] PROGMEM={
    {0x00,0x00,0x00,0x00,0x00},
    {0x79,0x65,0x60,0x41,0x8a},
    {0x00,0x00,0x00,0x00,0x00},
    {0x7a,0x23,0xd7,0x0a,0x3e},
    {0x00,0x00,0x00,0x00,0x00},
    {0x7c,0x4c,0xcc,0xcc,0xcd},
    {0x7e,0x19,0x99,0x99,0x9a},
    {0x7c,0x75,0xc2,0x8f,0x5d},
    {0x7c,0x23,0xd7,0x0a,0x3e},
    {0x7b,0x23,0xd7,0x0a,0x3e},
    {0x7c,0x4c,0xcc,0xcc,0xcd},
    {0x7c,0x23,0xd7,0x0a,0x3e},
    {0x7a,0x23,0xd7,0x0a,0x3e},
    {0x7b,0x23,0xd7,0x0a,0x3e},
    {0x80,0x00,0x00,0x00,0x00}
};
/* Only the foreground event scan owns this array. Nested resting updates RE
 * in the original; moving it out of the caller's stack also saves that frame. */
uint8_t oregon_event_thresholds[15][5];
uint16_t OregonJourneyRandomAmount(OregonPartyState *p,uint16_t whole,uint8_t half){
    uint8_t limit[5],one[5],sample[5];OregonNumberInteger(limit,whole);OregonNumberInteger(one,1);
    if(half){memcpy_P(sample,event_base[14],5);OregonNumberOperation(limit,limit,sample,0);}
    (void)OregonPartyRandomRange(p,1u);OregonNumberOperation(sample,p->random_state,limit,2);
    OregonFloat f;OregonFloatLoad(&f,sample);OregonFloatAdd(&f,one);
    return (uint16_t)OregonFloatFloor(&f);
}
void OregonJourneyProbabilities(OregonPartyState *p,uint8_t out[15][5]){
    OregonDailyEnsure(p);memcpy_P(out,event_base,sizeof(event_base));
    OregonNumberInteger(out[0],OregonDailyCompare(p,OREGON_FLOAT_SNOW,30)>0);
    uint8_t n[5];OregonNumberInteger(n,1500);
    /* 3160 keeps H/1500's FAC extension until adding stored FIN(.01). */
    OregonFloat health;OregonFloatLoad(&health,p->simulation[0]);OregonFloatDivide(&health,n);
    OregonFloatAdd(&health,out[3]);OregonFloatStore(&health,out[3]);
    OregonNumberInteger(out[4],OregonGravePassed(p));
    if(p->items[6])OregonNumberInteger(out[5],0);
    if(p->temperature>=2u)OregonNumberInteger(out[6],0);
    OregonNumberInteger(n,p->weather>7u);OregonNumberOperation(out[6],out[6],n,0);
    uint8_t zone=(p->landmark>2u)+(p->landmark>5u)+(p->landmark>10u)+(p->landmark>13u);
    if(zone>2u){
        static const uint8_t three_percent[5] PROGMEM={0x7b,0x75,0xc2,0x8f,0x5d};
        memcpy_P(n,three_percent,5);OregonNumberOperation(out[8],out[8],n,0);
    }else OregonNumberInteger(out[10],0);
    if(p->leg_month<5u || p->leg_month>9u)OregonNumberInteger(out[11],0);
    OregonNumberInteger(n,1);uint8_t ten[5];OregonNumberInteger(ten,10);
    OregonNumberOperation(n,n,ten,3);
    if(OregonNumberCompare(p->simulation[1],n)>=0)OregonNumberInteger(out[14],0);
}
static uint8_t member(OregonPartyState *p){
    uint8_t count=0,slots[5];
    for(uint8_t i=0;i<5u;i++) if(p->alive&(1u<<i)) slots[count++]=i;
    if(!count) return 0;
    uint8_t n=(uint8_t)OregonPartyRandomRange(p,count);
    do { n=(uint8_t)((n+1u)%count); } while(p->condition[slots[n]]<0);
    if(count>1u && !n) n=1u;
    return slots[n];
}
static void rest(OregonPartyState *p,uint8_t days,uint8_t *acute){
    uint8_t remaining[5];memcpy(remaining,p->simulation[5],5);
    while(days-- && p->alive){
        /* 500 sets D=0;3160 refreshes RE before each nested day's weather.
         * Restore native remaining before physiology/presentation callbacks. */
        memset(p->simulation[5],0,5);OregonJourneyProbabilities(p,oregon_event_thresholds);
        memcpy(p->simulation[5],remaining,5);OregonDailyAdvance(p,1u,0u);
    }
    /* Every nested 3100 executes HR=0, even when the outer scan resumes. */
    *acute=0;
}
static void delay(OregonPartyState *p,OregonEventNotice notice,uint8_t kind,
                  uint8_t subject,uint8_t limit,uint8_t *acute){
    uint8_t days=(uint8_t)OregonJourneyRandomAmount(p,limit,0);
    rest(p,days,acute);
    notify(p,notice,kind,subject,days,0);
}
static void lost_found(OregonPartyState *p,OregonEventNotice notice,uint8_t kind){
    uint16_t changes[7]={0};
    if(kind==OT_EVENT_THIEF){
        uint8_t item=(uint8_t)OregonPartyRandomRange(p,4u);
        if(item==3u) item=6u;
        uint16_t count=p->items[item];
        uint8_t half=item==0u && (p->simulation_flags&OREGON_OX_HALF);
        if(count || half){
            /* LF52010's two comparisons overlap for100.5 oxen, producing
             * 200.5 rather than a simple MIN(100,YY). Preserve that quirk. */
            uint16_t limit=count;
            if(count>=100u){
                limit=100;
                if(count==100u && half)limit=200;
                else half=0;
            }
            changes[item]=OregonJourneyRandomAmount(p,limit,half);
            if(changes[item]>count){p->items[item]=0;p->simulation_flags&=(uint8_t)~OREGON_OX_HALF;}
            else p->items[item]-=changes[item];
        }
    }else{
        for(uint8_t item=1;item<6u;item++){
            /* Applesoft AND evaluates the draw even for an empty inventory. */
            if(chance(p,1u,2u)){
                uint16_t count=p->items[item];
                if(kind==OT_EVENT_ABANDONED){
                    uint16_t add=OregonJourneyRandomAmount(p,3u,0);
                    if(item==2u) add*=21u;
                    if(item<3u || count+add<4u){ changes[item]=add;p->items[item]+=add; }
                }else if(count){
                    changes[item]=OregonJourneyRandomAmount(p,count,0);
                    p->items[item]-=changes[item];
                }
            }
        }
        if(kind==OT_EVENT_FIRE){
            uint16_t count=p->items[6];
            uint8_t selected=chance(p,1u,2u);
            if(count && selected){
                changes[6]=OregonJourneyRandomAmount(p,count,0);
                p->items[6]-=changes[6];
            }
        }
    }
    if(kind==OT_EVENT_THIEF)OregonDailyRefreshFactors(p,0);
    notify(p,notice,kind,0,0,changes);
}

static void remove_member(OregonPartyState *p,uint8_t who,uint8_t refresh){
    if(who>=5u || !(p->alive&(1u<<who))) return;
    uint8_t last=4u;
    while(!(p->alive&(1u<<last))) last--;
    if(OregonDailyCompare(p,OREGON_FLOAT_HEALTH,105)>=0)
        OregonDailySet(p,OREGON_FLOAT_HEALTH,105);
    p->condition[who]=p->condition[last];p->condition[last]=-1;
    p->duration[who]=p->duration[last];
    char name[10];memcpy(name,p->names[who],10);
    memcpy(p->names[who],p->names[last],10);memcpy(p->names[last],name,10);
    p->alive&=(uint8_t)~(1u<<last);
    if(!p->alive) p->phase=OREGON_PHASE_DEAD;
    else if(refresh)OregonDailyRefreshFactors(p,OregonDailyResting());
}
void OregonJourneyRemoveMember(OregonPartyState *p,uint8_t who){remove_member(p,who,1);}
void OregonJourneyFinishDrowning(OregonPartyState *p){
    /* 3504 calls TOMB directly, without GOSUB 650. TOMB resets L1 to zero,
     * so NEXT resumes at one after every swap. */
    for(uint8_t i=0;i<5u;i++)if(p->condition[i]==-2){remove_member(p,i,0);i=0;}
}
void OregonJourneyBeginLeg(OregonPartyState *p){
    p->leg_month=p->month;OregonDailySet(p,OREGON_FLOAT_REMAINING,p->leg_remaining);
    OregonDailyRefreshFactors(p,0);
    OregonGraveBegin(p);
}

static OregonEventNotice medical_notice;
void OregonJourneySetNotice(OregonEventNotice notice){medical_notice=notice;}
void OregonJourneyMedical(OregonPartyState *p){OregonJourneyIllness(p,medical_notice);}
void OregonJourneyIllness(OregonPartyState *p,OregonEventNotice notice){
    uint8_t kind=(uint8_t)(OregonPartyRandomRange(p,6u)+3u),who=member(p);
    if(p->condition[who]){
        p->condition[who]=-1;
        notify(p,notice,OT_EVENT_DEATH,who,0,0);
        OregonJourneyRemoveMember(p,who);
    }else{
        p->condition[who]=(int8_t)kind;p->duration[who]=10;
        notify(p,notice,OT_EVENT_ILLNESS,who,kind,0);
    }
}

uint8_t OregonJourneyEvents(OregonPartyState *p,OregonEventNotice notice){
    if(!p->leg_month) OregonJourneyBeginLeg(p);
    uint8_t acute=0;
    OregonJourneyProbabilities(p,oregon_event_thresholds);
    for(uint8_t event=0;event<15u;event++){
        if(!probability(p,oregon_event_thresholds[event]))continue;
        uint8_t who,kind;
        switch(event){
            case 0:delay(p,notice,OT_EVENT_SNOW,0,10,&acute);break;
            case 1:
                if(p->temperature<=2u) break;
                who=member(p);p->condition[who]=2;p->duration[who]=10;
                notify(p,notice,OT_EVENT_SNAKEBITE,who,2,0);break;
            case 3:
                acute=20;OregonJourneyIllness(p,notice);
                if(!p->alive)return acute;
                break;
            case 4:
                notify(p,notice,OT_EVENT_GRAVE,OregonGraveCurrent(),0,0);
                OregonGraveBegin(p);break;
            case 5:p->items[6]+=30u;notify(p,notice,OT_EVENT_FOOD,0,0,0);break;
            case 6:
                if(p->temperature==2u || p->temperature==3u) break;
                OregonDailyAdd(p,OREGON_FLOAT_WATER,1);
                if(p->temperature<2u){
                    /* Preserve both rounded assignments in10602. */
                    OregonDailyAdd(p,OREGON_FLOAT_WATER,-1);
                    OregonDailyAdd(p,OREGON_FLOAT_SNOW,8);kind=OT_EVENT_BLIZZARD;
                }else kind=OT_EVENT_THUNDER;
                delay(p,notice,kind,0,1,&acute);break;
            case 7:
                if(p->landmark>11u && p->temperature<5u){
                    (void)OregonPartyRandomRange(p,1u);
                    uint8_t half[5];memcpy_P(half,event_base[14],5);
                    if(OregonNumberCompare(p->random_state,half)>0)
                        delay(p,notice,OT_EVENT_FOG,0,1,&acute);
                    else notify(p,notice,OT_EVENT_FOG,0,0,0);
                }else if(p->landmark<=11u && p->temperature>4u) notify(p,notice,OT_EVENT_HAIL,0,0,0);
                break;
            case 8:
                if(chance(p,33u,100u)){
                    who=(uint8_t)(3u+OregonPartyRandomRange(p,3u));
                    uint8_t attempt=notice(OT_EVENT_REPAIR,who,0,0);
                    /* AND in PART.LIB evaluates RND even when declining. */
                    uint8_t repaired=chance(p,1u,2u);
                    if(attempt && repaired) notify(p,notice,OT_EVENT_REPAIRED,who,0,0);
                    else if(p->items[who]){p->items[who]--;notify(p,notice,OT_EVENT_REPLACED,who,0,0);}
                    else{p->blocked_item=who+1u;notify(p,notice,OT_EVENT_NO_SPARE,who,0,0);}
                    rest(p,1u,&acute);
                }else if(chance(p,1u,2u)){
                    who=member(p);kind=(uint8_t)OregonPartyRandomRange(p,2u);
                    p->condition[who]=(int8_t)kind;p->duration[who]=30;
                    notify(p,notice,OT_EVENT_INJURY,who,kind,0);
                }else{
                    if(p->simulation_flags&OREGON_OX_HALF){
                        p->simulation_flags&=(uint8_t)~OREGON_OX_HALF;kind=OT_EVENT_OX_DIED;
                    }else{
                        if(p->items[0]){p->items[0]--;p->simulation_flags|=OREGON_OX_HALF;}
                        kind=OT_EVENT_OX_INJURED;
                    }
                    notify(p,notice,kind,0,0,0);OregonDailyRefreshFactors(p,0);
                    if(!OregonJourneyCanTravel(p))notify(p,notice,OT_EVENT_NO_OXEN,0,0,0);
                }break;
            case 9:
                kind=chance(p,1u,2u)?OT_EVENT_WRONG_TRAIL:OT_EVENT_LOSE_TRAIL;
                delay(p,notice,kind,0,5,&acute);break;
            case 10:
                if(chance(p,1u,2u)){notify(p,notice,OT_EVENT_ROUGH,0,0,0);acute=10;}
                else delay(p,notice,OT_EVENT_IMPASSABLE,0,10,&acute);
                break;
            case 11:p->items[6]+=20u;notify(p,notice,OT_EVENT_FRUIT,0,0,0);break;
            case 12:
                kind=(uint8_t)OregonPartyRandomRange(p,3u);
                if(!kind) lost_found(p,notice,OT_EVENT_FIRE);
                else if(kind==1u){who=member(p);delay(p,notice,OT_EVENT_LOST,who,5,&acute);}
                else delay(p,notice,OT_EVENT_OX_WANDER,0,3,&acute);
                break;
            case 13:
                kind=chance(p,1u,2u)?OT_EVENT_THIEF:OT_EVENT_ABANDONED;lost_found(p,notice,kind);
                if(kind==OT_EVENT_THIEF && !OregonJourneyCanTravel(p))notify(p,notice,OT_EVENT_NO_OXEN,0,0,0);
                break;
            case 14:
                if(chance(p,1u,5u)){acute=20;kind=OT_EVENT_BAD_WATER;}
                else if(chance(p,1u,2u)){acute=10;kind=OT_EVENT_LITTLE_WATER;}
                else kind=OT_EVENT_GRASS;
                notify(p,notice,kind,0,0,0);break;
        }
        if(p->blocked_item || (p->simulation_flags&OREGON_MENU_REQUEST)){
            p->simulation_flags=(p->simulation_flags&~OREGON_MENU_REQUEST)|OREGON_TRAVEL_PENDING;
            p->pending_acute=acute;break;
        }
    }
    return acute;
}
