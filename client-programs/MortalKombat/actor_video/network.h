#pragma once
#include "un_uart_avr.h"
#include "un_pad.h"
static struct {u8 phase,player,frame,resume;} network;
static u8 mk_net_requested,mk_net_active,mk_net_failed,mk_net_hold;
static u8 mk_net_simulating,mk_net_sound[2];
static u16 mk_net_keys[2];
static u8 NetworkAdvance(void);
static u8 NetworkExchange(u16 buttons);
static void NetworkSettle(void);
static u8 NetworkMatch(void);
static void NetworkClose(void);
void GameRollbackState(u8 slot,u8 restore);
u32 GameNetworkState(u8 reset);
