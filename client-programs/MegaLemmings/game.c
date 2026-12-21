#include <string.h>
#include "game.h"
#include "world.h"
#include "input.h"
#include "framebuffer.h"
#include "levels.h"
#include "font.h"
#include "hud.h"
#include "progress.h"
#include "audio.h"
#include "link.h"

#ifndef MEGALEMMINGS_HOST
#include "Video.h"
#include <spiram.h>
#include <avr/pgmspace.h>
#else
#ifndef PROGMEM
#define PROGMEM
#endif
#define pgm_read_byte(p) (*(const u8 *)(p))
#define PSTR(s) (s)
#endif

/* Pass 45 reserves only the palette indices that foreground drawing needs.
 * Slots 2,3,4,5,9,13,14 are level-adaptive and are never emitted by runtime
 * sprites/effects. The aliases below deliberately collapse those old semantic
 * names onto stable fixed entries; source artwork is free to use the adaptive
 * indices in the resident 4bpp world. */
enum {
    C_BLACK=0,C_DARKBLUE=1,C_GRAY=6,C_WHITE=7,C_RED=8,
    C_YELLOW=10,C_LIGHTGREEN=11,C_LIGHTBLUE=12,C_BEIGE=15,
    C_PURPLE=C_RED,C_GREEN=C_LIGHTGREEN,C_BROWN=C_BEIGE,
    C_DARKGRAY=C_GRAY,C_ORANGE=C_YELLOW,C_BLUE=C_LIGHTBLUE,C_PINK=C_RED
};


/* Destructive/additive masks are intentionally tiny. All world mutation goes
 * through the generic SPI batching layer so physics never performs one SPI
 * command per changed pixel. */
static const u8 PROGMEM diggerMask[1]={0xFF};
static const u8 PROGMEM diggerEdgeMask[1]={0x80}; /* 8+1 = Lix 18-hires / 2 */
/* Exact 1/2-scale occupancy of Lix's 16x18 basher deletion mask. */
static const u8 PROGMEM basherMaskTop[8]={
    0xFE,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF
};
static const u8 PROGMEM basherMaskBottom[1]={0xFE};

/* Exact 2x2 downsample of Lix's 18x26 miner mask -> 9x13 resident pixels.
 * World_EraseMask batches at most 8x8, so each direction is stored as an
 * 8-column body plus a one-column edge, split into 8+5 rows. */
static const u8 PROGMEM minerRTop[8]={0xF8,0xFE,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF};
static const u8 PROGMEM minerRBottom[5]={0xFF,0xFF,0xFF,0x7F,0x1E};
static const u8 PROGMEM minerREdgeTop[8]={0x00,0x00,0x00,0x80,0x80,0x80,0x80,0x80};
static const u8 PROGMEM minerREdgeBottom[5]={0x80,0x80,0x80,0x00,0x00};
static const u8 PROGMEM minerLTop[8]={0x0F,0x3F,0x7F,0xFF,0xFF,0xFF,0xFF,0xFF};
static const u8 PROGMEM minerLBottom[5]={0xFF,0xFF,0xFF,0x7F,0x3C};
static const u8 PROGMEM minerLEdgeTop[8]={0x80,0x80,0x80,0x80,0x80,0x80,0x80,0x80};
static const u8 PROGMEM minerLEdgeBottom[5]={0x80,0x80,0x80,0x00,0x00};
static const u8 PROGMEM builderMask[1]={0xFC};       /* 6 px = Lix 12x2 / 2 */
static const u8 PROGMEM platformLongMask[1]={0xF0};  /* 4 px = Lix long brick / 2 */
static const u8 PROGMEM platformShortMask[1]={0xE0}; /* 3 px = Lix short brick / 2 */
static const u8 PROGMEM cubeMask[8]={0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF};

/* Pass 21 moves persistent 10-byte LemState records to unused SPI RAM. The
 * old 240-byte AVR pool becomes 60 compact four-byte render records, so the
 * maximum crowd grows from 24 to 60 with no increase in this static pool. */
typedef struct __attribute__((packed)) LemRender {
    u8 xLo;
    u8 yLo;
    u8 coord;
    u8 pose;
} LemRender;
typedef char UzelemLemRenderSizeCheck[(sizeof(LemRender)==4u)?1:-1];
typedef char UzelemLemSpiFitsBank[((u32)UL_LEM_STATE_ADDR+
    (u32)sizeof(LemState)*UL_MAX_LEMS<=65536UL)?1:-1];

/* 32 compact render bits cover the complete unscaled Lix source range:
 * x 11, y 10, state 4, direction 1, frame 2, plus four visual/action bits.
 * state==LEM_UNUSED is the active marker, so no separate active bit is needed. */
#define LEM_RENDER_X_HI_MASK     0x07u
#define LEM_RENDER_Y_HI_MASK     0x18u
#define LEM_RENDER_BOMBER        0x20u
#define LEM_RENDER_WALK_HOLD     0x40u
#define LEM_RENDER_FLOATER_OPEN  0x80u
#define LEM_RENDER_STATE_MASK    0x0fu
#define LEM_RENDER_DIR_RIGHT     0x10u
#define LEM_RENDER_FRAME_MASK    0x60u
#define LEM_RENDER_RUNNER        0x80u
#define LEM_TIMER_RUNNER         0x80u
#define LEM_TIMER_FUSE_MASK      0x7fu

typedef struct SelectorWork {
    u8 preview[LEVEL_PREVIEW_BYTES];
    char title[40];
    char author[16];
} SelectorWork;
typedef union GameWork {
    LemRender render[UL_MAX_LEMS];
    SelectorWork selector;
} GameWork;
static GameWork gameWork;
typedef char GameWorkByteCountFits[(sizeof(GameWork)<=255u)?1:-1];
#define renderLems (gameWork.render)
#define levelPreview (gameWork.selector.preview)
#define levelTitle (gameWork.selector.title)
#define levelAuthor (gameWork.selector.author)
typedef char SelectorProgressScratchFits[(sizeof(SelectorWork)>=MEGALEMMINGS_PROGRESS_BYTES)?1:-1];

/* Pass 35 physics scratch occupies the 57-byte HUD page that is not being
 * scanned. The existing 10-byte current LemState is followed by a four-entry
 * direct-mapped solid-tile cache and a 5-byte 16-pixel blocker occupancy map.
 * 10 + 40 + 5 = 55 bytes, so this adds no persistent AVR SRAM. */
#define PHYS_SCRATCH_STATE_OFF      0u
#define PHYS_SCRATCH_SOLID_OFF      ((u8)sizeof(LemState))
#define PHYS_BLOCKER_ZONE_SHIFT     4u
#define PHYS_BLOCKER_ZONES          ((UL_WORLD_WIDTH+15u)/16u)
#define PHYS_BLOCKER_BYTES          ((PHYS_BLOCKER_ZONES+7u)/8u)
#define PHYS_SCRATCH_BLOCKER_OFF    (PHYS_SCRATCH_SOLID_OFF+(u8)sizeof(WorldSolidCache))
typedef char UzelemPhysicsScratchFits[(PHYS_SCRATCH_BLOCKER_OFF+PHYS_BLOCKER_BYTES<=HUD_PAGE_BYTES)?1:-1];
typedef char EditScratchSharesOnlyInvalidatedCache[(WORLD_EDIT_SCRATCH_OFF==PHYS_SCRATCH_SOLID_OFF &&
    WORLD_EDIT_SCRATCH_BYTES<=sizeof(WorldSolidCache))?1:-1];

#ifdef MEGALEMMINGS_HOST
static LemState hostLemStore[UL_MAX_LEMS];
static u32 hostBlockerFullScans;
static u32 hostDrawStateBuilds;
/* Host-only candidate replay injection. This deliberately lives outside the
 * AVR build so bulk proof discovery can exercise the exact runtime physics
 * ordering without consuming target SRAM or flash. */
static const GameHostReplayEvent *hostReplayEvents;
static u16 hostReplayEventCount;
static u16 hostReplayEventIndex;
static u16 hostReplayPhysicsTick;
static u8 hostReplayFailed;
#endif
static u16 cameraX;
static u16 cameraY;
/* The selector does not use cameraX. Borrow it for the completed-level count;
 * Game_Reset overwrites it with the gameplay camera before simulation starts. */
#define selectorCompleted cameraX
/* Pass 48: hazard cache rebuilds are deferred while the viewport is moving.
 * Four bytes buy smooth scrolling: moving fields use the baked static hazard,
 * then the first stable non-physics field rebuilds animation for that camera. */
static u16 hazardLastCameraX=0xffffu;
static u16 hazardLastCameraY=0xffffu;
static u8 spawned;
static u8 saved;
static u8 dead;
static u8 releaseClock;
static u8 releaseTicksActive;
static u8 releaseRate;
static u8 physicsPhase;
static u8 rateNoticeFields;
/* Pass 58/59/70: rateNoticeFields is the WATCH event index. This 16-bit
 * physics clock now runs in normal play too, so resident Muncher cooldowns do
 * not need another AVR state variable. */
static u16 replayTick;
static u8 skillNoticeFields;
static s8 selected;
static u16 levelIndex;
static LevelMeta levelMeta;
static u16 titleScrollClock;
/* Outside the selector, titleScrollClock doubles as the level timer without
 * adding AVR SRAM. Bit 15 marks a timed level; bits 0..14 hold seconds.
 * physicsPhase uses only its low two bits for the 60->15 Hz divider, so bits
 * 2..5 hold the timer's 0..14 simulation-tick subcounter. */
#define GAME_TIMER_ACTIVE       0x8000u
#define GAME_TIMER_SECONDS_MASK 0x7fffu
#define PHYS_PHASE_MASK         0x03u
#define TIMER_SUB_SHIFT         2u
#define TIMER_SUB_MASK          0x3cu
/* Bits 6..7 remain spare.  Pass 57 moves skill timing back to per-lemming
 * Lix action phases; no global destructive cadence state is needed. */
static u8 levelTimed(void){ return (u8)((titleScrollClock&GAME_TIMER_ACTIVE)!=0u); }
static u16 levelTimeRemaining(void){ return (u16)(titleScrollClock&GAME_TIMER_SECONDS_MASK); }
static u8 selectorHasSolution(void){ return (u8)((titleScrollClock&GAME_TIMER_ACTIVE)!=0u); }
static u8 visualClock;
/* Display-only age; saturates at the same eight-field bound as the other
 * games' local previews. No input or world state is predicted. */
static u8 previewAge;
static u8 linkSaved[2];
/* Link mode simulates both teams on both consoles. Skill inventories are
 * gameplay state and therefore duplicated deterministically on each machine.
 * Team identity itself is free: slots 0..29 are P1, 30..59 are P2. */
static u8 linkSkillsP2[SKILL_COUNT];

typedef struct __attribute__((packed)) GameBits {
    u8 paused:1;
    u8 speedMode:1;
    u8 worldLoadPending:1;
    u8 previewReady:1;
    u8 levelComplete:1;
    u8 gameMode:3;
    u8 menuChoice:3;
    u8 currentSkill:4;
    u8 selectorLoadPending:1;
} GameBits;
static GameBits gameBits;
#define paused           gameBits.paused
#define speedMode        gameBits.speedMode
#define worldLoadPending gameBits.worldLoadPending
#define previewReady     gameBits.previewReady
#define levelComplete    gameBits.levelComplete
#define gameMode         gameBits.gameMode
#define menuChoice       gameBits.menuChoice
#define currentSkill     gameBits.currentSkill
#define selectorLoadPending gameBits.selectorLoadPending

/* Loading errors reuse selected while no lemming can be selected. -1 is the
 * normal loading sentinel; -2.. encode the public GAME_LOAD_ERROR_* values. */
static u8 loadingError(void){ return selected<-1?(u8)(-selected-1):GAME_LOAD_ERROR_NONE; }
static void setLoadError(u8 reason){
    if(reason==GAME_LOAD_ERROR_NONE) return;
    worldLoadPending=0u; selectorLoadPending=0u;
    selected=(s8)(-(s8)reason-1);
    gameMode=GAME_LOADING;
    if(Link_Active()) Link_Stop();
    Audio_SetScene(AUDIO_SCENE_MENU,0u);
    Audio_Play(AUDIO_SFX_FAIL);
}

#define MENU_CHOICE_REPLAY 7u
#define REPLAY_OP_ASSIGN_BASE       0x00u
#define REPLAY_OP_ASSIGN_LEFT_BASE  0x10u
#define REPLAY_OP_ASSIGN_RIGHT_BASE 0x20u
#define REPLAY_OP_SPAWNINT          0x30u
#define REPLAY_OP_NUKE              0x31u
#define REPLAY_OP_END               0xffu
static u8 replayRequested(void){ return (u8)(!Link_Active() && menuChoice==MENU_CHOICE_REPLAY); }
static u8 replayActive(void){ return (u8)(gameMode==GAME_PLAY && replayRequested()); }

static s16 clamp16(s16 v,s16 lo,s16 hi){
    if(v<lo) return lo;
    if(v>hi) return hi;
    return v;
}

static s16 abs16(s16 v){ return v<0?(s16)-v:v; }
static u8 torusX(void){ return Level_TorusX(&levelMeta); }
static u8 torusY(void){ return Level_TorusY(&levelMeta); }
static s16 wrapCoord(s16 v,u16 span,u8 wrap){
    if(!wrap) return v;
    while(v<0) v=(s16)(v+(s16)span);
    while(v>=(s16)span) v=(s16)(v-(s16)span);
    return v;
}
static s16 worldDelta(s16 a,s16 b,u16 span,u8 wrap){
    s16 d=(s16)(a-b);
    if(wrap){
        s16 half=(s16)(span/2u);
        if(d>half) d=(s16)(d-(s16)span);
        else if(d<(s16)-half) d=(s16)(d+(s16)span);
    }
    return d;
}
static s16 screenOffset(u16 coord,u16 camera,u16 span,u8 wrap){
    s16 d=(s16)((s16)coord-(s16)camera);
    if(wrap && d<0) d=(s16)(d+(s16)span);
    return d;
}
static void normalizeLemPosition(LemState *l){
    l->x=wrapCoord(l->x,levelMeta.width,torusX());
    l->y=wrapCoord(l->y,levelMeta.height,torusY());
}
static u8 lemActive(const LemState *l){ return l->state!=LEM_UNUSED; }

static void lemRead(u8 idx,LemState *l){
#ifdef MEGALEMMINGS_HOST
    *l=hostLemStore[idx];
#else
    SpiRamReadInto(UL_LEM_STATE_BANK,
                   (u16)(UL_LEM_STATE_ADDR+(u16)idx*sizeof(LemState)),
                   (u8 *)l,sizeof(*l));
#endif
}

static void lemWrite(u8 idx,const LemState *l){
#ifdef MEGALEMMINGS_HOST
    hostLemStore[idx]=*l;
#else
    SpiRamWriteFrom(UL_LEM_STATE_BANK,
                    (u16)(UL_LEM_STATE_ADDR+(u16)idx*sizeof(LemState)),
                    (void *)l,sizeof(*l));
#endif
}

static u8 renderState(u8 idx){ return (u8)(renderLems[idx].pose&LEM_RENDER_STATE_MASK); }
static u8 renderActive(u8 idx){ return renderState(idx)!=LEM_UNUSED; }
static s8 renderDir(u8 idx){ return (renderLems[idx].pose&LEM_RENDER_DIR_RIGHT)?1:-1; }
static u8 renderFrame(u8 idx){ return (u8)((renderLems[idx].pose&LEM_RENDER_FRAME_MASK)>>5); }
static u16 renderX(u8 idx){
    const LemRender *r=&renderLems[idx];
    return (u16)r->xLo|((u16)(r->coord&LEM_RENDER_X_HI_MASK)<<8);
}
static u16 renderY(u8 idx){
    const LemRender *r=&renderLems[idx];
    return (u16)r->yLo|((u16)((r->coord&LEM_RENDER_Y_HI_MASK)>>3)<<8);
}

/* Solo slots above the level population can never become active. Link play
 * reserves the fixed 30+30 split, so only link mode needs all 60 slots. */
static u8 activeSlotLimit(void){
    return Link_Active()?UL_MAX_LEMS:levelMeta.initial;
}

static void updateRender(u8 idx,const LemState *l){
    LemRender *r=&renderLems[idx];
    u16 x,y;
    u8 coord=0,pose;
    if(!lemActive(l)){
        r->xLo=r->yLo=r->coord=r->pose=0;
        return;
    }
    x=(u16)l->x; y=(u16)l->y;
    r->xLo=(u8)x;
    r->yLo=(u8)y;
    coord=(u8)((x>>8)&7u);
    coord|=(u8)(((y>>8)&3u)<<3);
    if(l->flags&LEM_FLAG_BOMBER) coord|=LEM_RENDER_BOMBER;
    if(l->state==LEM_WALKER && (l->flags&LEM_FLAG_SHRUGGER2)) coord|=LEM_RENDER_WALK_HOLD;
    if((l->flags&LEM_FLAG_FLOATER) && l->fallen>=UL_FLOATER_OPEN_FALL)
        coord|=LEM_RENDER_FLOATER_OPEN;
    pose=(u8)((l->state&15u)|(l->dir>0?LEM_RENDER_DIR_RIGHT:0u)|
              ((l->frame&3u)<<5));
    if(l->timer&LEM_TIMER_RUNNER) pose|=LEM_RENDER_RUNNER;
    r->coord=coord;
    r->pose=pose;
}

static u8 menuChoiceFromCursor(s8 y){
    if(y<30) return 0;
    if(y<35) return 1;
    if(y<40) return 2;
    if(y<45) return 3;
    if(y<50) return 4;
    if(y<55) return 5;
    return 6;
}

#define TITLE_CHOICE_SOLO      0u
#define TITLE_CHOICE_UZENET    1u
#define TITLE_CHOICE_LINK      2u
#define TITLE_CHOICE_CONTROLS  3u
#define TITLE_CHOICE_COUNT     4u

static u8 titleChoiceFromCursor(s8 y){
    u8 choice;
    if(y<27 || y>=51) return 0xffu;
    choice=(u8)((y-27)/6);
    return choice<TITLE_CHOICE_COUNT?choice:0xffu;
}

static void titleStepChoice(s8 delta){
    s8 next;
    if(!Levels_Ready()){
        menuChoice=TITLE_CHOICE_CONTROLS;
        return;
    }
    next=(s8)menuChoice+delta;
    if(next<0) next=(s8)(TITLE_CHOICE_COUNT-1u);
    else if(next>=(s8)TITLE_CHOICE_COUNT) next=0;
    menuChoice=(u8)next;
}

#ifdef MEGALEMMINGS_HOST
static u8 probeSolidAtLocal(WorldSolidProbe *p,s16 x,s16 y){
    x=wrapCoord(x,levelMeta.width,torusX());
    y=wrapCoord(y,levelMeta.height,torusY());
    if(x<0 || y<0 || x>=(s16)levelMeta.width || y>=(s16)levelMeta.height) return 0;
    return World_ProbeSolid(p,(u16)x,y);
}
#else
extern u8 World_ProbeSolidWrapped(WorldSolidProbe *p,s16 x,s16 y);
#define probeSolidAtLocal World_ProbeSolidWrapped
#endif
static WorldSolidCache *physicsSolidCache(void){
    return (WorldSolidCache *)(HUD_BackScratch()+PHYS_SCRATCH_SOLID_OFF);
}
static u8 *physicsBlockerMap(void){
    return HUD_BackScratch()+PHYS_SCRATCH_BLOCKER_OFF;
}
#ifdef MEGALEMMINGS_HOST
static u8 physicsSolidAt(s16 x,s16 y){
    x=wrapCoord(x,levelMeta.width,torusX());
    y=wrapCoord(y,levelMeta.height,torusY());
    if(x<0 || y<0 || x>=(s16)levelMeta.width || y>=(s16)levelMeta.height) return 0;
    return World_CacheSolid(physicsSolidCache(),(u16)x,y);
}
#else
extern u8 World_PhysicsSolidAt(s16 x,s16 y);
#define physicsSolidAt World_PhysicsSolidAt
typedef char AssemblyPhysicsCacheLayout[(PHYS_SCRATCH_SOLID_OFF==10u && HUD_PAGE_BYTES==57u && HUD_PAGES==2u)?1:-1];
#endif
static void physicsSolidInvalidate(void){ World_SolidCacheInit(physicsSolidCache()); }

static u16 cameraXMax(void){
    if(torusX()) return levelMeta.width? (u16)(levelMeta.width-1u):0u;
    return levelMeta.width>UL_SCREEN_WIDTH?(u16)(levelMeta.width-UL_SCREEN_WIDTH):0;
}
static u16 cameraYMax(void){
    if(torusY()) return levelMeta.height? (u16)(levelMeta.height-1u):0u;
    return levelMeta.height>UL_SCREEN_HEIGHT?(u16)(levelMeta.height-UL_SCREEN_HEIGHT):0;
}

static void clampCamera(void){
    u16 mx=cameraXMax(),my=cameraYMax();
    if(torusX()){ while(cameraX>=levelMeta.width) cameraX=(u16)(cameraX-levelMeta.width); }
    else if(cameraX>mx) cameraX=mx;
    cameraX&=(u16)~1u;
    if(torusX() && cameraX>=levelMeta.width) cameraX=0;
    if(torusY()){ while(cameraY>=levelMeta.height) cameraY=(u16)(cameraY-levelMeta.height); }
    else if(cameraY>my) cameraY=my;
}

static void setCameraSigned(s16 x,s16 y){
    if(torusX()) x=wrapCoord(x,levelMeta.width,1); else x=clamp16(x,0,(s16)cameraXMax());
    if(torusY()) y=wrapCoord(y,levelMeta.height,1); else y=clamp16(y,0,(s16)cameraYMax());
    cameraX=(u16)x; cameraY=(u16)y; clampCamera();
}

