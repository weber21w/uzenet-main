#pragma once
/* Caller-owned row-admission cache. Source OAM must remain stable between
 * preparation and its cell calls. Changes to Y, sprite height or sprite enable
 * invalidate it; background palette/bank and sprite X/flip decoding stay live.
 */
#define SPY_ADMIT_COUNT 0
#define SPY_ADMIT_Y 1
#define SPY_ADMIT_HEIGHT 2
#define SPY_ADMIT_ENABLED 3
#define SPY_ADMIT_INDICES 4
#define SPY_ADMIT_BYTES 12
