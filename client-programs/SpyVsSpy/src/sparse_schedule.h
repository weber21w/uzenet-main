#pragma once
/* Internal scanout metadata; original SPRS field storage is unchanged. */
#define SPY_SCHEDULE_COUNTS 0 /* 240 five-bit composite-cell counts */
#define SPY_SCHEDULE_PALETTES 150 /* fifteen packed horizontal BG maps */
#define SPY_SCHEDULE_COLORS 210 /* 32 original source palette bytes */
#define SPY_SCHEDULE_CONTROL 242
#define SPY_SCHEDULE_MASK 243
#define SPY_SCHEDULE_PAYLOAD 244 /* little-endian payload length */
#define SPY_SCHEDULE_BYTES 246