static u8 *skillPool(u8 player){
    return Link_Active() && (player&1u)?linkSkillsP2:levelMeta.skills;
}

static const u8 *localSkillPool(void){
    return skillPool(Link_Active()?Link_Player():0u);
}

static u8 firstAvailableSkill(void){
    const u8 *skills=localSkillPool();
    u8 i;
    for(i=0;i<SKILL_COUNT;i++) if(skills[i]) return i;
    return SKILL_BASHER;
}

static u8 hudSkillWindow(void){
    /* Eight physical HUD slots, fourteen logical skills. Keep the selected
     * skill visible and slide one slot at a time into the extended bank. */
    if(currentSkill<8u) return 0u;
    return (u8)(currentSkill-7u);
}

static u8 releaseRateMax(void){
    u8 base=levelMeta.releaseTicks;
    if(base<=1u) return 1u;
    return base<9u?base:9u;
}

static void applyReleaseRate(u8 rate){
    u8 max=releaseRateMax();
    u8 base=levelMeta.releaseTicks;
    u16 num;
    if(rate<1u) rate=1u;
    if(rate>max) rate=max;
    releaseRate=rate;
    if(max<=1u || base<=1u) releaseTicksActive=1u;
    else{
        /* RATE 1 is the level-authored spawn interval; the highest setting
         * reaches one physics tick between releases. Intermediate settings
         * are evenly distributed without any division in the physics loop. */
        num=(u16)(base-1u)*(u16)(max-rate);
        releaseTicksActive=(u8)(1u+(num+(u16)(max-2u))/(u16)(max-1u));
    }
    { u8 maxClock=(u8)(releaseTicksActive-1u);
      if(releaseClock>maxClock) releaseClock=maxClock;
    }
}

static void nudgeReleaseRate(s8 delta){
    s16 next=(s16)releaseRate+delta;
    u8 max=releaseRateMax();
    if(next<1) next=1;
    if(next>max) next=max;
    if((u8)next!=releaseRate){
        applyReleaseRate((u8)next);
        rateNoticeFields=60u;
        Audio_Play(AUDIO_SFX_UI_MOVE);
    }
}

static u16 availableLevels(void){
    u16 n=Levels_SingleCount();
    return n?n:1u;
}

static u8 refreshLevelMeta(u16 index,u8 buildPreview);
static void selectorMove(s8 delta);

static u8 selectorLoadProgressSnapshot(void){
    u8 *bits=(u8 *)&gameWork.selector;
    u16 done=0u;
    if(!Progress_LoadCompletionBits(bits,(u8)sizeof(SelectorWork)) ||
       !Levels_CacheCompletionBits(bits,&done)) return 0u;
    selectorCompleted=done;
    return 1u;
}

static void selectorFindIncomplete(s8 direction){
    u16 count=availableLevels(),i,index=levelIndex;
    /* The completion bitmap lives beside the optional selector directory
     * cache. In direct-I/O fallback mode there is no cheap global bitmap, so
     * make << / >> behave as a normal one-level move instead of pretending
     * every uncached entry is incomplete. */
    if(!Levels_SelectorCacheReady()){ selectorMove(direction); return; }
    for(i=0u;i<count;i++){
        if(direction<0) index=index?(u16)(index-1u):(u16)(count-1u);
        else index=(u16)((index+1u)%count);
        if(!Levels_CachedComplete(index)){
            levelIndex=index;
            (void)refreshLevelMeta(levelIndex,1u);
            Audio_Play(AUDIO_SFX_UI_MOVE);
            return;
        }
    }
    Audio_Play(AUDIO_SFX_FAIL);
}

static void restoreProfileLevel(void){
    u16 savedLevel=0u;
    u8 savedAudio=AUDIO_MODE_BOTH;
    (void)Progress_LoadProfile(&savedLevel,&savedAudio);
    levelIndex=savedLevel<availableLevels()?savedLevel:0u;
    Audio_SetMode(savedAudio);
}

static void selectorMove(s8 delta){
    u16 count=availableLevels();
    if(delta<0){
        u16 back=(u16)(-delta);
        levelIndex=(levelIndex>=back)?(u16)(levelIndex-back):
            (u16)(count-((back-levelIndex)%count));
        if(levelIndex==count) levelIndex=0u;
    }else if(delta>0){
        levelIndex=(u16)((levelIndex+(u8)delta)%count);
    }else return;
    refreshLevelMeta(levelIndex,1u);
    Audio_Play(AUDIO_SFX_UI_MOVE);
}

static u8 refreshLevelMeta(u16 index,u8 buildPreview){
    u8 ok;
#ifndef MEGALEMMINGS_HOST
    u8 reserveKind=0u; /* 1=short field reservation, 2=long settled reservation */
#endif
    /* Before Pass 42 selector changes sought around the SD dependency, so menu
     * music had to be stopped and scanout reserved for every click. Once the
     * directory is SPI-resident, selector metadata/text/preview reads are cheap
     * SPI-only transactions and menu music can keep running. Metadata-only
     * calls made while requesting gameplay still stop music before the large
     * level load exactly as before. */
    if(!buildPreview || !Levels_SelectorCacheReady()) Audio_StopMusic();
#ifndef MEGALEMMINGS_HOST
    /* Cached selector reads total only 186 bytes (meta/text/preview) and happen
     * in the normal per-field foreground slot, so use the immediate no-wait SPI
     * reservation. Uncached SD seeks retain the conservative two-VSYNC settled
     * reservation. Long callers such as the bulk cache build already own it. */
    if(!displaySpiReserved){
        if(buildPreview && Levels_SelectorCacheReady()){
            displayFrameStartSpiBegin(); reserveKind=1u;
        }else{
            displayReserveSpi(); reserveKind=2u;
        }
    }
#endif
    ok=Levels_GetMeta(index,&levelMeta);
    previewReady=0;
    if(ok && buildPreview){
        ok=Levels_GetText(index,levelTitle,levelAuthor);
        if(ok) previewReady=Levels_BuildPreview(index,&levelMeta,levelPreview);
    }else if(ok){
        u16 seconds=0;
        ok=Levels_GetTimeLimit(index,&seconds);
        if(seconds>GAME_TIMER_SECONDS_MASK) seconds=GAME_TIMER_SECONDS_MASK;
        titleScrollClock=seconds?(u16)(GAME_TIMER_ACTIVE|seconds):0u;
    }
#ifndef MEGALEMMINGS_HOST
    if(reserveKind==1u) displayFrameStartSpiEnd();
    else if(reserveKind==2u) displayReleaseSpi();
#endif
    /* EEPROM progress does not use the shared SPI bus. */
    if(ok){
        levelComplete=(buildPreview && Levels_SelectorCacheReady())?
            Levels_CachedComplete(index):Progress_IsComplete(levelMeta.sourceIndex);
        if(buildPreview) titleScrollClock=Levels_HasSolution(index)?GAME_TIMER_ACTIVE:0u;
    }
    return ok;
}

static void enterLevelSelect(u8 firstLevel){
    if(firstLevel) levelIndex=0u;
    selected=-1;
    worldLoadPending=0u;
    if(Levels_SelectorCacheReady()){
        selectorLoadPending=0u;
        (void)selectorLoadProgressSnapshot();
        if(refreshLevelMeta(levelIndex,1u)){
            gameMode=GAME_LEVEL_SELECT;
            Audio_SetScene(AUDIO_SCENE_MENU,0);
            return;
        }
    }
    /* Show one clean loading frame before the foreground starts the one-time
     * 121,002-byte SD -> SPI selector-directory copy. */
    selectorLoadPending=1u;
    previewReady=0u;
    gameMode=GAME_LOADING;
}

void Game_Reset(void){
    s16 cx,cy;
    memset(renderLems,0,sizeof(renderLems));
#ifdef MEGALEMMINGS_HOST
    memset(hostLemStore,0,sizeof(hostLemStore));
#endif
    spawned=saved=dead=0;
    linkSaved[0]=linkSaved[1]=0;
    if(Link_Active()){
        /* levelMeta.skills doubles as P1's live inventory; only P2 needs a
         * second copy. This saves 14 bytes of scarce AVR SRAM. */
        memcpy(linkSkillsP2,levelMeta.skills,SKILL_COUNT);
    }
    releaseClock=0;
    releaseRate=1u;
    releaseTicksActive=levelMeta.releaseTicks?levelMeta.releaseTicks:1u;
    physicsPhase=0;
    paused=0;
    speedMode=0;
    rateNoticeFields=0;
    replayTick=0;
    selected=-1;
    currentSkill=firstAvailableSkill();
    skillNoticeFields=0;
    visualClock=0;
    previewAge=8u;
    cx=(s16)levelMeta.hatches[0].x-(UL_SCREEN_WIDTH/2);
    cy=(s16)Level_HatchY(&levelMeta,0)-(UL_SCREEN_HEIGHT/2);
    setCameraSigned(cx,cy);
}

void Game_Init(void){
    Link_Stop();
    levelIndex=0;
    memset(&levelMeta,0,sizeof(levelMeta));
    restoreProfileLevel();
    if(Levels_Ready()) refreshLevelMeta(levelIndex,0);
    memset(renderLems,0,sizeof(renderLems));
#ifdef MEGALEMMINGS_HOST
    memset(hostLemStore,0,sizeof(hostLemStore));
#endif
    spawned=saved=dead=0; releaseClock=physicsPhase=paused=0;
    releaseTicksActive=1u; releaseRate=1u; speedMode=0; rateNoticeFields=0; replayTick=0;
    selected=-1; currentSkill=SKILL_BASHER;
    skillNoticeFields=0;
    worldLoadPending=0; selectorLoadPending=0;
    previewReady=0; menuChoice=0; levelComplete=0; visualClock=0;
    cameraX=cameraY=0;
    gameMode=GAME_TITLE;
    Audio_SetScene(AUDIO_SCENE_MENU,0);
}

static void requestLevel(u16 index){
    u16 count=Levels_Count();
    if(!count) return;
    if(index>=count) index=0;
    levelIndex=index;
    selected=-1;
    if(!refreshLevelMeta(levelIndex,0)){ setLoadError(GAME_LOAD_ERROR_META); return; }
    if(!Link_Active() && levelIndex<Levels_SingleCount())
        (void)Progress_SetLastLevel(levelIndex);
    Input_centerCursor();
    Game_Reset();
    menuChoice=0u;
    gameMode=GAME_LOADING;
    worldLoadPending=1;
}

static void requestSolution(u16 index){
    requestLevel(index);
    if(worldLoadPending) menuChoice=MENU_CHOICE_REPLAY;
}


static void __attribute__((noinline)) spawnLemTeam(u8 player){
    u8 i,first,last;
    if(!Link_Active()){
        if(spawned>=levelMeta.initial || spawned>=UL_MAX_LEMS) return;
        i=spawned; first=i; last=(u8)(i+1u);
    }else{
        first=(player&1u)?30u:0u;
        last=(u8)(first+30u);
    }
    if(spawned>=levelMeta.initial) return;
    for(i=first;i<last;i++) if(!renderActive(i)){
        LemState l; WorldHatch h;
        u8 hi;
        memset(&l,0,sizeof(l));
        if(Link_Active()) hi=(u8)((player&1u)%Level_HatchCount(&levelMeta));
        else hi=(u8)(spawned%Level_HatchCount(&levelMeta));
        if(!World_GetHatch(hi,&h)) return;
        l.x=(s16)h.x; l.y=(s16)h.y; l.dir=h.dir<0?-1:1;
        if(l.dir<0){
            l.x=(s16)(l.x-1);
            if(torusX()) l.x=wrapCoord(l.x,levelMeta.width,1u);
            else if(l.x<0) l.x=0;
        }
        l.state=LEM_FALLER;
        l.fallSpeed=UL_FALL_INITIAL;
        lemWrite(i,&l);
        updateRender(i,&l);
        spawned++;
        return;
    }
}

static void spawnLem(void){
    if(Link_Active()){
        spawnLemTeam(0);
        spawnLemTeam(1);
    }else spawnLemTeam(0);
}

static void killLem(LemState *l,u8 idx){
    if(!lemActive(l)) return;
    if(selected==(s8)idx) selected=-1;
    l->state=LEM_UNUSED;
    dead++;
}

static void saveLem(LemState *l,u8 idx,u8 exitIndex){
    if(!lemActive(l)) return;
    if(selected==(s8)idx) selected=-1;
    l->state=LEM_UNUSED;
    saved++;
    if(Link_Active() && exitIndex && exitIndex<=2u) linkSaved[exitIndex-1u]++;
    Audio_Play(AUDIO_SFX_SAVE);
}

/* Return one plus the exit index, reserving zero for no trigger. Link scoring
 * credits the exit owner rather than the lemming's original hatch/team. */
static u8 atExit(const LemState *l){
    if(l->x<0 || l->y<0) return 0;
    return World_ExitAt((u16)l->x,(u16)l->y);
}


static void blockerMapSet(u8 *map,u16 x){
    u8 zone;
    if(x>=levelMeta.width) return;
    zone=(u8)(x>>PHYS_BLOCKER_ZONE_SHIFT);
    if(zone<PHYS_BLOCKER_ZONES) map[zone>>3]|=(u8)(1u<<(zone&7u));
}
static u8 blockerMapAt(const u8 *map,s16 x){
    u8 zone;
    if(torusX()) x=wrapCoord(x,levelMeta.width,1u);
    if(x<0 || x>=(s16)levelMeta.width) return 0;
    zone=(u8)((u16)x>>PHYS_BLOCKER_ZONE_SHIFT);
    return (u8)(map[zone>>3]&(u8)(1u<<(zone&7u)));
}
static void buildBlockerMap(void){
    u8 i,*map=physicsBlockerMap();
    memset(map,0,PHYS_BLOCKER_BYTES);
    { u8 limit=activeSlotLimit();
      for(i=0;i<limit;i++)
        if(renderActive(i) && renderState(i)==LEM_BLOCKER) blockerMapSet(map,renderX(i));
    }
}
static u8 blockerTurnsWalker(const LemState *l,u8 self){
    const u8 *map=physicsBlockerMap();
    u8 i;
    s16 nx=l->x;
    /* Lix blocker force is |dx| < 14 hi-res px and -8 < dy < 16.  At the
     * resident half scale that is |dx| < 7 and -4 < dy < 8.  Probe the two
     * edge zones plus center before paying for the full render-pool scan.
     * Source blockers act on the current foot, before the Walker moves. */
    if(!blockerMapAt(map,(s16)(nx-7)) && !blockerMapAt(map,nx) &&
       !blockerMapAt(map,(s16)(nx+7))) return 0;
#ifdef MEGALEMMINGS_HOST
    hostBlockerFullScans++;
#endif
    { u8 limit=activeSlotLimit();
      for(i=0;i<limit;i++){
        s16 dx,dy;
        if(i==self || !renderActive(i) || renderState(i)!=LEM_BLOCKER) continue;
        dx=worldDelta((s16)renderX(i),nx,levelMeta.width,torusX());
        dy=worldDelta((s16)renderY(i),l->y,levelMeta.height,torusY());
        if(abs16(dx)<7 && dy>-4 && dy<8 &&
           ((dx>0 && l->dir>0) || (dx<0 && l->dir<0))) return 1;
      }
    }
    return 0;
}

static void startFalling(LemState *l){
    l->flags&=(u8)~LEM_FLAG_SHRUGGER2;
    l->state=LEM_FALLER;
    l->fallSpeed=UL_FALL_INITIAL; /* Lix source-pixel speed, 4..8. */
    /* Lix creates a fresh Faller job here.  Do not inherit the Walker's
     * animation phase: Faller landing/short-fall decisions depend on its own
     * frame, and carrying Walker frame 2/3 invented extra Lander pauses. */
    l->frame=0;
    l->work=0;                   /* bit 0 = half-res source-pixel carry */
    l->fallen=0;                 /* source-pixel fall distance */
}

static void startHazardDeath(LemState *l,u8 hazard);

static void fallMoveSourcePixels(LemState *l,u8 sourcePixels){
    u8 upper=(u8)(l->work&0xfeu);
    u8 sum=(u8)((l->work&1u)+sourcePixels);
    u8 move=(u8)(sum>>1);
    l->work=(u8)(upper|(sum&1u));
    if(move){
        l->y=(s16)(l->y+move);
        if(torusY()) l->y=wrapCoord(l->y,levelMeta.height,1u);
    }
    if((u16)l->fallen+sourcePixels<256u) l->fallen=(u8)(l->fallen+sourcePixels);
    else l->fallen=255u;
}

static void becomeLanderOrWalker(LemState *l,u8 idx){
    u8 shortFall;
    if(l->fallen>UL_SAFE_FALL && !(l->flags&LEM_FLAG_FLOATER)){
        killLem(l,idx); return;
    }
    shortFall=(u8)(((l->fallen<=9u) && l->frame<1u) || l->fallen==0u || l->frame<2u);
    if(shortFall){
        l->state=LEM_WALKER; l->fallSpeed=0; l->fallen=0; l->work=0;
        return;
    }
    /* No state ID is spent on Lander: Faller + speed 0 is otherwise impossible. */
    l->state=LEM_FALLER;
    l->fallSpeed=0u;
    l->work=(u8)((l->frame<3u)?1u:0u);
    l->fallen=0u;
    l->frame=0u;
}

static void tickLander(LemState *l){
    l->work++; /* 255 represents frame -1 after a Walker assignment. */
    if(l->work>=UL_LANDER_TICKS){
        l->state=LEM_WALKER; l->fallSpeed=0; l->work=0; l->fallen=0; l->frame=0;
    }else{
        l->frame++;
    }
}

static void __attribute__((noinline)) tickFaller(LemState *l,u8 idx){
    u8 i;
    u8 opening;

    if(l->fallSpeed==0u){ tickLander(l); return; }
    opening=(u8)((l->flags&LEM_FLAG_FLOATER) && l->fallen>=UL_FLOATER_OPEN_FALL);

    if(opening){
        static const u8 PROGMEM openSpeed[7]={6u,6u,2u,0u,0u,2u,4u};
        u8 phase=(u8)(l->work>>1);
        u8 parity=(u8)(l->work&1u);
        u8 speed;
        if(phase<7u) phase++;
        speed=pgm_read_byte(&openSpeed[phase?phase-1u:0u]);
        l->work=(u8)((phase<<1)|parity);
        for(i=0u;i<=speed;i++){
            u8 off=(u8)((parity+i+2u)>>1);
            if(physicsSolidAt(l->x,(s16)(l->y+off))){
                fallMoveSourcePixels(l,i);
                becomeLanderOrWalker(l,idx);
                return;
            }
        }
        fallMoveSourcePixels(l,speed);
        {
            u8 hz=World_HazardAt((u16)l->x,(u16)l->y);
            if(hz==WORLD_HAZARD_WATER || hz==WORLD_HAZARD_FIRE){ startHazardDeath(l,hz); return; }
        }
        if(!torusY() && l->y>=(s16)(levelMeta.height-1u)){ killLem(l,idx); return; }
        l->fallSpeed=UL_FLOATER_TERMINAL;
        l->frame++;
        return;
    }

    for(i=0u;i<=l->fallSpeed;i++){
        u8 off=(u8)(((l->work&1u)+i+2u)>>1);
        if(physicsSolidAt(l->x,(s16)(l->y+off))){
            fallMoveSourcePixels(l,i);
            becomeLanderOrWalker(l,idx);
            return;
        }
    }
    fallMoveSourcePixels(l,l->fallSpeed);
    {
        u8 hz=World_HazardAt((u16)l->x,(u16)l->y);
        if(hz==WORLD_HAZARD_WATER || hz==WORLD_HAZARD_FIRE){ startHazardDeath(l,hz); return; }
    }
    if(!torusY() && l->y>=(s16)(levelMeta.height-1u)){ killLem(l,idx); return; }
    if(l->fallSpeed<UL_FALL_TERMINAL) l->fallSpeed++;
    if((l->flags&LEM_FLAG_FLOATER) && l->fallen>=UL_FLOATER_OPEN_FALL)
        l->work&=1u;
    /* The packed frame has only two bits. Lix holds its late Faller frames
     * instead of cycling back to the initial short-fall frames. Saturate at
     * 3: landing only distinguishes 0, 1, 2, and >=3. Wrapping here skipped
     * Lander on long falls (first source replay divergence at phyu 69). */
    if(l->frame<3u) l->frame++;
}

/* Pass 66: LEM_FLINGER folds Lix's Jumper and Tumbler into one compact state.
 * fallen bit 7 tags a true Tumbler; bits 0..6 hold source-pixel ballistic
 * fall distance. This storage is otherwise free while state==LEM_FLINGER. */
static void startClimber(LemState *l);

#define FLINGER_TUMBLER_BIT 0x80u
#define FLINGER_FALL_MASK   0x7fu

static u8 flingerFallAdd(u8 packed,u8 sourcePixels){
    u8 tag=(u8)(packed&FLINGER_TUMBLER_BIT);
    u8 d=(u8)(packed&FLINGER_FALL_MASK);
    u16 sum=(u16)d+sourcePixels;
    if(sum>FLINGER_FALL_MASK) sum=FLINGER_FALL_MASK;
    return (u8)(tag|(u8)sum);
}

