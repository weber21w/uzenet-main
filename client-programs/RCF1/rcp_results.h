#pragma once
#include <stdint.h>
#include "rcp_ai.h"
typedef struct {
    uint16_t clock,deadline;
    /* Per car: lap-start time while driving, total time after done is set.
     * A finished car never needs its previous lap-start time again. */
    union { uint16_t total[4]; uint16_t start[4]; };
    uint16_t best[4],points[4];
    uint8_t lap[4],place[4];
    uint8_t done:4,complete:1;
    uint8_t estimated; /* low four cars plus the network-finish flag */
} RcpResults;
void RcpResultsStart(RcpResults *r);
uint8_t RcpResultsStep(RcpResults *r,const RcpProgress *p,const uint8_t *order,uint8_t humans);
uint8_t RcpResultsAward(const RcpResults *r,uint8_t car);
void RcpResultsFinish(RcpResults *r,const uint8_t *order);
void RcpAnalysisDraw(const RcpResults *r,uint8_t phase,uint8_t first);
