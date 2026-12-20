#pragma once
#include <stdint.h>
#define MM_CAMPAIGN_ARCHIVE_BYTES 498688UL
#define MM_CAMPAIGN_IMAGE_BYTES 61952UL
#define MM_CAMPAIGN_TABLE (61952UL+MM_CAMPAIGN_ARCHIVE_BYTES)
#define MM_CAMPAIGN_IMAGES (MM_CAMPAIGN_TABLE+512UL)
#define MM_ENEMY_ASSETS_FILE_BASE (MM_CAMPAIGN_IMAGES+6UL*MM_CAMPAIGN_IMAGE_BYTES)
#define MM_CAMPAIGN_PAYLOAD_BYTES (MM_CAMPAIGN_ARCHIVE_BYTES+512UL+6UL*MM_CAMPAIGN_IMAGE_BYTES+6UL*12288UL)
/* Retired quad-stage tail, below terrain at1e800 and shared art at1f600. */
#define MM_CAMPAIGN_CARRY_ADDRESS 0xe700u
typedef char CampaignCarryAfterQuadStage[0x1e700UL>=0x1e000UL+1568UL?1:-1];
typedef char CampaignCarryBeforeTerrain[0x1e700UL+256UL<=0x1e800UL?1:-1];
extern uint8_t direct_campaign_target,direct_campaign_carry;
extern uint8_t direct_players;
extern uint8_t direct_online;
uint8_t MmCampaignNetworkInit(uint16_t now),MmCampaignNetworkExit(void);
uint8_t MmCampaignPlayers(uint8_t count);
void MmCampaignRead(void);
void MmCampaignChoose(uint16_t pad);
uint8_t MmCampaignInit(void),MmCampaignLeave(uint8_t advance);
uint8_t MmStorageSwitchCourse(uint8_t course,uint8_t *scratch);