static void tickFlinger(LemState *l,u8 idx){
    u8 n,movedDown=0u,skipGravity=0u;
    s8 sourceVx=(s8)l->work,sourceVy=(s8)l->fallSpeed;
    u8 ax=(u8)(sourceVx<0?-sourceVx:sourceVx),ay=(u8)(sourceVy<0?-sourceVy:sourceVy);
    u8 xsum=(u8)(ax+(l->frame&1u)),ysum=(u8)(ay+((l->frame>>1)&1u));
    u8 xsteps=(u8)(xsum>>1),ysteps=(u8)(ysum>>1);
    s8 sx=(sourceVx<0)?-1:1,sy=(sourceVy<0)?-1:1;
    /* frame's two bits are half-pixel X/Y remainders while ballistic. Even
     * source speeds therefore reproduce Pass-70 motion exactly; odd gadget
     * speeds alternate floor/ceil resident steps without new LemState bytes. */
    l->frame=(u8)((xsum&1u)|((ysum&1u)<<1));

    if(sourceVy<0) l->fallen&=FLINGER_TUMBLER_BIT;

    for(n=0;n<xsteps;n++){
        s16 nx=(s16)(l->x+sx);
        u8 hit;
        if(!torusX() && (nx<1 || nx>=(s16)(levelMeta.width-1u))){ sourceVx=0; l->frame&=(u8)~1u; break; }
        nx=wrapCoord(nx,levelMeta.width,torusX());
        hit=(u8)(physicsSolidAt(nx,l->y) || physicsSolidAt(nx,(s16)(l->y-3)));
        if(hit){
            if(physicsSolidAt(nx,l->y)){
                if(!(l->fallen&FLINGER_TUMBLER_BIT) && (l->flags&LEM_FLAG_CLIMBER)){
                    startClimber(l);
                    return;
                }
                l->dir=(s8)-l->dir;
                sourceVx=(s8)-sourceVx;
            }else sourceVx=0;
            l->frame&=(u8)~1u;
            break;
        }
        l->x=nx;
    }
    for(n=0;n<ysteps;n++){
        if(sy<0){
            if(physicsSolidAt(l->x,(s16)(l->y-6))){
                u8 hav=(u8)(sourceVx<0?-sourceVx:sourceVx);
                u8 half=(u8)((hav+1u)>>1);
                sourceVx=(sourceVx<0)?(s8)-half:(s8)half;
                sourceVy=4; /* Lix head-bonk rebound: +4 source px/phyu. */
                if(!(l->fallen&FLINGER_TUMBLER_BIT)) skipGravity=1u;
                l->fallen=FLINGER_TUMBLER_BIT;
                l->frame=0u;
                break;
            }
            l->y--;
            if(torusY()) l->y=wrapCoord(l->y,levelMeta.height,1);
            else if(l->y<1){ l->y=1; sourceVy=0; l->frame&=(u8)~2u; break; }
        }else{
            if(physicsSolidAt(l->x,(s16)(l->y+1))){
                u8 landed=flingerFallAdd(l->fallen,(u8)(movedDown*2u));
                if(!torusY() && !(l->flags&LEM_FLAG_FLOATER) &&
                   (landed&FLINGER_FALL_MASK)>UL_SAFE_FALL){
                    killLem(l,idx);
                    return;
                }
                l->state=LEM_WALKER; l->work=0; l->fallSpeed=0; l->fallen=0; l->frame=0;
                return;
            }
            l->y++;
            movedDown++;
            if(torusY()) l->y=wrapCoord(l->y,levelMeta.height,1);
            else if(l->y>=(s16)(levelMeta.height-1u)){ killLem(l,idx); return; }
        }
        {
            u8 hz=World_HazardAt((u16)l->x,(u16)l->y);
            if(hz==WORLD_HAZARD_WATER || hz==WORLD_HAZARD_FIRE){ startHazardDeath(l,hz); return; }
        }
    }
    if(sy>0 && movedDown) l->fallen=flingerFallAdd(l->fallen,(u8)(movedDown*2u));

    /* Gravity is +2 source px/phyu. Speeds remain source-scale fixed point in
     * work/fallSpeed; the old even-speed trajectories are byte-for-byte motion
     * equivalent while +1/+3 gadget speeds retain their intended averages. */
    if(!skipGravity && sourceVy<16) sourceVy=(s8)(sourceVy+2);
    l->work=(u8)sourceVx; l->fallSpeed=(u8)sourceVy;
    if(sourceVy>=16){
        if(l->flags&LEM_FLAG_FLOATER){
            l->state=LEM_FALLER;
            l->fallen=UL_FLOATER_OPEN_FALL;
            l->fallSpeed=UL_FALL_TERMINAL;
            l->work=0; l->frame=0;
        }else l->fallen|=FLINGER_TUMBLER_BIT;
    }
}


static void startAscender(LemState *l,u8 rise);
static u8 ascenderRiseHere(const LemState *l);

static void __attribute__((noinline)) tickClimber(LemState *l){
    s16 nx=(s16)(l->x+l->dir);
    u8 move=0;
    if(!torusX() && (nx<1 || nx>=(s16)(levelMeta.width-1u))){ l->dir=(s8)-l->dir; startFalling(l); return; }
    nx=wrapCoord(nx,levelMeta.width,torusX());

    l->work=(l->work>=12u)?4u:(u8)(l->work+1u);
    if(l->work==9u) move=1u;
    else if(l->work==10u) move=2u;
    else if(l->work==11u) move=1u;

    while(move--){
        u8 rise;
        if(physicsSolidAt(l->x,(s16)(l->y-8))){
            l->dir=(s8)-l->dir; startFalling(l); return;
        }
        if(!physicsSolidAt(nx,(s16)(l->y-8))){
            l->x=nx;
            rise=ascenderRiseHere(l);
            if(rise==0xffu){ startFalling(l); return; }
            startAscender(l,rise);
            return;
        }
        l->y--;
        if(torusY()) l->y=wrapCoord(l->y,levelMeta.height,1u);
    }
    if(!physicsSolidAt(nx,(s16)(l->y-8))){
        u8 rise;
        l->x=nx;
        rise=ascenderRiseHere(l);
        if(rise==0xffu){ startFalling(l); return; }
        startAscender(l,rise);
        return;
    }
    l->frame++;
}

static void startAscender(LemState *l,u8 rise){
    u8 initial;
    l->state=LEM_ASCENDER;
    initial=(rise==0u)?0u:(rise>6u?(u8)(rise-5u):1u);
    l->work=(u8)(rise-initial);
    l->fallSpeed=0; l->fallen=0; l->frame=0;
    if(initial){
        l->y=(s16)(l->y-initial);
        if(torusY()) l->y=wrapCoord(l->y,levelMeta.height,1u);
    }
}

static void __attribute__((noinline)) tickAscender(LemState *l){
    if(l->work){
        l->y=(s16)(l->y-1);
        if(torusY()) l->y=wrapCoord(l->y,levelMeta.height,1u);
        l->work--; l->frame++;
        return;
    }
    l->state=LEM_WALKER; l->fallSpeed=0; l->fallen=0; l->frame=0;
}

static u8 ascenderRiseHere(const LemState *l){
    u8 h;
    for(h=0u;h<13u;h++){
        s16 solidY=(s16)(l->y+1-(s16)h);
        s16 airY=(s16)(solidY-1);
        if(physicsSolidAt(l->x,solidY) && !physicsSolidAt(l->x,airY)) return h;
    }
    return 0xffu;
}

static void startClimber(LemState *l){
    s16 nx=(s16)(l->x+l->dir);
    u8 i;
    l->state=LEM_CLIMBER;
    l->frame=0;
    l->work=3u;
    l->fallSpeed=0u;
    l->fallen=0u;
    if(!torusX() && (nx<1 || nx>=(s16)(levelMeta.width-1u))) return;
    nx=wrapCoord(nx,levelMeta.width,torusX());
    for(i=8u;i<18u;i++){
        s16 py=(s16)(l->y-(s16)(i>>1));
        if(physicsSolidAt(l->x,py)){
            l->dir=(s8)-l->dir;
            if(physicsSolidAt(l->x,(s16)(l->y+1))) l->state=LEM_WALKER;
            else startFalling(l);
            return;
        }
        if(i>9u && !physicsSolidAt(nx,py)){
            u8 rise;
            l->x=nx;
            rise=ascenderRiseHere(l);
            if(rise==0xffu) startFalling(l);
            else startAscender(l,rise);
            return;
        }
    }
}

static void __attribute__((noinline)) tickBasher(LemState *l);

static void tickWalker(LemState *l,u8 idx){
    s16 nx;
    if(l->flags&LEM_FLAG_SHRUGGER2){
        if(l->work){ l->work--; l->frame++; return; }
        l->flags&=(u8)~LEM_FLAG_SHRUGGER2;
        l->frame=0;
    }
    nx=(s16)(l->x+l->dir);
    u8 s,d;
    if(!torusX() && (nx<1 || nx>=(s16)(levelMeta.width-1u))){ l->dir=(s8)-l->dir; return; }
    nx=wrapCoord(nx,levelMeta.width,torusX());
    if(physicsSolidAt(nx,l->y)){
        for(s=1;s<=UL_WALK_STEP_UP;s++){
            if(physicsSolidAt(nx,(s16)(l->y-s+1)) &&
               !physicsSolidAt(nx,(s16)(l->y-s))){
                l->x=nx;
                if(s>=3u) startAscender(l,s);
                else{
                    l->y=(s16)(l->y-s); l->frame++;
                    { u8 ex=atExit(l); if(ex) saveLem(l,idx,ex); }
                }
                return;
            }
        }
        if(l->flags&LEM_FLAG_CLIMBER){
            u8 clear=1u;
            for(s=1u;s<=6u;s++) if(physicsSolidAt(l->x,(s16)(l->y-s))){ clear=0u; break; }
            if(clear){ startClimber(l); return; }
        }
        l->dir=(s8)-l->dir; l->frame++; return;
    }
    l->x=nx;
    if(physicsSolidAt(nx,(s16)(l->y+1))){ l->frame++; { u8 ex=atExit(l); if(ex) saveLem(l,idx,ex); } return; }
    for(d=1;d<=UL_WALK_STEP_DOWN;d++){
        if(physicsSolidAt(nx,(s16)(l->y+d+1))){ l->y=(s16)(l->y+d); l->frame++; { u8 ex=atExit(l); if(ex) saveLem(l,idx,ex); } return; }
    }
    startFalling(l);
    {
        u8 entrySource=(u8)(physicsSolidAt(l->x,(s16)(l->y+5))?4u:2u);
        fallMoveSourcePixels(l,entrySource);
    }
}

static u8 followGroundOrFall(LemState *l,u8 maxDown){
    u8 d;
    if(physicsSolidAt(l->x,(s16)(l->y+1))) return 1u;
    for(d=1;d<=maxDown;d++){
        if(physicsSolidAt(l->x,(s16)(l->y+d+1))){
            l->y=(s16)(l->y+d);
            return 1u;
        }
    }
    startFalling(l);
    return 0u;
}

static u8 eraseDiggerRow(s16 x,s16 y){
    u8 changed=World_EraseMask((s16)(x-4),y,diggerMask,8,1,0);
    changed|=World_EraseMask((s16)(x+4),y,diggerEdgeMask,1,1,0);
    return changed;
}

static u8 diggerSupported(const LemState *l){
    s16 y=(s16)(l->y+1);
    return (u8)(physicsSolidAt((s16)(l->x-1),y) ||
                physicsSolidAt(l->x,y) ||
                physicsSolidAt((s16)(l->x+1),y));
}

static void __attribute__((noinline)) tickDigger(LemState *l,u8 idx){
    u8 row;
    if(!torusY() && l->y>=(s16)(levelMeta.height-2u)){ killLem(l,idx); return; }
    if(!diggerSupported(l)){ startFalling(l); return; }

    /* Lix Digger swings on source frame 16, then loops 4..16.  Keep the
     * resulting ~12-phyu stroke interval instead of moving every phyu. */
    if(l->fallSpeed>1u){ l->fallSpeed--; l->frame++; return; }
    /* Lix loops frames 4..16 inclusive after each stroke: 13 phyus. */
    l->fallSpeed=13u;

    /* One Lix stroke can descend up to 4 hi-res rows = 2 resident rows.
     * Its 18-pixel tunnel becomes exactly 9 resident pixels. The first swing
     * also has a four-hi-res upstroke, represented by these two extra rows. */
    if(!l->work){
        (void)eraseDiggerRow(l->x,(s16)(l->y-1));
        (void)eraseDiggerRow(l->x,l->y);
        physicsSolidInvalidate();
        l->work=1u;
    }
    for(row=0;row<2u;row++){
        u8 removed;
        s16 cutY=(s16)(l->y+1);
        if(!physicsSolidAt(l->x,cutY) &&
           !physicsSolidAt((s16)(l->x-1),cutY) &&
           !physicsSolidAt((s16)(l->x+1),cutY)) break;
        removed=eraseDiggerRow(l->x,cutY);
        physicsSolidInvalidate();
        /* If the centre stayed solid after the erase, it is protected steel.
         * Lix stops the digger rather than moving it into that row. */
        if(physicsSolidAt(l->x,cutY)){
            l->state=LEM_WALKER; l->frame++; return;
        }
        if(!removed) break;
        l->y++;
        l->y=wrapCoord(l->y,levelMeta.height,torusY());
    }
    l->frame++;
    l->fallen=0;
    if(!diggerSupported(l)) startFalling(l);
}

static void __attribute__((noinline)) tickBasher(LemState *l){
    u8 ph;
    if(!torusX() && (l->x<9 || l->x>=(s16)(levelMeta.width-9u))){ l->state=LEM_WALKER; return; }
    ph=(u8)((l->fallSpeed+1u)&15u);
    l->fallSpeed=ph;
    l->frame++;

    if(ph==7u){
        s16 left=l->dir>0?l->x:(s16)(l->x-7);
        u8 removed=World_EraseMask(left,(s16)(l->y-8),basherMaskTop,8,8,l->dir<0);
        removed|=World_EraseMask(left,l->y,basherMaskBottom,8,1,l->dir<0);
        physicsSolidInvalidate();
        l->work=(u8)(removed==0u); /* defer the Lix stop check until frame 10 */
    }else if(ph==10u && l->work){
        l->state=LEM_WALKER;
        l->work=0;
        return;
    }else if(ph>=11u && ph<16u){
        s16 nx=(s16)(l->x+l->dir);
        if(!torusX() && (nx<1 || nx>=(s16)(levelMeta.width-1u))){ l->state=LEM_WALKER; return; }
        l->x=wrapCoord(nx,levelMeta.width,torusX());
    }
    /* Lix runs its downward/anti-shock check on every Basher phyu, not only
     * during the five walk-ahead frames. Two resident rows cover the useful
     * half-scale step range without letting the basher surf deep gaps. */
    if(l->state==LEM_BASHER) (void)followGroundOrFall(l,2u);
}

static u8 builderFullyInsideTerrain(const LemState *l){
    /* Lix Builder remembers solidWallHeight(0, 2) > Walker.highestStepUp
     * (12 source pixels).  At exact 1/2 scale, seven consecutive resident
     * rows from the floor sample prove a wall taller than 12 source pixels. */
    u8 n;
    for(n=0u;n<7u;n++) if(!physicsSolidAt(l->x,(s16)(l->y+1-(s16)n))) return 0u;
    return 1u;
}

static void __attribute__((noinline)) tickBuilder(LemState *l){
    u8 ph;
    ph=(l->fallSpeed>=15u)?0u:(u8)(l->fallSpeed+1u);
    l->fallSpeed=ph;
    l->frame++;

    if(ph==0u){
        if(!l->work){ l->state=LEM_WALKER; l->fallSpeed=0; }
        return;
    }
    if(ph==8u){
        s16 oldY,left;
        if(!l->work) return;
        if(!torusY() && l->y<=1){ l->state=LEM_WALKER; return; }
        /* fullyInsideTerrain is needed only until frame 12; Builder otherwise
         * leaves LemState.fallen unused, so bit 0 is free scratch state. */
        if(builderFullyInsideTerrain(l)) l->fallen|=1u; else l->fallen&=(u8)~1u;
        oldY=l->y;
        left=l->dir>0?l->x:(s16)(l->x-5);
        /* Source order is move up 2 hi-res then add at ey+2; at half scale
         * that is equivalent to placing at oldY and moving the lix up one. */
        (void)World_AddMask(left,oldY,builderMask,6,1,l->dir<0,C_BEIGE);
        physicsSolidInvalidate();
        l->y=wrapCoord((s16)(l->y-1),levelMeta.height,torusY());
        l->work--;
        return;
    }
    if(ph==12u){
        s16 f1=wrapCoord((s16)(l->x+l->dir),levelMeta.width,torusX());
        s16 f2=wrapCoord((s16)(l->x+l->dir*2),levelMeta.width,torusX());
        /* Keep the resident collision projection that already has replay
         * coverage.  Only add Lix's trapped-inside-terrain recovery here. */
        if((physicsSolidAt(f2,(s16)(l->y+1)) && physicsSolidAt(f2,(s16)(l->y-1))) ||
           (physicsSolidAt(f1,(s16)(l->y+1)) && physicsSolidAt(f1,(s16)(l->y-1))) ||
           physicsSolidAt(f2,(s16)(l->y-8))){
            l->dir=(s8)-l->dir;
            if(l->fallen&1u) l->y=wrapCoord((s16)(l->y+1),levelMeta.height,torusY());
            l->fallen&=(u8)~1u;
            l->state=LEM_WALKER;
            l->fallSpeed=0;
        }
        return;
    }
    if(ph==13u || ph==14u){
        s16 nx=(s16)(l->x+l->dir);
        if(!torusX() && (nx<1 || nx>=(s16)(levelMeta.width-1u))){ l->state=LEM_WALKER; return; }
        l->x=wrapCoord(nx,levelMeta.width,torusX());
    }
}

static u8 eraseMinerMask(const LemState *l,u8 *hitSteel){
    u8 changed=0,steel=0u;
    if(hitSteel) *hitSteel=0u;
    s16 left=(l->dir>0)?l->x:(s16)(l->x-8);
    const u8 *top=(l->dir>0)?minerRTop:minerLTop;
    const u8 *bottom=(l->dir>0)?minerRBottom:minerLBottom;
    const u8 *edgeTop=(l->dir>0)?minerREdgeTop:minerLEdgeTop;
    const u8 *edgeBottom=(l->dir>0)?minerREdgeBottom:minerLEdgeBottom;
    changed|=World_EraseMaskChecked(left,(s16)(l->y-10),top,8,8,0,&steel); if(steel && hitSteel) *hitSteel=1u;
    changed|=World_EraseMaskChecked(left,(s16)(l->y-2),bottom,8,5,0,&steel); if(steel && hitSteel) *hitSteel=1u;
    changed|=World_EraseMaskChecked((s16)(left+8),(s16)(l->y-10),edgeTop,1,8,0,&steel); if(steel && hitSteel) *hitSteel=1u;
    changed|=World_EraseMaskChecked((s16)(left+8),(s16)(l->y-2),edgeBottom,1,5,0,&steel); if(steel && hitSteel) *hitSteel=1u;
    return changed;
}

static u8 minerAntiShock(LemState *l,u8 maxDepth,u8 resilience){
    u8 d,maxRows=(u8)(maxDepth>>1);
    if(physicsSolidAt(l->x,(s16)(l->y+1))) return 1u;
    for(d=1u;d<=maxRows;d++) if(physicsSolidAt(l->x,(s16)(l->y+d+1u))){
        /* fallen bit 4 is the Miner's one-source-pixel Y phase.  When that
         * phase is already present, advancing one resident row completes only
         * one new source pixel of anti-shock descent, not two.  Landing on a
         * resident row consumes the half-pixel phase. */
        u8 half=(u8)((l->fallen&0x10u)?1u:0u);
        u8 moved=(u8)((d<<1)-half);
        l->y=(s16)(l->y+d);
        l->fallen&=(u8)~0x10u;
        if((u16)l->work+moved>255u) l->work=255u; else l->work=(u8)(l->work+moved);
        if(l->work>resilience){ startFalling(l); return 0u; }
        return 1u;
    }
    startFalling(l);
    return 0u;
}

static u8 minerFutureGround(const LemState *l,u8 j){
    s16 x=(s16)(l->x+l->dir*(s16)(j+1u));
    u8 extra=(l->work>j)?(u8)(l->work-j):0u;
    u8 sourceY=(u8)(3u+j+extra); /* Lix: 2 + (j+1) + max(moved-j,0) */
    u8 half=(u8)((l->fallen&0x10u)?1u:0u);
    /* Effective source Y is 2*residentY + half.  Project the exact source
     * future-ground row back into the resident 2-row occupancy cell. */
    s16 y=(s16)(l->y+(s16)((sourceY+half)>>1));
    if(torusX()) x=wrapCoord(x,levelMeta.width,1u);
    else if(x<0 || x>=(s16)levelMeta.width) return 0u;
    return physicsSolidAt(x,y);
}

