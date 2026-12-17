/* Applesoft OREGON 650/660 and 3200-3255. Each BASIC binary node
 * rounds through its original stored five-byte representation. */
#include "daily_sim.h"
#include "oregon_random.h"
#include "oregon_float.h"
#include "journey_events.h"
#include <string.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(address) (*(const uint8_t *)(address))
#define memcpy_P memcpy
#endif
#include "data/generated/daily/climate.inc"

static uint8_t people(const OregonPartyState *p){
    uint8_t n=0,m=p->alive; while(m){ n+=(m&1u); m>>=1; } return n;
}
static uint8_t region(const OregonPartyState *p){
    uint8_t l=p->landmark; return (l>2u)+(l>5u)+(l>10u)+(l>13u);
}
static uint8_t climate_byte(const OregonPartyState *p,uint8_t which){
    return pgm_read_byte(&climate[region(p)][(p->month-1u)*2u+which]);
}
static uint8_t initial_temperature(const OregonPartyState *p){
    return (uint8_t)((int16_t)climate_byte(p,0)-40)/20u;
}
uint8_t OregonDailyWeather(const OregonPartyState *p){
    return p->weather_ready?p->weather:initial_temperature(p);
}
static void ensure_weather(OregonPartyState *p){
    if(!p->weather_ready){
        p->temperature=initial_temperature(p); p->weather=p->temperature;
        p->precip=0; p->weather_ready=1;
    }
}

static const uint8_t formula_constants[16][5] PROGMEM;
typedef uint8_t Number[5];
#define integer OregonNumberInteger
#define compare OregonNumberCompare
#define operation OregonNumberOperation
static void constant(uint8_t *out,uint8_t index){memcpy_P(out,formula_constants[index+7u],5);}
static uint32_t scaled(const uint8_t *n){
    if(!n[0] || (n[1]&128u))return 0;
    uint32_t m=128u|n[1];
    for(uint8_t i=2;i<5u;i++)m=(m<<8)|n[i];
    uint8_t shift=152u-n[0];return shift>=32u?0:m>>shift;
}
void OregonDailyEnsure(OregonPartyState *p){
    if(p->simulation_flags&OREGON_SIM_READY)return;
    const uint32_t values[6]={(uint16_t)p->health*256u+p->health_frac,p->ar_q8,
        p->snow_q8,p->fatigue_q8,(uint32_t)p->miles*256u+p->miles_frac,
        (uint32_t)p->leg_remaining*256u+p->leg_frac};
    for(uint8_t i=0;i<6u;i++){
        integer(p->simulation[i],values[i]);
        if(p->simulation[i][0])p->simulation[i][0]-=8u;
    }
    p->simulation_flags|=OREGON_SIM_READY;
}
void OregonDailyMirror(OregonPartyState *p){
    uint32_t v=scaled(p->simulation[0]);if(v>139u*256ul)v=139u*256ul;
    p->health=(uint8_t)(v>>8);p->health_frac=(uint8_t)v;
    v=scaled(p->simulation[1]);p->ar_q8=v>65535ul?65535u:(uint16_t)v;
    v=scaled(p->simulation[2]);p->snow_q8=v>65535ul?65535u:(uint16_t)v;
    v=scaled(p->simulation[3]);p->fatigue_q8=v>65535ul?65535u:(uint16_t)v;
    v=scaled(p->simulation[4]);p->miles=(uint16_t)(v>>8);p->miles_frac=(uint8_t)v;
    v=scaled(p->simulation[5]);p->leg_remaining=(uint16_t)(v>>8);p->leg_frac=(uint8_t)v;
}
void OregonDailySet(OregonPartyState *p,uint8_t field,int16_t value){
    OregonDailyEnsure(p);integer(p->simulation[field],value);OregonDailyMirror(p);
}
void OregonDailyAdd(OregonPartyState *p,uint8_t field,int16_t value){
    Number n;OregonDailyEnsure(p);integer(n,value);
    operation(p->simulation[field],p->simulation[field],n,0);OregonDailyMirror(p);
}
int8_t OregonDailyCompare(OregonPartyState *p,uint8_t field,int16_t value){
    Number n;OregonDailyEnsure(p);integer(n,value);return compare(p->simulation[field],n);
}
uint8_t OregonDailyTravelRemaining(const OregonPartyState *p){
    return p->simulation_flags&OREGON_SIM_READY?p->simulation[5][0]!=0:
        (p->leg_remaining!=0 || p->leg_frac!=0);
}
void OregonDailyRefreshFactors(OregonPartyState *p,uint8_t resting){
    uint8_t count=people(p);if(!count)return;
    OregonDailyEnsure(p);
    uint16_t ox=(uint16_t)(p->items[0]*2u+!!(p->simulation_flags&OREGON_OX_HALF));
    if(ox>8u)ox=8u;
    p->cached_speed_q8=(uint16_t)p->leg_md*16u*ox*(resting?1u:p->pace+2u);
    Number n;integer(n,count);integer(p->cached_clothing,p->items[1]);
    operation(p->cached_clothing,p->cached_clothing,n,3);
    p->cached_food=count*(3u-p->rations);p->cached_ration=2u*p->rations;
    p->simulation_flags|=OREGON_FACTORS_READY;
}
void OregonDailyInitialize(OregonPartyState *p){
    p->simulation_flags=0;p->blocked_item=0;p->pending_acute=0;
    p->weather_ready=0;ensure_weather(p);
    p->health_frac=p->miles_frac=p->leg_frac=0;
    p->snow_q8=p->fatigue_q8=0;OregonDailyEnsure(p);
    Number n,m;
    (void)OregonPartyRandomRange(p,1);memcpy(n,p->random_state,5);integer(m,12);
    operation(p->simulation[2],n,m,2);
    if(p->month>=4u)integer(p->simulation[2],0);
    (void)OregonPartyRandomRange(p,1);memcpy(n,p->random_state,5);integer(m,7-p->month);
    operation(p->simulation[1],n,m,0);
    OregonDailyRefreshFactors(p,0);OregonDailyMirror(p);
}
static void weather_draw(OregonPartyState *p,OregonDailyRandom random,uint8_t out[5]){
    uint16_t fraction=random(p);
    if(random==OregonPartyRandom16)memcpy(out,p->random_state,5);
    else{integer(out,fraction);if(out[0])out[0]-=16u;}
}
void OregonDailyChooseWeather(OregonPartyState *p,OregonDailyRandom random){
    ensure_weather(p);Number sample,threshold;constant(threshold,2);weather_draw(p,random,sample);
    if(compare(sample,threshold)<0){
        int16_t degrees=(int16_t)climate_byte(p,0)-50;
        weather_draw(p,random,sample);integer(threshold,41);
        OregonFloat f;OregonFloatLoad(&f,threshold);OregonFloatMultiply(&f,sample);
        degrees+=(int16_t)OregonFloatFloor(&f);
        p->temperature=(uint8_t)((degrees+10)/20);
        weather_draw(p,random,sample);
        /* FN W(1): literal.003 times the original climate byte delta. */
        static const uint8_t rain[5] PROGMEM={0x78,0x44,0x9b,0xa5,0xe4};
        memcpy_P(threshold,rain,5);Number climate_n;integer(climate_n,climate_byte(p,1)-30u);
        operation(threshold,threshold,climate_n,2);
        p->precip=compare(sample,threshold)<0;p->weather=p->temperature;
    }
    if(p->precip){
        weather_draw(p,random,sample);integer(threshold,3);Number ten;integer(ten,10);
        operation(threshold,threshold,ten,3);p->weather=compare(sample,threshold)<0?8u:6u;
        if(p->temperature<2u)p->weather++;
    }
}

