#pragma once
#include "rcp_online.h"
#include "rcp_frontend.h"
#include "rcp_results.h"
#include "rcp_series.h"
extern RcpCar phys[4];
extern RcpProgress race_prog[4];
extern RcpResults results;
extern RcpFrontend ui;
extern uint8_t human_mask;
uint8_t Rcf1NetOwned(uint8_t car);
void Rcf1NetHumans(uint8_t mask);
void Rcf1NetCountdown(uint8_t seconds);