static void __attribute__((noinline)) tickMiner(LemState *l){
    u8 ph=(u8)((l->fallSpeed+1u)&15u);
    l->fallSpeed=ph;
    l->frame++;
    if((!torusX() && (l->x<9 || l->x>=(s16)(levelMeta.width-9u))) ||
       (!torusY() && l->y>=(s16)(levelMeta.height-4u))){
        l->state=LEM_WALKER;
        return;
    }

    if(ph==1u){
        u8 j,future=0u;
        for(j=0u;j<4u;j++) if(minerFutureGround(l,j)) future|=(u8)(1u<<j);
        l->fallen=(u8)((l->fallen&0x10u)|future);
        if(!minerAntiShock(l,3u,3u)) return;
    }else if(ph==2u){
        u8 hitSteel=0u;
        (void)eraseMinerMask(l,&hitSteel);
        physicsSolidInvalidate();
        if(hitSteel){
            l->dir=(s8)-l->dir;
            l->state=LEM_WALKER;
            l->work=0u; l->fallen=0u;
            return;
        }
        l->work=0u; /* Lix resets movedDownSinceSwing after each pickaxe swing. */
        /* Lix doesn't stop merely because this mask changed no terrain. At
         * half scale, source swings may legitimately map to already-cleared
         * resident cells; anti-shock decides whether mining continues. */
        if(!minerAntiShock(l,4u,4u)) return;
    }else if(ph>=3u && ph<7u){
        if(!minerAntiShock(l,4u,4u)) return;
    }else if(ph>=7u && ph<12u){
        u8 futureIndex=(ph==7u)?0u:((ph==8u || ph==9u)?1u:(ph==10u?2u:3u));
        u8 future=(u8)(l->fallen&(u8)(1u<<futureIndex));
        if(ph!=9u){
            s16 nx=(s16)(l->x+l->dir);
            if(!torusX() && (nx<1 || nx>=(s16)(levelMeta.width-1u))){ l->state=LEM_WALKER; return; }
            l->x=wrapCoord(nx,levelMeta.width,torusX());
            if(l->work) l->work--;
            else if(l->fallen&0x10u){
                l->y=wrapCoord((s16)(l->y+1),levelMeta.height,torusY());
                l->fallen&=(u8)~0x10u;
            }else l->fallen|=0x10u;
        }
        if(future && !minerAntiShock(l,3u,3u)) return;
        if(l->state==LEM_MINER){
            u8 solid=(u8)(physicsSolidAt(l->x,(s16)(l->y+1)) || future);
            u8 leeway=(u8)((ph==7u || ph==10u) && physicsSolidAt(l->x,(s16)(l->y+2)));
            if(l->work>3u || (!solid && !leeway)){ startFalling(l); return; }
        }
    }else{
        if(!minerAntiShock(l,3u,3u)) return;
    }
}

static void tickBlocker(LemState *l){
    if(!physicsSolidAt(l->x,(s16)(l->y+1))){ startFalling(l); return; }
    l->frame++;
}

static s16 platformLocalX(const LemState *l,s8 sourceDx){
    /* All current Platformer x probes are even in Lix source space. */
    return wrapCoord((s16)(l->x+l->dir*(sourceDx/2)),levelMeta.width,torusX());
}

static s16 platformLocalY(const LemState *l,s8 sourceDy){
    /* Preserve source vertical phase at 2x: +1 remains on the foot row,
     * while -1 maps to the resident row above. */
    s8 residentDy=(sourceDy>=0)?(s8)(sourceDy/2):(s8)-(((-sourceDy)+1)/2);
    return wrapCoord((s16)(l->y+residentDy),levelMeta.height,torusY());
}

static u8 platformLocalSolid(const LemState *l,s8 sourceDx,s8 sourceDy){
    s16 x;
    if(!torusX()){
        s16 raw=(s16)(l->x+l->dir*(sourceDx/2));
        if(raw<0 || raw>=(s16)levelMeta.width) return 0u;
        x=raw;
    }else x=platformLocalX(l,sourceDx);
    if(!torusY()){
        s8 residentDy=(sourceDy>=0)?(s8)(sourceDy/2):(s8)-(((-sourceDy)+1)/2);
        s16 y=(s16)(l->y+residentDy);
        if(y<0 || y>=(s16)levelMeta.height) return 0u;
        return physicsSolidAt(x,y);
    }
    return physicsSolidAt(x,platformLocalY(l,sourceDy));
}

static u8 platformTreatsAsSolid(const LemState *l,s8 x,s8 y){
    /* Current Lix Platformer collision rule.  x/y remain in source pixels so
     * every even offset stays exact under the resident 2x projection. */
    if(!platformLocalSolid(l,x,y)) return 0u;
    if(platformLocalSolid(l,(s8)(x+2),y) && platformLocalSolid(l,(s8)(x+4),y)) return 1u;
    return (u8)(platformLocalSolid(l,(s8)(x+2),(s8)(y-2)) ||
                platformLocalSolid(l,x,(s8)(y-2)) ||
                platformLocalSolid(l,(s8)(x-2),(s8)(y-2)));
}

static u8 platformMoveAhead(LemState *l){
    s16 nx=(s16)(l->x+l->dir);
    if(!torusX() && (nx<1 || nx>=(s16)(levelMeta.width-1u))) return 0u;
    if(platformTreatsAsSolid(l,2,1)) return 0u;
    l->x=wrapCoord(nx,levelMeta.width,torusX());
    return 1u;
}

static void platformStandUp(LemState *l,u8 sourceFrame){
    /* Lix shrugger2 uses frames 0..15. Collision aborts enter at frame 9;
     * natural brick exhaustion enters at frame 0. Keep it as a Walker-side
     * pseudo-state so the packed LemState remains 10 bytes. */
    l->state=LEM_WALKER;
    l->flags|=LEM_FLAG_SHRUGGER2;
    l->frame=sourceFrame;
    l->work=(u8)(15u-sourceFrame);
    l->fallSpeed=0;
    l->fallen=0;
}

static void tickPlatformer(LemState *l){
    u8 ph,looped=0u;
    if(l->fallSpeed==0xffu) ph=0u;
    else if(l->fallSpeed>=25u){ ph=10u; looped=1u; }
    else ph=(u8)(l->fallSpeed+1u);
    l->fallSpeed=ph;
    l->frame++;

    if(looped){
        if(!l->work){ platformStandUp(l,0u); return; }
        if(platformTreatsAsSolid(l,2,1) && platformTreatsAsSolid(l,4,1) &&
           platformTreatsAsSolid(l,6,1)){
            platformStandUp(l,9u); return;
        }
    }
    if(ph==2u){
        s16 left;
        if(!l->work){ l->state=LEM_WALKER; return; }
        left=l->dir>0?l->x:(s16)(l->x-3);
        (void)World_AddMask(left,l->y,platformLongMask,4,1,l->dir<0,C_BEIGE);
        physicsSolidInvalidate();
        l->work--;
    }else if(ph==5u){
        if(platformTreatsAsSolid(l,6,-1) && platformTreatsAsSolid(l,8,-1) &&
           platformTreatsAsSolid(l,10,-1)){
            l->state=LEM_WALKER; l->fallSpeed=0; return;
        }
    }else if(ph==7u){
        /* Preserve Lix's legacy Platformer ordering: frame 7 always attempts
         * move-ahead even when the preceding move-up collision already
         * changed the job to Shrugger2.  JobUnion historically allowed this
         * second call, and current Lix deliberately retains the behavior. */
        if(platformLocalSolid(l,0,-1)) platformStandUp(l,9u);
        else l->y=wrapCoord((s16)(l->y-1),levelMeta.height,torusY());
        if(!platformMoveAhead(l)) platformStandUp(l,9u);
    }else if(ph==8u){
        if(!platformMoveAhead(l)){ platformStandUp(l,9u); return; }
    }else if(ph==18u){
        s16 left;
        if(!l->work) return;
        left=l->dir>0?(s16)(l->x+2):(s16)(l->x-4);
        (void)World_AddMask(left,(s16)(l->y+1),platformShortMask,3,1,l->dir<0,C_BEIGE);
        physicsSolidInvalidate();
        l->work--;
    }else if(ph>=22u && ph<25u){
        if(!platformMoveAhead(l)){ platformStandUp(l,9u); return; }
    }
}

static void tickCuber(LemState *l,u8 idx){
    u8 ph=l->work;
    if(ph>=2u){
        u8 h=(ph==2u)?1u:(ph==3u)?2u:(ph==4u)?3u:8u;
        (void)World_AddMask((s16)(l->x-4),(s16)(l->y-h+1),cubeMask,8,h,0,C_BEIGE);
        physicsSolidInvalidate();
    }
    l->frame++;
    if(ph>=5u){ killLem(l,idx); return; }
    l->work=(u8)(ph+1u);
}

static u8 isHazardDeathState(const LemState *l){
    return l->state==LEM_DROWNER || l->state==LEM_BURNER;
}

static void startHazardDeath(LemState *l,u8 hazard){
    if(!lemActive(l) || isHazardDeathState(l)) return;
    l->state=(hazard==WORLD_HAZARD_FIRE)?LEM_BURNER:LEM_DROWNER;
    l->work=UL_HAZARD_DEATH_TICKS;
    l->frame=0;
    l->fallSpeed=0;
    l->fallen=0;
    l->flags&=(u8)~(LEM_FLAG_BOMBER|LEM_FLAG_SHRUGGER2);
    l->timer=0;
    Audio_Play(hazard==WORLD_HAZARD_FIRE?AUDIO_SFX_BURN:AUDIO_SFX_DROWN);
}

static void tickHazardDeath(LemState *l,u8 idx){
    l->frame++;
    /* A drowner settles slightly into the liquid while burning stays put. */
    if(l->state==LEM_DROWNER && (l->frame&1u)){
        if(torusY()) l->y=wrapCoord((s16)(l->y+1),levelMeta.height,1);
        else if(l->y<(s16)(levelMeta.height-1u)) l->y++;
    }
    if(l->work) l->work--;
    if(!l->work) killLem(l,idx);
}

static void flingOne(LemState *l,s16 ex,s16 ey){
    s16 dx=worldDelta(l->x,ex,levelMeta.width,torusX());
    s16 dy=worldDelta(l->y,ey,levelMeta.height,torusY());
    u16 d2=(u16)(dx*dx+dy*dy);
    s16 adx=abs16(dx);
    if(d2>841u) return; /* about 29 low-res pixels: Lix's fling range */
    {
        s8 vx=(dx<0)?-1:1;
        s8 vy;
        if(adx<8) vx=(s8)(vx*3);
        else if(adx<18) vx=(s8)(vx*2);
        /* Near the blast center, favor the characteristic upward launch.
         * Flinger reuses work/fallSpeed as signed vx/vy, so the persistent
         * 10-byte SPI state record does not grow. */
        vy=(dy<-8)?-2:(d2<196u?-5:(d2<484u?-4:-3));
        l->state=LEM_FLINGER;
        l->dir=(vx<0)?-1:1;
        l->work=(u8)(s8)(vx*2);
        l->fallSpeed=(u8)(s8)(vy*2);
        l->fallen=FLINGER_TUMBLER_BIT;
        l->frame=0;
    }
}

static void flingNearby(const LemState *source,u8 sourceIdx){
    u8 i;
    s16 ex=source->x;
    s16 ey=(s16)(source->y-3);
    { u8 limit=activeSlotLimit();
      for(i=0;i<limit;i++){
        s16 dx,dy;
        u16 d2;
        LemState t;
        if(i==sourceIdx || !renderActive(i)) continue;
        if(renderState(i)==LEM_DROWNER || renderState(i)==LEM_BURNER) continue;
        dx=worldDelta((s16)renderX(i),ex,levelMeta.width,torusX());
        dy=worldDelta((s16)renderY(i),ey,levelMeta.height,torusY());
        d2=(u16)(dx*dx+dy*dy);
        if(d2>841u) continue;
        lemRead(i,&t);
        if(!lemActive(&t) || isHazardDeathState(&t)) continue;
        flingOne(&t,ex,ey);
        lemWrite(i,&t);
        updateRender(i,&t);
      }
    }
}

static void batNearby(const LemState *source,u8 sourceIdx){
    u8 i;
    { u8 limit=activeSlotLimit();
      for(i=0;i<limit;i++){
        s16 dx,dy,front;
        LemState t;
        if(i==sourceIdx || !renderActive(i)) continue;
        dx=worldDelta((s16)renderX(i),source->x,levelMeta.width,torusX());
        dy=worldDelta((s16)renderY(i),source->y,levelMeta.height,torusY());
        front=(s16)(dx*source->dir);
        /* Lix's 26x25 source sweet zone maps to -3..+9 resident pixels
         * along the facing axis and -8..+4 vertically. Blockers receive
         * Lix's special 6-pixel backward / 8-pixel forward extension, i.e.
         * approximately -6..+13 at half scale. Read state before the X test
         * only for the nearby vertical strip so the normal path stays cheap. */
        if(dy<-8 || dy>4) continue;
        lemRead(i,&t);
        if(!lemActive(&t) || isHazardDeathState(&t)) continue;
        if(t.state==LEM_BLOCKER){
            if(front<-6 || front>13) continue;
        }else if(front<-3 || front>9) continue;
        t.state=LEM_FLINGER;
        t.dir=source->dir;
        t.work=(u8)(s8)(source->dir*10);
        t.fallSpeed=(u8)(s8)-12;
        t.fallen=FLINGER_TUMBLER_BIT; t.frame=0;
        lemWrite(i,&t); updateRender(i,&t);
      }
    }
}

static void tickBatter(LemState *l,u8 idx){
    /* Lix Batter aborts to Faller when its foot has no support. */
    if(!physicsSolidAt(l->x,(s16)(l->y+1))){ startFalling(l); return; }
    if(l->work>1u){ l->work--; l->frame++; return; }
    batNearby(l,idx);
    l->work=0; l->state=LEM_WALKER; l->frame++;
}

static u8 tickBomber(LemState *l,u8 idx){
    u8 fuse;
    if(!(l->flags&LEM_FLAG_BOMBER)) return 0;
    fuse=(u8)(l->timer&LEM_TIMER_FUSE_MASK);
    if(fuse) fuse--;
    l->timer=(u8)((l->timer&LEM_TIMER_RUNNER)|fuse);
    if(fuse) return 0;
    Audio_Play(AUDIO_SFX_EXPLOSION);
    if(Level_PloderType(&levelMeta)==LEVEL_PLODER_FLING){
        /* Lix EXPLODER2: larger circular crater centered slightly above the
         * feet, and nearby lemmings are physically flung away. */
        World_EraseCircle(l->x,(s16)(l->y-3),11);
        physicsSolidInvalidate();
        flingNearby(l,idx);
    }else{
        /* Lix EXPLODER/imploder: terrain deletion without flinging. */
        World_EraseCircle(l->x,(s16)(l->y-4),9);
        physicsSolidInvalidate();
    }
    l->flags&=(u8)~LEM_FLAG_BOMBER;
    killLem(l,idx);
    return 1;
}

static u8 workerSkillForState(u8 state){
    static const u8 PROGMEM skills[]={SKILL_DIGGER,SKILL_BASHER,SKILL_BUILDER,
        SKILL_MINER,0xffu,0xffu,0xffu,0xffu,0xffu,SKILL_PLATFORMER,0xffu,SKILL_BATTER};
    if(state<LEM_DIGGER || state>LEM_BATTER) return 0xffu;
    return pgm_read_byte(&skills[state-LEM_DIGGER]);
}

static u8 assignSkill(LemState *l,u8 skill){
    WorldSolidProbe probe;
    u8 activeWorker;
    if(!l || !lemActive(l) || isHazardDeathState(l) || l->state==LEM_CUBER) return 0;
    if(l->flags&LEM_FLAG_SHRUGGER2){
        l->flags&=(u8)~LEM_FLAG_SHRUGGER2;
        l->work=0; l->frame=0;
    }

    if(skill==SKILL_CLIMBER){
        if(l->flags&LEM_FLAG_CLIMBER) return 0;
        l->flags|=LEM_FLAG_CLIMBER;
        return 1;
    }
    if(skill==SKILL_FLOATER){
        if(l->flags&LEM_FLAG_FLOATER) return 0;
        l->flags|=LEM_FLAG_FLOATER;
        return 1;
    }
    if(skill==SKILL_BOMBER){
        if(l->flags&LEM_FLAG_BOMBER) return 0;
        l->flags|=LEM_FLAG_BOMBER;
        l->timer=(u8)((l->timer&LEM_TIMER_RUNNER)|(Link_Active()?UL_BOMBER_TICKS:1u));
        return 1;
    }
    if(skill==SKILL_RUNNER){
        if(l->timer&LEM_TIMER_RUNNER) return 0;
        l->timer|=LEM_TIMER_RUNNER;
        return 1;
    }

    if(skill==SKILL_BUILDER && l->state==LEM_BUILDER){
        if(l->work>(u8)(255u-UL_BUILDER_STEPS)) return 0;
        l->work=(u8)(l->work+UL_BUILDER_STEPS);
        return 1;
    }
    if(skill==SKILL_PLATFORMER && l->state==LEM_PLATFORMER){
        if(l->work>(u8)(255u-UL_PLATFORMER_STEPS)) return 0;
        l->work=(u8)(l->work+UL_PLATFORMER_STEPS);
        return 1;
    }

    if(skill==SKILL_WALKER){
        if(l->state==LEM_FALLER && l->fallSpeed==0u){
            /* Source retains the Lander job and resets its frame to -1. */
            l->dir=(s8)-l->dir; l->work=255u; l->frame=3u;
            return 1;
        }
        if(l->state==LEM_WALKER){
            l->state=LEM_WALKER;
            l->dir=(s8)-l->dir;
            /* Lix assigns frame -1 to the existing Walker/Runner job. Its
             * next frame is 0: turn now, but stand still for one phyu. Reuse
             * the packed Walker hold; Runner consumes two cycles per phyu. */
            l->flags|=LEM_FLAG_SHRUGGER2;
            l->work=(l->timer&LEM_TIMER_RUNNER)?2u:1u;
            l->fallSpeed=0; l->fallen=0; l->frame=3u;
            return 1;
        }else if(l->state==LEM_CLIMBER){
            l->dir=(s8)-l->dir;
            startFalling(l);
        }else if(l->state==LEM_ASCENDER){
            l->state=LEM_WALKER;
            l->dir=(s8)-l->dir;
        }else if(l->state==LEM_BLOCKER || workerSkillForState(l->state)!=0xffu){
            l->state=LEM_WALKER;
        }else return 0;
        l->flags&=(u8)~LEM_FLAG_SHRUGGER2;
        l->work=0; l->fallSpeed=0; l->fallen=0; l->frame=0;
        return 1;
    }

    /* Lix lets a different worker skill replace an active worker job. Compact
     * Lander is grounded, and a finished Ascender is likewise assignable. */
    if(l->state!=LEM_WALKER){
        if(l->state==LEM_FALLER && l->fallSpeed==0u) l->state=LEM_WALKER;
        else if(l->state==LEM_ASCENDER && l->work==0u) l->state=LEM_WALKER;
        else{
            activeWorker=workerSkillForState(l->state);
            if(activeWorker==0xffu || activeWorker==skill) return 0;
            l->state=LEM_WALKER;
        }
    }

    if(skill==SKILL_JUMPER){
        s8 vx=(s8)(l->dir*((l->timer&LEM_TIMER_RUNNER)?8:6));
        l->state=LEM_FLINGER;
        l->work=(u8)vx;
        l->fallSpeed=(u8)(s8)((l->timer&LEM_TIMER_RUNNER)?-12:-8);
        l->fallen=0; l->frame=0;
        l->flags&=(u8)~LEM_FLAG_SHRUGGER2;
        return 1;
    }

    l->flags&=(u8)~LEM_FLAG_SHRUGGER2;
    l->frame=0; l->fallSpeed=0; l->fallen=0; l->work=0;
    switch(skill){
        case SKILL_BLOCKER:
            l->state=LEM_BLOCKER;
            break;
        case SKILL_BUILDER:
            l->state=LEM_BUILDER;
            l->work=UL_BUILDER_STEPS;
            l->fallSpeed=5u; /* assigned before this phyu's perform: source frame 6 */
            break;
        case SKILL_BASHER:
            l->state=LEM_BASHER;
            l->fallSpeed=1u; /* source onBecome frame 2 on this phyu */
            break;
        case SKILL_MINER:
            l->state=LEM_MINER;
            l->fallSpeed=15u;
            break;
        case SKILL_DIGGER:
            World_ProbeInit(&probe);
            if(!probeSolidAtLocal(&probe,l->x,(s16)(l->y+1))) return 0;
            l->state=LEM_DIGGER;
            l->fallSpeed=16u;
            break;
        case SKILL_PLATFORMER:
            l->state=LEM_PLATFORMER;
            l->work=UL_PLATFORMER_STEPS;
            l->fallSpeed=0xffu; /* virtual source frame -1 */
            break;
        case SKILL_BATTER:
            l->state=LEM_BATTER;
            l->work=UL_BATTER_WINDUP;
            break;
        case SKILL_CUBER:
            World_ProbeInit(&probe);
            if(!probeSolidAtLocal(&probe,l->x,(s16)(l->y+1))) return 0;
            if(l->dir<0){
                l->dir=1;
                l->x=wrapCoord((s16)(l->x+1),levelMeta.width,torusX());
            }
            l->state=LEM_CUBER;
            break;
        default:
            return 0;
    }
    return 1;
}

static u8 tryAssignSkillForPlayer(LemState *l,u8 skill,u8 player){
    u8 *skills=skillPool(player);
    if(skill>=SKILL_COUNT || !skills[skill]) return 0;
    if(!assignSkill(l,skill)) return 0;
    skills[skill]--;
    Audio_Play(AUDIO_SFX_SKILL_ASSIGN);
    return 1;
}

static u8 tryAssignSkill(LemState *l,u8 skill){
    return tryAssignSkillForPlayer(l,skill,Link_Active()?Link_Player():0u);
}

static void selectNextAvailableSkill(void){
    const u8 *skills=localSkillPool();
    u8 n;
    skillNoticeFields=120u;
    for(n=1;n<=SKILL_COUNT;n++){
        u8 s=(u8)((currentSkill+n)%SKILL_COUNT);
        if(skills[s]){
            if(s!=currentSkill) Audio_Play(AUDIO_SFX_SKILL_SELECT);
            currentSkill=s;
            return;
        }
    }
}

static u8 skillAvailableAnywhere(u8 skill){
    if(skill>=SKILL_COUNT) return 0;
    if(Link_Active()) return (u8)(levelMeta.skills[skill] || linkSkillsP2[skill]);
    return levelMeta.skills[skill]!=0;
}

static u8 terminalBlockerCount(void){
    u8 i,n=0;
    /* Walker can release a blocker, Batter can dislodge one, and Bomber can
     * remove one directly. Only treat blockers as final accounting when none
     * of those interactions remain available. */
    if(skillAvailableAnywhere(SKILL_WALKER) || skillAvailableAnywhere(SKILL_BATTER) ||
       skillAvailableAnywhere(SKILL_BOMBER)) return 0;
    { u8 limit=activeSlotLimit();
      for(i=0;i<limit;i++)
        if(renderActive(i) && renderState(i)==LEM_BLOCKER &&
           !(renderLems[i].coord&LEM_RENDER_BOMBER)) n++;
    }
    return n;
}