static const uint8_t formula_constants[][5] PROGMEM={
    {0x00,0x00,0x00,0x00,0x00},
    {0x81,0x00,0x00,0x00,0x00},
    {0x83,0x20,0x00,0x00,0x00},
    {0x84,0x00,0x00,0x00,0x00},
    {0x86,0x20,0x00,0x00,0x00},
    {0x88,0x0b,0x00,0x00,0x00},
    {0x89,0x00,0x00,0x00,0x00},
    {0x7d,0x4c,0xcc,0xcc,0xcd},
    {0x7e,0x4c,0xcc,0xcc,0xcd},
    {0x80,0x00,0x00,0x00,0x00},
    {0x80,0x4c,0xcc,0xcc,0xcd},
    {0x80,0x66,0x66,0x66,0x66},
    {0x80,0x78,0x51,0xeb,0x85},
    {0x81,0x0c,0xcc,0xcc,0xcd},
    {0x81,0x4c,0xcc,0xcc,0xcd},
    {0x83,0x4c,0xcc,0xcc,0xcd},
};
static const uint8_t formula_cold[] PROGMEM={72,8,6,255};
static const uint8_t formula_fatigue_good[] PROGMEM={131,3,29,255};
static const uint8_t formula_health[] PROGMEM={128,31,0,0,0,9,0,0,8,0,0,10,0,0,11,0,0,3,0,0,12,0,0,13,255};
static const uint8_t formula_weather[] PROGMEM={129,31,1,1,1,14,130,32,2,2,2,15,255};
static const uint8_t formula_melt[] PROGMEM={1,1,29,66,2,22,255};
static const uint8_t formula_move[] PROGMEM={210,2,24,82,21,18,255};
static const uint8_t formula_speed[] PROGMEM={147,27,12,83,21,19,145,7,19,145,17,16,145,17,18,147,33,17,255};
static const uint8_t formula_finish[] PROGMEM={69,5,17,4,4,17,255};
/* Stored bytecode replaces repeated AVR call setup, not gameplay stages.
 * Every instruction is one original, separately rounded BASIC binary node. */
