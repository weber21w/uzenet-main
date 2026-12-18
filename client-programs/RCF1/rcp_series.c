#include "rcp_series.h"
#include <avr/pgmspace.h>
#include <string.h>
RcpSeries rcp_series;
static const uint8_t prix[9] PROGMEM={0,129,2,131,4,5,6,130,128};
__attribute__((noinline)) void RcpSeriesBegin(uint8_t network,uint8_t selection){
    (void)network;
    (void)selection;
    /* Called once per event, never between the three Grand Prix races. */
    memset(&rcp_series,0,sizeof(rcp_series));
    for(uint8_t car=0;car<4u;car++)
        rcp_series.credit[car]=2u;
}
uint8_t RcpSeriesTrack(uint8_t selection){
    return selection&RCP_GP_FLAG?pgm_read_byte(prix+(selection&63u)*3u+rcp_series.round):selection;
}
__attribute__((noinline)) uint8_t RcpSeriesLevel(uint8_t car,uint8_t stat){
    const RcpCarSetup *s=&rcp_series.car[car];
    return stat==0?s->engine_level:stat==1?s->accel_level:s->tire_level;
}
uint8_t RcpSeriesCost(uint8_t car,uint8_t stat){
    uint8_t n=RcpSeriesLevel(car,stat); return n<4u?(uint8_t)(2u+2u*n):0;
}
#if defined(__AVR__) && RCP_SPRITE_OPACITY
#include <stddef.h>
_Static_assert(sizeof(RcpCarSetup)==2 && offsetof(RcpSeries,credit)==8 &&
    offsetof(RcpSeries,ready)==12,"assembly purchase layout");
#else
__attribute__((noinline)) uint8_t RcpSeriesApply(uint8_t car,uint8_t input){
    uint8_t mask=(uint8_t)(1u<<car),changed=0;
    if(rcp_series.ready&mask) return 0;
    for(uint8_t stat=0,buy=32u;stat<3u;stat++,buy<<=1) if(input&buy){
        uint8_t cost=RcpSeriesCost(car,stat);
        if(cost && cost<=rcp_series.credit[car]){
            RcpCarSetup *s=&rcp_series.car[car];
            rcp_series.credit[car]-=cost;
            if(stat==0)s->engine_level++;else if(stat==1)s->accel_level++;else s->tire_level++;
            changed=1;
        }
    }
    if(input&RCP_SETUP_READY){ rcp_series.ready|=mask; changed=1; }
    return changed;
}
#endif
__attribute__((noinline)) void RcpSeriesTune(uint8_t humans){
    rcp_series.awarded=0; rcp_series.ready=0;
    for(uint8_t car=0;car<4u;car++) if(!(humans&(1u<<car))){
        uint8_t stat=car+rcp_series.round;
        if(stat>=3u) stat-=3u;
        RcpSeriesApply(car,(uint8_t)((32u<<stat)|RCP_SETUP_READY));
    }
}
void RcpSeriesAward(const RcpResults *results,uint8_t selection){
    if(rcp_series.awarded) return;
    for(uint8_t car=0;car<4u;car++){
        uint16_t n=(uint16_t)rcp_series.credit[car]+RcpResultsAward(results,car);
        rcp_series.credit[car]=n>255u?255u:(uint8_t)n;
    }
    rcp_series.awarded=1;
    rcp_series.final=(uint8_t)((selection&RCP_GP_FLAG) && rcp_series.round==2u);
}
uint8_t RcpSeriesPlace(const RcpResults *results,uint8_t car){
    uint8_t place=1;
    for(uint8_t i=0;i<4u;i++) if(results->points[i]>results->points[car] ||
        (results->points[i]==results->points[car] && i<car)) place++;
    return place;
}