static void finishSolo(u8 won){
    if(won){
        if(!replayRequested()) Progress_MarkComplete(levelMeta.sourceIndex);
        levelComplete=1;
        gameMode=GAME_WON;
        Audio_SetScene(AUDIO_SCENE_RESULT,0);
        Audio_Play(AUDIO_SFX_WIN);
    }else{
        gameMode=GAME_FAILED;
        Audio_SetScene(AUDIO_SCENE_RESULT,1);
        Audio_Play(AUDIO_SFX_FAIL);
    }
    paused=0;
}

static void finishLink(void){
    u8 me=Link_Player(),other=(u8)(me^1u);
    gameMode=GAME_LINK_RESULT;
    Audio_SetScene(AUDIO_SCENE_RESULT,linkSaved[me]>=linkSaved[other]?0u:1u);
    Audio_Play(linkSaved[me]>linkSaved[other]?AUDIO_SFX_WIN:AUDIO_SFX_FAIL);
    paused=0;
}

/* The gameplay simulation runs at 15 Hz. Counting simulation ticks instead of
 * display fields makes pause exact and lets the existing 4x mode accelerate
 * the countdown together with every other piece of game state. */
static u8 advanceLevelTimer(void){
    u8 sub;
    u16 remaining;
    if(!levelTimed()) return 0;
    remaining=levelTimeRemaining();
    if(!remaining) return 1;
    sub=(u8)((physicsPhase&TIMER_SUB_MASK)>>TIMER_SUB_SHIFT);
    sub++;
    physicsPhase=(u8)((physicsPhase&~TIMER_SUB_MASK)|((sub&15u)<<TIMER_SUB_SHIFT));
    if(sub<15u) return 0;
    physicsPhase&=(u8)~TIMER_SUB_MASK;
    remaining--;
    titleScrollClock=(u16)(GAME_TIMER_ACTIVE|remaining);
    return remaining==0u;
}

static void replayApplySpawnInterval(u8 ticks){
    u8 maxClock;
    if(!ticks) ticks=1u;
    releaseTicksActive=ticks;
    maxClock=(u8)(ticks-1u);
    if(releaseClock>maxClock) releaseClock=maxClock;
}

static void replayNuke(void){
    u8 i,limit=activeSlotLimit();
    /* Nuke also cancels every lemming that has not left a hatch yet. Without
     * accounting for those unreleased lemmings, an early player nuke would
     * set spawned==initial but could never satisfy the normal end-of-level
     * saved+dead accounting. */
    if(spawned<levelMeta.initial) dead=(u8)(dead+(levelMeta.initial-spawned));
    spawned=levelMeta.initial;
    for(i=0;i<limit;i++) if(renderActive(i)){
        LemState l;
        lemRead(i,&l);
        killLem(&l,i);
        lemWrite(i,&l);
        updateRender(i,&l);
    }
}

static void cancelReplay(void){
    if(menuChoice==MENU_CHOICE_REPLAY){
        menuChoice=0u;
        rateNoticeFields=0u;
    }
}

static void __attribute__((noinline)) replayApplyCurrentTick(void){
    u8 ev[MEGALEMMINGS_REPLAY_EVENT_SIZE];
    while(replayActive() && selected!=-2){
        u16 tick;
        u8 op,arg,skill=0xffu;
        if(!Levels_ReadSolutionEvent(rateNoticeFields,ev)){ cancelReplay(); return; }
        tick=(u16)ev[0]|((u16)ev[1]<<8);
        op=ev[2]; arg=ev[3];
        if(op==REPLAY_OP_END || tick==0xffffu){ selected=-2; return; }
        if(tick>replayTick) return;
        if(tick<replayTick){ cancelReplay(); Audio_Play(AUDIO_SFX_FAIL); return; }
        if(op<=0x0du) skill=op;
        else if(op>=REPLAY_OP_ASSIGN_LEFT_BASE && op<=REPLAY_OP_ASSIGN_LEFT_BASE+0x0du)
            skill=(u8)(op-REPLAY_OP_ASSIGN_LEFT_BASE);
        else if(op>=REPLAY_OP_ASSIGN_RIGHT_BASE && op<=REPLAY_OP_ASSIGN_RIGHT_BASE+0x0du)
            skill=(u8)(op-REPLAY_OP_ASSIGN_RIGHT_BASE);
        if(skill<SKILL_COUNT){
            if(arg>=UL_MAX_LEMS || !renderActive(arg)){
                cancelReplay(); Audio_Play(AUDIO_SFX_FAIL); return;
            }else{
                LemState l;
                lemRead(arg,&l);
                if((op>=REPLAY_OP_ASSIGN_LEFT_BASE && op<=REPLAY_OP_ASSIGN_LEFT_BASE+0x0du && l.dir>0) ||
                   (op>=REPLAY_OP_ASSIGN_RIGHT_BASE && op<=REPLAY_OP_ASSIGN_RIGHT_BASE+0x0du && l.dir<0)){
                    cancelReplay(); Audio_Play(AUDIO_SFX_FAIL); return;
                }
                if(!tryAssignSkill(&l,skill)){
                    cancelReplay(); Audio_Play(AUDIO_SFX_FAIL); return;
                }
                /* LEFT/RIGHT variants encode Lix's forced pick direction. */
                lemWrite(arg,&l);
                updateRender(arg,&l);
                selected=(s8)arg;
                setCameraSigned((s16)(l.x-(UL_SCREEN_WIDTH/2)),
                                (s16)(l.y-(UL_SCREEN_HEIGHT/2)));
            }
        }else if(op==REPLAY_OP_SPAWNINT) replayApplySpawnInterval(arg);
        else if(op==REPLAY_OP_NUKE) replayNuke();
        else{ cancelReplay(); Audio_Play(AUDIO_SFX_FAIL); return; }
        rateNoticeFields++;
    }
}

#ifdef MEGALEMMINGS_HOST
static void hostReplayApplyCurrentTick(void){
    while(hostReplayEvents && hostReplayEventIndex<hostReplayEventCount){
        const GameHostReplayEvent *e=&hostReplayEvents[hostReplayEventIndex];
        u8 op=e->op,arg=e->arg,skill=0xffu;
        if(e->tick>hostReplayPhysicsTick) return;
        if(e->tick<hostReplayPhysicsTick){ hostReplayFailed=1u; return; }
        if(op<=0x0du) skill=op;
        else if(op>=REPLAY_OP_ASSIGN_LEFT_BASE && op<=REPLAY_OP_ASSIGN_LEFT_BASE+0x0du)
            skill=(u8)(op-REPLAY_OP_ASSIGN_LEFT_BASE);
        else if(op>=REPLAY_OP_ASSIGN_RIGHT_BASE && op<=REPLAY_OP_ASSIGN_RIGHT_BASE+0x0du)
            skill=(u8)(op-REPLAY_OP_ASSIGN_RIGHT_BASE);
        if(skill<SKILL_COUNT){
            if(arg>=UL_MAX_LEMS || !renderActive(arg)){ hostReplayFailed=1u; return; }
            else{
                LemState l;
                lemRead(arg,&l);
                if((op>=REPLAY_OP_ASSIGN_LEFT_BASE && op<=REPLAY_OP_ASSIGN_LEFT_BASE+0x0du && l.dir>0) ||
                   (op>=REPLAY_OP_ASSIGN_RIGHT_BASE && op<=REPLAY_OP_ASSIGN_RIGHT_BASE+0x0du && l.dir<0)){
                    hostReplayFailed=1u; return;
                }
                if(!tryAssignSkill(&l,skill)){ hostReplayFailed=1u; return; }
                lemWrite(arg,&l);
                updateRender(arg,&l);
            }
        }else if(op==REPLAY_OP_SPAWNINT) replayApplySpawnInterval(arg);
        else if(op==REPLAY_OP_NUKE) replayNuke();
        else{ hostReplayFailed=1u; return; }
        hostReplayEventIndex++;
    }
}
#endif

static void physicsTickCore(void){
    u8 i;
    if(paused) return;

    physicsSolidInvalidate();

    if(spawned<levelMeta.initial){
        if(!releaseClock){ spawnLem(); releaseClock=(u8)(releaseTicksActive-1u); }
        else releaseClock--;
    }

    if(replayActive()) replayApplyCurrentTick();
#ifdef MEGALEMMINGS_HOST
    else if(hostReplayEvents && !hostReplayFailed) hostReplayApplyCurrentTick();
#endif

    /* Replay assignments can create a blocker on this very phyu. */
    buildBlockerMap();

    { u8 limit=activeSlotLimit();
      for(i=0;i<limit;i++) if(renderActive(i)){
        /* The non-front 57-byte HUD page is guaranteed unscanned until the
         * next Game_Draw/HUD_Publish. Borrow ten bytes for the current full
         * state so the deepest 60-lemming physics call chain does not spend
         * those bytes on the already-tight AVR stack. */
        LemState *l=(LemState *)(HUD_BackScratch()+PHYS_SCRATCH_STATE_OFF);
        u8 hz;
        lemRead(i,l);
        if(!lemActive(l)){ updateRender(i,l); continue; }
        if(isHazardDeathState(l)) tickHazardDeath(l,i);
        else if(!tickBomber(l,i)){
            switch(l->state){
                case LEM_FALLER: tickFaller(l,i); break;
                case LEM_DIGGER: tickDigger(l,i); break;
                case LEM_BASHER: tickBasher(l); break;
                case LEM_BUILDER: tickBuilder(l); break;
                case LEM_MINER: tickMiner(l); break;
                case LEM_BLOCKER: tickBlocker(l); break;
                case LEM_CLIMBER: tickClimber(l); break;
                case LEM_ASCENDER: tickAscender(l); break;
                case LEM_FLINGER: tickFlinger(l,i); break;
                case LEM_PLATFORMER: tickPlatformer(l); break;
                case LEM_CUBER: tickCuber(l,i); break;
                case LEM_BATTER: tickBatter(l,i); break;
                default:
                    { s8 oldDir;
                      /* Source blocker force precedes both Runner cycles.
                       * The turn itself does not consume a walking step. */
                      if(blockerTurnsWalker(l,i)) l->dir=(s8)-l->dir;
                      oldDir=l->dir;
                      tickWalker(l,i);
                      /* Lix Runner performs a second Walker cycle only if the
                       * first cycle neither changed action nor turned around. */
                      if(lemActive(l) && l->state==LEM_WALKER &&
                         (l->timer&LEM_TIMER_RUNNER) && l->dir==oldDir)
                          tickWalker(l,i);
                    }
                    break;
            }
            if(lemActive(l)){
                normalizeLemPosition(l);
                hz=World_HazardAt((u16)l->x,(u16)l->y);
                if(hz==WORLD_HAZARD_WATER || hz==WORLD_HAZARD_FIRE) startHazardDeath(l,hz);
                else {
                    s8 flingX=0,flingY=0;
                    u8 triggered=World_TriggeredAt((u16)l->x,(u16)l->y,replayTick,l->dir,&flingX,&flingY);
                    if(triggered==WORLD_TRIGGERED_MUNCHER) killLem(l,i);
                    else if(triggered==WORLD_TRIGGERED_FLINGER){
                        l->state=LEM_FLINGER;
                        if(flingX) l->dir=(flingX<0)?-1:1;
                        l->work=(u8)flingX; l->fallSpeed=(u8)flingY;
                        l->fallen=FLINGER_TUMBLER_BIT; l->frame=0u;
                    }
                }

                /* Lix processes goal encounters after the current job and
                 * after hazards. Platformers may therefore enter an exit
                 * without first returning to Walker. Broader busy-worker goal
                 * projection over-triggers in this half-scale world, so keep
                 * this to the replay-proven Platformer case. */
                if(lemActive(l) && l->state==LEM_PLATFORMER){
                    u8 ex=atExit(l);
                    if(ex) saveLem(l,i,ex);
                }
            }
        }
        lemWrite(i,l);
        updateRender(i,l);
      }
    }

    replayTick++;
#ifdef MEGALEMMINGS_HOST
    if(hostReplayEvents) hostReplayPhysicsTick++;
#endif

    if(spawned>=levelMeta.initial &&
       (u8)(saved+dead+terminalBlockerCount())>=levelMeta.initial){
        if(Link_Active()) finishLink();
        else finishSolo(saved>=levelMeta.required);
        return;
    }

    if(advanceLevelTimer()){
        if(Link_Active()) finishLink();
        else finishSolo(saved>=levelMeta.required);
    }
}

static void applyLinkFrame(const LinkFrame *f){
    if(!f) return;
    if(f->action==LINK_ACTION_ASSIGN){
        if(f->target<UL_MAX_LEMS && f->value<SKILL_COUNT && renderActive(f->target)){
            LemState l;
            lemRead(f->target,&l);
            if(tryAssignSkillForPlayer(&l,f->value,f->player)){
                lemWrite(f->target,&l);
                updateRender(f->target,&l);
            }
        }
    }else if(f->action==LINK_ACTION_RATE){
        nudgeReleaseRate(f->value?1:-1);
    }
}

/* Return 1 only when a deterministic logic tick actually advances. LinkCore
 * captures input on its independent 15 Hz wall clock and exposes a tick only
 * when both Pair14 words are resident. Cable and UzeNet then execute P1 and P2
 * commands in canonical order before identical physics. */
static u8 __attribute__((noinline)) applyLinkInputs(void){
    LinkFrame p0,p1;
    if(!Link_GetFrame(0,&p0) || !Link_GetFrame(1,&p1)) return 0;
    if(p0.action==LINK_ACTION_QUIT || p1.action==LINK_ACTION_QUIT){
        Link_Stop();
        restoreProfileLevel();
        previewReady=0u;
        gameMode=GAME_TITLE;
        Audio_SetScene(AUDIO_SCENE_MENU,0);
        Audio_Play(AUDIO_SFX_UI_BACK);
        return 2;
    }
    applyLinkFrame(&p0);
    applyLinkFrame(&p1);
    return 1u;
}

static u8 __attribute__((noinline)) physicsTick(void){
    if(paused) return 0;
    if(Link_Active()){
        u8 result;
        if(!Link_FrameReady()) return 0;
        result=applyLinkInputs();
        if(result!=1u) return result==2u;
    }
    physicsTickCore();
    if(Link_Active()){ previewAge=0u; Link_Advance(); }
    return 1;
}

static s8 findAtScreen(s8 sx,s8 sy){
    u8 i;
    s8 best=-1;
    u8 bestD=10;
    { u8 limit=activeSlotLimit();
      for(i=0;i<limit;i++) if(renderActive(i)){
        s16 lx=screenOffset(renderX(i),cameraX,levelMeta.width,torusX());
        s16 ly=(s16)(screenOffset(renderY(i),cameraY,levelMeta.height,torusY())-3);
        s16 dx=lx-sx; if(dx<0) dx=-dx;
        s16 dy=ly-sy; if(dy<0) dy=-dy;
        u8 d=(u8)(dx+dy);
        if(d<bestD && d<=6){ best=(s8)i; bestD=d; }
      }
    }
    return best;
}