static void formula(Number slots[20],const uint8_t *program){
    Number a,b;
    for(;;){
        uint8_t instruction=pgm_read_byte(program++);if(instruction==255u)return;
        uint8_t left=pgm_read_byte(program++),right=pgm_read_byte(program++);
        if(left<20u)memcpy(a,slots[left],5);else memcpy_P(a,formula_constants[left-20u],5);
        if(right<20u)memcpy(b,slots[right],5);else memcpy_P(b,formula_constants[right-20u],5);
        operation(slots[instruction&63u],a,b,instruction>>6);
    }
}
static uint8_t daily_resting;
uint8_t OregonDailyResting(void){return daily_resting;}
static void apply(OregonPartyState *p,uint8_t resting,uint8_t acute,uint8_t medical){
    if(!people(p))return;
    daily_resting=resting;OregonDailyEnsure(p);
    if(!(p->simulation_flags&OREGON_FACTORS_READY))OregonDailyRefreshFactors(p,0);
    uint8_t ill=0;
    for(uint8_t i=0;i<5u;i++)if(p->condition[i]>0){
        ill++;if(p->duration[i])p->duration[i]--;
        if(!p->duration[i])p->condition[i]=0;
    }
    Number v[20],n;memset(v,0,sizeof(v));memcpy(v,p->simulation,30);
    memcpy(v[6],p->cached_clothing,5);integer(v[7],p->cached_speed_q8);
    if(v[7][0])v[7][0]-=8u;
    uint8_t temp=p->temperature;
    integer(v[8],5-2*(int16_t)temp);formula(v,formula_cold);
    if(v[8][1]&128u)integer(v[8],0);
    constant(n,2);
    if(compare(v[8],n)>0 || !p->items[6]){
        /* 3225 parses the right-hand literal .8 into FAC, retaining FIN's
         * extension: $80:CCCCCCCC:80, before adding stored FS. Rounding .8
         * first changes low fatigue values after long fair-weather rests. */
        OregonFloat f;constant(n,3);OregonFloatLoad(&f,n);
        uint8_t *m=(uint8_t*)&f.mantissa;m[0]=128u;m[1]--;
        OregonFloatAdd(&f,v[3]);OregonFloatStore(&f,v[3]);
    }else formula(v,formula_fatigue_good);
    integer(v[9],temp>=3u?temp-3u:2u-temp);
    integer(v[10],p->items[6]?p->cached_ration:8);
    integer(v[11],(p->weather>5u)+(p->weather>7u)+(resting?0u:2u*(p->pace+1u)));
    integer(v[12],ill);integer(v[13],acute);integer(v[16],!resting);
    formula(v,formula_health);
    p->items[6]=p->items[6]>p->cached_food?p->items[6]-p->cached_food:0;
    integer(n,139);
    if(medical && compare(v[0],n)>0){
        memcpy(p->simulation,v,30);OregonDailyMirror(p);OregonJourneyMedical(p);
        if(!p->alive){daily_resting=0;return;}
        memcpy(v,p->simulation,30);integer(v[7],p->cached_speed_q8);if(v[7][0])v[7][0]-=8u;
    }
    if(p->weather>=6u)constant(v[temp<2u?15u:14u],temp<2u?(p->weather>=8u?8u:7u):(p->weather>=8u?3u:1u));
    formula(v,formula_weather);
    if(v[2][0] && (temp>2u || p->weather==8u)){
        formula(v,formula_melt);if(v[2][1]&128u)integer(v[2],0);
    }
    formula(v,formula_move);if(v[18][1]&128u)integer(v[18],0);
    formula(v,formula_speed);
    if(compare(v[19],v[5])>0)memcpy(v[17],v[5],5);
    formula(v,formula_finish);integer(n,139);
    if(compare(v[0],n)>0)memcpy(v[0],n,5);
    memcpy(p->simulation,v,30);OregonDailyMirror(p);
    uint8_t days=31u;
    if(p->month==2u)days=28u;
    else if(p->month==4u || p->month==6u || p->month==9u || p->month==11u)days=30u;
    if(++p->day>days){p->day=1;if(++p->month>12u){p->month=1;p->year++;}}
    daily_resting=0;
}
void OregonDailyApply(OregonPartyState *p,uint8_t resting,uint8_t acute){apply(p,resting,acute,0);}
void OregonDailyAdvance(OregonPartyState *p,uint8_t resting,uint8_t acute){
    if(resting)p->pending_acute=0;
    OregonDailyChooseWeather(p,OregonPartyRandom16);apply(p,resting,acute,1);
}
void OregonDailyRiverAdvance(OregonPartyState *p,uint8_t days){
    while(days-- && p->alive){OregonDailyChooseWeather(p,OregonPartyRandom16);apply(p,1,0,0);}
}
