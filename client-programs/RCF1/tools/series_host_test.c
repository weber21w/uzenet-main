#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "rcp_series.h"
#include "assets/track_catalog.h"
int main(void){
    RcpResults results={0}; const uint8_t route[]={0,129,2,131,4,5,6,130,128};
    for(unsigned selection=0;selection<256;selection++){
        unsigned valid=((selection&192)==64)?((selection&63)<3):((selection&192)!=192 && (selection&63)<7);
        assert((!!RCP_SELECTION_VALID(selection))==valid);
    }
    for(unsigned gp=0;gp<3;gp++) for(unsigned round=0;round<3;round++){
        rcp_series.round=round;assert(RcpSeriesTrack(64+gp)==route[3*gp+round]);
    }
    for(unsigned track=0;track<7;track++){
        assert(RcpSeriesTrack(track)==track);assert(RcpSeriesTrack(128+track)==128+track);
    }
    for(unsigned car=0;car<4;car++) for(unsigned stat=0;stat<3;stat++){
        memset(&rcp_series,0,sizeof(rcp_series));rcp_series.credit[car]=20;
        for(unsigned level=0;level<4;level++){
            unsigned cost=2+2*level,credit=rcp_series.credit[car];
            assert(RcpSeriesCost(car,stat)==cost);
            assert(RcpSeriesApply(car,32u<<stat));
            assert(RcpSeriesLevel(car,stat)==level+1 && rcp_series.credit[car]==credit-cost);
            const RcpCarSetup *setup=rcp_series.car+car;
            assert((stat==0?setup->engine_level:stat==1?setup->accel_level:setup->tire_level)==level+1);
            assert(setup->vehicle_class==0);
        }
        assert(RcpSeriesCost(car,stat)==0 && !RcpSeriesApply(car,32u<<stat));
        assert(rcp_series.credit[car]==0);
        assert(RcpSeriesApply(car,8));rcp_series.credit[car]=255;
        assert(!RcpSeriesApply(car,224));
    }
    memset(&rcp_series,0,sizeof(rcp_series));assert(!RcpSeriesApply(0,32));
    rcp_series.credit[0]=20;assert(RcpSeriesApply(0,224));assert(rcp_series.credit[0]==14);
    RcpSeriesBegin(0,0);assert(rcp_series.credit[0]==2 && RcpSeriesLevel(0,0)==0);
    RcpSeriesBegin(1,64);assert(rcp_series.credit[0]==2 && RcpSeriesLevel(0,0)==0);
    for(unsigned car=0;car<4;car++) assert(rcp_series.credit[car]==2);
    assert(RcpSeriesApply(0,32) && !RcpSeriesApply(0,64));assert(rcp_series.credit[0]==0);
    rcp_series.round=1;RcpSeriesTune(15);assert(rcp_series.credit[0]==0);
    assert(RcpSeriesLevel(0,0)==1 && RcpSeriesLevel(0,1)==0);
    rcp_series.credit[0]=30;RcpSeriesBegin(0,64);assert(rcp_series.credit[0]==2);
    for(unsigned network=0;network<2;network++)for(unsigned gp=0;gp<2;gp++){
        memset(&rcp_series,255,sizeof rcp_series);
        RcpSeriesBegin(network,gp?64:0);
        for(unsigned car=0;car<4;car++){
            assert(rcp_series.credit[car]==2);
            for(unsigned stat=0;stat<3;stat++)assert(!RcpSeriesLevel(car,stat));
        }
        assert(!rcp_series.round && !rcp_series.ready && !rcp_series.awarded && !rcp_series.final);
    }
    RcpSeriesBegin(1,128);assert(rcp_series.credit[0]==2 && RcpSeriesLevel(0,0)==0);
    assert(RcpSeriesApply(0,224));assert(!RcpSeriesApply(0,96));
    assert(rcp_series.credit[0]==0 && RcpSeriesLevel(0,0)==1 &&
           RcpSeriesLevel(0,1)==0 && RcpSeriesLevel(0,2)==0);
    for(unsigned round=0;round<3;round++) for(unsigned humans=0;humans<16;humans++){
        RcpSeriesBegin(1,64);rcp_series.round=round;RcpSeriesTune(humans);
        assert(rcp_series.ready==(humans^15u));
        for(unsigned car=0;car<4;car++){
            assert(rcp_series.credit[car]==((humans&(1u<<car))?2u:0u));
            for(unsigned stat=0;stat<3;stat++)
                assert(RcpSeriesLevel(car,stat)==(!(humans&(1u<<car)) && stat==(car+round)%3));
        }
    }
    for(unsigned i=0;i<4;i++){results.place[i]=i+1;results.points[i]=12;rcp_series.credit[i]=250;}
    RcpSeriesTune(15);assert(rcp_series.ready==0);
    rcp_series.round=2;RcpSeriesAward(&results,64);assert(rcp_series.final);
    const uint8_t expected[]={255,255,254,252};assert(!memcmp(expected,rcp_series.credit,4));
    RcpSeriesAward(&results,64);assert(!memcmp(expected,rcp_series.credit,4));
    for(unsigned i=0;i<4;i++){assert(results.points[i]==12);assert(RcpSeriesPlace(&results,i)==i+1);}
    results.points[3]=30;assert(RcpSeriesPlace(&results,3)==1 && RcpSeriesPlace(&results,0)==2);
    RcpSeriesTune(3);assert(rcp_series.ready==12 && !rcp_series.awarded);
    assert(RcpSeriesApply(0,8));assert(RcpSeriesApply(1,8));assert(rcp_series.ready==15);
    puts("PASS real C series: presets, selections, purchase costs/limits, per-car stats, ready locking, wallet carry/reset, saturation, score separation, standings ties");
    return 0;
}
