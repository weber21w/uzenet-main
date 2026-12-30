#include "teamdb.h"
#include "team_assets.h"
#include "framebuffer.h"
#include "swos.h"
#include "uzeswos_config.h"
#include "tactics_assets.h"
#include "player_sprites.h"
#include "goalkeeper_sprites.h"
#include <stdint.h>

#ifndef UZESWOS_HOST
#include <avr/pgmspace.h>
#include <petitfatfs/pff.h>
#include <spiram.h>
#define RD_DEMO(p) pgm_read_byte(p)
#else
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define RD_DEMO(p) (*(const u8 *)(p))
#endif

#define TEAMDB_DIR_BANK 0u
#define TEAMDB_DIR_ADDR 0x1000u
#define TEAMDB_RAW_BANK 1u
#define TEAMDB_RAW_HOME_ADDR 0x0000u
#define TEAMDB_RAW_AWAY_ADDR 0x0300u
#define TEAMDB_SKILL_ADDR 0x0600u
#define TEAMDB_SKILL_BYTES (SWOS_DEMO_TEAM_COUNT*SWOS_ROSTER_PLAYERS*SWOS_PLAYER_SKILL_BYTES)
#define TEAMDB_GOALIE_OFFSET TEAMDB_SKILL_BYTES
#define TEAMDB_ORDER_OFFSET (TEAMDB_GOALIE_OFFSET+2u)
#define TEAMDB_ORDER_BYTES 32u
#define TEAMDB_CACHE_BYTES (TEAMDB_ORDER_OFFSET+TEAMDB_ORDER_BYTES)
#define TEAMDB_TACTIC_BANK 1u
#define TEAMDB_TACTIC_ADDR 0x0800u
#define TEAMDB_TACTIC_STORE_BYTES (SWOS_TACTIC_COUNT*SWOS_TACTIC_BYTES)
#define TEAMDB_TACTIC_CACHE_OFFSET TEAMDB_CACHE_BYTES
#define TEAMDB_TACTIC_CACHE_BYTES 20u
/* Pass 23G: the full 252x330 scaled pitch is pre-rendered in UZESWOS.DAT and
 * copied once to bank 1. Runtime camera draws are row-wise SPI reads, replacing
 * 6180 bytes of AVR pitch map/metatile graphics. */
#define TEAMDB_PITCH_BANK 1u
#define TEAMDB_PITCH_ADDR 0x2000u
#define TEAMDB_PITCH_W 252u
#define TEAMDB_PITCH_H 330u
#define TEAMDB_PITCH_STRIDE (TEAMDB_PITCH_W/2u)
#define TEAMDB_PITCH_BYTES ((u16)(TEAMDB_PITCH_STRIDE*TEAMDB_PITCH_H))
/* Pass 24A: field-player and keeper frame pixels + five-byte frame metadata
 * live after the pitch in dependency/SPI RAM as fixed 29-byte records. */
#define TEAMDB_PLAYER_SPRITE_BANK 1u
#define TEAMDB_PLAYER_SPRITE_ADDR 0xC300u
#define TEAMDB_PLAYER_SPRITE_BYTES 2668u
#define TEAMDB_KEEPER_SPRITE_BANK 1u
#define TEAMDB_KEEPER_SPRITE_ADDR 0xCE00u
#define TEAMDB_KEEPER_SPRITE_BYTES 1682u
#define TEAMDB_SPRITE_READ_BYTES 29u
#define TEAMDB_MAX_DIR_ENTRIES ((65536ul-TEAMDB_DIR_ADDR)/SWOS_TEAM_DIR_ENTRY_BYTES)

static u16 teamCount;
static u8 packReady;
static u8 matchReady;
static u8 pitchReady;
static u8 selectedTactic[2];

/* Pass 24J: expose state/address breadcrumbs without changing normal logic. */
u8 TeamDb_DebugState(void){
    return (u8)((packReady?1u:0u)|(matchReady?2u:0u)|(pitchReady?4u:0u));
}
u8 TeamDb_DebugPackReadyRaw(void){return packReady;}
u8 TeamDb_DebugMatchReadyRaw(void){return matchReady;}
u8 TeamDb_DebugPitchReadyRaw(void){return pitchReady;}
u16 TeamDb_DebugPitchReadyAddr(void){return (u16)(uintptr_t)&pitchReady;}
u16 TeamDb_DebugMatchReadyAddr(void){return (u16)(uintptr_t)&matchReady;}
u16 TeamDb_DebugPackReadyAddr(void){return (u16)(uintptr_t)&packReady;}