void __attribute__((noinline)) Game_HandleInput(void){
    s16 cx=cameraX;
    s16 cy=cameraY;
    s8 cursorX,cursorY;

    if(Link_Active()) Link_Poll();
    if(Link_Active() && Link_Status()==LINK_STATUS_ERROR && gameMode==GAME_PLAY){
        gameMode=GAME_LOADING;
        worldLoadPending=0u;
    }

    /* One pointer model everywhere: mouse motion and joypad D-pad both move
     * the same persistent cursor. A connected mouse no longer disables the
     * joypad fallback, so either device can take over at any time. */
    if(gameMode!=GAME_LOADING) Input_updateCursor();
    cursorX=Input_cursorX();
    cursorY=Input_cursorY();
    if(gameMode==GAME_LEVEL_SELECT)
        titleScrollClock=(u16)((titleScrollClock&GAME_TIMER_ACTIVE)|
                               ((titleScrollClock+1u)&GAME_TIMER_SECONDS_MASK));

    if(gameMode==GAME_TITLE){
        u8 hover=titleChoiceFromCursor(cursorY);
        u8 activate=0u;
        /* previewReady is still the zero-SRAM controls-page flag, but the
         * front page is now a conventional menu rather than a set of secret
         * button shortcuts. */
        if(previewReady){
            if(Input_primaryPressed() || Input_pressed(INPUT_START) ||
               Input_pressed(INPUT_B) || Input_mouseRightPressed()){
                previewReady=0u;
                Audio_Play(AUDIO_SFX_UI_BACK);
            }
            return;
        }

        if(menuChoice>=TITLE_CHOICE_COUNT)
            menuChoice=Levels_Ready()?TITLE_CHOICE_SOLO:TITLE_CHOICE_CONTROLS;
        if(!Levels_Ready()) menuChoice=TITLE_CHOICE_CONTROLS;

        if(Input_hasMouse() && hover!=0xffu &&
           (Levels_Ready() || hover==TITLE_CHOICE_CONTROLS)){
            if(menuChoice!=hover){
                menuChoice=hover;
                Audio_Play(AUDIO_SFX_UI_MOVE);
            }
        }else if(Input_pressed(INPUT_UP)){
            titleStepChoice(-1);
            Audio_Play(AUDIO_SFX_UI_MOVE);
        }else if(Input_pressed(INPUT_DOWN)){
            titleStepChoice(1);
            Audio_Play(AUDIO_SFX_UI_MOVE);
        }

        if(Input_pressed(INPUT_A) || Input_pressed(INPUT_START)) activate=1u;
        if(Input_mouseLeftPressed() && hover==menuChoice) activate=1u;
        if(!activate) return;

        switch(menuChoice){
            case TITLE_CHOICE_SOLO:
                if(!Levels_Ready()) break;
                Link_Stop();
                enterLevelSelect(0u);
                Audio_Play(AUDIO_SFX_UI_CONFIRM);
                return;
            case TITLE_CHOICE_UZENET:
                if(!Levels_Ready() || Levels_LinkIndex()==0xffffu) break;
                Link_StartUzeNet();
                worldLoadPending=0u;
                gameMode=GAME_LOADING;
                Audio_Play(AUDIO_SFX_UI_CONFIRM);
                return;
            case TITLE_CHOICE_LINK:
                if(!Levels_Ready() || Levels_LinkIndex()==0xffffu) break;
                /* Direct cable role is negotiated like Catacombs: both peers
                 * advertise random tokens and the lower token becomes P1. Do
                 * not begin level I/O until both sides have acknowledged the
                 * role, so the title no longer asks the player to choose P1/P2. */
                Link_StartCableAuto();
                worldLoadPending=0u;
                gameMode=GAME_LOADING;
                Audio_Play(AUDIO_SFX_UI_CONFIRM);
                return;
            default:
                previewReady=1u;
                Audio_Play(AUDIO_SFX_UI_CONFIRM);
                return;
        }
        Audio_Play(AUDIO_SFX_UI_BACK);
        return;
    }

    if(gameMode==GAME_LEVEL_SELECT){
        /* Pointer controls remain primary, while shoulder buttons provide a
         * practical ten-level page step through the 591-level release pack. */
        if(Input_pressed(INPUT_B) || Input_mouseRightPressed()){
            previewReady=0u;
            gameMode=GAME_TITLE;
            Audio_SetScene(AUDIO_SCENE_MENU,0);
            Audio_Play(AUDIO_SFX_UI_BACK);
            return;
        }
        if(Input_pressed(INPUT_L)){ selectorMove(-10); return; }
        if(Input_pressed(INPUT_R)){ selectorMove(10); return; }
        if(Input_pressed(INPUT_X)){ selectorFindIncomplete(-1); return; }
        if(Input_pressed(INPUT_Y)){ selectorFindIncomplete(1); return; }
        if(Input_primaryPressed() && Input_cursorY()>=50 && Input_cursorY()<58){
            selectorFindIncomplete(Input_cursorX()<48?-1:1);
            return;
        }
        if(Input_primaryPressed() && Input_cursorY()>=58){
            s8 x=Input_cursorX();
            s8 delta=0;
            if(x<8) delta=-1;
            else if(x>=9 && x<24) delta=-10;
            else if(x>=27 && x<47){
                Audio_Play(AUDIO_SFX_UI_CONFIRM);
                requestLevel(levelIndex);
                return;
            }else if(x>=49 && x<71){
                if(selectorHasSolution()){
                    Audio_Play(AUDIO_SFX_UI_CONFIRM);
                    requestSolution(levelIndex);
                }else Audio_Play(AUDIO_SFX_FAIL);
                return;
            }else if(x>=72 && x<87) delta=10;
            else if(x>=89) delta=1;
            if(delta) selectorMove(delta);
        }
        return;
    }

    if(gameMode==GAME_LOADING){
        u8 error=loadingError();
        if(error){
            if(Input_pressed(INPUT_B) || Input_mouseRightPressed()){
                selected=-1;
                if(error==GAME_LOAD_ERROR_SELECTOR || levelIndex>=Levels_SingleCount()){
                    gameMode=GAME_TITLE;
                    Audio_SetScene(AUDIO_SCENE_MENU,0u);
                }else enterLevelSelect(0u);
                Audio_Play(AUDIO_SFX_UI_BACK);
                return;
            }
            if(Input_primaryPressed() || Input_pressed(INPUT_START)){
                u8 watch=(u8)(menuChoice==MENU_CHOICE_REPLAY);
                selected=-1;
                if(error==GAME_LOAD_ERROR_SELECTOR) enterLevelSelect(0u);
                else if(levelIndex>=Levels_SingleCount()){
                    gameMode=GAME_TITLE;
                    Audio_SetScene(AUDIO_SCENE_MENU,0u);
                }else if(watch) requestSolution(levelIndex);
                else requestLevel(levelIndex);
                Audio_Play(AUDIO_SFX_UI_CONFIRM);
                return;
            }
            return;
        }
        /* Selector-cache loading is performed by main after this loading frame
         * has been published; there are no interactive targets in this state. */
        if(selectorLoadPending) return;
        /* Both network transports acquire a canonical slot before level I/O.
         * UzeNet gets it from Room; direct UzeLink auto-negotiates P1/P2 with
         * token beacons. Discovery remains alive while loading and through the
         * common tick-0 sync, so a later-entering cable peer cannot be missed. */
        if(Link_Active() && !worldLoadPending){
            if(Input_pressed(INPUT_B) || Input_mouseRightPressed() ||
               (Link_Status()==LINK_STATUS_ERROR && Input_pressed(INPUT_START))){
                Link_Stop();
                previewReady=0u;
                gameMode=GAME_TITLE;
                Audio_SetScene(AUDIO_SCENE_MENU,0);
                Audio_Play(AUDIO_SFX_UI_BACK);
                return;
            }
            if(Link_MatchReady() && Levels_LinkIndex()!=0xffffu){
                Audio_Play(AUDIO_SFX_UI_CONFIRM);
                requestLevel(Levels_LinkIndex());
            }
        }
        return;
    }

    if(gameMode==GAME_MENU){
        u8 oldChoice=menuChoice;
        if(Input_pressed(INPUT_START) || Input_pressed(INPUT_B) || Input_mouseRightPressed()){
            gameMode=GAME_PLAY;
            Audio_Play(AUDIO_SFX_UI_BACK);
            return;
        }
        menuChoice=menuChoiceFromCursor(cursorY);
        if(menuChoice!=oldChoice) Audio_Play(AUDIO_SFX_UI_MOVE);
        if(Input_primaryPressed()){
            switch(menuChoice){
                case 0:
                    gameMode=GAME_PLAY;
                    Audio_Play(AUDIO_SFX_UI_CONFIRM);
                    break;
                case 1:
                    Audio_Play(AUDIO_SFX_UI_CONFIRM);
                    requestLevel(levelIndex);
                    break;
                case 2:
                    if(releaseRate>=releaseRateMax()) applyReleaseRate(1u);
                    else applyReleaseRate((u8)(releaseRate+1u));
                    rateNoticeFields=60u;
                    Audio_Play(AUDIO_SFX_UI_MOVE);
                    break;
                case 3:
                    speedMode^=1u;
                    physicsPhase&=(u8)~PHYS_PHASE_MASK;
                    Audio_Play(AUDIO_SFX_UI_CONFIRM);
                    break;
                case 4:
                    Audio_CycleMode();
                    (void)Progress_SetAudioMode(Audio_Mode());
                    Audio_Play(AUDIO_SFX_UI_CONFIRM);
                    break;
                case 5:
                    /* Manual nuke was previously available only to embedded
                     * WATCH streams. Expose the same deterministic operation to
                     * normal play from the pause menu. */
                    replayNuke();
                    paused=0u;
                    gameMode=GAME_PLAY;
                    Audio_Play(AUDIO_SFX_EXPLOSION);
                    break;
                default:
                    enterLevelSelect(0u);
                    Audio_Play(AUDIO_SFX_UI_BACK);
                    break;
            }
        }
        return;
    }

    if(gameMode==GAME_LINK_RESULT){
        if(Input_primaryPressed() || Input_pressed(INPUT_START) ||
           Input_pressed(INPUT_B) || Input_mouseRightPressed()){
            Link_Stop();
            restoreProfileLevel();
            previewReady=0u;
            gameMode=GAME_TITLE;
            Audio_SetScene(AUDIO_SCENE_MENU,0);
            Audio_Play(AUDIO_SFX_UI_BACK);
        }
        return;
    }

    if(gameMode==GAME_WON || gameMode==GAME_FAILED){
        if(Input_pressed(INPUT_B) || Input_mouseRightPressed()){
            enterLevelSelect(0u);
            Audio_Play(AUDIO_SFX_UI_BACK);
            return;
        }
        if(Input_primaryPressed() || Input_pressed(INPUT_START)){
            Audio_Play(AUDIO_SFX_UI_CONFIRM);
            if(gameMode==GAME_WON) requestLevel((u16)((levelIndex+1u)%availableLevels()));
            else requestLevel(levelIndex);
        }
        return;
    }

    if(Link_Active()){
        /* Pause and fast-forward are intentionally absent in lockstep. Camera,
         * cursor and skill selection stay local; only gameplay mutations are
         * queued for the next shared 15 Hz tick. */
        if(Input_pressed(INPUT_START) || Input_mouseMenuChordPressed()){
            Link_QueueAction(LINK_ACTION_QUIT,0,0);
            return;
        }
        if(Input_pressed(INPUT_B) || Input_mouseRightPressed()) selectNextAvailableSkill();
        if(Input_pressed(INPUT_L)) Link_QueueAction(LINK_ACTION_RATE,0,0);
        if(Input_pressed(INPUT_R)) Link_QueueAction(LINK_ACTION_RATE,0,1);

        if(cursorX<UL_CAMERA_EDGE) cx-=2;
        else if(cursorX>=UL_SCREEN_WIDTH-UL_CAMERA_EDGE) cx+=2;
        if(cursorY<UL_CAMERA_EDGE) cy--;
        else if(cursorY>=UL_SCREEN_HEIGHT-UL_CAMERA_EDGE) cy++;

        if(Input_primaryPressed()){
            selected=findAtScreen(cursorX,cursorY);
            if(selected>=0) Link_QueueAction(LINK_ACTION_ASSIGN,(u8)selected,currentSkill);
        }
        if(Input_pressed(INPUT_Y) && selected>=0 && renderActive((u8)selected)){
            cx=(s16)((s16)renderX((u8)selected)-(UL_SCREEN_WIDTH/2));
            cy=(s16)((s16)renderY((u8)selected)-(UL_SCREEN_HEIGHT/2));
        }
        setCameraSigned(cx,cy);
        return;
    }

    /* WATCH remains the normal simulation. Start/Select pause it without
     * destroying replay state; 4X remains available through X. Any actual
     * gameplay mutation below cancels WATCH and hands control to the player. */
    if(replayActive() && (Input_pressed(INPUT_START) || Input_pressed(INPUT_SELECT) ||
                          Input_mouseMenuChordPressed())){
        paused^=1u;
        Audio_Play(AUDIO_SFX_PAUSE);
        return;
    }

    /* Start is a real pause/menu now. Mouse-only players can reach the same
     * menu by pressing both mouse buttons together; the opening frame returns
     * before either click can assign/cycle a skill. */
    if(Input_pressed(INPUT_START) || Input_mouseMenuChordPressed()){
        paused=0;
        menuChoice=menuChoiceFromCursor(cursorY);
        gameMode=GAME_MENU;
        Audio_Play(AUDIO_SFX_PAUSE);
        return;
    }
    if(Input_pressed(INPUT_SELECT)){
        paused^=1u;
        Audio_Play(AUDIO_SFX_PAUSE);
    }
    if(Input_pressed(INPUT_B) || Input_mouseRightPressed()){
        if(replayActive()) cancelReplay();
        selectNextAvailableSkill();
    }
    /* Classic release-rate control. RATE 1 is the authored minimum speed; R
     * increases the flow and L backs it down, never slower than the level. */
    if(Input_pressed(INPUT_L)){ if(replayActive()) cancelReplay(); nudgeReleaseRate(-1); }
    if(Input_pressed(INPUT_R)){ if(replayActive()) cancelReplay(); nudgeReleaseRate(1); }

    if(cursorX<UL_CAMERA_EDGE) cx-=2;
    else if(cursorX>=UL_SCREEN_WIDTH-UL_CAMERA_EDGE) cx+=2;
    if(cursorY<UL_CAMERA_EDGE) cy--;
    else if(cursorY>=UL_SCREEN_HEIGHT-UL_CAMERA_EDGE) cy++;

    if(Input_primaryPressed()){
        if(replayActive()) cancelReplay();
        selected=findAtScreen(cursorX,cursorY);
        if(selected>=0){
            LemState l;
            u8 idx=(u8)selected;
            lemRead(idx,&l);
            if(tryAssignSkill(&l,currentSkill)){
                lemWrite(idx,&l);
                updateRender(idx,&l);
            }
        }
    }

    if(Input_pressed(INPUT_Y) && selected>=0 && renderActive((u8)selected)){
        cx=(s16)((s16)renderX((u8)selected)-(UL_SCREEN_WIDTH/2));
        cy=(s16)((s16)renderY((u8)selected)-(UL_SCREEN_HEIGHT/2));
    }

    setCameraSigned(cx,cy);
}

static void drawOneHatch(u8 index){
    const LevelHatch *h=&levelMeta.hatches[index];
    s16 sx=screenOffset(h->x,cameraX,levelMeta.width,torusX());
    s16 sy=screenOffset(Level_HatchY(&levelMeta,index),cameraY,levelMeta.height,torusY());
    /* Keep foreground hatches on their final stable frame. Pass 28's four-step
     * opening animation was visually confusable with HUD/tile corruption on
     * hardware and added startup-only drawing churn. */
    u8 f=3u;
    u8 edge=index&1u?C_LIGHTBLUE:C_GRAY;
    if(sx<-7||sx>UL_SCREEN_WIDTH+7||sy<-8||sy>UL_SCREEN_HEIGHT+2) return;
    FB_FillRect((s16)(sx-5),(s16)(sy-8),11,6,C_DARKGRAY);
    FB_HLine((s16)(sx-4),(s16)(sy-7),9,edge);
    FB_FillRect((s16)(sx-4),(s16)(sy-6),9,4,C_BLACK);
    if(f==0u){
        FB_FillRect((s16)(sx-3),(s16)(sy-6),7,4,C_GRAY);
        FB_VLine(sx,(s16)(sy-6),4,C_DARKGRAY);
    }else if(f==1u){
        FB_FillRect((s16)(sx-3),(s16)(sy-6),2,4,C_GRAY);
        FB_FillRect((s16)(sx+2),(s16)(sy-6),2,4,C_GRAY);
    }else if(f==2u){
        FB_VLine((s16)(sx-3),(s16)(sy-6),4,C_GRAY);
        FB_VLine((s16)(sx+3),(s16)(sy-6),4,C_GRAY);
    }
    FB_Pixel(sx,(s16)(sy-7),((visualClock>>3)&1u)?C_YELLOW:C_LIGHTGREEN);
}

static void drawHatches(void){
    u8 i,n=Level_HatchCount(&levelMeta)>LEVEL_MAX_HATCHES?LEVEL_MAX_HATCHES:Level_HatchCount(&levelMeta);
    for(i=0;i<n;i++) drawOneHatch(i);
}

static void drawOneExit(u8 index){
    const LevelExit *g=&levelMeta.exits[index];
    s16 sx=screenOffset(g->x,cameraX,levelMeta.width,torusX());
    s16 sy=screenOffset(Level_ExitY(&levelMeta,index),cameraY,levelMeta.height,torusY());
    u8 f=(u8)((visualClock>>2)&3u);
    u8 portal=(f==0u)?C_LIGHTGREEN:(f==1u)?C_YELLOW:(f==2u)?C_LIGHTBLUE:C_WHITE;
    s8 rise=(s8)(f-1u);
    if(sx<-8||sx>UL_SCREEN_WIDTH+8||sy<-12||sy>UL_SCREEN_HEIGHT+4) return;
    FB_VLine((s16)(sx-5),(s16)(sy-9),10,C_DARKGRAY);
    FB_VLine((s16)(sx+5),(s16)(sy-9),10,C_DARKGRAY);
    FB_HLine((s16)(sx-5),(s16)(sy-9),11,index&1u?C_LIGHTBLUE:C_GRAY);
    FB_HLine((s16)(sx-4),(s16)(sy-8),9,C_WHITE);
    FB_FillRect((s16)(sx-3),(s16)(sy-7),7,8,C_BLACK);
    FB_HLine((s16)(sx-2),(s16)(sy-1-rise),5,portal);
    FB_HLine((s16)(sx-1),(s16)(sy-4-rise),3,(f&1u)?C_LIGHTBLUE:C_LIGHTGREEN);
    FB_Pixel(sx,(s16)(sy-7+((f+index)&1u)),C_WHITE);
}

static void drawExits(void){
    u8 i,n=Level_ExitCount(&levelMeta)>LEVEL_MAX_EXITS?LEVEL_MAX_EXITS:Level_ExitCount(&levelMeta);
    for(i=0;i<n;i++) drawOneExit(i);
}

static void drawBombMark(const LemState *l,s16 x,s16 y){
    if(!(l->flags&LEM_FLAG_BOMBER)) return;
    if((l->timer&3u)<2u) FB_Pixel(x,(s16)(y-8),C_RED);
    else FB_Pixel(x,(s16)(y-8),C_YELLOW);
}

static const u8 PROGMEM lemHairColors[4]={C_LIGHTGREEN,C_YELLOW,C_RED,C_WHITE};
static const u8 PROGMEM lemBodyColors[4]={C_LIGHTBLUE,C_YELLOW,C_RED,C_WHITE};
static u8 lemHairColor(u8 idx){
    if(Link_Active()) return idx>=30u?C_YELLOW:C_LIGHTGREEN;
    return pgm_read_byte(&lemHairColors[idx&3u]);
}
static u8 lemBodyColor(u8 idx){
    if(Link_Active()) return idx>=30u?C_RED:C_LIGHTBLUE;
    return pgm_read_byte(&lemBodyColors[idx&3u]);
}

static void drawLem(const LemState *l,u8 idx){
    s16 x=screenOffset((u16)l->x,cameraX,levelMeta.width,torusX());
    s16 y=screenOffset((u16)l->y,cameraY,levelMeta.height,torusY());
    s8 lean=(l->state==LEM_WALKER && (l->frame&1u))?l->dir:0;
    u8 hair=lemHairColor(idx),body=lemBodyColor(idx);
    if(x<-7||x>UL_SCREEN_WIDTH+7||y<-2||y>UL_SCREEN_HEIGHT+7) return;

    if(selected==(s8)idx){
        FB_Pixel((s16)(x-3),(s16)(y-7),C_YELLOW);
        FB_Pixel((s16)(x+3),(s16)(y-7),C_YELLOW);
        FB_Pixel((s16)(x-3),(s16)(y+1),C_YELLOW);
        FB_Pixel((s16)(x+3),(s16)(y+1),C_YELLOW);
    }
    drawBombMark(l,x,y);

    if(l->state==LEM_DROWNER){
        u8 bob=(u8)(l->frame&1u);
        FB_HLine((s16)(x-2),(s16)(y-2+bob),5,C_LIGHTBLUE);
        FB_Pixel(x,(s16)(y-4+bob),hair);
        FB_HLine((s16)(x-1),(s16)(y-3+bob),3,C_BEIGE);
        FB_Pixel((s16)(x-2),(s16)(y-1+bob),C_LIGHTBLUE);
        FB_Pixel((s16)(x+2),(s16)(y-1+bob),C_LIGHTBLUE);
        return;
    }

    if(l->state==LEM_BURNER){
        FB_Pixel(x,(s16)(y-5),C_YELLOW);
        FB_Pixel((s16)(x-1),(s16)(y-4),C_ORANGE);
        FB_Pixel((s16)(x+1),(s16)(y-4),C_RED);
        FB_HLine((s16)(x-1),(s16)(y-3),3,C_BEIGE);
        FB_Pixel(x,(s16)(y-2),C_ORANGE);
        FB_Pixel((s16)(x+((l->frame&1u)?1:-1)),(s16)(y-1),C_YELLOW);
        return;
    }

    if(l->state==LEM_FLINGER){
        FB_Pixel(x,(s16)(y-5),hair);
        FB_HLine((s16)(x-1),(s16)(y-4),3,C_BEIGE);
        FB_HLine((s16)(x-1),(s16)(y-3),3,body);
        FB_HLine((s16)(x-3),(s16)(y-2),7,C_BEIGE);
        FB_Pixel((s16)(x-2),(s16)(y-1),body);
        FB_Pixel((s16)(x+2),(s16)(y-1),body);
        return;
    }

    if(l->state==LEM_FALLER){
        if((l->flags&LEM_FLAG_FLOATER) && l->fallen>=UL_FLOATER_OPEN_FALL){
            FB_HLine((s16)(x-3),(s16)(y-7),7,C_PINK);
            FB_Pixel((s16)(x-2),(s16)(y-6),C_WHITE);
            FB_Pixel(x,(s16)(y-6),C_WHITE);
            FB_Pixel((s16)(x+2),(s16)(y-6),C_WHITE);
        }
        FB_Pixel(x,(s16)(y-5),hair);
        FB_HLine((s16)(x-1),(s16)(y-4),3,C_BEIGE);
        FB_Pixel(x,(s16)(y-3),body);
        FB_HLine((s16)(x-2),(s16)(y-2),5,body);
        FB_Pixel((s16)(x-1),(s16)(y-1),C_BEIGE);
        FB_Pixel((s16)(x+1),(s16)(y-1),C_BEIGE);
        return;
    }

    if(l->state==LEM_DIGGER){
        FB_Pixel(x,(s16)(y-5),hair);
        FB_HLine((s16)(x-1),(s16)(y-4),3,C_BEIGE);
        FB_HLine((s16)(x-1),(s16)(y-3),3,body);
        FB_HLine((s16)(x-2),(s16)(y-2),5,C_ORANGE);
        FB_Pixel(x,(s16)(y-1),C_GRAY);
        FB_HLine((s16)(x-2),y,5,C_GRAY);
        return;
    }

    if(l->state==LEM_BASHER){
        s16 tx=(s16)(x+l->dir*3);
        FB_Pixel(x,(s16)(y-5),hair);
        FB_HLine((s16)(x-1),(s16)(y-4),3,C_BEIGE);
        FB_HLine((s16)(x-1),(s16)(y-3),3,body);
        FB_Pixel((s16)(x+l->dir),(s16)(y-2),C_BEIGE);
        FB_HLine(l->dir>0?(s16)(x+1):tx,(s16)(y-2),3,C_ORANGE);
        FB_Pixel(tx,(s16)(y-3),C_GRAY);
        FB_Pixel(x,(s16)(y-1),C_BEIGE);
        return;
    }

    if(l->state==LEM_BUILDER){
        FB_Pixel(x,(s16)(y-5),hair);
        FB_HLine((s16)(x-1),(s16)(y-4),3,C_BEIGE);
        FB_HLine((s16)(x-1),(s16)(y-3),3,body);
        FB_HLine(l->dir>0?(s16)(x+1):(s16)(x-4),y,4,C_ORANGE);
        FB_Pixel((s16)(x+l->dir*2),(s16)(y-2),C_BEIGE);
        return;
    }

    if(l->state==LEM_PLATFORMER){
        FB_Pixel(x,(s16)(y-5),hair);
        FB_HLine((s16)(x-1),(s16)(y-4),3,C_BEIGE);
        FB_HLine((s16)(x-1),(s16)(y-3),3,body);
        FB_HLine(l->dir>0?(s16)(x+1):(s16)(x-4),(s16)(y+1),4,C_ORANGE);
        FB_Pixel((s16)(x+l->dir*2),(s16)(y-2),C_BEIGE);
        return;
    }

    if(l->state==LEM_BATTER){
        s16 bx=(s16)(x+l->dir*4);
        FB_Pixel(x,(s16)(y-5),hair);
        FB_HLine((s16)(x-1),(s16)(y-4),3,C_BEIGE);
        FB_HLine((s16)(x-1),(s16)(y-3),3,body);
        FB_HLine(l->dir>0?(s16)(x+1):bx,(s16)(y-3),4,C_ORANGE);
        FB_Pixel(bx,(s16)(y-4),C_BEIGE);
        return;
    }

    if(l->state==LEM_CUBER){
        FB_HLine((s16)(x-3),(s16)(y-6),7,C_BEIGE);
        FB_HLine((s16)(x-3),(s16)(y-1),7,C_BEIGE);
        FB_VLine((s16)(x-3),(s16)(y-6),6,C_BEIGE);
        FB_VLine((s16)(x+3),(s16)(y-6),6,C_BEIGE);
        FB_Pixel(x,(s16)(y-4),hair);
        return;
    }

    if(l->state==LEM_MINER){
        s16 tx=(s16)(x+l->dir*3);
        FB_Pixel(x,(s16)(y-5),hair);
        FB_HLine((s16)(x-1),(s16)(y-4),3,C_BEIGE);
        FB_HLine((s16)(x-1),(s16)(y-3),3,body);
        FB_Pixel(tx,(s16)(y-1),C_GRAY);
        FB_Pixel((s16)(x+l->dir*2),(s16)(y-2),C_ORANGE);
        FB_Pixel((s16)(x+l->dir),(s16)(y-1),C_ORANGE);
        return;
    }

    if(l->state==LEM_BLOCKER){
        FB_Pixel(x,(s16)(y-5),hair);
        FB_HLine((s16)(x-1),(s16)(y-4),3,C_BEIGE);
        FB_HLine((s16)(x-1),(s16)(y-3),3,body);
        FB_HLine((s16)(x-4),(s16)(y-2),9,C_BEIGE);
        FB_Pixel(x,(s16)(y-1),body);
        return;
    }

    if(l->state==LEM_CLIMBER){
        FB_Pixel((s16)(x+l->dir),(s16)(y-5),hair);
        FB_HLine((s16)(x-1),(s16)(y-4),3,C_BEIGE);
        FB_VLine(x,(s16)(y-3),3,body);
        FB_Pixel((s16)(x+l->dir*2),(s16)(y-3),C_BEIGE);
        FB_Pixel((s16)(x+l->dir),(s16)(y-1),C_BEIGE);
        return;
    }

    if(l->timer&LEM_TIMER_RUNNER){
        FB_Pixel((s16)(x-l->dir*3),(s16)(y-3),C_GRAY);
        FB_Pixel((s16)(x-l->dir*4),(s16)(y-2),C_DARKGRAY);
    }
    FB_Pixel((s16)(x+lean),(s16)(y-5),hair);
    FB_HLine((s16)(x-1+lean),(s16)(y-4),3,C_BEIGE);
    FB_Pixel((s16)(x+l->dir+lean),(s16)(y-4),C_BLACK);
    FB_HLine((s16)(x-1),(s16)(y-3),3,body);
    FB_Pixel(x,(s16)(y-2),body);
    if(l->frame&1u){
        FB_Pixel((s16)(x-l->dir),(s16)(y-1),C_BEIGE);
        FB_Pixel((s16)(x+l->dir),y,C_BEIGE);
    }else{
        FB_Pixel((s16)(x+l->dir),(s16)(y-1),C_BEIGE);
        FB_Pixel((s16)(x-l->dir),y,C_BEIGE);
    }
}

