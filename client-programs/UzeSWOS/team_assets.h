#ifndef UZESWOS_TEAM_ASSETS_H
#define UZESWOS_TEAM_ASSETS_H
#ifdef UZESWOS_HOST
#include <stdint.h>
typedef uint8_t u8;
#else
#include <uzebox.h>
#endif

/* SWOS on-disk team format. A team record is a 76-byte header followed by
 * sixteen 38-byte player records = 684 bytes. These offsets intentionally
 * match docs/SWOS/teams.txt and src/swos/swos.h from the supplied reference. */
#define SWOS_TEAMFILE_HEADER_BYTES 76u
#define SWOS_PLAYERFILE_BYTES 38u
#define SWOS_TEAMFILE_BYTES 684u
#define SWOS_TEAMFILE_NAME_OFS 5u
#define SWOS_TEAMFILE_TACTIC_OFS 24u
#define SWOS_TEAMFILE_PLAYER_ORDER_OFS 60u
#define SWOS_PLAYERFILE_NAME_OFS 3u
#define SWOS_PLAYERFILE_POSITION_FACE_OFS 26u
#define SWOS_PLAYERFILE_SKILLS_OFS 28u

#define SWOS_DEMO_TEAM_COUNT 2u
#define SWOS_ROSTER_PLAYERS 16u
#define SWOS_PLAYER_SKILL_BYTES 4u

/* Compact match cache derived from the real TeamFile byte layout. The four
 * skill bytes are exactly TeamFile player offsets 28..31:
 *   [0] low nibble passing
 *   [1] high shooting / low heading
 *   [2] high tackling / low ball control
 *   [3] high speed / low finishing
 * This keeps the native hot path O(1) and avoids retaining two 684-byte raw
 * team records in flash before the SD-backed database loader is added. */
extern const u8 swosDemoTeamTactic[SWOS_DEMO_TEAM_COUNT];
extern const char swosDemoTeamName[SWOS_DEMO_TEAM_COUNT][17];
extern const u8 swosDemoPlayerPositionFace[SWOS_DEMO_TEAM_COUNT*SWOS_ROSTER_PLAYERS];
extern const u8 swosDemoPlayerSkills[SWOS_DEMO_TEAM_COUNT*SWOS_ROSTER_PLAYERS][SWOS_PLAYER_SKILL_BYTES];
extern const u8 swosDemoGoalieSkill[SWOS_DEMO_TEAM_COUNT];

#endif