#ifndef UZESWOS_HOST
/* No extra FATFS or SD scratch allocation: before the match starts swosMatch is
 * dead storage. Borrow its first bytes for Petit FatFs and a small transfer
 * buffer, then SWOS_Init() reconstructs the complete match after selection. */
#define DB_FS ((FATFS *)(void *)&swosMatch)
#define DB_SCRATCH ((u8 *)(void *)&swosMatch + sizeof(FATFS))
#define DB_SCRATCH_BYTES 128u
static u32 recordsOffset;
static u32 tacticsOffset;
static u32 pitchOffset;
static u32 playerSpriteOffset;
static u32 keeperSpriteOffset;

static u8 readExact(void *dst,u16 bytes){
    UINT br=0;
    if(pf_read(dst,(UINT)bytes,&br)!=FR_OK)return 0u;
    return (u8)(br==bytes);
}
static u8 seekPack(u32 offset){return (u8)(pf_lseek((DWORD)(UZESWOS_DEPENDENCY_OFFSET+offset))==FR_OK);}

static u8 copySdToSpi(u8 bank,u16 addr,u16 bytes){
    u16 done=0;
    while(done<bytes){
        u16 n=(u16)(bytes-done);if(n>DB_SCRATCH_BYTES)n=DB_SCRATCH_BYTES;
        if(!readExact(DB_SCRATCH,n))return 0u;
        SpiRamWriteFrom(bank,(u16)(addr+done),DB_SCRATCH,n);
        done=(u16)(done+n);
    }
    return 1u;
}

static u8 readDirBytes(u16 index,u8 ofs,void *dst,u8 bytes){
    u32 a=(u32)TEAMDB_DIR_ADDR+(u32)index*SWOS_TEAM_DIR_ENTRY_BYTES+ofs;
    if(index>=teamCount || a+bytes>65536ul)return 0u;
    SpiRamReadInto(TEAMDB_DIR_BANK,(u16)a,dst,bytes);return 1u;
}

static u8 loadRawTeam(u8 team,u16 index){
    u32 off=recordsOffset+(u32)index*SWOS_TEAMFILE_BYTES;
    u16 addr=team?TEAMDB_RAW_AWAY_ADDR:TEAMDB_RAW_HOME_ADDR;
    if(!seekPack(off))return 0u;
    return copySdToSpi(TEAMDB_RAW_BANK,addr,SWOS_TEAMFILE_BYTES);
}

static void buildCompactSkills(void){
    u8 s[4];
    for(u8 team=0;team<2u;team++){
        u16 raw=team?TEAMDB_RAW_AWAY_ADDR:TEAMDB_RAW_HOME_ADDR;
        for(u8 p=0;p<SWOS_ROSTER_PLAYERS;p++){
            u16 src=(u16)(raw+SWOS_TEAMFILE_HEADER_BYTES+(u16)p*SWOS_PLAYERFILE_BYTES+SWOS_PLAYERFILE_SKILLS_OFS);
            u16 dst=(u16)(TEAMDB_SKILL_ADDR+(u16)team*64u+(u16)p*4u);
            SpiRamReadInto(TEAMDB_RAW_BANK,src,s,4u);
            SpiRamWriteFrom(TEAMDB_RAW_BANK,dst,s,4u);
        }
        /* Original SWOS derives goalkeeper skill from the goalkeeper's price,
         * not the spare high nibble of PlayerFile.passing. The full game then
         * adds a small random/control adjustment. UzeSWOS uses the deterministic
         * +1 branch here: ((price+3)/7)+1, clamped to the runtime 0..7 scale. */
        SpiRamReadInto(TEAMDB_RAW_BANK,(u16)(raw+SWOS_TEAMFILE_HEADER_BYTES+32u),s,1u);
        s[0]=(u8)(((u16)s[0]+3u)/7u+1u);if(s[0]>7u)s[0]=7u;
        SpiRamWriteFrom(TEAMDB_RAW_BANK,(u16)(TEAMDB_SKILL_ADDR+TEAMDB_GOALIE_OFFSET+team),s,1u);
        /* Preserve TeamFile header[60..75]: SWOS uses this order for the
         * starting XI and five bench identities. */
        for(u8 p=0;p<SWOS_ROSTER_PLAYERS;p++){
            SpiRamReadInto(TEAMDB_RAW_BANK,(u16)(raw+SWOS_TEAMFILE_PLAYER_ORDER_OFS+p),s,1u);
            s[0]&=15u;
            SpiRamWriteFrom(TEAMDB_RAW_BANK,(u16)(TEAMDB_SKILL_ADDR+TEAMDB_ORDER_OFFSET+(u16)team*16u+p),s,1u);
        }
    }
}

