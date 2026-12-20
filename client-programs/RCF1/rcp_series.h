#pragma once
#include "car_physics.h"
#include "rcp_results.h"
#define RCP_GP_FLAG 64u
#define RCP_MIRROR_FLAG 128u
#define RCP_GP_COUNT 3u
#define RCP_SETUP_READY 8u
typedef struct {
    RcpCarSetup car[4];
    uint8_t credit[4],ready; uint8_t round:2,awarded:1,final:1,local:2;
} RcpSeries;
extern RcpSeries rcp_series;
void RcpSeriesBegin(uint8_t network,uint8_t selection);
void RcpSeriesTune(uint8_t humans);
uint8_t RcpSeriesTrack(uint8_t selection);
uint8_t RcpSeriesLevel(uint8_t car,uint8_t stat);
uint8_t RcpSeriesCost(uint8_t car,uint8_t stat);
uint8_t RcpSeriesApply(uint8_t car,uint8_t input);
void RcpSeriesAward(const RcpResults *results,uint8_t selection);
uint8_t RcpSeriesPlace(const RcpResults *results,uint8_t car);
