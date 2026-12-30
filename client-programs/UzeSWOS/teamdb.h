#ifndef UZESWOS_TEAMDB_H
#define UZESWOS_TEAMDB_H
#ifdef UZESWOS_HOST
#include <stdint.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32;
#else
#include <uzebox.h>
#endif

#define SWOS_TEAM_PACK_MAGIC0 'U'
#define SWOS_TEAM_PACK_MAGIC1 'S'
#define SWOS_TEAM_PACK_MAGIC2 'W'
#define SWOS_TEAM_PACK_MAGIC3 '1'
#define SWOS_TEAM_PACK_HEADER_BYTES 8u
#define SWOS_TEAM_DIR_ENTRY_BYTES 18u
#define SWOS_TEAM_DIR_NAME_BYTES 17u

/* Pre-match database lifecycle. On AVR the selected pack is the dependency
 * appended to UZESWOS.UZE. SD is never accessed after TeamDb_LoadSelected(). */
u8 TeamDb_InitPreMatch(void);
u16 TeamDb_Count(void);
u8 TeamDb_ReadName(u16 index,char *dst,u8 maxBytes);
u8 TeamDb_LoadSelected(u16 homeIndex,u16 awayIndex);
void TeamDb_EndPreMatch(void);

u8 TeamDb_MatchReady(void);
u8 TeamDb_Tactic(u8 team);

/* Match-time hot cache. PrepareLogicCache() performs one short SPI-RAM bulk
 * read after active scanout; PlayerSkillByte() then reads from framebuffer
 * scratch that SWOS_Draw() will overwrite later in the same 30 Hz update. */
void TeamDb_PrepareLogicCache(void);
void TeamDb_PrepareTacticCache(u8 id0,u8 q0,u8 id1,u8 q1);
u8 TeamDb_PitchReady(void);
u8 TeamDb_DrawPitchWindow(u16 cameraX,u16 cameraY);
u8 TeamDb_DrawPitchRows(u16 cameraX,u16 cameraY,u8 firstRow,u8 rowCount);
/* Pass 24A: sprite frame records are SPI-resident. dst must provide 29 bytes. */
u8 TeamDb_ReadPlayerSpriteFrame(u8 frame,u8 *dst);
u8 TeamDb_ReadGoalkeeperSpriteFrame(u8 frame,u8 *dst);
u8 TeamDb_TacticCached(u8 team,u8 role);
u8 TeamDb_TacticByte(u8 id,u8 role,u8 q);
u8 TeamDb_PlayerSkillByte(u8 team,u8 local,u8 byteNo);
u8 TeamDb_GoalieSkill(u8 team);
u8 TeamDb_InitialRosterLocal(u8 team,u8 orderPos);
u8 TeamDb_RosterOrder(u8 team,u8 orderPos);

/* Pass 24J diagnostic-only visibility into the tiny runtime DB state. */
u8 TeamDb_DebugState(void);
u8 TeamDb_DebugPackReadyRaw(void);
u8 TeamDb_DebugMatchReadyRaw(void);
u8 TeamDb_DebugPitchReadyRaw(void);
u16 TeamDb_DebugPitchReadyAddr(void);
u16 TeamDb_DebugMatchReadyAddr(void);
u16 TeamDb_DebugPackReadyAddr(void);

#ifdef UZESWOS_HOST
void TeamDb_HostReset(void);
#endif
#endif