u8 TeamDb_InitPreMatch(void){
    u8 h[SWOS_TEAM_PACK_HEADER_BYTES];u32 dirBytes;
    typedef char TeamDbWorkspaceMustFit[(sizeof(FATFS)+DB_SCRATCH_BYTES<=sizeof(SwosMatch))?1:-1];
    (void)sizeof(TeamDbWorkspaceMustFit);
    teamCount=0;packReady=0;matchReady=0;pitchReady=0;
    if(pf_mount(DB_FS)!=FR_OK)return 0u;
    if(pf_open("UZESWOS.UZE")!=FR_OK)return 0u;
    if(!seekPack(0u)||!readExact(h,sizeof(h)))return 0u;
    if(h[0]!=SWOS_TEAM_PACK_MAGIC0||h[1]!=SWOS_TEAM_PACK_MAGIC1||h[2]!=SWOS_TEAM_PACK_MAGIC2||h[3]!=SWOS_TEAM_PACK_MAGIC3)return 0u;
    if(h[6]!=SWOS_TEAM_DIR_ENTRY_BYTES)return 0u;
    teamCount=(u16)(h[4]|((u16)h[5]<<8));
    if(teamCount<2u||teamCount>TEAMDB_MAX_DIR_ENTRIES){teamCount=0;return 0u;}
    dirBytes=(u32)teamCount*SWOS_TEAM_DIR_ENTRY_BYTES;
    recordsOffset=SWOS_TEAM_PACK_HEADER_BYTES+dirBytes;
    tacticsOffset=recordsOffset+(u32)teamCount*SWOS_TEAMFILE_BYTES;
    pitchOffset=tacticsOffset+(u32)TEAMDB_TACTIC_STORE_BYTES;
    playerSpriteOffset=pitchOffset+(u32)TEAMDB_PITCH_BYTES;
    keeperSpriteOffset=playerSpriteOffset+(u32)TEAMDB_PLAYER_SPRITE_BYTES;
    if(!seekPack(SWOS_TEAM_PACK_HEADER_BYTES))return 0u;
    /* Directory fits entirely in bank 0 after the 3 KB video front buffer. */
    {u32 done=0;while(done<dirBytes){u16 n=(u16)(dirBytes-done);if(n>DB_SCRATCH_BYTES)n=DB_SCRATCH_BYTES;
        if(!readExact(DB_SCRATCH,n)){teamCount=0;return 0u;}
        SpiRamWriteFrom(TEAMDB_DIR_BANK,(u16)(TEAMDB_DIR_ADDR+done),DB_SCRATCH,n);done+=n;}}
    /* Complete tactic bank follows the team records in the dependency.  It is
     * stored quadrant-major so a match tick needs just two contiguous 10-byte
     * reads for the two active team tactics. */
    if(!(h[7]&1u)||!seekPack(tacticsOffset)||!copySdToSpi(TEAMDB_TACTIC_BANK,TEAMDB_TACTIC_ADDR,TEAMDB_TACTIC_STORE_BYTES)){teamCount=0;return 0u;}
    /* The dependency also contains a complete packed 4bpp background. Copy it
     * now while SD/SPI are exclusively reserved; match play never touches SD. */
    if(!(h[7]&2u)||!seekPack(pitchOffset)||!copySdToSpi(TEAMDB_PITCH_BANK,TEAMDB_PITCH_ADDR,TEAMDB_PITCH_BYTES)){teamCount=0;return 0u;}
    /* Sprite payloads are also copied before kickoff. One visible sprite is
     * fetched as a fixed 29-byte record into the inactive HUD page, so no
     * permanent SRAM buffer and no SD access are needed during play. */
    if(!(h[7]&4u)||!seekPack(playerSpriteOffset)||!copySdToSpi(TEAMDB_PLAYER_SPRITE_BANK,TEAMDB_PLAYER_SPRITE_ADDR,TEAMDB_PLAYER_SPRITE_BYTES)){teamCount=0;return 0u;}
    if(!seekPack(keeperSpriteOffset)||!copySdToSpi(TEAMDB_KEEPER_SPRITE_BANK,TEAMDB_KEEPER_SPRITE_ADDR,TEAMDB_KEEPER_SPRITE_BYTES)){teamCount=0;return 0u;}
    pitchReady=1;packReady=1;return 1u;
}

