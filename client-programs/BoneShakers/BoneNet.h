#ifndef BONE_NET_H
#define BONE_NET_H
#include <stdint.h>
#include <stdbool.h>

enum { BONE_NET_OFF, BONE_NET_CONNECTING, BONE_NET_MATCHED, BONE_NET_ERROR };
enum { BONE_NET_ERR_MODULE=1, BONE_NET_ERR_PROTOCOL, BONE_NET_ERR_TIMEOUT,
       BONE_NET_ERR_BACKEND };

/* One online room has four seats. The first human can start with three bots;
 * later humans inherit bot state at a shared frozen simulation boundary. */
void BoneNet_Start(void);
void BoneNet_Stop(void);
void BoneNet_Service(void);
uint8_t BoneNet_Status(void);
uint8_t BoneNet_LocalPlayer(void);
uint8_t BoneNet_HostPlayer(void);
uint8_t BoneNet_HumanMask(void);
uint8_t BoneNet_Error(void);

void BoneNet_Queue(uint16_t value);
bool BoneNet_Joining(void);
/* Game-owned frozen snapshot hooks; no second world buffer is allocated. */
uint16_t BoneNet_StateSize(void);
uint8_t BoneNet_StateByte(uint16_t offset,bool write,uint8_t value);
void BoneNet_StateRestored(void);

/* Latches localValue once. WAIT/retry never resamples it. Returns each granted
 * frame once, expanded into canonical slots 0..3 (CPU slots contain zero).
 * No prediction or input delay: the first grant may carry a course config. */
bool BoneNet_Exchange(uint16_t localValue,uint16_t out[4]);
#endif