/* Rebase on a fresh draw copy every time. Deliberately restrict the initial
 * preview to one ordinary flat-ground Walker step. Never dispatch actor,
 * exit, gadget, terrain, skill, audio or timer interactions. */
static void __attribute__((noinline)) previewWalker(LemState *l){
    WorldSolidProbe probe;
    s16 nx;
    u8 h;
    if(gameMode!=GAME_PLAY || paused || !Link_Connected() || previewAge<2u || previewAge>=8u ||
       l->state!=LEM_WALKER || (l->flags&(LEM_FLAG_BOMBER|LEM_FLAG_SHRUGGER2)) ||
       (l->timer&LEM_TIMER_RUNNER)) return;
    nx=(s16)(l->x+l->dir);
    if(nx<1 || nx>=(s16)(levelMeta.width-1u) || l->y<4 || l->y>=(s16)(levelMeta.height-1u)) return;
    World_ProbeInit(&probe);
    if(!World_ProbeSolid(&probe,(u16)l->x,(s16)(l->y+1)) ||
       !World_ProbeSolid(&probe,(u16)nx,(s16)(l->y+1))) return;
    for(h=0u;h<5u;h++) if(World_ProbeSolid(&probe,(u16)nx,(s16)(l->y-h))) return;
    __asm__ volatile(".global network_preview_draw\nnetwork_preview_draw:" ::: "memory");
    l->x=nx; l->frame++;
}

static void drawRenderLem(u8 idx){
    const LemRender *r=&renderLems[idx];
    u16 wx=renderX(idx),wy=renderY(idx);
    s16 sx=screenOffset(wx,cameraX,levelMeta.width,torusX());
    s16 sy=screenOffset(wy,cameraY,levelMeta.height,torusY());
    LemState l;
    u8 c,p;
    /* Reject from the compact four-byte render record before reconstructing
     * the temporary ten-byte draw state. This is the common path whenever a
     * large level has lemmings outside the 96x64 viewport. */
    if(sx<-7||sx>UL_SCREEN_WIDTH+7||sy<-2||sy>UL_SCREEN_HEIGHT+7) return;
#ifdef MEGALEMMINGS_HOST
    hostDrawStateBuilds++;
#endif
    c=r->coord; p=r->pose;
    l.x=(s16)wx;
    l.y=(s16)wy;
    l.state=renderState(idx);
    l.dir=renderDir(idx);
    l.frame=renderFrame(idx);
    l.flags=0;
    if(c&LEM_RENDER_BOMBER) l.flags|=LEM_FLAG_BOMBER;
    if(c&LEM_RENDER_WALK_HOLD) l.flags|=LEM_FLAG_SHRUGGER2;
    if(c&LEM_RENDER_FLOATER_OPEN) l.flags|=LEM_FLAG_FLOATER;
    l.fallSpeed=0;
    l.fallen=(c&LEM_RENDER_FLOATER_OPEN)?UL_FLOATER_OPEN_FALL:0;
    l.timer=(u8)((visualClock&3u)|((p&LEM_RENDER_RUNNER)?LEM_TIMER_RUNNER:0u));
    l.work=0;
    previewWalker(&l);
    drawLem(&l,idx);
}

static void drawCursor(void){
    s16 x,y;
    if(!Input_cursorVisible()) return;
    x=Input_cursorX(); y=Input_cursorY();
    /* Cursor coordinates are always framebuffer coordinates. The 224x16 HUD
     * above the bitmap is intentionally not pointer-addressable. */
    FB_Pixel(x,y,C_WHITE);
    FB_Pixel(x,(s16)(y+1),C_WHITE);
    FB_Pixel(x,(s16)(y+2),C_WHITE);
    FB_Pixel((s16)(x+1),(s16)(y+1),C_WHITE);
    FB_Pixel((s16)(x+2),(s16)(y+2),C_WHITE);
    FB_Pixel((s16)(x+1),(s16)(y+2),C_BLACK);
    FB_Pixel((s16)(x+2),(s16)(y+3),C_BLACK);
}

static void centerTextP(s16 y,const char *s,u8 color){
    s16 x=(s16)((UL_SCREEN_WIDTH-Font_WidthP(s))/2);
    if(x<0) x=0;
    Font_TextP(x,y,s,color);
}
static void centerText(s16 y,const char *s,u8 color){
    s16 x=(s16)((UL_SCREEN_WIDTH-Font_Width(s))/2);
    if(x<0) x=0;
    Font_Text(x,y,s,color);
}

static u8 hazardAnimationEnabled(void){
    /* 4x has no spare non-physics fields, and link play prioritizes transport +
     * deterministic simulation timing. Both retain the baked static hazards. */
    return (u8)(World_HasHazards() && !Link_Active() && !speedMode && !Input_held(INPUT_X));
}

static const char PROGMEM skillNoticeLabels[SKILL_COUNT][24]={
    "CLIMB VERTICAL WALLS","FLOAT DOWN SAFELY","EXPLODE AND CLEAR LAND",
    "BLOCK AND TURN WALKERS","BUILD STAIRS UPWARD","DIG SIDEWAYS",
    "DIG DIAGONALLY DOWN","DIG STRAIGHT DOWN","TURN OR STOP WORK",
    "JUMP OVER GAPS","RUN FASTER","BUILD A FLAT BRIDGE",
    "BAT OTHER WALKERS","BUILD A SOLID CUBE"
};
static void __attribute__((noinline)) drawSkillNotice(void){
    if(!skillNoticeFields || gameMode!=GAME_PLAY) return;
    FB_FillRect(0,0,UL_SCREEN_WIDTH,7,C_BLACK);
    Font_TextP(2,1,skillNoticeLabels[currentSkill],(skillNoticeFields&8u)?C_WHITE:C_YELLOW);
}

static void drawGameplayScene(u8 showCursor){
    u8 i,statusY=(showCursor && skillNoticeFields)?8u:1u;
    World_ReadViewport(cameraX,cameraY,displayBuffer);
    if(hazardAnimationEnabled())
        World_DrawHazardAnimation(cameraX,cameraY,displayBuffer,(u8)(visualClock>>2));
    drawHatches();
    drawExits();
    { u8 limit=activeSlotLimit();
      for(i=0;i<limit;i++) if(renderActive(i)) drawRenderLem(i);
    }
    if(showCursor) drawSkillNotice();
    /* Keep transient status messages below the seven-line skill description. */
    if(rateNoticeFields){
        FB_FillRect(1,statusY,31,7,C_BLACK);
        Font_TextP(3,(s16)(statusY+1u),PSTR("RATE"),C_YELLOW);
        Font_Number(23,(s16)(statusY+1u),releaseRate,1,C_WHITE);
    }
    if(Link_Active() && !Link_Connected()){
        FB_FillRect(1,statusY,45,7,C_BLACK);
        if(Link_Mode()==LINK_MODE_UZENET) Font_TextP(3,(s16)(statusY+1u),PSTR("NET WAIT"),C_YELLOW);
        else Font_TextP(3,(s16)(statusY+1u),Link_Player()?PSTR("P2 WAIT"):PSTR("P1 WAIT"),C_YELLOW);
    }
    if(speedMode || Input_held(INPUT_X)){
        FB_FillRect((s16)(UL_SCREEN_WIDTH-14),statusY,13,7,C_BLACK);
        Font_TextP((s16)(UL_SCREEN_WIDTH-12),(s16)(statusY+1u),PSTR("4X"),C_YELLOW);
    }
    if(showCursor) drawCursor();
}

static void drawGameplay(void){ drawGameplayScene(1); }

#ifndef MEGALEMMINGS_TITLE_CROWD
#define MEGALEMMINGS_TITLE_CROWD 3
#endif
#if MEGALEMMINGS_TITLE_CROWD > 9
#error MEGALEMMINGS_TITLE_CROWD must be 0..9
#endif
static const u8 PROGMEM titleCrowdOffsets[9]={0,13,27,39,54,66,79,91,104};

static void drawTitleWalker(s16 x,s16 footY,u8 frame,u8 alt){
    u8 hair=alt?C_YELLOW:C_LIGHTGREEN;
    u8 body=alt?C_WHITE:C_LIGHTBLUE;
    /* Tiny procedural lemming: green/yellow hair, face, tunic and a two-frame
     * stride. No title sprite assets or RAM animation state are required. */
    FB_Pixel(x,(s16)(footY-6),hair);
    FB_HLine((s16)(x-1),(s16)(footY-5),3,hair);
    FB_Pixel(x,(s16)(footY-4),C_BEIGE);
    FB_HLine((s16)(x-1),(s16)(footY-3),3,body);
    FB_HLine((s16)(x-1),(s16)(footY-2),3,body);
    if(frame&1u){
        FB_Pixel((s16)(x-1),(s16)(footY-1),C_BEIGE);
        FB_Pixel((s16)(x+1),footY,C_BEIGE);
    }else{
        FB_Pixel((s16)(x+1),(s16)(footY-1),C_BEIGE);
        FB_Pixel((s16)(x-1),footY,C_BEIGE);
    }
}

static void drawTitleCrowd(void){
    u8 i;
    u16 travel=(u16)(UL_SCREEN_WIDTH+20u);
    u16 clock=(u16)(visualClock>>1);
    FB_HLine(0,62,UL_SCREEN_WIDTH,C_LIGHTGREEN);
    FB_FillRect(0,63,UL_SCREEN_WIDTH,1,C_BLACK);
    for(i=0;i<(u8)MEGALEMMINGS_TITLE_CROWD;i++){
        u16 pos=(u16)((clock+pgm_read_byte(&titleCrowdOffsets[i]))%travel);
        s16 x=(s16)pos-8;
        drawTitleWalker(x,61u,(u8)((visualClock>>2)+i),(u8)(i==4u));
    }
}

static void drawTitleMenuEntry(u8 choice,s16 y,const char *label,u8 color,u8 enabled){
    u8 selected=(u8)(menuChoice==choice);
    if(selected) FB_FillRect(14,(s16)(y-1),68,7,C_BLACK);
    Font_TextP(18,y,selected?PSTR(">"):PSTR(" "),enabled?C_WHITE:C_GRAY);
    Font_TextP(25,y,label,enabled?(selected?C_WHITE:color):C_GRAY);
}

static void drawTitle(void){
    s16 x;
    FB_Clear(C_DARKBLUE);
    if(previewReady){
        FB_FillRect(5,2,86,58,C_BLACK);
        centerTextP(4,PSTR("CONTROLS"),C_YELLOW);
        Font_TextP(11,12,PSTR("GAME"),C_LIGHTGREEN);
        Font_TextP(24,12,PSTR("A/LMB ASSIGN"),C_WHITE);
        Font_TextP(24,18,PSTR("B/RMB SKILL"),C_WHITE);
        Font_TextP(11,26,PSTR("SPEED"),C_YELLOW);
        Font_TextP(32,26,PSTR("L/R RATE"),C_WHITE);
        Font_TextP(32,32,PSTR("X HOLD 4X"),C_WHITE);
        Font_TextP(11,40,PSTR("VIEW"),C_LIGHTBLUE);
        Font_TextP(32,40,PSTR("Y FOLLOW"),C_WHITE);
        Font_TextP(11,48,PSTR("MENU"),C_GRAY);
        Font_TextP(32,48,PSTR("SELECT PAUSE"),C_WHITE);
        Font_TextP(32,54,PSTR("START MENU"),C_WHITE);
        centerTextP(59,PSTR("A/B  BACK"),C_GRAY);
        if(Input_hasMouse()) drawCursor();
        return;
    }

    /* A compact two-line logo keeps the title independent of SD assets. */
    x=(s16)((UL_SCREEN_WIDTH-Font_Width2xP(PSTR("MEGA")))/2);
    Font_Text2xP((s16)(x+1),1,PSTR("MEGA"),C_BLACK);
    Font_Text2xP(x,0,PSTR("MEGA"),C_LIGHTGREEN);
    x=(s16)((UL_SCREEN_WIDTH-Font_Width2xP(PSTR("LEMMINGS")))/2);
    Font_Text2xP((s16)(x+1),11,PSTR("LEMMINGS"),C_BLACK);
    Font_Text2xP(x,10,PSTR("LEMMINGS"),C_YELLOW);

    if(Levels_Ready()){
        drawTitleMenuEntry(TITLE_CHOICE_SOLO,29,PSTR("SOLO"),C_LIGHTGREEN,1u);
        drawTitleMenuEntry(TITLE_CHOICE_UZENET,35,PSTR("UZENET"),C_YELLOW,1u);
        drawTitleMenuEntry(TITLE_CHOICE_LINK,41,PSTR("LINK CABLE"),C_LIGHTBLUE,1u);
        drawTitleMenuEntry(TITLE_CHOICE_CONTROLS,47,PSTR("CONTROLS"),C_GRAY,1u);
    }else{
        centerTextP(20,PSTR("DATA ERROR"),C_RED);
        switch(Levels_Error()){
            case LEVELS_ERROR_DATA_FILE: centerTextP(27,PSTR("MEGALEMM.UZE MISSING"),C_WHITE); break;
            case LEVELS_ERROR_HEADER_READ: centerTextP(27,PSTR("DATA READ FAILED"),C_WHITE); break;
            case LEVELS_ERROR_VERSION: centerTextP(27,PSTR("WRONG DATA VERSION"),C_WHITE); break;
            case LEVELS_ERROR_DIRECTORY: centerTextP(27,PSTR("BAD LEVEL DIRECTORY"),C_WHITE); break;
            default: centerTextP(27,PSTR("BAD DATA HEADER"),C_WHITE); break;
        }
        centerTextP(35,PSTR("CHECK SD / RESET"),C_GRAY);
        drawTitleMenuEntry(TITLE_CHOICE_CONTROLS,47,PSTR("CONTROLS"),C_GRAY,1u);
    }
    drawTitleCrowd();
    if(Input_hasMouse()) drawCursor();
}


static void drawScrollingLevelTitleAt(s16 y){
    const u8 left=2u, visible=(u8)(UL_SCREEN_WIDTH-4u);
    u16 w=Font_Width(levelTitle);
    u16 maxOff,phase,span;
    u16 off=0;
    if(w<=visible){
        centerText(y,levelTitle,C_WHITE);
        return;
    }
    maxOff=(u16)(w-visible);
    /* Pause at each end, then move one pixel every two 60 Hz fields. This is
     * slow enough to read while still exposing a 36-character title quickly. */
    span=(u16)(45u+maxOff*2u+45u+maxOff*2u);
    phase=span?(u16)((titleScrollClock&GAME_TIMER_SECONDS_MASK)%span):0;
    if(phase<45u) off=0;
    else if(phase<(u16)(45u+maxOff*2u)) off=(u16)((phase-45u)>>1);
    else if(phase<(u16)(90u+maxOff*2u)) off=maxOff;
    else{
        u16 back=(u16)((phase-(90u+maxOff*2u))>>1);
        off=(back>=maxOff)?0:(u16)(maxOff-back);
    }
    Font_Text((s16)left-(s16)off,y,levelTitle,C_WHITE);
}

static u8 previewBit(u8 x,u8 y){
    return (levelPreview[(u16)y*LEVEL_PREVIEW_STRIDE+(x>>3)]&(u8)(0x80u>>(x&7u)))!=0;
}

static void drawLevelPreview(void){
    const s16 x0=(s16)((UL_SCREEN_WIDTH-LEVEL_PREVIEW_W)/2),y0=28;
    u8 x,y;
    FB_FillRect((s16)(x0-1),(s16)(y0-1),LEVEL_PREVIEW_W+2u,LEVEL_PREVIEW_H+2u,C_BLACK);
    FB_HLine((s16)(x0-1),(s16)(y0-1),LEVEL_PREVIEW_W+2u,C_GRAY);
    FB_HLine((s16)(x0-1),(s16)(y0+LEVEL_PREVIEW_H),LEVEL_PREVIEW_W+2u,C_GRAY);
    FB_VLine((s16)(x0-1),(s16)(y0-1),LEVEL_PREVIEW_H+2u,C_GRAY);
    FB_VLine((s16)(x0+LEVEL_PREVIEW_W),(s16)(y0-1),LEVEL_PREVIEW_H+2u,C_GRAY);
    if(!previewReady){ centerTextP(34,PSTR("NO PREVIEW"),C_RED); return; }
    for(y=0;y<LEVEL_PREVIEW_H;y++) for(x=0;x<LEVEL_PREVIEW_W;x++)
        if(previewBit(x,y)) FB_Pixel((s16)(x0+x),(s16)(y0+y),C_GRAY);
    if(levelMeta.width && levelMeta.height){
        u8 i;
        for(i=0;i<(Level_HatchCount(&levelMeta)>LEVEL_MAX_HATCHES?LEVEL_MAX_HATCHES:Level_HatchCount(&levelMeta));i++){
            s16 hx=(s16)(x0+(u16)levelMeta.hatches[i].x*LEVEL_PREVIEW_W/levelMeta.width);
            s16 hy=(s16)(y0+(u16)Level_HatchY(&levelMeta,i)*LEVEL_PREVIEW_H/levelMeta.height);
            if(hx>=(s16)(x0+LEVEL_PREVIEW_W)) hx=(s16)(x0+LEVEL_PREVIEW_W-1);
            if(hy>=(s16)(y0+LEVEL_PREVIEW_H)) hy=(s16)(y0+LEVEL_PREVIEW_H-1);
            FB_Pixel(hx,hy,C_LIGHTGREEN);
        }
        for(i=0;i<(Level_ExitCount(&levelMeta)>LEVEL_MAX_EXITS?LEVEL_MAX_EXITS:Level_ExitCount(&levelMeta));i++){
            s16 gx=(s16)(x0+(u16)levelMeta.exits[i].x*LEVEL_PREVIEW_W/levelMeta.width);
            s16 gy=(s16)(y0+(u16)Level_ExitY(&levelMeta,i)*LEVEL_PREVIEW_H/levelMeta.height);
            if(gx>=(s16)(x0+LEVEL_PREVIEW_W)) gx=(s16)(x0+LEVEL_PREVIEW_W-1);
            if(gy>=(s16)(y0+LEVEL_PREVIEW_H)) gy=(s16)(y0+LEVEL_PREVIEW_H-1);
            FB_Pixel(gx,gy,C_YELLOW);
        }
    }
}

static void drawLevelSelect(void){
    FB_Clear(C_DARKBLUE);
    centerTextP(2,PSTR("SELECT LEVEL"),C_YELLOW);
    Font_TextP(2,9,PSTR("LEVEL"),C_GRAY);
    {
        u16 shown=(u16)(levelIndex+1u);
        u8 slashX=(shown>=100u)?35u:34u;
        Font_Number(26,9,shown,1,C_WHITE);
        Font_TextP(slashX,9,PSTR("/"),C_GRAY);
        Font_Number((u8)(slashX+5u),9,availableLevels(),1,C_WHITE);
    }
    if(levelComplete) Font_TextP(76,9,PSTR("DONE"),C_LIGHTGREEN);
    drawScrollingLevelTitleAt(16);
    centerText(22,levelAuthor,C_GRAY);
    drawLevelPreview();
    Font_TextP(2,48,PSTR("SAVE"),C_LIGHTGREEN);
    Font_Number(21,48,levelMeta.required,1,C_WHITE);
    Font_TextP(30,48,PSTR("/"),C_GRAY);
    Font_Number(35,48,levelMeta.initial,1,C_WHITE);
    Font_TextP(48,48,PSTR("DONE"),C_LIGHTGREEN);
    Font_Number(67,48,selectorCompleted,1,C_WHITE);
    Font_TextP(78,48,PSTR("/"),C_GRAY);
    Font_Number(83,48,availableLevels(),1,C_WHITE);
    Font_TextP(9,53,PSTR("X< OPEN"),C_YELLOW);
    Font_TextP(60,53,PSTR("OPEN >Y"),C_YELLOW);
    /* The two OPEN regions above jump to incomplete levels; the bottom row keeps
     * the six navigation/play targets. WATCH is gray unless a verified source
     * proof is embedded for this level. */
    Font_TextP(1,59,PSTR("<"),C_YELLOW);
    Font_TextP(12,59,PSTR("<<"),C_YELLOW);
    Font_TextP(28,59,PSTR("PLAY"),C_LIGHTGREEN);
    Font_TextP(50,59,PSTR("WATCH"),selectorHasSolution()?C_YELLOW:C_GRAY);
    Font_TextP(77,59,PSTR(">>"),C_YELLOW);
    Font_TextP(92,59,PSTR(">"),C_YELLOW);
    drawCursor();
}