u16 TeamDb_Count(void){return teamCount;}
u8 TeamDb_ReadName(u16 index,char *dst,u8 maxBytes){
    u8 n;if(!dst||maxBytes==0u||!packReady||index>=teamCount)return 0u;
    n=(u8)(maxBytes-1u);if(n>SWOS_TEAM_DIR_NAME_BYTES)n=SWOS_TEAM_DIR_NAME_BYTES;
    if(!readDirBytes(index,0u,dst,n))return 0u;
    dst[n]=0;
    for(u8 i=0;i<n;i++){if(dst[i]==0)break;}
    return 1u;
}

u8 TeamDb_LoadSelected(u16 homeIndex,u16 awayIndex){
    u8 t;
    if(!packReady||homeIndex>=teamCount||awayIndex>=teamCount||homeIndex==awayIndex)return 0u;
    if(!readDirBytes(homeIndex,SWOS_TEAM_DIR_NAME_BYTES,&t,1u))return 0u;
    selectedTactic[0]=(t<12u)?t:0u;
    if(!readDirBytes(awayIndex,SWOS_TEAM_DIR_NAME_BYTES,&t,1u))return 0u;
    selectedTactic[1]=(t<12u)?t:0u;
    if(!loadRawTeam(0u,homeIndex)||!loadRawTeam(1u,awayIndex))return 0u;
    buildCompactSkills();matchReady=1;return 1u;
}
void TeamDb_EndPreMatch(void){pf_mount((FATFS *)0);packReady=0;teamCount=0;}

void TeamDb_PrepareLogicCache(void){
    if(matchReady)SpiRamReadInto(TEAMDB_RAW_BANK,TEAMDB_SKILL_ADDR,displayBuffer,TEAMDB_CACHE_BYTES);
}
void TeamDb_PrepareTacticCache(u8 id0,u8 q0,u8 id1,u8 q1){
    u16 a;
    if(!matchReady)return;
    if(id0>=SWOS_TACTIC_COUNT)id0=SWOS_TACTIC_442;
    if(id1>=SWOS_TACTIC_COUNT)id1=SWOS_TACTIC_442;
    a=(u16)(TEAMDB_TACTIC_ADDR+(u16)id0*SWOS_TACTIC_BYTES+(u16)(q0%SWOS_TACTIC_BALL_QUADRANTS)*10u);
    SpiRamReadInto(TEAMDB_TACTIC_BANK,a,displayBuffer+TEAMDB_TACTIC_CACHE_OFFSET,10u);
    a=(u16)(TEAMDB_TACTIC_ADDR+(u16)id1*SWOS_TACTIC_BYTES+(u16)(q1%SWOS_TACTIC_BALL_QUADRANTS)*10u);
    SpiRamReadInto(TEAMDB_TACTIC_BANK,a,displayBuffer+TEAMDB_TACTIC_CACHE_OFFSET+10u,10u);
}

u8 TeamDb_PitchReady(void){return pitchReady;}

