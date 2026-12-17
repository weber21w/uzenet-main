#ifndef SOCCER_NET_H
#define SOCCER_NET_H
#include <stdint.h>
#include <stdbool.h>
enum { SOCCER_NET_OFF, SOCCER_NET_CONNECTING, SOCCER_NET_MATCHED, SOCCER_NET_ERROR };
enum { SOCCER_NET_ERR_MODULE=1, SOCCER_NET_ERR_PROTOCOL, SOCCER_NET_ERR_TIMEOUT, SOCCER_NET_ERR_BACKEND };
void SoccerNet_Start(void);
void SoccerNet_Stop(void);
void SoccerNet_Service(void);
void SoccerNet_ServiceSlice(void);
uint8_t SoccerNet_Status(void);
uint8_t SoccerNet_LocalPlayer(void);
uint8_t SoccerNet_HumanMask(void);
uint8_t SoccerNet_Error(void);
bool SoccerNet_Exchange(uint16_t localValue,uint16_t out[4]);
void SoccerNet_Queue(uint16_t value);
#endif