static void drawGameMenu(void){
    const s16 boxX=(s16)((UL_SCREEN_WIDTH-76)/2);
    drawGameplayScene(0);
    FB_FillRect(boxX,2,76,62,C_BLACK);
    FB_HLine(boxX,2,76,C_YELLOW);
    FB_HLine(boxX,63,76,C_YELLOW);
    centerTextP(4,PSTR("PAUSED"),C_YELLOW);
    Font_TextP(27,11,PSTR("LEVEL"),C_GRAY);
    Font_Number(52,11,(u16)(levelIndex+1u),1,C_WHITE);
    Font_TextP(12,22,PSTR("SAVED"),C_LIGHTGREEN);
    Font_Number(37,22,saved,1,C_WHITE);
    Font_TextP(45,22,PSTR("/"),C_GRAY);
    Font_Number(50,22,levelMeta.required,1,C_WHITE);
    Font_TextP(14,27,menuChoice==0u?PSTR("> CONTINUE"):PSTR("  CONTINUE"),menuChoice==0u?C_WHITE:C_GRAY);
    Font_TextP(14,32,menuChoice==1u?PSTR("> RESTART"):PSTR("  RESTART"),menuChoice==1u?C_WHITE:C_GRAY);
    Font_TextP(14,37,menuChoice==2u?PSTR("> RATE"):PSTR("  RATE"),menuChoice==2u?C_WHITE:C_GRAY);
    Font_Number(48,37,releaseRate,1,menuChoice==2u?C_WHITE:C_GRAY);
    Font_TextP(14,42,menuChoice==3u?PSTR("> SPEED"):PSTR("  SPEED"),menuChoice==3u?C_WHITE:C_GRAY);
    Font_TextP(52,42,speedMode?PSTR("4X"):PSTR("1X"),menuChoice==3u?C_YELLOW:C_GRAY);
    Font_TextP(14,47,menuChoice==4u?PSTR("> AUDIO"):PSTR("  AUDIO"),menuChoice==4u?C_WHITE:C_GRAY);
    Font_TextP(50,47,Audio_Mode()==AUDIO_MODE_BOTH?PSTR("BOTH"):(Audio_Mode()==AUDIO_MODE_SFX?PSTR("SFX"):PSTR("OFF")),menuChoice==4u?C_YELLOW:C_GRAY);
    Font_TextP(14,52,menuChoice==5u?PSTR("> NUKE"):PSTR("  NUKE"),menuChoice==5u?C_RED:C_GRAY);
    Font_TextP(14,57,menuChoice==6u?PSTR("> QUIT"):PSTR("  QUIT"),menuChoice==6u?C_WHITE:C_GRAY);
    drawCursor();
}

static void drawLoading(void){
    u8 error=loadingError();
    FB_Clear(C_DARKBLUE);
    if(error){
        centerTextP(16,PSTR("LOAD ERROR"),C_RED);
        switch(error){
            case GAME_LOAD_ERROR_SELECTOR: centerTextP(28,PSTR("LEVEL LIST CACHE"),C_WHITE); break;
            case GAME_LOAD_ERROR_META: centerTextP(28,PSTR("LEVEL DIRECTORY"),C_WHITE); break;
            case GAME_LOAD_ERROR_PALETTE: centerTextP(28,PSTR("LEVEL PALETTE"),C_WHITE); break;
            case GAME_LOAD_ERROR_WORLD: {
                u8 d=World_LoadDiagnostic();
                if(d==WORLD_LOAD_DIAG_TABLE) centerTextP(28,PSTR("STREAM TABLE"),C_WHITE);
                else if(d==WORLD_LOAD_DIAG_VIS_SEEK) centerTextP(28,PSTR("VIS SEEK"),C_WHITE);
                else if(d==WORLD_LOAD_DIAG_VIS_READ) centerTextP(28,PSTR("VIS READ"),C_WHITE);
                else if(d==WORLD_LOAD_DIAG_VIS_RLE) centerTextP(28,PSTR("VIS RLE"),C_WHITE);
                else if(d==WORLD_LOAD_DIAG_SOLID_SEEK) centerTextP(28,PSTR("SOLID SEEK"),C_WHITE);
                else if(d==WORLD_LOAD_DIAG_SOLID_READ) centerTextP(28,PSTR("SOLID READ"),C_WHITE);
                else if(d==WORLD_LOAD_DIAG_SOLID_RLE) centerTextP(28,PSTR("SOLID RLE"),C_WHITE);
                else if(d==WORLD_LOAD_DIAG_STEEL_SEEK) centerTextP(28,PSTR("STEEL SEEK"),C_WHITE);
                else if(d==WORLD_LOAD_DIAG_STEEL_READ) centerTextP(28,PSTR("STEEL READ"),C_WHITE);
                else if(d==WORLD_LOAD_DIAG_STEEL_RLE) centerTextP(28,PSTR("STEEL RLE"),C_WHITE);
                else if(d==WORLD_LOAD_DIAG_TRIGGER_SEEK) centerTextP(28,PSTR("TRIGGER SEEK"),C_WHITE);
                else if(d==WORLD_LOAD_DIAG_TRIGGER_READ) centerTextP(28,PSTR("TRIGGER READ"),C_WHITE);
                else if(d==WORLD_LOAD_DIAG_TRIGGER_RLE) centerTextP(28,PSTR("TRIGGER RLE"),C_WHITE);
                else centerTextP(28,PSTR("LEVEL STREAM"),C_WHITE);
                break;
            }
            case GAME_LOAD_ERROR_SOLUTION: centerTextP(28,PSTR("WATCH DATA"),C_WHITE); break;
            default: centerTextP(28,PSTR("UNKNOWN DATA"),C_WHITE); break;
        }
        if(error==GAME_LOAD_ERROR_SELECTOR || levelIndex>=Levels_SingleCount())
            centerTextP(45,PSTR("A RETRY  B TITLE"),C_GRAY);
        else centerTextP(45,PSTR("A RETRY  B LEVELS"),C_GRAY);
        return;
    }
    if(selectorLoadPending){
        centerTextP(25,PSTR("LOADING LEVELS"),C_WHITE);
    }else if(Link_Active() && !worldLoadPending){
        if(Link_Mode()==LINK_MODE_UZENET){
            centerTextP(18,PSTR("UZENET"),C_YELLOW);
            if(Link_Status()==LINK_STATUS_CONNECTING) centerTextP(30,PSTR("CONNECTING"),C_WHITE);
            else if(Link_Status()==LINK_STATUS_WAITING_PLAYER) centerTextP(30,PSTR("WAITING PLAYER"),C_WHITE);
            else if(Link_Status()==LINK_STATUS_MATCHED) centerTextP(30,PSTR("MATCHED"),C_LIGHTGREEN);
            else centerTextP(30,PSTR("NETWORK ERROR"),C_RED);
        }else{
            centerTextP(18,PSTR("LINK CABLE"),C_LIGHTBLUE);
            if(Link_Status()==LINK_STATUS_CONNECTING) centerTextP(30,PSTR("FINDING PEER"),C_WHITE);
            else if(Link_Status()==LINK_STATUS_MATCHED)
                centerTextP(30,Link_Player()?PSTR("CONNECTED AS P2"):PSTR("CONNECTED AS P1"),C_LIGHTGREEN);
            else centerTextP(30,PSTR("LINK ERROR"),C_RED);
        }
        centerTextP(47,PSTR("B CANCEL"),C_GRAY);
    }else{
        centerTextP(21,PSTR("LOADING"),C_WHITE);
        Font_TextP(26,31,PSTR("LEVEL"),C_GRAY);
        Font_Number(52,31,(u16)(levelIndex+1u),1,C_WHITE);
        if(Link_Active()) centerTextP(41,Link_Player()?PSTR("PLAYER 2"):PSTR("PLAYER 1"),Link_Player()?C_PINK:C_LIGHTBLUE);
    }
    /* Loading has no pointer targets. Keep the shared cursor position, but do
     * not draw it until the next interactive screen. */
}

static void drawResult(u8 won){
    const s16 boxX=(s16)((UL_SCREEN_WIDTH-64)/2);
    drawGameplay();
    FB_FillRect(boxX,20,64,25,C_BLACK);
    FB_HLine(boxX,20,64,won?C_LIGHTGREEN:C_RED);
    FB_HLine(boxX,44,64,won?C_LIGHTGREEN:C_RED);
    centerTextP(24,won?PSTR("LEVEL CLEAR"):PSTR("TRY AGAIN"),won?C_LIGHTGREEN:C_RED);
    Font_TextP(22,32,PSTR("SAVED"),C_GRAY);
    Font_Number(45,32,saved,1,C_WHITE);
    Font_TextP(52,32,PSTR("/"),C_GRAY);
    Font_Number(57,32,levelMeta.required,1,C_WHITE);
    centerTextP(38,won?PSTR("A NEXT  B LEVELS"):PSTR("A RETRY B LEVELS"),C_WHITE);
}

static void drawLinkResult(void){
    u8 me=Link_Player(),other=(u8)(me^1u);
    const s16 boxX=(s16)((UL_SCREEN_WIDTH-72)/2);
    const char *msg=linkSaved[me]>linkSaved[other]?PSTR("YOU WIN"):
                    linkSaved[me]<linkSaved[other]?PSTR("YOU LOSE"):PSTR("TIE");
    u8 col=linkSaved[me]>linkSaved[other]?C_LIGHTGREEN:
           linkSaved[me]<linkSaved[other]?C_RED:C_YELLOW;
    drawGameplay();
    FB_FillRect(boxX,16,72,33,C_BLACK);
    FB_HLine(boxX,16,72,col); FB_HLine(boxX,48,72,col);
    centerTextP(20,msg,col);
    Font_TextP(18,29,PSTR("P1"),C_LIGHTBLUE); Font_Number(33,29,linkSaved[0],1,C_WHITE);
    Font_TextP(50,29,PSTR("P2"),C_PINK);      Font_Number(65,29,linkSaved[1],1,C_WHITE);
    centerTextP(39,PSTR("A/B TITLE"),C_WHITE);
}

void Game_Draw(void){
    /* Pass 49 keeps hazard-cache construction out of the pre-draw blanking
     * budget entirely. While scrolling, or on the first stable frame after a
     * scroll, the baked static hazard artwork is drawn. Game_AfterPublish()
     * builds the matching animation cache only after that completed framebuffer
     * has been published, so normal viewport SPI reads are never delayed into
     * active scanout by the one-time cache rebuild. */
    if(gameMode==GAME_PLAY || gameMode==GAME_MENU || gameMode==GAME_WON ||
       gameMode==GAME_FAILED || gameMode==GAME_LINK_RESULT){
        const u8 *skills=localSkillPool();
        HUD_Gameplay(levelIndex,saved,levelMeta.required,skills,SKILL_COUNT,currentSkill,hudSkillWindow(),
                     (u8)(paused||gameMode==GAME_MENU),0xffu,(u8)((visualClock&0x10u)!=0u),
                     Link_Active(),linkSaved[0],linkSaved[1],
                     levelTimed(),levelTimeRemaining());
    }else
        HUD_Clear();
    switch(gameMode){
        case GAME_TITLE: drawTitle(); break;
        case GAME_LEVEL_SELECT: drawLevelSelect(); break;
        case GAME_LOADING: drawLoading(); break;
        case GAME_MENU: drawGameMenu(); break;
        case GAME_WON: drawResult(1); break;
        case GAME_FAILED: drawResult(0); break;
        case GAME_LINK_RESULT: drawLinkResult(); break;
        default: drawGameplay(); break;
    }
}

/* Keep age arithmetic out of main: inlining pins its constants in saved
 * registers across every deep gameplay/loading call, spending stack all day. */
void __attribute__((noinline)) Game_DisplayFieldsElapsed(u16 fields){
    if(fields>=skillNoticeFields) skillNoticeFields=0;
    else skillNoticeFields=(u8)(skillNoticeFields-(u8)fields);
    if(fields>=8u || previewAge>=8u-(u8)fields) previewAge=8u;
    else previewAge=(u8)(previewAge+(u8)fields);
}

void __attribute__((noinline)) Game_AfterPublish(void){
    if(gameMode==GAME_TITLE || (gameMode==GAME_PLAY && !paused) || gameMode==GAME_WON ||
       gameMode==GAME_FAILED || gameMode==GAME_LINK_RESULT) visualClock++;

    /* Pass 51: main.c already holds displayFrameStartSpiBegin() across the
     * complete post-publish phase. Pass 51 additionally slices cache building
     * across several non-physics fields, preventing the first stationary field
     * from inheriting a full 96x64 trigger scan. Exit-only levels skip this path
     * completely because World_HasHazards() is false. */
    if(gameMode==GAME_PLAY && !paused && hazardAnimationEnabled() &&
       cameraX==hazardLastCameraX && cameraY==hazardLastCameraY &&
       (physicsPhase&PHYS_PHASE_MASK)!=(UL_PHYSICS_DIV-1u))
        (void)World_PrepareHazardAnimationStep(cameraX,cameraY);
    hazardLastCameraX=cameraX;
    hazardLastCameraY=cameraY;

    if(gameMode!=GAME_PLAY) return;
    if(rateNoticeFields && !replayActive()) rateNoticeFields--;
    if(Link_Active()){
        /* LinkCore owns both 15-Hz wall-clock capture and the adaptive
         * simulation clock. Cable and UzeNet therefore execute the exact same
         * deterministic frames; only their byte transports differ. */
        if(Link_Field()) physicsTick();
        return;
    }
    if(speedMode || Input_held(INPUT_X)){
        /* One 15 Hz logic tick every displayed field = 4x simulation speed,
         * without increasing the cost of an individual physics update. */
        physicsPhase&=(u8)~PHYS_PHASE_MASK;
        physicsTick();
        return;
    }
    {
        u8 phase=(u8)((physicsPhase&PHYS_PHASE_MASK)+1u);
        if(phase>=UL_PHYSICS_DIV){
            physicsPhase&=(u8)~PHYS_PHASE_MASK;
            physicsTick();
        }else physicsPhase=(u8)((physicsPhase&~PHYS_PHASE_MASK)|phase);
    }
}

u16 Game_CameraX(void){ return cameraX; }
u16 Game_CameraY(void){ return cameraY; }
u8 Game_Spawned(void){ return spawned; }
u8 Game_Saved(void){ return saved; }
u8 Game_Dead(void){ return dead; }
u8 Game_Paused(void){ return paused; }
s8 Game_Selected(void){ return selected; }
u8 Game_CurrentSkill(void){ return currentSkill; }
u8 Game_ReleaseRate(void){ return releaseRate; }
u8 Game_ReleaseTicks(void){ return releaseTicksActive; }
u8 Game_SpeedMode(void){ return speedMode; }
u16 Game_TimeRemaining(void){ return levelTimeRemaining(); }
u8 Game_SkillRemaining(u8 skill){ const u8 *skills=localSkillPool(); return skill<SKILL_COUNT?skills[skill]:0; }
u8 Game_LinkScore(u8 player){ return linkSaved[player&1u]; }
u8 Game_WorldLoadPending(void){ return worldLoadPending; }
u8 Game_SolutionRequested(void){ return replayRequested(); }
u8 Game_SolutionActive(void){ return replayActive(); }
void Game_CancelSolution(void){ cancelReplay(); }
u8 Game_SelectorLoadPending(void){ return selectorLoadPending; }
u8 __attribute__((noinline)) Game_LoadSelectorCache(void){
    u8 cached,ok;
    if(!selectorLoadPending) return (u8)(Levels_SelectorCacheReady() || gameMode==GAME_LEVEL_SELECT);
#ifdef MEGALEMMINGS_HOST
    /* Keep the bulk cache exercised by host regression tests. Real hardware
     * deliberately skips it: 591 entries require more than a thousand raw
     * partial-sector transactions, and one SD fault poisons the same session
     * that Pass 83 then tried to use for its fallback. */
    cached=Levels_CacheSelector((void *)&gameWork.selector,(u8)sizeof(SelectorWork));
#else
    cached=0u;
    Levels_InvalidateSelectorCache();
#endif
    selectorLoadPending=0u;
    if(cached) (void)selectorLoadProgressSnapshot();
    else Levels_InvalidateSelectorCache();

    /* Hardware enters the selector through the short direct directory path.
     * This is the same dependency reader that already succeeded during startup,
     * without first stressing it with the optional 591-level bulk transfer. */
    ok=refreshLevelMeta(levelIndex,1u);
    if(ok){
        selected=-1;
        gameMode=GAME_LEVEL_SELECT;
        /* Direct selector navigation needs SD access, so streamed menu music
         * stays stopped. Host/cached builds retain the old menu-music behavior. */
        if(cached) Audio_SetScene(AUDIO_SCENE_MENU,0);
    }else setLoadError(GAME_LOAD_ERROR_SELECTOR);
    return ok;
}
u16 Game_LevelIndex(void){ return levelIndex; }
u16 Game_LevelWidth(void){ return levelMeta.width; }
u16 Game_LevelHeight(void){ return levelMeta.height; }
u8 Game_LevelWrap(void){ return (u8)((torusX()?WORLD_WRAP_X:0u)|(torusY()?WORLD_WRAP_Y:0u)); }
u8 Game_Mode(void){ return gameMode; }
u8 *Game_LoadScratch(void){ return (u8 *)&gameWork; }
u8 Game_LoadScratchBytes(void){ return (u8)sizeof(gameWork); }
void Game_AcknowledgeWorldLoad(void){
    /* The buffered world loader borrows gameWork while no lemmings are active.
     * Rebuild all gameplay/render state only after the resident world is safe. */
    Game_Reset();
    worldLoadPending=0;
    selected=-1;
    gameMode=GAME_PLAY;
    Audio_SetScene(AUDIO_SCENE_GAME,(u8)levelIndex);
    if(Link_Active()) Link_BeginGameplay();
}
void Game_ReportLoadError(u8 reason){ setLoadError(reason); }
const LemState *Game_Lem(u8 i){
#ifdef MEGALEMMINGS_HOST
    return i<UL_MAX_LEMS?&hostLemStore[i]:0;
#else
    (void)i;
    return 0;
#endif
}

#ifdef MEGALEMMINGS_HOST
u16 Game_HostSelectorCompleted(void){ return selectorCompleted; }
u8 Game_HostLoadingError(void){ return loadingError(); }
void Game_HostEnterSelector(void){ enterLevelSelect(0u); }
void Game_HostSetCamera(u16 x,u16 y){ setCameraSigned((s16)x,(s16)y); }
void Game_HostPhysicsTick(void){ physicsTick(); }
void Game_HostSetLem(u8 i,s16 x,s16 y,s8 dir,u8 state){
    LemState l;
    if(i>=UL_MAX_LEMS) return;
    memset(&l,0,sizeof(l));
    l.x=x; l.y=y; l.dir=dir; l.state=state;
    lemWrite(i,&l);
    updateRender(i,&l);
    spawned=levelMeta.initial;
}
void Game_HostSetLemDynamics(u8 i,u8 fallSpeed,u8 fallen,u8 work,u8 flags,u8 timer){
    LemState l;
    if(i>=UL_MAX_LEMS || !renderActive(i)) return;
    lemRead(i,&l);
    l.fallSpeed=fallSpeed; l.fallen=fallen; l.work=work; l.flags=flags; l.timer=timer;
    lemWrite(i,&l); updateRender(i,&l);
}
u8 Game_HostAssignSkill(u8 i,u8 skill){
    LemState l;
    u8 ok;
    if(i>=UL_MAX_LEMS || !renderActive(i)) return 0;
    lemRead(i,&l);
    ok=assignSkill(&l,skill);
    if(ok){ lemWrite(i,&l); updateRender(i,&l); }
    return ok;
}
u8 Game_HostTryAssignSkill(u8 i,u8 skill){
    LemState l;
    u8 ok;
    if(i>=UL_MAX_LEMS || !renderActive(i)) return 0;
    lemRead(i,&l);
    ok=tryAssignSkill(&l,skill);
    if(ok){ lemWrite(i,&l); updateRender(i,&l); }
    return ok;
}
void Game_HostRequestLevel(u16 level){ requestLevel(level); }
void Game_HostRequestSolution(u16 level){ requestSolution(level); }
void Game_HostReplaySpawnInterval(u8 ticks){ replayApplySpawnInterval(ticks); }
void Game_HostReplayNuke(void){ replayNuke(); }
void Game_HostReplaySet(const GameHostReplayEvent *events,u16 count){
    hostReplayEvents=events; hostReplayEventCount=count; hostReplayEventIndex=0u;
    hostReplayPhysicsTick=0u; hostReplayFailed=0u;
}
u8 Game_HostReplayFailed(void){ return hostReplayFailed; }
u16 Game_HostReplayTick(void){ return hostReplayPhysicsTick; }
void Game_HostSetCounts(u8 spawnedCount,u8 savedCount,u8 deadCount){ spawned=spawnedCount; saved=savedCount; dead=deadCount; }
void Game_HostSetVisualClock(u8 clock){ visualClock=clock; }
void Game_HostSetSkillCount(u8 skill,u8 count){ if(skill<SKILL_COUNT){ levelMeta.skills[skill]=count; if(Link_Active()) linkSkillsP2[skill]=count; } }
void Game_HostSetTimer(u16 seconds){ if(seconds>GAME_TIMER_SECONDS_MASK) seconds=GAME_TIMER_SECONDS_MASK; titleScrollClock=seconds?(u16)(GAME_TIMER_ACTIVE|seconds):0u; physicsPhase&=(u8)~TIMER_SUB_MASK; }
void Game_HostResetPerf(void){ hostBlockerFullScans=0; hostDrawStateBuilds=0; World_HostResetPerf(); }
u32 Game_HostBlockerFullScans(void){ return hostBlockerFullScans; }
u32 Game_HostDrawStateBuilds(void){ return hostDrawStateBuilds; }
u8 Game_HostActiveSlotLimit(void){ return activeSlotLimit(); }
#endif