u8 TeamDb_DrawPitchRows(u16 cameraX,u16 cameraY,u8 firstRow,u8 rowCount){
    u8 tail,last;
    if(!pitchReady||firstRow>=64u||rowCount==0u)return 0u;
    last=(u8)(firstRow+rowCount);if(last>64u)last=64u;
    if(cameraX+48u*2u>TEAMDB_PITCH_W||cameraY+64u>TEAMDB_PITCH_H)return 0u;
    for(u8 y=firstRow;y<last;y++){
        u8 *dst=displayBuffer+(u16)y*48u;
        u16 addr=(u16)(TEAMDB_PITCH_ADDR+(u16)(cameraY+y)*TEAMDB_PITCH_STRIDE+(cameraX>>1));
        if(!(cameraX&1u)){
            SpiRamReadInto(TEAMDB_PITCH_BANK,addr,dst,48u);
        }else{
            /* Never spill the 49th source byte into another framebuffer row:
             * a split render may leave that row live until the following field. */
            SpiRamReadInto(TEAMDB_PITCH_BANK,addr,dst,48u);
            SpiRamReadInto(TEAMDB_PITCH_BANK,(u16)(addr+48u),&tail,1u);
            {u8 cur=dst[0];for(u8 x=0;x<47u;x++){u8 next=dst[x+1u];dst[x]=(u8)((cur<<4)|(next>>4));cur=next;}dst[47]=(u8)((cur<<4)|(tail>>4));}
        }
    }
    return 1u;
}

u8 TeamDb_DrawPitchWindow(u16 cameraX,u16 cameraY){return TeamDb_DrawPitchRows(cameraX,cameraY,0u,64u);}

u8 TeamDb_ReadPlayerSpriteFrame(u8 frame,u8 *dst){
    /* Before TeamDb_InitPreMatch() completes, these SPI addresses do not yet
     * contain sprite records. The boot/loading frame must never touch them. */
    if(!pitchReady||frame>=SWOS_PLAYER_FRAME_COUNT||!dst)return 0u;
    SpiRamReadInto(TEAMDB_PLAYER_SPRITE_BANK,(u16)(TEAMDB_PLAYER_SPRITE_ADDR+(u16)frame*TEAMDB_SPRITE_READ_BYTES),dst,TEAMDB_SPRITE_READ_BYTES);
    return 1u;
}
u8 TeamDb_ReadGoalkeeperSpriteFrame(u8 frame,u8 *dst){
    if(!pitchReady||frame>=SWOS_GOALKEEPER_FRAME_COUNT||!dst)return 0u;
    SpiRamReadInto(TEAMDB_KEEPER_SPRITE_BANK,(u16)(TEAMDB_KEEPER_SPRITE_ADDR+(u16)frame*TEAMDB_SPRITE_READ_BYTES),dst,TEAMDB_SPRITE_READ_BYTES);
    return 1u;
}

#else
static FILE *packFile;
static u32 recordsOffset;
static u32 tacticsOffset;
static u32 pitchOffset;
static u32 playerSpriteOffset;
static u32 keeperSpriteOffset;
static u8 hostSkills[TEAMDB_CACHE_BYTES];
static u8 hostTactics[TEAMDB_TACTIC_STORE_BYTES];
static u8 hostTacticCache[TEAMDB_TACTIC_CACHE_BYTES];

