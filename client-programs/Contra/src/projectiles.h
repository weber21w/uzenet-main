/* Foreground point-projectile overlay. GPL-3.0-or-later. */
#pragma once
#include <stdint.h>
void ProjectilesReset(void);
void ProjectilesSnapshot(void);
void ProjectilesErase(uint8_t buffer,uint8_t viewport);
void ProjectilesDraw(uint8_t buffer,uint16_t camera);
uint8_t JungleProjectileSwap(uint16_t address);
void JungleProjectileRestore(uint16_t address,uint8_t value);