static u8 hostRead(void *dst,size_t n){return (u8)(fread(dst,1,n,packFile)==n);}
u8 TeamDb_InitPreMatch(void){
    u8 h[8];teamCount=0;packReady=0;matchReady=0;pitchReady=0;
    if(packFile){fclose(packFile);packFile=0;}
    packFile=fopen("../default/UZESWOS.DAT","rb");if(!packFile)packFile=fopen("default/UZESWOS.DAT","rb");if(!packFile)return 0u;
    if(!hostRead(h,8u))return 0u;
    if(memcmp(h,"USW1",4)!=0||h[6]!=SWOS_TEAM_DIR_ENTRY_BYTES)return 0u;
    teamCount=(u16)(h[4]|((u16)h[5]<<8));if(teamCount<2u)return 0u;
    recordsOffset=8ul+(u32)teamCount*SWOS_TEAM_DIR_ENTRY_BYTES;
    tacticsOffset=recordsOffset+(u32)teamCount*SWOS_TEAMFILE_BYTES;
    pitchOffset=tacticsOffset+(u32)TEAMDB_TACTIC_STORE_BYTES;
    playerSpriteOffset=pitchOffset+(u32)TEAMDB_PITCH_BYTES;
    keeperSpriteOffset=playerSpriteOffset+(u32)TEAMDB_PLAYER_SPRITE_BYTES;
    if(!(h[7]&1u)||fseek(packFile,(long)tacticsOffset,SEEK_SET)!=0||fread(hostTactics,1,sizeof(hostTactics),packFile)!=sizeof(hostTactics))return 0u;
    if((h[7]&7u)!=7u||fseek(packFile,0,SEEK_END)!=0||(u32)ftell(packFile)<keeperSpriteOffset+(u32)TEAMDB_KEEPER_SPRITE_BYTES)return 0u;
    pitchReady=1;packReady=1;return 1u;
}
u16 TeamDb_Count(void){return teamCount;}
u8 TeamDb_ReadName(u16 index,char *dst,u8 maxBytes){
    size_t n;if(!packReady||index>=teamCount||!dst||!maxBytes)return 0u;n=maxBytes-1u;if(n>17u)n=17u;
    if(fseek(packFile,(long)(8ul+(u32)index*18ul),SEEK_SET)!=0)return 0u;
    if(fread(dst,1,n,packFile)!=n)return 0u;
    dst[n]=0;return 1u;
}
static u8 hostReadRecord(u8 team,u16 index){
    u8 rec[SWOS_TEAMFILE_BYTES];if(fseek(packFile,(long)(recordsOffset+(u32)index*SWOS_TEAMFILE_BYTES),SEEK_SET)!=0)return 0u;
    if(fread(rec,1,sizeof(rec),packFile)!=sizeof(rec))return 0u;
    selectedTactic[team]=(rec[SWOS_TEAMFILE_TACTIC_OFS]<12u)?rec[SWOS_TEAMFILE_TACTIC_OFS]:0u;
    for(u8 p=0;p<16u;p++)memcpy(&hostSkills[(u16)team*64u+(u16)p*4u],&rec[SWOS_TEAMFILE_HEADER_BYTES+(u16)p*SWOS_PLAYERFILE_BYTES+SWOS_PLAYERFILE_SKILLS_OFS],4u);
    hostSkills[TEAMDB_GOALIE_OFFSET+team]=(u8)(((u16)rec[SWOS_TEAMFILE_HEADER_BYTES+32u]+3u)/7u+1u);
    if(hostSkills[TEAMDB_GOALIE_OFFSET+team]>7u)hostSkills[TEAMDB_GOALIE_OFFSET+team]=7u;
    for(u8 p=0;p<16u;p++)hostSkills[TEAMDB_ORDER_OFFSET+(u16)team*16u+p]=(u8)(rec[SWOS_TEAMFILE_PLAYER_ORDER_OFS+p]&15u);
    return 1u;
}
u8 TeamDb_LoadSelected(u16 homeIndex,u16 awayIndex){if(!packReady||homeIndex>=teamCount||awayIndex>=teamCount||homeIndex==awayIndex)return 0u;if(!hostReadRecord(0u,homeIndex)||!hostReadRecord(1u,awayIndex))return 0u;matchReady=1;return 1u;}
void TeamDb_EndPreMatch(void){if(packFile){fclose(packFile);packFile=0;}packReady=0;teamCount=0;}
void TeamDb_PrepareLogicCache(void){}
void TeamDb_PrepareTacticCache(u8 id0,u8 q0,u8 id1,u8 q1){
    if(!matchReady)return;
    if(id0>=SWOS_TACTIC_COUNT)id0=0u;
    if(id1>=SWOS_TACTIC_COUNT)id1=0u;
    memcpy(hostTacticCache,&hostTactics[(u16)id0*SWOS_TACTIC_BYTES+(u16)(q0%35u)*10u],10u);
    memcpy(hostTacticCache+10,&hostTactics[(u16)id1*SWOS_TACTIC_BYTES+(u16)(q1%35u)*10u],10u);
}
void TeamDb_HostReset(void){TeamDb_EndPreMatch();matchReady=0;pitchReady=0;}
u8 TeamDb_PitchReady(void){return pitchReady;}
u8 TeamDb_DrawPitchWindow(u16 cameraX,u16 cameraY){(void)cameraX;(void)cameraY;return pitchReady;}
u8 TeamDb_DrawPitchRows(u16 cameraX,u16 cameraY,u8 firstRow,u8 rowCount){(void)cameraX;(void)cameraY;(void)firstRow;(void)rowCount;return pitchReady;}
u8 TeamDb_ReadPlayerSpriteFrame(u8 frame,u8 *dst){(void)frame;(void)dst;return 0u;}
u8 TeamDb_ReadGoalkeeperSpriteFrame(u8 frame,u8 *dst){(void)frame;(void)dst;return 0u;}
#endif

u8 TeamDb_TacticByte(u8 id,u8 role,u8 q){
    if(id>=SWOS_TACTIC_COUNT)id=SWOS_TACTIC_442;
    if(role==0u||role>SWOS_TACTIC_FIELD_PLAYERS)role=1u;
    q=(u8)(q%SWOS_TACTIC_BALL_QUADRANTS);
    if(matchReady){
#ifdef UZESWOS_HOST
        return hostTactics[(u16)id*SWOS_TACTIC_BYTES+(u16)q*10u+(role-1u)];
#else
        u8 v;
        SpiRamReadInto(TEAMDB_TACTIC_BANK,(u16)(TEAMDB_TACTIC_ADDR+(u16)id*SWOS_TACTIC_BYTES+(u16)q*10u+(role-1u)),&v,1u);
        return v;
#endif
    }
#ifdef UZESWOS_HOST
    return swosTacticData[(u16)id*SWOS_TACTIC_BYTES+(u16)(role-1u)*SWOS_TACTIC_BALL_QUADRANTS+q];
#else
    /* Database-missing target fallback uses the procedural base formation.
     * Normal packaged play never reaches this byte path. */
    return 0u;
#endif
}

u8 TeamDb_TacticCached(u8 team,u8 role){
    if(role==0u||role>10u)role=1u;
#ifdef UZESWOS_HOST
    return hostTacticCache[(team?10u:0u)+(role-1u)];
#else
    if(matchReady)return displayBuffer[TEAMDB_TACTIC_CACHE_OFFSET+(team?10u:0u)+(role-1u)];
    return 0u;
#endif
}

u8 TeamDb_MatchReady(void){return matchReady;}
u8 TeamDb_Tactic(u8 team){if(matchReady)return selectedTactic[team&1u];return RD_DEMO(&swosDemoTeamTactic[team&1u]);}
u8 TeamDb_PlayerSkillByte(u8 team,u8 local,u8 byteNo){
    if(matchReady){
#ifdef UZESWOS_HOST
        return hostSkills[(u16)(team&1u)*64u+(u16)(local&15u)*4u+(byteNo&3u)];
#else
        return displayBuffer[(u16)(team&1u)*64u+(u16)(local&15u)*4u+(byteNo&3u)];
#endif
    }
    return RD_DEMO(&swosDemoPlayerSkills[(u8)((team&1u)*16u+(local&15u))][byteNo&3u]);
}
u8 TeamDb_GoalieSkill(u8 team){
    if(matchReady){
#ifdef UZESWOS_HOST
        return hostSkills[TEAMDB_GOALIE_OFFSET+(team&1u)];
#else
        return displayBuffer[TEAMDB_GOALIE_OFFSET+(team&1u)];
#endif
    }
    return RD_DEMO(&swosDemoGoalieSkill[team&1u]);
}

u8 TeamDb_InitialRosterLocal(u8 team,u8 orderPos){
    u8 v=(u8)(orderPos&15u);
    if(!matchReady)return v;
#ifdef UZESWOS_HOST
    return (u8)(hostSkills[TEAMDB_ORDER_OFFSET+(u16)(team&1u)*16u+(orderPos&15u)]&15u);
#else
    {u16 raw=(team&1u)?TEAMDB_RAW_AWAY_ADDR:TEAMDB_RAW_HOME_ADDR;
     SpiRamReadInto(TEAMDB_RAW_BANK,(u16)(raw+SWOS_TEAMFILE_PLAYER_ORDER_OFS+(orderPos&15u)),&v,1u);}
    return (u8)(v&15u);
#endif
}
u8 TeamDb_RosterOrder(u8 team,u8 orderPos){
    if(!matchReady)return (u8)(orderPos&15u);
#ifdef UZESWOS_HOST
    return (u8)(hostSkills[TEAMDB_ORDER_OFFSET+(u16)(team&1u)*16u+(orderPos&15u)]&15u);
#else
    return (u8)(displayBuffer[TEAMDB_ORDER_OFFSET+(u16)(team&1u)*16u+(orderPos&15u)]&15u);
#endif
}
