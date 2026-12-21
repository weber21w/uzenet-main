#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../world.h"
#include "../game.h"
#include "../input.h"
#include "../framebuffer.h"
#include "../levels.h"
#include "../hud.h"
#include "../hud_tiles.h"
#include "../progress.h"
#include "../audio.h"
#include "../datafile.h"
#include "../link.h"

static void fail(const char *msg){ fprintf(stderr,"FAIL: %s\n",msg); exit(1); }

static u8 loadWorld(u16 level){
    static u8 loadScratch[UL_MAX_LEMS*4u];
    LevelMeta m;
    if(!Levels_GetMeta(level,&m)) return 0;
    return World_LoadLevelBuffered(level,m.width,m.height,(u8)((Level_TorusX(&m)?WORLD_WRAP_X:0u)|(Level_TorusY(&m)?WORLD_WRAP_Y:0u)),
        loadScratch,(u8)sizeof(loadScratch));
}

static int visible_nonbg(u8 bg){
    int n=0,y,x;
    for(y=0;y<FB_HEIGHT;y++) for(x=0;x<FB_WIDTH;x++) if(FB_GetPixel((s16)x,(s16)y)!=bg) n++;
    return n;
}
static int findLevel(const char *title,u16 *out){
    u16 i; char t[40],a[16];
    for(i=0;i<Levels_Count();i++) if(Levels_GetText(i,t,a) && strcmp(t,title)==0){ *out=i; return 1; }
    return 0;
}
static int find_pixel(u16 level,u8 wantSteel,u16 *ox,u8 *oy){
    LevelMeta m; u16 x; u8 y;
    if(!Levels_GetMeta(level,&m) || !loadWorld(level)) return 0;
    for(x=0;x<m.width;x++) for(y=0;y<m.height;y++){
        u8 solid=World_HostSolid(x,y),steel=World_HostSteel(x,y);
        if(solid && steel==wantSteel){ *ox=x; *oy=y; return 1; }
    }
    return 0;
}
static int find_hazard(u16 level,u8 type,u16 *ox,u8 *oy){
    LevelMeta m; u16 x; u8 y;
    if(!Levels_GetMeta(level,&m) || !loadWorld(level)) return 0;
    for(x=0;x<m.width;x++) for(y=0;y<m.height;y++) if(World_HostHazard(x,y)==type){ *ox=x; *oy=y; return 1; }
    return 0;
}
static int find_walk_spot(u16 level,u16 *ox,u8 *oy){
    LevelMeta m; u16 x; u8 y;
    if(!Levels_GetMeta(level,&m) || !loadWorld(level)) return 0;
    for(x=8;x+8u<m.width;x++) for(y=8;y+8u<m.height;y++)
        if(!World_HostSolid(x,y) && World_HostSolid(x,(u8)(y+1u)) &&
           World_HostHazard(x,y)==WORLD_HAZARD_NONE){ *ox=x; *oy=y; return 1; }
    return 0;
}

static u8 worldColorCount(u16 level){
    LevelMeta m; u8 seen[16]={0}; u8 n=0,y; u16 x;
    if(!Levels_GetMeta(level,&m) || !loadWorld(level)) return 0;
    for(y=0;y<m.height;y++) for(x=0;x<m.width;x++) seen[World_HostPixel(x,y)&15u]=1;
    for(y=0;y<16;y++) if(seen[y]) n++;
    return n;
}

static int find_empty_rect(u16 level,u8 rw,u8 rh,u16 *ox,u8 *oy){
    LevelMeta m; u16 x; u8 y,xx,yy;
    if(!Levels_GetMeta(level,&m) || !loadWorld(level)) return 0;
    if(m.width<=rw+4u || m.height<=rh+4u) return 0;
    for(y=4;y<(u8)(m.height-rh-2u);y++){
        for(x=4;x<(u16)(m.width-rw-2u);x++){
            int clean=1;
            for(yy=0;yy<rh && clean;yy++) for(xx=0;xx<rw;xx++){
                if(World_HostSolid((u16)(x+xx),(u8)(y+yy)) ||
                   World_HostHazard((u16)(x+xx),(u8)(y+yy))!=WORLD_HAZARD_NONE){ clean=0; break; }
            }
            if(clean){ *ox=x; *oy=y; return 1; }
        }
    }
    return 0;
}

int main(void){
    LevelMeta m0,m1,m2,m3,last;
    char t0[40],t1[40],t2[40],t3[40],tl[40],ta[16];
    u16 x,lowIdx,climbIdx,bashIdx,blockIdx,fireIdx,behindIdx,backslashIdx; u8 y;
    static const u8 onePixel[1]={0x80};

    if(FB_WIDTH!=96 || FB_HEIGHT!=64 || FB_BYTES!=3072) fail("Pass 21 framebuffer dimensions");
    if(sizeof(LemState)!=10u) fail("packed LemState is not 10 bytes");
    if(sizeof(InputState)!=10u) fail("packed InputState is not 10 bytes");
    if(sizeof(LevelMeta)!=55u) fail("Pass 30 compact LevelMeta is not 55 bytes");
    if(DATAFILE_SCRATCH_BYTES!=16u) fail("Pass 30 SD scratch is not 16 bytes");
    if(!Levels_Init() || !Levels_Ready()) fail("UZLP dependency did not open");
    Audio_Init();
    if(Audio_Mode()!=AUDIO_MODE_BOTH) fail("audio did not default to music+sfx");
    Audio_HostResetStats();
    Audio_Play(AUDIO_SFX_UI_MOVE);
    if(Audio_HostSfxCount(AUDIO_SFX_UI_MOVE)!=1u) fail("basic SFX event");
    Audio_CycleMode();
    if(Audio_Mode()!=AUDIO_MODE_SFX) fail("audio BOTH->SFX mode");
    Audio_Play(AUDIO_SFX_UI_MOVE);
    if(Audio_HostSfxCount(AUDIO_SFX_UI_MOVE)!=2u) fail("SFX-only muted effects");
    Audio_CycleMode();
    if(Audio_Mode()!=AUDIO_MODE_OFF) fail("audio SFX->OFF mode");
    Audio_Play(AUDIO_SFX_UI_MOVE);
    if(Audio_HostSfxCount(AUDIO_SFX_UI_MOVE)!=2u) fail("OFF did not mute effects");
    Audio_CycleMode();
    if(Audio_Mode()!=AUDIO_MODE_BOTH) fail("audio OFF->BOTH mode");
    if(Levels_Count()!=592 || Levels_SingleCount()!=591 || Levels_LinkIndex()!=591u) fail("solo/link level counts");
    /* Pass 69 release profile: last solo level and audio choice survive a
       restart independently of the source-index completion bitmap. */
    { u16 savedLevel=99u; u8 savedAudio=99u;
      Progress_HostClear();
      if(Progress_LoadProfile(&savedLevel,&savedAudio) || savedLevel!=0u || savedAudio!=AUDIO_MODE_BOTH)
          fail("fresh release profile defaults");
      if(!Progress_SetLastLevel(123u) || !Progress_SetAudioMode(AUDIO_MODE_SFX) ||
         !Progress_LoadProfile(&savedLevel,&savedAudio) || savedLevel!=123u || savedAudio!=AUDIO_MODE_SFX)
          fail("release profile persistence");
      Game_Init();
      if(Game_LevelIndex()!=123u || Audio_Mode()!=AUDIO_MODE_SFX) fail("Game_Init did not restore release profile");
      Progress_HostClear();
      Audio_SetMode(AUDIO_MODE_BOTH);
    }
    if(!Levels_GetMeta(0,&m0) || !Levels_GetMeta(1,&m1) || !Levels_GetMeta(2,&m2) || !Levels_GetMeta(3,&m3) ||
       !Levels_GetMeta((u16)(Levels_Count()-1u),&last) ||
       !Levels_GetText(0,t0,ta) || !Levels_GetText(1,t1,ta) || !Levels_GetText(2,t2,ta) ||
       !Levels_GetText(3,t3,ta) || !Levels_GetText((u16)(Levels_Count()-1u),tl,ta)) fail("metadata read");
    if(strcmp(t0,"Bashers") || m0.initial!=5 || m0.required!=5 || m0.skills[SKILL_BASHER]!=30)
        fail("Bashers metadata");
    if(strcmp(t1,"Climbers and Floaters") || m1.skills[SKILL_CLIMBER]!=8 || m1.skills[SKILL_FLOATER]!=8)
        fail("Climbers/Floaters metadata");
    if(strcmp(t2,"Blockers") || m2.skills[SKILL_BLOCKER]==0) fail("Blockers metadata");
    if(strcmp(t3,"Miners") || m3.skills[SKILL_MINER]!=40) fail("Miners metadata");
    if(!tl[0]) fail("last level metadata empty");
    if(strcmp(tl,"Invertislands") || last.initial!=60 || Level_HatchCount(&last)!=2 || Level_ExitCount(&last)!=2 ||
       last.sourceIndex!=LEVEL_SOURCE_LINK || last.skills[SKILL_BLOCKER]!=99 ||
       last.skills[SKILL_BUILDER]!=99 || last.skills[SKILL_MINER]!=99)
        fail("Invertislands link metadata");
    if(m0.sourceIndex>=MEGALEMMINGS_PROGRESS_MAX_SOURCE || m1.sourceIndex>=MEGALEMMINGS_PROGRESS_MAX_SOURCE || m0.sourceIndex==m1.sourceIndex)
        fail("stable progress source indices");
    /* Pass 72 reads all four EEPROM completion blocks once for selector-wide
       counts/navigation, rather than issuing one EEPROM transaction per level. */
    {
        u8 bits[MEGALEMMINGS_PROGRESS_BYTES]; u16 source=0xffffu;
        Progress_HostClear();
        if(!Progress_MarkComplete(m0.sourceIndex) || !Progress_MarkComplete(m1.sourceIndex) ||
           !Progress_LoadCompletionBits(bits,(u8)sizeof(bits))) fail("Pass 72 completion snapshot");
        if(!(bits[m0.sourceIndex>>3]&(u8)(1u<<(m0.sourceIndex&7u))) ||
           !(bits[m1.sourceIndex>>3]&(u8)(1u<<(m1.sourceIndex&7u)))) fail("Pass 72 completion snapshot bits");
        if(!Levels_GetSourceIndex(0u,&source) || source!=m0.sourceIndex) fail("Pass 72 cached source index");
        Game_Init();
        Game_HostEnterSelector();
        if(Game_SelectorLoadPending() && !Game_LoadSelectorCache()) fail("Pass 72 selector cache load");
        if(Game_Mode()!=GAME_LEVEL_SELECT || Game_HostSelectorCompleted()!=2u) fail("Pass 72 selector completed count");
        input.pressed=INPUT_Y; input.held=0u; Game_HandleInput(); Input_consumePressed();
        if(Game_LevelIndex()!=2u) fail("Pass 72 next incomplete navigation");
        input.pressed=INPUT_X; Game_HandleInput(); Input_consumePressed();
        if(Game_LevelIndex()!=590u) fail("Pass 72 previous incomplete wrap");
        Game_ReportLoadError(GAME_LOAD_ERROR_WORLD);
        if(Game_Mode()!=GAME_LOADING || Game_HostLoadingError()!=GAME_LOAD_ERROR_WORLD) fail("Pass 72 load-error state");
        Progress_HostClear();
        Game_Init();
    }
    {
        u16 ji; LevelMeta jm;
        if(!findLevel("Jumpers",&ji) || ji!=25u || !Levels_GetMeta(ji,&jm) || jm.skills[SKILL_JUMPER]!=99u)
            fail("Pass 24 appended Jumpers metadata/order");
    }
    {
        u16 gi; LevelMeta gm; WorldHatch wh;
        if(!findLevel("Minefield",&gi) || gi<396u || !Levels_GetMeta(gi,&gm) || Level_HatchCount(&gm)!=30u || Level_ExitCount(&gm)!=1u)
            fail("Pass 34 30-hatch resident metadata/order");
        if(!loadWorld(gi) || !World_GetHatch(29u,&wh) || wh.x>=gm.width || wh.y>=gm.height)
            fail("Pass 34 resident hatch 29");
        if(!findLevel("Solar Eclipse",&gi) || !Levels_GetMeta(gi,&gm) || Level_HatchCount(&gm)!=9u || Level_ExitCount(&gm)!=5u)
            fail("Pass 34 five-exit resident metadata");
        if(!loadWorld(gi) || !World_ExitAt(gm.exits[0].x,Level_ExitY(&gm,0)))
            fail("Pass 34 resident exit trigger");
    }
    if(!findLevel("Low Clearance",&lowIdx) || !findLevel("Climbers and Floaters",&climbIdx) ||
       !findLevel("Bashers",&bashIdx) || !findLevel("Blockers",&blockIdx) ||
       !findLevel("Turnabout Sisters",&fireIdx) || !findLevel("BEHIND YOU",&behindIdx) ||
       !findLevel("Backslash",&backslashIdx)) fail("curated title lookup");

    /* Pass 51 records whether a level contains any water/fire during the one-time
       resident trigger scan. Bashers still has its animated exit/exit trigger,
       but must not schedule hazard-cache SPI work at runtime. */
    if(!loadWorld(bashIdx) || World_HasHazards())
        fail("Pass 51 exit-only level incorrectly marked as water/fire");

    /* Pass 70 reuses trigger code 3 for lethal .T Munchers, but only v2
       gadget metadata changes unmatched code-3 pixels from solo exits into traps.
       This keeps every old v1 level byte-for-byte compatible. */
    {
        LevelMeta tm; u16 tx=0u,xx; u8 ty=0u,yy; int found=0;
        if(!Levels_GetMeta(bashIdx,&tm) || !loadWorld(bashIdx)) fail("Pass 70 trap fixture load");
        for(yy=8u;yy+8u<tm.height && !found;yy++) for(xx=8u;xx+8u<tm.width;xx++){
            if(!World_HostSolid(xx,yy) && World_HostHazard(xx,yy)==WORLD_HAZARD_NONE && !World_ExitAt(xx,yy)){
                tx=xx; ty=yy; found=1; break;
            }
        }
        if(!found) fail("Pass 70 trap fixture point");
        World_HostSetTrigger(tx,ty,3u);
        World_HostSetGadgetFormat(2u,1u);
        World_HostSetTrapRecord(0u,tx,(u8)ty,3u,0xffffu);
        if(World_ExitAt(tx,ty)!=0u || !World_TrapAt(tx,ty,10u)) fail("Pass 70 v2 Muncher disambiguation");
        if(World_TrapAt(tx,ty,11u) || World_TrapAt(tx,ty,12u) || !World_TrapAt(tx,ty,13u))
            fail("Pass 70 Muncher cooldown");
        if(!World_ExitAt(tm.exits[0].x,Level_ExitY(&tm,0)) ||
           World_TrapAt(tm.exits[0].x,Level_ExitY(&tm,0),13u)) fail("Pass 70 exit priority over Muncher");
        /* Reloading the original v1 stream restores the historical fallback. */
        if(!loadWorld(bashIdx) || World_TrapAt(tx,ty,14u)) fail("Pass 70 v1 compatibility restore");
    }

    /* Pass 71 admits Catapult/Steam levels without putting a gadget scan in
       the normal lemming hot path. Isolated hash contacts name one exact
       occurrence; a two-way overlap names both. Catapults retain their source
       cooldown and facing-relative X launch, and v3 Munchers still win over
       the flinger interpretation of trigger code 3. */
    {
        u16 rainIdx,origamiIdx,routerIdx,waysIdx,runs; u32 isolatedReads,overlapReads;
        s8 fx=0,fy=0; u8 triggered; static u8 base[FB_BYTES]; int changed=0; u8 phase;
        if(!findLevel("Land of Rainbows and Unicorns",&rainIdx) ||
           !findLevel("Origami Master",&origamiIdx) ||
           !findLevel("Inside Your Router",&routerIdx) ||
           !findLevel("100 Ways to Die",&waysIdx)) fail("Pass 71 flinger fixtures missing");

        if(!loadWorld(rainIdx)) fail("Pass 71 40-flinger fixture load");
        World_HostResetPerf();
        triggered=World_TriggeredAt(8u,190u,100u,1,&fx,&fy);
        isolatedReads=World_HostTriggeredOccurrenceReads();
        if(triggered!=WORLD_TRIGGERED_FLINGER || fx!=4 || fy!=0 || isolatedReads!=1u)
            fail("Pass 71 isolated Steam hash lookup");

        if(!loadWorld(origamiIdx)) fail("Pass 71 overlap fixture load");
        World_HostResetPerf(); fx=fy=0;
        triggered=World_TriggeredAt(270u,140u,100u,1,&fx,&fy);
        overlapReads=World_HostTriggeredOccurrenceReads();
        if(triggered!=WORLD_TRIGGERED_FLINGER || fx!=4 || fy!=4 || overlapReads!=2u)
            fail("Pass 71 two-Steam vector sum/hash lookup");
        fx=fy=0;
        triggered=World_TriggeredAt(254u,61u,200u,1,&fx,&fy);
        if(triggered!=WORLD_TRIGGERED_MUNCHER || fx || fy ||
           World_TriggeredAt(254u,61u,201u,1,&fx,&fy)!=WORLD_TRIGGERED_NONE)
            fail("Pass 71 v3 Muncher disambiguation/cooldown");

        if(!loadWorld(routerIdx)) fail("Pass 71 Catapult fixture load");
        World_HostResetPerf(); fx=fy=0;
        triggered=World_TriggeredAt(50u,133u,300u,1,&fx,&fy);
        if(triggered!=WORLD_TRIGGERED_FLINGER || fx!=3 || fy!=-24 || World_HostTriggeredOccurrenceReads()!=1u)
            fail("Pass 71 Catapult source launch");
        fx=fy=0;
        if(World_TriggeredAt(50u,133u,301u,1,&fx,&fy)!=WORLD_TRIGGERED_NONE)
            fail("Pass 71 Catapult cooldown closed");
        fx=fy=0;
        triggered=World_TriggeredAt(50u,133u,306u,-1,&fx,&fy);
        if(triggered!=WORLD_TRIGGERED_FLINGER || fx!=-3 || fy!=-24)
            fail("Pass 71 Catapult facing-relative relaunch");
        printf("pass71 trigger perf: isolated=%lu occurrence read, two-way overlap=%lu reads\n",
               (unsigned long)isolatedReads,(unsigned long)overlapReads);

        /* Former 256-run fallback stress case: the general compact cache must
           animate its exact worst viewport with no level-specific exception. */
        if(!loadWorld(waysIdx)) fail("Pass 71 100 Ways fixture load");
        runs=World_PrepareHazardAnimation(162u,66u);
        if(runs!=470u || runs>UL_HAZARD_ANIM_MAX_RUNS) fail("Pass 71 100 Ways compact hazard cache");
        World_ReadViewport(162u,66u,displayBuffer); memcpy(base,displayBuffer,FB_BYTES);
        for(phase=0;phase<4u;phase++){
            memcpy(displayBuffer,base,FB_BYTES);
            World_DrawHazardAnimation(162u,66u,displayBuffer,phase);
            if(memcmp(displayBuffer,base,FB_BYTES)!=0) changed=1;
        }
        if(!changed) fail("Pass 71 100 Ways hazards did not animate");
    }

    /* Pass 48 converts only the current 96x64 hazard viewport into compact SPI
       runs without touching the live framebuffer, then applies the sparse
       animation overlay after the normal world copy. */
    {
        u16 hx,cx,runs; u8 hy,cy,phase,steps=0; int changed=0; LevelMeta hm;
        static u8 base[FB_BYTES];
        if(UL_HAZARD_ANIM_MAX_RUNS!=497u) fail("Pass 71 compact hazard cache cap");
        if(!find_hazard(blockIdx,WORLD_HAZARD_WATER,&hx,&hy) || !Levels_GetMeta(blockIdx,&hm))
            fail("Pass 48 no water hazard");
        cx=hx>48u?(u16)(hx-48u):0u;
        if(hm.width>UL_SCREEN_WIDTH && cx>hm.width-UL_SCREEN_WIDTH) cx=(u16)(hm.width-UL_SCREEN_WIDTH);
        cx&=(u16)~1u;
        cy=hy>32u?(u8)(hy-32u):0u;
        if(hm.height>UL_SCREEN_HEIGHT && cy>hm.height-UL_SCREEN_HEIGHT) cy=(u8)(hm.height-UL_SCREEN_HEIGHT);
        if(!World_HasHazards()) fail("Pass 51 water level missing global hazard flag");
        memset(displayBuffer,0x5au,FB_BYTES); memcpy(base,displayBuffer,FB_BYTES);
        do{
            steps++;
            if(steps>64u) fail("Pass 51 incremental hazard preparation did not finish");
        }while(!World_PrepareHazardAnimationStep(cx,cy));
        if(steps<=1u) fail("Pass 51 hazard preparation was not incremental");
        runs=World_PrepareHazardAnimation(cx,cy);
        if(memcmp(displayBuffer,base,FB_BYTES)!=0) fail("Pass 48 hazard preparation touched framebuffer");
        if(!runs || runs>UL_HAZARD_ANIM_MAX_RUNS) fail("Pass 48 visible hazard run build");
        World_ReadViewport(cx,cy,displayBuffer); memcpy(base,displayBuffer,FB_BYTES);
        for(phase=0;phase<4u;phase++){
            memcpy(displayBuffer,base,FB_BYTES);
            World_DrawHazardAnimation(cx,cy,displayBuffer,phase);
            if(memcmp(displayBuffer,base,FB_BYTES)!=0) changed=1;
        }
        if(!changed) fail("Pass 48 hazard overlay did not animate framebuffer");
        memcpy(displayBuffer,base,FB_BYTES);
        World_DrawHazardAnimation((u16)(cx+2u),cy,displayBuffer,0u);
        if(memcmp(displayBuffer,base,FB_BYTES)!=0) fail("Pass 48 stale camera cache painted wrong viewport");
    }

    /* Pass 37 layers a coarse trigger occupancy plane on the Pass 35 caches.
       Empty terrain should touch only one shared occupancy byte and never the
       2bpp trigger plane. A 50-walker level still exercises the full crowd. */
    {
        u16 wx,j,perfIdx; u8 wy,i; LevelMeta pm; WorldSolidCache cache;
        if(!find_walk_spot(bashIdx,&wx,&wy)) fail("Pass 37 no walk spot");
        World_HostResetPerf();
        World_SolidCacheInit(&cache);
        for(i=0;i<32u;i++) (void)World_CacheSolid(&cache,wx,(s16)(wy+1u));
        if(World_HostSolidTileReads()!=1u) fail("Pass 37 shared solid cache repeated tile read");
        World_HostResetPerf();
        for(i=0;i<32u;i++) (void)World_HazardAt(wx,wy);
        if(World_HostTriggerOccupancyReads()!=1u || World_HostTriggerReads()!=0u)
            fail("Pass 37 empty trigger occupancy did not suppress trigger-plane reads");
        {
            u16 hx; u8 hy;
            if(!find_hazard(blockIdx,WORLD_HAZARD_WATER,&hx,&hy)) fail("Pass 37 trigger cache hazard lookup");
            World_HostResetPerf();
            for(i=0;i<32u;i++) (void)World_HazardAt(hx,hy);
            if(World_HostTriggerOccupancyReads()!=1u || World_HostTriggerReads()!=1u)
                fail("Pass 37 exact trigger cache repeated trigger-plane read");
        }

        perfIdx=Levels_SingleCount();
        for(j=0;j<Levels_SingleCount();j++){
            if(Levels_GetMeta(j,&pm) && pm.initial>=50u && find_walk_spot(j,&wx,&wy)){
                perfIdx=j; break;
            }
        }
        if(perfIdx>=Levels_SingleCount()) fail("Pass 37 no 50-lemming resident perf level");
        Game_Init(); Game_HostRequestLevel(perfIdx); if(!loadWorld(perfIdx)) fail("Pass 37 load crowd perf level"); Game_AcknowledgeWorldLoad();
        for(i=0;i<50u;i++) Game_HostSetLem(i,(s16)wx,(s16)wy,1,LEM_WALKER);
        Game_HostResetPerf();
        Game_HostPhysicsTick();
        printf("pass37 perf: 50 walkers solid-tile reads=%lu trigger-occ reads=%lu trigger-byte reads=%lu blocker full-scans=%lu\n",
               (unsigned long)World_HostSolidTileReads(),
               (unsigned long)World_HostTriggerOccupancyReads(),
               (unsigned long)World_HostTriggerReads(),
               (unsigned long)Game_HostBlockerFullScans());
        if(Game_HostBlockerFullScans()!=0u) fail("Pass 37 no-blocker prefilter still scanned crowd");
        if(World_HostSolidTileReads()>6u) fail("Pass 37 50-walker collision cache miss count");
        if(World_HostTriggerOccupancyReads()>2u) fail("Pass 37 50-walker trigger occupancy miss count");
        if(World_HostTriggerReads()>1u) fail("Pass 37 50-walker trigger plane miss count");

        /* A nearby blocker must still force the exact scan and turn the walker. */
        Game_HostRequestLevel(perfIdx); if(!loadWorld(perfIdx)) fail("Pass 37 reload blocker perf level"); Game_AcknowledgeWorldLoad();
        Game_HostSetLem(0,(s16)wx,(s16)wy,1,LEM_WALKER);
        Game_HostSetLem(1,(s16)(wx+2u),(s16)wy,1,LEM_BLOCKER);
        Game_HostResetPerf(); Game_HostPhysicsTick();
        if(Game_HostBlockerFullScans()==0u || Game_Lem(0)->dir!=-1) fail("Pass 37 blocker prefilter false negative");
    }

    /* Solo work stops at the declared population. Bashers has five lemmings;
       an impossible synthetic slot 10 must therefore be ignored by physics. */
    {
        u16 wx; u8 wy; s16 x10;
        if(!find_walk_spot(bashIdx,&wx,&wy)) fail("Pass 37 solo slot-limit walk spot");
        Game_Init(); Game_HostRequestLevel(bashIdx); if(!loadWorld(bashIdx)) fail("Pass 37 solo slot-limit load"); Game_AcknowledgeWorldLoad();
        if(Game_HostActiveSlotLimit()!=m0.initial || m0.initial!=5u) fail("Pass 37 solo active slot limit");
        Game_HostSetLem(0,(s16)wx,(s16)wy,1,LEM_WALKER);
        Game_HostSetLem(10,(s16)(wx+20u),(s16)wy,1,LEM_WALKER);
        x10=Game_Lem(10)->x;
        Game_HostPhysicsTick();
        if(Game_Lem(10)->x!=x10) fail("Pass 37 solo physics scanned beyond population");
    }

    /* Off-screen render records are rejected before the temporary 10-byte draw
       state is reconstructed. Only the one visible synthetic lemming should
       enter the draw-state build path. */
    {
        u8 i;
        Game_Init(); Game_HostRequestLevel(bashIdx); if(!loadWorld(bashIdx)) fail("Pass 37 draw-cull load"); Game_AcknowledgeWorldLoad();
        Game_HostSetCamera(0,0);
        Game_HostSetLem(0,20,20,1,LEM_WALKER);
        for(i=1;i<m0.initial;i++) Game_HostSetLem(i,(s16)(180u+i*10u),20,1,LEM_WALKER);
        Game_HostResetPerf(); Game_Draw();
        if(Game_HostDrawStateBuilds()!=1u) fail("Pass 37 off-screen render cull built hidden LemState");
    }

    /* Pass 11 restores Lix ploder semantics. BEHIND YOU is an EXPLODER2
       puzzle and was effectively impossible when it was treated as a tiny
       non-flinging bomber. */
    {
        LevelMeta bm,mm;
        if(!Levels_GetMeta(behindIdx,&bm) || Level_PloderType(&bm)!=LEVEL_PLODER_FLING || bm.skills[SKILL_BOMBER]!=10)
            fail("BEHIND YOU ploder metadata");
        if(!Levels_GetMeta(lowIdx,&mm) || Level_PloderType(&mm)!=LEVEL_PLODER_IMPLODER) fail("imploder metadata");
    }

    /* Multiple entrances/exits are now first-class metadata. */
    {
        LevelMeta mm;
        if(!Levels_GetMeta(backslashIdx,&mm) || Level_HatchCount(&mm)!=2 || Level_ExitCount(&mm)!=2)
            fail("Backslash multi hatch/exit metadata");
    }

    /* Pass 9 visual stream is genuine source-color 4bpp, not a two-color
       runtime pattern. Bashers should use a substantial fraction of palette. */
    if(worldColorCount(bashIdx)<8u) fail("4bpp source artwork lacks color diversity");

    {
        u8 preview[LEVEL_PREVIEW_BYTES]; unsigned i,nonzero=0;
        if(!Levels_BuildPreview(0,&m0,preview)) fail("selector preview decode from 4bpp stream");
        for(i=0;i<LEVEL_PREVIEW_BYTES;i++) if(preview[i]) nonzero++;
        if(nonzero<4u) fail("selector preview unexpectedly empty");
    }

    /* Pass 10 permanent hazards are data-driven 2bpp trigger maps. Water and
       fire enter visible death states before the lemming is finally removed. */
    if(!find_hazard(blockIdx,WORLD_HAZARD_WATER,&x,&y)) fail("Blockers water trigger missing");
    Game_Init();
    if(Audio_HostScene()!=AUDIO_SCENE_MENU) fail("title did not select menu music scene");
    Game_HostRequestLevel(blockIdx); if(!loadWorld(blockIdx)) fail("load water level"); Game_AcknowledgeWorldLoad();
    if(Audio_HostScene()!=AUDIO_SCENE_GAME) fail("level load did not select game music scene");
    Audio_HostResetStats();
    Game_HostSetLem(0,(s16)x,(s16)y,1,LEM_BLOCKER); Game_HostPhysicsTick();
    if(Game_Lem(0)->state!=LEM_DROWNER || Game_Lem(0)->state==LEM_UNUSED) fail("water did not start drowning");
    if(Audio_HostSfxCount(AUDIO_SFX_DROWN)!=1u) fail("drowning SFX not fired");
    { u8 t; for(t=0;t<UL_HAZARD_DEATH_TICKS;t++) Game_HostPhysicsTick(); }
    if(Game_Lem(0)->state!=LEM_UNUSED || Game_Dead()==0) fail("drowner did not finish dying");

    if(!find_hazard(fireIdx,WORLD_HAZARD_FIRE,&x,&y)) fail("Turnabout fire trigger missing");
    Game_HostRequestLevel(fireIdx); if(!loadWorld(fireIdx)) fail("load fire level"); Game_AcknowledgeWorldLoad();
    Audio_HostResetStats();
    Game_HostSetLem(0,(s16)x,(s16)y,1,LEM_BLOCKER); Game_HostPhysicsTick();
    if(Game_Lem(0)->state!=LEM_BURNER || Game_Lem(0)->state==LEM_UNUSED) fail("fire did not start burning");
    if(Audio_HostSfxCount(AUDIO_SFX_BURN)!=1u) fail("burning SFX not fired");

    /* Title -> selector -> load/play. */
    Progress_HostClear();
    Audio_SetMode(AUDIO_MODE_BOTH);
    Input_reset(); HUD_Init(); Game_Init();
    if(Game_Mode()!=GAME_TITLE) fail("did not start on title");
    if(!Input_cursorVisible() || !Input_mouseCursorVisible()) fail("cursor is not permanently visible");
    /* Joypad must steer the shared cursor even when a mouse is also present. */
    input.mouseFlags=1; input.mouseX=(s8)(UL_SCREEN_WIDTH/2); input.mouseY=32; input.held=INPUT_RIGHT;
    Input_updateCursor();
    if(input.mouseX<=(s8)(UL_SCREEN_WIDTH/2)) fail("joypad did not emulate cursor with mouse present");
    input.mouseFlags=0; input.held=0; Input_centerCursor();
    Game_Draw(); if(visible_nonbg(1)<100) fail("title did not draw");
    /* Pass 73 title is a conventional menu. Mouse-hover/click CONTROLS, return,
     * exercise D-pad up/down/wrap, then activate SOLO. */
    input.mouseFlags=1u; input.mouseY=47; input.mousePressed=MOUSE_BUTTON_LEFT;
    Game_HandleInput(); Input_consumePressed();
    if(Game_Mode()!=GAME_TITLE) fail("title controls page changed game mode");
    Game_Draw(); if(visible_nonbg(1)<100) fail("controls page did not draw");
    input.mouseFlags=0u; input.pressed=INPUT_A; Game_HandleInput(); Input_consumePressed();
    if(Game_Mode()!=GAME_TITLE) fail("controls page A did not return to title");
    input.pressed=INPUT_UP; Game_HandleInput(); Input_consumePressed();
    input.pressed=INPUT_DOWN; Game_HandleInput(); Input_consumePressed();
    input.pressed=INPUT_DOWN; Game_HandleInput(); Input_consumePressed();
    input.pressed=INPUT_A; Game_HandleInput(); Input_consumePressed();
    if(Game_Mode()!=GAME_LOADING || !Game_SelectorLoadPending()) fail("SOLO menu item did not request selector cache load");
    Game_Draw();
    if(FB_GetPixel((s16)(UL_SCREEN_WIDTH-2),0)==7u) fail("cursor visible during selector cache loading");
    Audio_StopMusic();
    if(!Game_LoadSelectorCache()) fail("selector cache build failed");
    if(Game_Mode()!=GAME_LEVEL_SELECT || Game_SelectorLoadPending() || !Levels_SelectorCacheReady())
        fail("selector cache load did not enter level select");
    if(Audio_HostScene()!=AUDIO_SCENE_MENU) fail("selector cache load did not restore menu music");
    input.mouseFlags=0; input.mouseX=(s8)(UL_SCREEN_WIDTH-2); input.mouseY=0; Game_Draw();
    if(FB_GetPixel((s16)(UL_SCREEN_WIDTH-2),0)!=7) fail("level selector cursor disappeared");
    input.pressed=INPUT_B; Game_HandleInput(); Input_consumePressed();
    if(Game_Mode()!=GAME_TITLE || Audio_HostScene()!=AUDIO_SCENE_MENU) fail("selector B did not restore title music");
    input.pressed=INPUT_A; Game_HandleInput(); Input_consumePressed();
    if(Game_Mode()!=GAME_LEVEL_SELECT || Game_SelectorLoadPending() || Audio_HostScene()!=AUDIO_SCENE_MENU)
        fail("cached title re-entry was not immediate");

    {
        u32 selectorPos=DataFile_Position();
        LevelMeta cm; char ct[40],ca[16]; u8 cp[LEVEL_PREVIEW_BYTES];
        if(!Levels_GetMeta(123u,&cm) || !Levels_GetText(123u,ct,ca) ||
           !Levels_BuildPreview(123u,&cm,cp)) fail("cached selector entry read");
        /* Entry 260 begins 64 bytes before the physical Bank-0 cache limit, so
         * its metadata crosses into Bank 1. Exercise that split explicitly. */
        if(!Levels_GetMeta(260u,&cm) || !Levels_GetText(260u,ct,ca) ||
           !Levels_BuildPreview(260u,&cm,cp) || !ct[0]) fail("cached selector bank boundary read");
        if(DataFile_Position()!=selectorPos) fail("cached selector touched SD position");
    }

    /* Pass 69 keeps D-pad pointer steering, but L/R now page by ten levels so
       the 591-level pack remains practical on a joypad. START remains unbound here. */
    input.mouseX=48; input.mouseY=32; input.held=INPUT_RIGHT; input.pressed=INPUT_RIGHT;
    Game_HandleInput(); Input_consumePressed();
    if(Game_LevelIndex()!=0 || input.mouseX<=48) fail("selector D-pad stopped steering pointer");
    input.held=0; input.pressed=INPUT_R; Game_HandleInput(); Input_consumePressed();
    if(Game_LevelIndex()!=10) fail("selector R did not page forward ten");
    input.pressed=INPUT_L; Game_HandleInput(); Input_consumePressed();
    if(Game_LevelIndex()!=0) fail("selector L did not page back ten");
    input.mouseX=48; input.mouseY=60; input.pressed=INPUT_START; Game_HandleInput(); Input_consumePressed();
    if(Game_Mode()!=GAME_LEVEL_SELECT || Game_LevelIndex()!=0) fail("selector START unexpectedly changed selection");

    /* Mouse and joypad A click the identical five targets: <, <<, PLAY, >>, >. */
    input.mouseFlags=1; input.mouseX=78; input.mouseY=60; input.mousePressed=MOUSE_BUTTON_LEFT;
    Game_HandleInput(); Input_consumePressed();
    if(Game_LevelIndex()!=10) fail("selector mouse >> did not advance ten");
    if(Audio_HostScene()!=AUDIO_SCENE_MENU) fail("cached selector click stopped menu music");
    input.mouseX=14; input.mouseY=60; input.pressed=INPUT_A; Game_HandleInput(); Input_consumePressed();
    if(Game_LevelIndex()!=0) fail("selector joypad << did not go back ten");
    input.mouseX=93; input.mouseY=60; input.pressed=INPUT_A; Game_HandleInput(); Input_consumePressed();
    if(Game_LevelIndex()!=1) fail("selector joypad > did not advance one");
    input.mouseX=2; input.mouseY=60; input.mousePressed=MOUSE_BUTTON_LEFT; Game_HandleInput(); Input_consumePressed();
    if(Game_LevelIndex()!=0) fail("selector mouse < did not go back one");
    /* Leave the selector on level 2 so the existing skill-inventory regression
       below continues to exercise the same authored level as earlier passes. */
    input.mouseX=93; input.mouseY=60; input.pressed=INPUT_A; Game_HandleInput(); Input_consumePressed();
    if(Game_LevelIndex()!=1) fail("selector > did not restore level two before PLAY");
    input.mouseX=36; input.mouseY=60; input.pressed=INPUT_A; Game_HandleInput(); Input_consumePressed();
    if(Game_Mode()!=GAME_LOADING || !Game_WorldLoadPending()) fail("selector PLAY did not request load");
    { u16 savedLevel=0u; u8 savedAudio=0u;
      if(!Progress_LoadProfile(&savedLevel,&savedAudio) || savedLevel!=1u)
          fail("PLAY did not persist last solo level");
    }
    if(Audio_HostScene()!=0xffu) fail("music was not stopped before world load");
    Game_Draw();
    if(FB_GetPixel(48,60)==7u) fail("cursor remained visible during level loading");
    if(!loadWorld(Game_LevelIndex())) fail("external level stream load");
    if(Levels_SelectorCacheReady()) fail("world load did not invalidate selector cache");
    Game_AcknowledgeWorldLoad();
    if(Game_Mode()!=GAME_PLAY || Game_WorldLoadPending()) fail("load acknowledge did not enter play");
    if(Game_SkillRemaining(SKILL_CLIMBER)!=8 || Game_SkillRemaining(SKILL_FLOATER)!=8)
        fail("per-level skill inventory not loaded");

    /* Start pause/menu preserves the current world. The shared pointer now
       dictates the highlighted row: a D-pad edge alone must not jump the menu. */
    input.mouseFlags=1; input.mouseX=70; input.mouseY=28;
    input.pressed=INPUT_START; Game_HandleInput(); Input_consumePressed();
    if(Game_Mode()!=GAME_MENU) fail("Start did not open in-game menu");
    input.mouseX=70; input.mouseY=60; Game_Draw();
    if(FB_GetPixel(70,60)!=7) fail("pause menu cursor disappeared");
    input.mouseY=28; input.pressed=INPUT_DOWN; input.held=0; Game_HandleInput(); Input_consumePressed();
    input.pressed=INPUT_A; Game_HandleInput(); Input_consumePressed();
    if(Game_Mode()!=GAME_PLAY) fail("D-pad edge moved menu without cursor motion");

    input.mouseY=42; input.pressed=INPUT_START; Game_HandleInput(); Input_consumePressed();
    input.pressed=INPUT_A; Game_HandleInput(); Input_consumePressed();
    if(Game_Mode()!=GAME_MENU || !Game_SpeedMode()) fail("cursor-selected SPEED did not toggle 4X");
    input.mouseY=47; input.pressed=0; Game_HandleInput(); Input_consumePressed();
    input.pressed=INPUT_A; Game_HandleInput(); Input_consumePressed();
    if(Audio_Mode()!=AUDIO_MODE_SFX) fail("cursor-selected AUDIO did not cycle to SFX");
    { u16 savedLevel=0u; u8 savedAudio=AUDIO_MODE_BOTH;
      if(!Progress_LoadProfile(&savedLevel,&savedAudio) || savedAudio!=AUDIO_MODE_SFX)
          fail("menu audio choice was not persisted");
    }
    Game_HostSetLem(0,100,100,1,LEM_WALKER);
    Game_HostSetCounts(1u,0u,0u);
    input.mouseY=52; input.pressed=0; Game_HandleInput(); Input_consumePressed();
    input.pressed=INPUT_A; Game_HandleInput(); Input_consumePressed();
    if(Game_Mode()!=GAME_PLAY || Game_Lem(0)->state!=LEM_UNUSED || Game_Dead()!=m1.initial)
        fail("cursor-selected NUKE did not account for active+unreleased lemmings");
    input.mouseY=57; input.pressed=INPUT_START; Game_HandleInput(); Input_consumePressed();
    input.pressed=INPUT_A; Game_HandleInput(); Input_consumePressed();
    if(Game_Mode()!=GAME_LOADING || !Game_SelectorLoadPending()) fail("cursor-selected Quit did not request selector reload");
    Audio_StopMusic();
    if(!Game_LoadSelectorCache() || Game_Mode()!=GAME_LEVEL_SELECT) fail("quit selector cache reload failed");
    input.mouseFlags=0;
    if(Audio_HostScene()!=AUDIO_SCENE_MENU) fail("quit selector did not restore menu music");
    /* Put normal music+SFX back for the remainder of regression testing. */
    Audio_SetMode(AUDIO_MODE_BOTH);
    (void)Progress_SetAudioMode(AUDIO_MODE_BOTH);
    if(Audio_Mode()!=AUDIO_MODE_BOTH) fail("audio mode restore after menu test");

    /* Limited skills consume only on successful assignment. Low Clearance has
       all eight classic skills and is part of the strict curated set. */
    Game_HostRequestLevel(lowIdx); if(!loadWorld(lowIdx)) fail("load Low Clearance"); Game_AcknowledgeWorldLoad();
    Game_HostSetLem(0,100,100,1,LEM_WALKER);
    Audio_HostResetStats();
    if(!Game_HostTryAssignSkill(0,SKILL_BUILDER)) fail("available builder rejected");
    if(Game_SkillRemaining(SKILL_BUILDER)!=4) fail("builder count not decremented");
    if(Audio_HostSfxCount(AUDIO_SFX_SKILL_ASSIGN)!=1u) fail("skill assignment SFX not fired");

    /* Pass 13 forgiving Basher assignment: click before a small ramp, walk it,
       then automatically begin bashing at the first wall that cannot be
       stepped over. This is the exact level-1 usability regression. */
    {
        u16 ex; u8 ey; u16 bx; u8 by; u8 t,yy;
        if(!find_empty_rect(bashIdx,24,20,&ex,&ey)) fail("no empty host area for armed Basher test");
        Game_HostRequestLevel(bashIdx); if(!loadWorld(bashIdx)) fail("load Bashers for armed Basher"); Game_AcknowledgeWorldLoad();
        Game_HostSetCounts(m0.initial,0,0);
        bx=(u16)(ex+2u); by=(u8)(ey+12u);
        /* Flat ground, then a one-pixel ramp/plateau, then a thick wall. */
        for(t=0;t<5u;t++) World_AddMask((s16)(bx+t),(s16)(by+1u),onePixel,1,1,0,15);
        for(t=5u;t<9u;t++) World_AddMask((s16)(bx+t),(s16)by,onePixel,1,1,0,15);
        for(t=9u;t<12u;t++) for(yy=(u8)(by-7u);yy<=by;yy++)
            World_AddMask((s16)(bx+t),(s16)yy,onePixel,1,1,0,15);
        Game_HostSetLem(0,(s16)bx,(s16)by,1,LEM_WALKER);
        if(!Game_HostTryAssignSkill(0,SKILL_BASHER)) fail("Lix Basher assignment rejected");
        if(Game_Lem(0)->state!=LEM_BASHER || (Game_Lem(0)->flags&LEM_FLAG_SHRUGGER2))
            fail("Lix Basher did not start immediately");
        for(t=0;t<14u;t++) Game_HostPhysicsTick();
    }

    /* Pass 57: source-timed Lix physics at MegaLemmings' half spatial
       scale. Lix itself runs 15 physics updates/sec, so only distances are
       halved; action-frame cadence remains in source phyus. */
    {
        u16 ex; u8 ey,t,xx,yy;
        s16 sx,sy;
        LevelMeta bm;
        char bt[40],ba[16];

        /* Level 7 is a sensitive Builder regression: it intentionally gives
           exactly two Builders. */
        if(!Levels_GetMeta(6u,&bm) || !Levels_GetText(6u,bt,ba) || strcmp(bt,"Tribute to Sliding")!=0)
            fail("Pass 57 level 7 identity");
        if(bm.skills[SKILL_BUILDER]!=2u) fail("Pass 57 level 7 Builder count");

        /* Digger: first source stroke is frame 16, then frames 4..16 loop.
           A stroke can descend 4 hi-res rows = 2 resident rows. */
        if(!find_empty_rect(bashIdx,32,28,&ex,&ey)) fail("Pass 57 no Digger area");
        Game_HostRequestLevel(bashIdx); if(!loadWorld(bashIdx)) fail("Pass 57 Digger load"); Game_AcknowledgeWorldLoad();
        sx=(s16)(ex+12u); sy=(s16)(ey+5u);
        for(yy=(u8)(sy+1);yy<(u8)(sy+15);yy++)
            for(xx=0;xx<9u;xx++) World_AddMask((s16)(sx-4+(s16)xx),(s16)yy,onePixel,1,1,0,15);
        Game_HostSetLem(0,sx,sy,1,LEM_WALKER);
        if(!Game_HostAssignSkill(0,SKILL_DIGGER)) fail("Pass 57 Digger assignment");
        for(t=0;t<15u;t++) Game_HostPhysicsTick();
        if(Game_Lem(0)->y!=sy) fail("Pass 57 Digger acted before frame 16");
        Game_HostPhysicsTick();
        if(Game_Lem(0)->y!=(s16)(sy+2)) fail("Pass 57 Digger stroke depth");
        /* Pass 67: source loops frames 4..16 inclusive, so the next stroke is
           13 phyus later, not 12. */
        for(t=0;t<12u;t++) Game_HostPhysicsTick();
        if(Game_Lem(0)->y!=(s16)(sy+2)) fail("Pass 67 Digger repeated too early");
        Game_HostPhysicsTick();
        if(Game_Lem(0)->y!=(s16)(sy+4)) fail("Pass 67 Digger 13-phyu repeat cadence");

        /* Basher: source starts frame 2, swings on 7, then advances on
           11..15: five resident pixels per complete action cycle. */
        if(!find_empty_rect(bashIdx,40,28,&ex,&ey)) fail("Pass 57 no Basher area");
        Game_HostRequestLevel(bashIdx); if(!loadWorld(bashIdx)) fail("Pass 57 Basher load"); Game_AcknowledgeWorldLoad();
        sx=(s16)(ex+7u); sy=(s16)(ey+15u);
        for(xx=0;xx<28u;xx++) World_AddMask((s16)(sx+(s16)xx),(s16)(sy+1),onePixel,1,1,0,15);
        for(yy=(u8)(sy-7);yy<=sy;yy++)
            for(xx=1;xx<28u;xx++) World_AddMask((s16)(sx+(s16)xx),(s16)yy,onePixel,1,1,0,15);
        Game_HostSetLem(0,sx,sy,1,LEM_WALKER);
        if(!Game_HostAssignSkill(0,SKILL_BASHER)) fail("Pass 57 Basher arm");
        for(t=0;t<14u;t++) Game_HostPhysicsTick();
        if(Game_Lem(0)->x!=(s16)(sx+5)) fail("Pass 59 Basher five-frame advance");

        /* Miner: erase on frame 2; move ahead on 7,8,10,11. Four source
           2-pixel advances become four resident X pixels per cycle. */
        if(!find_empty_rect(bashIdx,44,32,&ex,&ey)) fail("Pass 57 no Miner area");
        Game_HostRequestLevel(bashIdx); if(!loadWorld(bashIdx)) fail("Pass 57 Miner load"); Game_AcknowledgeWorldLoad();
        sx=(s16)(ex+10u); sy=(s16)(ey+15u);
        for(yy=(u8)(sy-6);yy<(u8)(sy+12);yy++)
            for(xx=0;xx<28u;xx++) World_AddMask((s16)(sx+(s16)xx),(s16)yy,onePixel,1,1,0,15);
        Game_HostSetLem(0,sx,sy,1,LEM_WALKER);
        if(!Game_HostAssignSkill(0,SKILL_MINER)) fail("Pass 57 Miner assignment");
        for(t=0;t<6u;t++) Game_HostPhysicsTick();
        if(Game_Lem(0)->x!=sx) fail("Pass 57 Miner moved before frame 7");
        for(t=0;t<6u;t++) Game_HostPhysicsTick();
        if(Game_Lem(0)->x!=(s16)(sx+4)) fail("Pass 59 Miner four-frame advance");

        /* Pass 68: Miner anti-shock must account for the existing half-source-
           pixel descent phase.  With one half-pixel already accrued, moving
           down one resident row adds only one source pixel of anti-shock debt
           and consumes the phase.  This uses the same support probes/state. */
        Game_HostRequestLevel(bashIdx); if(!loadWorld(bashIdx)) fail("Pass 68 Miner half-phase load"); Game_AcknowledgeWorldLoad();
        sx=(s16)(ex+10u); sy=(s16)(ey+12u);
        World_AddMask(sx,(s16)(sy+2),onePixel,1,1,0,15);
        Game_HostSetLem(0,sx,sy,1,LEM_MINER);
        Game_HostSetLemDynamics(0,0u,0x10u,0u,0u,0u);
        Game_HostPhysicsTick();
        if(Game_Lem(0)->state!=LEM_MINER || Game_Lem(0)->y!=(s16)(sy+1) ||
           Game_Lem(0)->work!=1u || (Game_Lem(0)->fallen&0x10u))
            fail("Pass 68 Miner half-phase anti-shock accounting");

        /* Pass 60: Lix Miner turns immediately when its frame-2 deletion
           mask hits steel. The checked erase API reports this from the steel
           tile already fetched to protect deletion, with no extra SPI probe. */
        Game_HostRequestLevel(bashIdx); if(!loadWorld(bashIdx)) fail("Pass 60 Miner steel load"); Game_AcknowledgeWorldLoad();
        sx=(s16)(ex+10u); sy=(s16)(ey+18u);
        for(yy=(u8)(sy-10);yy<(u8)(sy+4);yy++) for(xx=0;xx<10u;xx++)
            World_HostSetSteel((u16)(sx+(s16)xx),yy,1u);
        Game_HostSetLem(0,sx,sy,1,LEM_WALKER);
        if(!Game_HostAssignSkill(0,SKILL_MINER)) fail("Pass 60 Miner steel assignment");
        for(t=0;t<3u;t++) Game_HostPhysicsTick();
        if(Game_Lem(0)->state!=LEM_WALKER || Game_Lem(0)->dir!=-1)
            fail("Pass 60 Miner did not turn immediately on steel");

        /* Builder: source onBecome frame 6, brick at 8, moves ahead at
           13 and 14. Half scale is a 6x1 brick, +2 X / -1 Y per brick. */
        if(!find_empty_rect(bashIdx,48,36,&ex,&ey)) fail("Pass 57 no Builder area");
        Game_HostRequestLevel(bashIdx); if(!loadWorld(bashIdx)) fail("Pass 57 Builder load"); Game_AcknowledgeWorldLoad();
        sx=(s16)(ex+10u); sy=(s16)(ey+24u);
        Game_HostSetLem(0,sx,sy,1,LEM_WALKER);
        if(!Game_HostAssignSkill(0,SKILL_BUILDER)) fail("Pass 57 Builder assignment");
        Game_HostPhysicsTick();
        if(Game_Lem(0)->x!=sx || Game_Lem(0)->y!=sy) fail("Pass 59 Builder frame 6 motion");
        Game_HostPhysicsTick();
        if(Game_Lem(0)->x!=sx || Game_Lem(0)->y!=sy) fail("Pass 59 Builder frame 7 motion");
        Game_HostPhysicsTick();
        if(Game_Lem(0)->x!=sx || Game_Lem(0)->y!=(s16)(sy-1)) fail("Pass 59 Builder frame 8 rise");
        for(xx=0;xx<6u;xx++) if(!World_HostSolid((u16)(sx+(s16)xx),(u8)sy)) fail("Pass 57 Builder 6-pixel brick");
        for(t=0;t<6u;t++) Game_HostPhysicsTick();
        if(Game_Lem(0)->x!=(s16)(sx+2) || Game_Lem(0)->y!=(s16)(sy-1)) fail("Pass 57 Builder +2/-1 geometry");

        /* Reassignment queues another 12 bricks without resetting the cycle. */
        Game_HostRequestLevel(bashIdx); if(!loadWorld(bashIdx)) fail("Pass 57 Builder chain load"); Game_AcknowledgeWorldLoad();
        Game_HostSetSkillCount(SKILL_BUILDER,2u); Game_HostSetLem(0,sx,sy,1,LEM_WALKER);
        if(!Game_HostTryAssignSkill(0,SKILL_BUILDER) || !Game_HostTryAssignSkill(0,SKILL_BUILDER) ||
           Game_Lem(0)->work!=(u8)(UL_BUILDER_STEPS*2u)) fail("Pass 57 Builder queue");

        /* Blocker field is half of Lix's |dx|<14, -8<dy<16 source field. */
        Game_HostRequestLevel(bashIdx); if(!loadWorld(bashIdx)) fail("Pass 57 Blocker load"); Game_AcknowledgeWorldLoad();
        sx=(s16)(ex+10u); sy=(s16)(ey+20u);
        for(xx=0;xx<24u;xx++) World_AddMask((s16)(sx+(s16)xx-2),(s16)(sy+1),onePixel,1,1,0,15);
        Game_HostSetLem(0,sx,sy,1,LEM_WALKER); Game_HostSetLem(1,(s16)(sx+7),sy,1,LEM_BLOCKER);
        Game_HostPhysicsTick();
        if(Game_Lem(0)->dir!=1 || Game_Lem(0)->x!=(s16)(sx+1)) fail("Blocker turned Walker on exclusive field boundary");
        Game_HostPhysicsTick();
        if(Game_Lem(0)->dir!=-1 || Game_Lem(0)->x!=sx) fail("Blocker did not turn then move Walker inside field");
        /* The same field must not turn a lix that is already walking away. */
        Game_HostSetLem(0,(s16)(sx+5),sy,-1,LEM_WALKER);
        Game_HostPhysicsTick();
        if(Game_Lem(0)->dir!=-1 || Game_Lem(0)->x!=(s16)(sx+4)) fail("Pass 57 Blocker turned an escaping walker");
        Game_HostSetLem(0,(s16)(sx+14),sy,-1,LEM_WALKER);
        Game_HostPhysicsTick();
        if(Game_Lem(0)->dir!=-1 || Game_Lem(0)->x!=(s16)(sx+13)) fail("Blocker mirrored exclusive boundary");
        Game_HostPhysicsTick();
        if(Game_Lem(0)->dir!=1 || Game_Lem(0)->x!=(s16)(sx+14)) fail("Blocker mirrored turn-and-move");
        Game_HostSetLem(0,(s16)(sx+1),sy,1,LEM_WALKER);
        Game_HostSetLemDynamics(0,0u,0u,0u,0u,0x80u); /* permanent Runner */
        Game_HostPhysicsTick();
        if(Game_Lem(0)->dir!=-1 || Game_Lem(0)->x!=(s16)(sx-1)) fail("Blocker consumed Runner's second step");
        /* A replay-created blocker affects the current phyu, even though its
           old render slot was a Walker at physics entry. */
        {
            GameHostReplayEvent event={0u,SKILL_BLOCKER,1u};
            Game_HostSetLem(0,(s16)(sx+1),sy,1,LEM_WALKER);
            Game_HostSetLem(1,(s16)(sx+7),sy,1,LEM_WALKER);
            Game_HostSetSkillCount(SKILL_BLOCKER,1u);
            Game_HostReplaySet(&event,1u);
            Game_HostPhysicsTick();
            if(Game_HostReplayFailed() || Game_Lem(0)->dir!=-1 || Game_Lem(0)->x!=sx)
                fail("New replay Blocker field was delayed one phyu");
            Game_HostReplaySet(0,0u);
        }
    }

    /* Pass 64: Walker -> Faller constructs a fresh Lix Faller job.  The
       Walker animation phase must not leak into Faller.frame because Lix uses
       the Faller's own frame when deciding short-fall vs Lander behavior. */
    {
        u16 ex; u8 ey,t; s16 sx,sy;
        if(!find_empty_rect(bashIdx,20,20,&ex,&ey)) fail("Pass 64 no fresh-Faller area");
        Game_HostRequestLevel(bashIdx); if(!loadWorld(bashIdx)) fail("Pass 64 fresh-Faller load"); Game_AcknowledgeWorldLoad();
        sx=(s16)(ex+6u); sy=(s16)(ey+5u);
        /* Three supported steps advance Walker.frame to 3; the fourth step
           walks off the ledge and must enter a frame-0 Faller. */
        for(t=1u;t<=3u;t++) World_AddMask((s16)(sx+t),(s16)(sy+1),onePixel,1,1,0,15);
        Game_HostSetLem(0,sx,sy,1,LEM_WALKER);
        for(t=0u;t<3u;t++) Game_HostPhysicsTick();
        if(Game_Lem(0)->state!=LEM_WALKER || Game_Lem(0)->frame!=3u) fail("Pass 64 Walker phase setup");
        Game_HostPhysicsTick();
        if(Game_Lem(0)->state!=LEM_FALLER || Game_Lem(0)->frame!=0u) fail("Pass 64 Faller inherited Walker frame");
    }

    /* Faller keeps source 4..8 hi-res speed and a one-bit remainder, so the
       first five source moves halve exactly to 2,2,3,4,4 resident pixels.
       Floater opening likewise follows 6,6,2,0,0,2,4 -> 3,3,1,0,0,1,2. */
    {
        u16 ex; u8 ey,t; s16 sx,sy;
        if(!find_empty_rect(bashIdx,20,48,&ex,&ey)) fail("Pass 57 no faller/floater area");
        Game_HostRequestLevel(bashIdx); if(!loadWorld(bashIdx)) fail("Pass 57 Faller load"); Game_AcknowledgeWorldLoad();
        sx=(s16)(ex+8u); sy=(s16)(ey+4u);
        Game_HostSetLem(0,sx,sy,1,LEM_FALLER);
        Game_HostSetLemDynamics(0,UL_FALL_INITIAL,0u,0u,0u,0u);
        for(t=0;t<5u;t++) Game_HostPhysicsTick();
        if(Game_Lem(0)->y!=(s16)(sy+15)) fail("Pass 57 exact half-scale Faller accumulation");
        if(Game_Lem(0)->frame!=3u) fail("Long Faller wrapped into short-fall phase");
        /* Land after the packed frame would previously wrap to 0/1. Lix
           enters frame-0 Lander, holds for two phyus, then walks. */
        World_AddMask(sx,(s16)(sy+35),onePixel,1,1,0,15);
        for(t=0;t<12u && Game_Lem(0)->fallSpeed;t++) Game_HostPhysicsTick();
        if(Game_Lem(0)->state!=LEM_FALLER || Game_Lem(0)->fallSpeed || Game_Lem(0)->work)
            fail("Long fall skipped frame-0 Lander");
        Game_HostPhysicsTick();
        if(Game_Lem(0)->state!=LEM_FALLER) fail("Long fall Lander ended early");
        Game_HostPhysicsTick();
        if(Game_Lem(0)->state!=LEM_WALKER || Game_Lem(0)->x!=sx)
            fail("Long fall Lander duration");

        Game_HostRequestLevel(bashIdx); if(!loadWorld(bashIdx)) fail("Pass 57 Floater load"); Game_AcknowledgeWorldLoad();
        Game_HostSetLem(0,sx,sy,1,LEM_FALLER);
        Game_HostSetLemDynamics(0,UL_FALL_TERMINAL,UL_FLOATER_OPEN_FALL,0u,LEM_FLAG_FLOATER,0u);
        for(t=0;t<7u;t++) Game_HostPhysicsTick();
        if(Game_Lem(0)->y!=(s16)(sy+10)) fail("Pass 57 Floater opening speed sequence");
    }

    /* Pass 59 performance guard: source-pixel Faller collision precision must
       not turn into extra SPI tile traffic for a full 60-lix falling crowd.
       Pass 57 and Pass 59 both read 32 solid tiles in this synthetic case. */
    {
        u16 fi=34u; LevelMeta fm; u8 n;
        if(!Levels_GetMeta(fi,&fm) || fm.initial!=60u) fail("Pass 59 60-faller perf level");
        Game_HostRequestLevel(fi); if(!loadWorld(fi)) fail("Pass 59 60-faller perf load"); Game_AcknowledgeWorldLoad();
        for(n=0;n<60u;n++){
            Game_HostSetLem(n,(s16)(4u+(u16)n*5u),20,1,LEM_FALLER);
            Game_HostSetLemDynamics(n,UL_FALL_INITIAL,0u,0u,0u,0u);
        }
        Game_HostResetPerf(); Game_HostPhysicsTick();
        if(World_HostSolidTileReads()>32u) fail("Pass 59 Faller SPI tile-read budget regressed");
        printf("pass59 faller perf: 60 fallers solid-tile reads=%lu\n",(unsigned long)World_HostSolidTileReads());
    }

    /* Steel survives destructive masks; ordinary terrain mutates visual and collision together. */
    {
        u16 li; int found=0;
        for(li=0;li<Levels_Count() && !found;li++) found=find_pixel(li,1,&x,&y);
        if(!found) fail("curated pack contains no steel");
        {
            u8 before=World_HostPixel(x,y);
            if(World_EraseMask((s16)x,(s16)y,onePixel,1,1,0)!=0) fail("steel reported erased");
            if(!World_HostSolid(x,y) || !World_HostSteel(x,y) || World_HostPixel(x,y)!=before)
                fail("steel changed after erase mask");
        }
    }
    if(!find_pixel(bashIdx,0,&x,&y)) fail("Bashers contains no ordinary terrain");
    if(!World_EraseMask((s16)x,(s16)y,onePixel,1,1,0)) fail("ordinary terrain did not erase");
    if(World_HostSolid(x,y) || World_HostPixel(x,y)!=1) fail("erase visual/collision mismatch");
    if(!World_AddMask((s16)x,(s16)y,onePixel,1,1,0,15)) fail("terrain add rejected");
    if(!World_HostSolid(x,y) || World_HostPixel(x,y)!=15) fail("add visual/collision mismatch");

    /* Fling exploder: five-second fuse, larger crater, and nearby lemming gets
       an actual ballistic state rather than merely dying/standing still. */
    Game_HostRequestLevel(behindIdx); if(!loadWorld(behindIdx)) fail("load BEHIND YOU"); Game_AcknowledgeWorldLoad();
    Game_HostSetLem(0,200,100,1,LEM_BLOCKER);
    Game_HostSetLem(1,210,100,1,LEM_BLOCKER);
    World_AddMask(200,101,onePixel,1,1,0,15);
    World_AddMask(210,101,onePixel,1,1,0,15);
    if(!Game_HostAssignSkill(0,SKILL_BOMBER)) fail("fling bomber assignment");
    Audio_HostResetStats();
    Game_HostPhysicsTick();
    if(Audio_HostSfxCount(AUDIO_SFX_EXPLOSION)!=1u) fail("solo immediate explosion SFX not fired");
    if(Game_Lem(0)->state!=LEM_UNUSED) fail("exploder source survived");
    if(Game_Lem(1)->state==LEM_UNUSED || Game_Lem(1)->state!=LEM_FLINGER) fail("EXPLODER2 did not fling neighbor");
    if(World_HostSolid(200,97)) fail("large explosion crater did not clear center terrain");

    /* Alternating multi-hatch release: first and second spawn use different
       entrances, matching the classic multi-entrance behavior. */
    Game_HostRequestLevel(backslashIdx); if(!loadWorld(backslashIdx)) fail("load Backslash"); Game_AcknowledgeWorldLoad();
    {
        LevelMeta mm; u8 t;
        if(!Levels_GetMeta(backslashIdx,&mm)) fail("Backslash metadata reread");
        Game_HostPhysicsTick();
        if(Game_Spawned()!=1) fail("first multi-hatch spawn");
        if(Game_Lem(0)->x!=(s16)mm.hatches[0].x) fail("first hatch X");
        for(t=0;t<=mm.releaseTicks;t++) Game_HostPhysicsTick();
        if(Game_Spawned()<2) fail("second multi-hatch spawn");
        if(Game_Lem(1)->x!=(s16)mm.hatches[1].x || Game_Lem(1)->y<(s16)Level_HatchY(&mm,1))
            fail("multi-hatch release did not alternate");
    }

    /* Pass 23 adds Lix's six assignable skills to the classic eight; the
       fourteen-skill HUD slides without growing beyond eight physical slots. */
    Game_HostRequestLevel(blockIdx); if(!loadWorld(blockIdx)) fail("load Blockers for Walker"); Game_AcknowledgeWorldLoad();
    Game_HostSetSkillCount(SKILL_WALKER,2);
    Game_HostSetLem(0,120,80,1,LEM_BLOCKER);
    if(!Game_HostTryAssignSkill(0,SKILL_WALKER) || Game_Lem(0)->state!=LEM_WALKER) fail("Walker did not cancel blocker");
    Game_HostSetLem(0,120,80,1,LEM_WALKER);
    if(!Game_HostTryAssignSkill(0,SKILL_WALKER) || Game_Lem(0)->dir!=-1) fail("Walker did not turn walker");
    { u8 si; for(si=0;si<SKILL_COUNT;si++) Game_HostSetSkillCount(si,0); Game_HostSetSkillCount(SKILL_WALKER,2); }
    input.pressed=INPUT_B; input.held=0; Game_HandleInput(); Input_consumePressed();
    if(Game_CurrentSkill()!=SKILL_WALKER) fail("extended skill cycling");
    Game_HostSetVisualClock(0); Game_Draw(); HUD_Publish();
    if(HUD_HostCell(21,0)!=HUD_TILE_ICON_NORMAL_BASE+SKILL_WALKER ||
       HUD_HostCell(21,1)!=HUD_TILE_ICON_SELECTED_BODY) fail("sliding Walker HUD slot");

    /* Exercise every other Lix-specific assignable skill in a deliberately
       empty patch of a real packed map. These are mechanics regressions, not
       only enum/icon checks. */
    {
        u16 ex; u8 ey; s16 lx; u8 ly,t;
        if(!find_empty_rect(bashIdx,32,24,&ex,&ey)) fail("no empty host area for extended skills");
        lx=(s16)(ex+8u); ly=(u8)(ey+14u);

        /* Runner is permanent and performs walker movement twice per tick. */
        Game_HostRequestLevel(bashIdx); if(!loadWorld(bashIdx)) fail("load Runner test"); Game_AcknowledgeWorldLoad();
        for(t=0;t<8u;t++) World_AddMask((s16)(lx+t),(s16)(ly+1u),onePixel,1,1,0,15);
        Game_HostSetSkillCount(SKILL_RUNNER,1); Game_HostSetLem(0,lx,ly,1,LEM_WALKER);
        if(!Game_HostTryAssignSkill(0,SKILL_RUNNER)) fail("Runner assignment rejected");
        Game_HostPhysicsTick();
        if(Game_Lem(0)->x!=(s16)(lx+2)) fail("Runner did not move twice per tick");
        if(Game_HostTryAssignSkill(0,SKILL_RUNNER)) fail("Runner assigned twice");

        /* Climber uses Lix's source frames 3 -> 4..12, with 1/2-scale
           upward motion 1,2,1 on source frames 9,10,11. */
        Game_HostRequestLevel(bashIdx); if(!loadWorld(bashIdx)) fail("load Climber cadence test"); Game_AcknowledgeWorldLoad();
        for(t=0;t<12u;t++) World_AddMask((s16)(lx+t),(s16)(ly+1u),onePixel,1,1,0,15);
        { u8 cy; for(cy=(u8)(ly-12u);cy<=ly;cy++) World_AddMask((s16)(lx+1),(s16)cy,onePixel,1,1,0,15); }
        Game_HostSetSkillCount(SKILL_CLIMBER,1); Game_HostSetLem(0,lx,ly,1,LEM_WALKER);
        if(!Game_HostTryAssignSkill(0,SKILL_CLIMBER)) fail("Climber ability assignment");
        Game_HostPhysicsTick();
        if(Game_Lem(0)->state!=LEM_CLIMBER || Game_Lem(0)->work!=3u) fail("Climber did not enter on source frame 3");
        for(t=0;t<5u;t++) Game_HostPhysicsTick();
        if(Game_Lem(0)->y!=ly) fail("Climber moved before source frame 9");
        Game_HostPhysicsTick();
        if(Game_Lem(0)->y!=(s16)(ly-1)) fail("Climber frame 9 half-scale motion");
        Game_HostPhysicsTick();
        if(Game_Lem(0)->y!=(s16)(ly-3)) fail("Climber frame 10 half-scale motion");
        Game_HostPhysicsTick();
        if(Game_Lem(0)->y!=(s16)(ly-4)) fail("Climber frame 11 half-scale motion");

        /* Jumper uses source 6,-8 or runner 8,-12 velocities, halved. */
        Game_HostRequestLevel(bashIdx); if(!loadWorld(bashIdx)) fail("load Jumper test"); Game_AcknowledgeWorldLoad();
        Game_HostSetSkillCount(SKILL_JUMPER,1); Game_HostSetLem(0,lx,ly,1,LEM_WALKER);
        if(!Game_HostTryAssignSkill(0,SKILL_JUMPER) || Game_Lem(0)->state!=LEM_FLINGER) fail("Jumper assignment/state");
        Game_HostPhysicsTick();
        if(Game_Lem(0)->state!=LEM_FLINGER || Game_Lem(0)->x!=(s16)(lx+3) || Game_Lem(0)->y!=(s16)(ly-4))
            fail("Jumper 3/-4 half-scale launch");
        Game_HostRequestLevel(bashIdx); if(!loadWorld(bashIdx)) fail("load Runner-Jumper test"); Game_AcknowledgeWorldLoad();
        Game_HostSetLem(0,lx,ly,1,LEM_WALKER);
        if(!Game_HostAssignSkill(0,SKILL_RUNNER) || !Game_HostAssignSkill(0,SKILL_JUMPER)) fail("Runner-Jumper assignment");
        Game_HostPhysicsTick();
        if(Game_Lem(0)->x!=(s16)(lx+4) || Game_Lem(0)->y!=(s16)(ly-6)) fail("Runner-Jumper 4/-6 half-scale launch");

        /* Pass 66: compact Jumper/Tumbler distinctions reuse fallen bit 7
           without growing LemState. Low-body wall hits turn ordinary Jumpers. */
        Game_HostRequestLevel(bashIdx); if(!loadWorld(bashIdx)) fail("load Pass 66 Jumper wall-turn test"); Game_AcknowledgeWorldLoad();
        World_AddMask((s16)(lx+1),(s16)ly,onePixel,1,1,0,15);
        Game_HostSetLem(0,lx,ly,1,LEM_FLINGER);
        Game_HostSetLemDynamics(0,0u,0u,(u8)(s8)4,0u,0u);
        Game_HostPhysicsTick();
        if(Game_Lem(0)->state!=LEM_FLINGER || Game_Lem(0)->dir!=-1 || (s8)Game_Lem(0)->work!=-4)
            fail("Pass 71 source-scale Jumper low-wall turn");

        /* A rising Jumper that bonks its head becomes a true Tumbler, rebounds
           at +4 source Y speed before gravity, and approximately halves source X. */
        Game_HostRequestLevel(bashIdx); if(!loadWorld(bashIdx)) fail("load Pass 66 Jumper head-bonk test"); Game_AcknowledgeWorldLoad();
        World_AddMask((s16)(lx+3),(s16)(ly-6),onePixel,1,1,0,15);
        Game_HostSetLem(0,lx,ly,1,LEM_FLINGER);
        Game_HostSetLemDynamics(0,(u8)(s8)-4,0u,(u8)(s8)6,0u,0u);
        Game_HostPhysicsTick();
        if(Game_Lem(0)->state!=LEM_FLINGER || !(Game_Lem(0)->fallen&0x80u) ||
           (s8)Game_Lem(0)->fallSpeed!=4 || (s8)Game_Lem(0)->work!=3)
            fail("Pass 71 source-scale Jumper head-bonk to Tumbler");

        /* A fast descending Jumper promotes to Tumbler at the source float
           threshold even without Floater ability. */
        Game_HostRequestLevel(bashIdx); if(!loadWorld(bashIdx)) fail("load Pass 66 fast-Jumper promotion test"); Game_AcknowledgeWorldLoad();
        Game_HostSetLem(0,lx,ly,1,LEM_FLINGER);
        Game_HostSetLemDynamics(0,14u,0u,0u,0u,0u);
        Game_HostPhysicsTick();
        if(Game_Lem(0)->state!=LEM_FLINGER || !(Game_Lem(0)->fallen&0x80u) || (s8)Game_Lem(0)->fallSpeed<16)
            fail("Pass 71 source-scale fast Jumper did not promote to Tumbler");

        /* Ballistic landing uses the same 126-source-pixel safe-fall boundary
           as Lix on ordinary maps, with no extra collision probes. */
        Game_HostRequestLevel(bashIdx); if(!loadWorld(bashIdx)) fail("load Pass 66 ballistic splat boundary test"); Game_AcknowledgeWorldLoad();
        World_AddMask(lx,(s16)(ly+1),onePixel,1,1,0,15);
        Game_HostSetLem(0,lx,ly,1,LEM_FLINGER);
        Game_HostSetLemDynamics(0,2u,126u,0u,0u,0u);
        Game_HostPhysicsTick();
        if(Game_Lem(0)->state!=LEM_WALKER) fail("Pass 66 126px ballistic safe landing");
        Game_HostSetLem(0,lx,ly,1,LEM_FLINGER);
        Game_HostSetLemDynamics(0,2u,127u,0u,0u,0u);
        Game_HostPhysicsTick();
        if(Game_Lem(0)->state!=LEM_UNUSED) fail("Pass 66 127px ballistic splat");

        /* Platformer follows Lix's first 26-frame cycle: first long brick on
           frame 2, then a one-pixel rise and two forward moves on 7/8. */
        Game_HostRequestLevel(bashIdx); if(!loadWorld(bashIdx)) fail("load Platformer test"); Game_AcknowledgeWorldLoad();
        Game_HostSetSkillCount(SKILL_PLATFORMER,1); Game_HostSetLem(0,lx,ly,1,LEM_WALKER);
        Game_HostResetPerf();
        if(!Game_HostTryAssignSkill(0,SKILL_PLATFORMER)) fail("Platformer assignment rejected");
        Game_HostPhysicsTick();
        if(Game_Lem(0)->x!=lx || Game_Lem(0)->y!=ly) fail("Platformer acted on virtual pre-frame");
        Game_HostPhysicsTick();
        if(Game_Lem(0)->x!=lx || Game_Lem(0)->y!=ly) fail("Platformer acted before frame 2");
        Game_HostPhysicsTick();
        if(!World_HostSolid((u16)lx,(u8)ly)) fail("Platformer first long brick missing");
        for(t=0;t<6u;t++) Game_HostPhysicsTick();
        if(Game_Lem(0)->x!=(s16)(lx+2) || Game_Lem(0)->y!=(s16)(ly-1)) fail("Platformer first-cycle movement");
        { u32 p9=World_HostSolidTileReads(),p26;
          for(t=0;t<17u;t++) Game_HostPhysicsTick();
          p26=World_HostSolidTileReads();
          if(p9>5u || p26>9u) fail("Pass 59 Platformer collision-probe budget regressed");
          printf("pass59 platformer perf: solid-tile reads 9ticks=%lu 26ticks=%lu\n",(unsigned long)p9,(unsigned long)p26);
        }

        /* Pass 65: Shrugger2 must fit the packed four-bit flags field. The
         * old Basher-pending flag was reserved after Pass 59, so bit 3 now
         * carries Platformer's stand-up pseudo-state at zero SRAM/SPI cost. */
        Game_HostRequestLevel(bashIdx); if(!loadWorld(bashIdx)) fail("load Shrugger2 packed-flag test"); Game_AcknowledgeWorldLoad();
        Game_HostSetLem(0,lx,ly,1,LEM_PLATFORMER);
        Game_HostSetLemDynamics(0,25u,0u,0u,0u,0u);
        Game_HostPhysicsTick();
        if(Game_Lem(0)->state!=LEM_WALKER || !(Game_Lem(0)->flags&LEM_FLAG_SHRUGGER2) || Game_Lem(0)->work!=15u)
            fail("Pass 65 Shrugger2 packed flag did not persist");
        { s16 sx=Game_Lem(0)->x, sy=Game_Lem(0)->y;
          Game_HostPhysicsTick();
          if(Game_Lem(0)->x!=sx || Game_Lem(0)->y!=sy || !(Game_Lem(0)->flags&LEM_FLAG_SHRUGGER2) || Game_Lem(0)->work!=14u)
              fail("Pass 65 Shrugger2 stand-up cadence");
        }

        /* Cuber requires ground, converts to terrain, and sacrifices the lix. */
        Game_HostRequestLevel(bashIdx); if(!loadWorld(bashIdx)) fail("load Cuber test"); Game_AcknowledgeWorldLoad();
        World_AddMask(lx,(s16)(ly+1u),onePixel,1,1,0,15);
        Game_HostSetSkillCount(SKILL_CUBER,1); Game_HostSetLem(0,lx,ly,1,LEM_WALKER);
        if(!Game_HostTryAssignSkill(0,SKILL_CUBER) || Game_Lem(0)->state!=LEM_CUBER) fail("Cuber assignment rejected");
        Game_HostPhysicsTick(); Game_HostPhysicsTick();
        if(Game_Lem(0)->state!=LEM_CUBER || World_HostSolid((u16)lx,(u8)(ly-4u))) fail("Cuber grew too early");
        Game_HostPhysicsTick();
        if(!World_HostSolid((u16)lx,(u8)ly)) fail("Cuber first growth stage");
        Game_HostPhysicsTick(); Game_HostPhysicsTick(); Game_HostPhysicsTick();
        if(Game_Lem(0)->state!=LEM_UNUSED || !World_HostSolid((u16)lx,(u8)(ly-4u))) fail("Cuber staged terrain conversion");

        /* Batter launches a lix in front of it, including a blocker. */
        Game_HostRequestLevel(bashIdx); if(!loadWorld(bashIdx)) fail("load Batter test"); Game_AcknowledgeWorldLoad();
        for(t=0;t<16u;t++) World_AddMask((s16)(lx+t),(s16)(ly+1u),onePixel,1,1,0,15);
        Game_HostSetSkillCount(SKILL_BATTER,1);
        Game_HostSetLem(0,(s16)(lx+6),ly,1,LEM_BLOCKER); Game_HostSetLem(1,lx,ly,1,LEM_WALKER);
        if(!Game_HostTryAssignSkill(1,SKILL_BATTER)) fail("Batter assignment rejected");
        for(t=0;t<UL_BATTER_WINDUP;t++) Game_HostPhysicsTick();
        if(Game_Lem(0)->state!=LEM_FLINGER || (s8)Game_Lem(0)->work!=10 || (s8)Game_Lem(0)->fallSpeed!=-12 ||
           !(Game_Lem(0)->fallen&0x80u))
            fail("Pass 71 Batter source-scale 10/-12 launch");

        /* Highest logical skill still lands in physical HUD slot eight. */
        { u8 si; for(si=0;si<SKILL_COUNT;si++) Game_HostSetSkillCount(si,0); Game_HostSetSkillCount(SKILL_CUBER,2); }
        input.pressed=INPUT_B; input.held=0; Game_HandleInput(); Input_consumePressed();
        if(Game_CurrentSkill()!=SKILL_CUBER) fail("Cuber extended skill cycling");
        Game_HostSetVisualClock(0); Game_Draw(); HUD_Publish();
        if(HUD_HostCell(21,0)!=HUD_TILE_ICON_NORMAL_BASE+SKILL_CUBER ||
           HUD_HostCell(21,1)!=HUD_TILE_ICON_SELECTED_BODY) fail("sliding Cuber HUD slot");
    }

    /* Pass 36 uses one exact two-byte semantic frame over both transports.
       Exhaustively round-trip every assignment/tick combination plus the
       three non-assignment commands. First bytes are 0x81..0xEA and second
       bytes always have bit 7 clear, making a dropped byte self-recovering. */
    {
        u8 tt,target,skill,pair[2]; LinkFrame wf;
        for(tt=0;tt<16u;tt++){
            if(!Link_EncodeWire(tt,LINK_ACTION_NONE,0,0,pair) ||
               !Link_DecodeWire(pair,&wf) || wf.tick!=tt || wf.action!=LINK_ACTION_NONE)
                fail("Pass 36 NONE wire roundtrip");
            if(pair[0]<0x81u || pair[0]>0xeau || (pair[1]&0x80u)) fail("Pass 36 pair framing range");
            if(!Link_EncodeWire(tt,LINK_ACTION_QUIT,0,0,pair) || !Link_DecodeWire(pair,&wf) || wf.action!=LINK_ACTION_QUIT)
                fail("Pass 36 QUIT wire roundtrip");
            if(!Link_EncodeWire(tt,LINK_ACTION_RATE,0,0,pair) || !Link_DecodeWire(pair,&wf) || wf.action!=LINK_ACTION_RATE || wf.value!=0u)
                fail("Pass 36 RATE- wire roundtrip");
            if(!Link_EncodeWire(tt,LINK_ACTION_RATE,0,1,pair) || !Link_DecodeWire(pair,&wf) || wf.action!=LINK_ACTION_RATE || wf.value!=1u)
                fail("Pass 36 RATE+ wire roundtrip");
            for(target=0;target<60u;target++) for(skill=0;skill<14u;skill++){
                if(!Link_EncodeWire(tt,LINK_ACTION_ASSIGN,target,skill,pair) || !Link_DecodeWire(pair,&wf) ||
                   wf.tick!=tt || wf.action!=LINK_ACTION_ASSIGN || wf.target!=target || wf.value!=skill)
                    fail("Pass 36 assignment wire roundtrip");
            }
        }
    }

    /* Pass 74 direct cable auto-role follows the Catacombs token model: each
       side advertises a token, lower token is canonical P1, and a separate ACK
       proves that both peers saw the role before level loading. Discovery also
       remains alive during tick-0 sync for a later-entering peer. */
    Link_StartCableAuto(); Link_HostSetCableToken(3u);
    if(Link_Status()!=LINK_STATUS_CONNECTING) fail("auto cable did not enter discovery");
    Link_HostInjectCableBeacon(9u);
    if(Link_Player()!=0u || Link_MatchReady()) fail("auto cable P1 candidate/early match");
    Link_HostInjectCableAck(3u);
    if(!Link_MatchReady() || Link_Player()!=0u) fail("auto cable lower token not P1");
    Link_HostResetTxStats(); Link_BeginGameplay(); Link_Poll();
    if(Link_HostTxCount()<2u) fail("auto cable discovery did not persist into sync");
    Link_Stop();

    Link_StartCableAuto(); Link_HostSetCableToken(12u);
    Link_HostInjectCableBeacon(2u); Link_HostInjectCableAck(12u);
    if(!Link_MatchReady() || Link_Player()!=1u) fail("auto cable higher token not P2");
    Link_Stop();

    Link_StartCableAuto(); Link_HostSetCableToken(5u);
    Link_HostInjectCableBeacon(5u);
    if(Link_MatchReady()) fail("auto cable token collision matched");
    /* Host re-roll is deterministic here (token 1 after StartCableAuto's first
       draw), making the collision recovery itself directly testable. */
    Link_HostInjectCableBeacon(9u); Link_HostInjectCableAck(1u);
    if(!Link_MatchReady() || Link_Player()!=0u) fail("auto cable token collision did not recover");
    Link_Stop();

    /* Deterministic cable smoke test. The level-load acknowledgement begins
       LinkCore; physics cannot advance until the common tick-0 pair exists. */
    Link_StartCable(0);
    Game_HostRequestLevel(Levels_LinkIndex()); if(!loadWorld(Levels_LinkIndex())) fail("load Invertislands link"); Game_AcknowledgeWorldLoad();
    Game_HostPhysicsTick();
    if(Game_Spawned()!=0) fail("link advanced without peer frame");
    Link_HostInjectRemote(0u,1,LINK_ACTION_NONE,0,0);
    if(!Link_Field()) fail("cable tick-0 sync not ready");
    Game_HostPhysicsTick();
    if(Game_Spawned()!=2 || !Game_Lem(0) || !Game_Lem(30)) fail("link pair spawn count");
    if(Game_Lem(0)->x!=(s16)(last.hatches[0].x+(last.hatches[0].dir<0?-1:0)) || Game_Lem(30)->x!=(s16)(last.hatches[1].x+(last.hatches[1].dir<0?-1:0))) fail("link team slot/hatch ownership");
    Game_HostSetLem(0,120,80,1,LEM_WALKER);
    if(!Link_QueueAction(LINK_ACTION_ASSIGN,0,SKILL_BLOCKER)) fail("queue local link assignment");
    Link_HostInjectRemote(1u,1,LINK_ACTION_NONE,0,0);
    { u8 f,did=0; for(f=0;f<6u;f++) if(Link_Field()){ Game_HostPhysicsTick(); did=1; break; } if(!did) fail("field scheduler did not capture tick 1"); }
    if(Game_Lem(0)->state!=LEM_BLOCKER || Game_SkillRemaining(SKILL_BLOCKER)!=98u) fail("lockstep skill assignment/inventory");
    Link_Stop();

    /* Cable and UzeNet share the same adaptive field scheduler. Delaying one
       remote tick by two video fields must increase local action lag without
       stopping wall-clock capture; eight stable early-ready ticks then pay
       one field back. */
    Link_StartCable(0); Link_BeginGameplay();
    Link_HostInjectRemote(0u,1,LINK_ACTION_NONE,0,0);
    if(!Link_Field()) fail("adaptive cable tick 0");
    Link_Advance();
    { u8 f; for(f=0;f<5u;f++) if(Link_Field()) fail("adaptive cable advanced before delayed peer"); }
    Link_HostInjectRemote(1u,1,LINK_ACTION_NONE,0,0);
    if(!Link_Field()) fail("adaptive cable delayed tick not released");
    Link_Advance();
    if(Link_LagFields()!=2u) fail("adaptive cable did not accumulate two lag fields");
    {
        u16 tick; u8 before=Link_LagFields();
        for(tick=2u;tick<12u;tick++){
            u8 guard=0; Link_HostInjectRemote(tick,1,LINK_ACTION_NONE,0,0);
            while(!Link_Field() && ++guard<8u){}
            if(guard>=8u) fail("adaptive cable stable tick timeout");
            Link_Advance();
        }
        if(Link_LagFields()>=before) fail("adaptive cable did not claw back lag");
    }
    Link_Stop();

    /* Blocking a cable tick causes only the ordinary two-byte word to be
       repeated. There is no ACK/NACK/latency message stream. */
    Link_StartCable(0); Link_BeginGameplay(); Link_HostInjectRemote(0u,1,LINK_ACTION_NONE,0,0);
    if(!Link_Field()) fail("repair cable tick 0");
    Link_Advance();
    { u8 f; for(f=0;f<4u;f++) (void)Link_Field(); } /* capture local tick 1 */
    Link_HostResetTxStats();
    { u8 f; for(f=0;f<3u;f++) (void)Link_Field(); }
    if(Link_HostTxCount()!=1u) fail("cable implicit repair did not send exactly one pair");
    Link_Stop();

    /* UzeNet matchmaking changes only transport/slot acquisition. Once Room
       supplies the slot and peer-ready barrier, the exact same tick-0 and
       assignment words are consumed by LinkCore. */
    Link_StartUzeNet(); Link_HostSetUzeNetMatched(0); Link_BeginGameplay(); Link_HostSetUzeNetPeerReady();
    Link_HostInjectRemote(0u,1,LINK_ACTION_NONE,0,0);
    if(!Link_Field()) fail("UzeNet tick-0 common-core sync");
    { LinkFrame a,b; if(!Link_GetFrame(0,&a) || !Link_GetFrame(1,&b) || a.tick!=0u || b.tick!=0u) fail("UzeNet common frames"); }
    Link_Advance();
    if(!Link_QueueAction(LINK_ACTION_ASSIGN,59,SKILL_CUBER)) fail("UzeNet queue assignment");
    Link_HostInjectRemote(1u,1,LINK_ACTION_RATE,0,1);
    { u8 f,ready=0; for(f=0;f<5u;f++) if(Link_Field()){ ready=1; break; } if(!ready) fail("UzeNet common scheduler tick 1"); }
    { LinkFrame a,b; if(!Link_GetFrame(0,&a) || !Link_GetFrame(1,&b) || a.action!=LINK_ACTION_ASSIGN || a.target!=59u || a.value!=SKILL_CUBER || b.action!=LINK_ACTION_RATE || b.value!=1u) fail("UzeNet/cable semantic parity"); }
    Link_Advance(); Link_Stop();

    /* Camera uses actual dimensions. */
    Game_HostRequestLevel(bashIdx); if(!loadWorld(bashIdx)) fail("reload Bashers"); Game_AcknowledgeWorldLoad();
    Game_HostSetCamera(999,200);
    if(Game_CameraX()!=(u16)(m0.width-UL_SCREEN_WIDTH) || (Game_CameraX()&1u)) fail("actual-width camera X clamp");
    if(Game_CameraY()!=96) fail("actual-height camera Y clamp");

    /* Pass 27 accepts current-Lix torus levels. Metadata costs no new bytes,
       cameras can straddle both seams, and the compact render coordinates are
       interpreted in the shortest wrapped screen space. */
    {
        u16 torusIdx; LevelMeta tm; u16 yy; u8 foundFloor=0;
        if(!findLevel("Stripe",&torusIdx) || !Levels_GetMeta(torusIdx,&tm) ||
           !Level_TorusX(&tm) || !Level_TorusY(&tm)) fail("torus metadata");
        Game_HostRequestLevel(torusIdx); if(!loadWorld(torusIdx)) fail("load torus level"); Game_AcknowledgeWorldLoad();
        Game_HostSetCamera((u16)(tm.width+7u),(u16)(tm.height+5u));
        if(Game_CameraX()!=6u || Game_CameraY()!=5u) fail("torus camera coordinate wrap");
        Game_HostSetCamera((u16)(tm.width-20u),(u16)(tm.height-6u));
        if(!World_EnsureViewport(torusIdx,Game_CameraX(),Game_CameraY())) fail("torus resident viewport");
        World_ReadViewport(Game_CameraX(),Game_CameraY(),displayBuffer);
        Game_HostSetLem(3,10,10,1,LEM_BLOCKER); Game_Draw();
        if(FB_GetPixel(30,13)!=7u && FB_GetPixel(30,7)!=7u) fail("torus wrapped render position");
        /* Find a walkable floor at wrapped X=0 and verify a walker crossing
           the right edge enters X=0 instead of turning or dying. */
        for(yy=7u;yy+2u<tm.height;yy++){
            if(!World_HostSolid(0,yy) && World_HostSolid(0,(u16)(yy+1u)) &&
               World_HostHazard(0,yy)==WORLD_HAZARD_NONE){ foundFloor=1; break; }
        }
        if(foundFloor){
            Game_HostSetLem(0,(s16)(tm.width-1u),(s16)yy,1,LEM_WALKER); Game_HostPhysicsTick();
            if(Game_Lem(0)->x!=0) fail("torus walker seam crossing");
        }
    }

    /* The crowd now uses four visible hair/body color variants instead of one
       identical green/blue sprite palette. */
    Game_HostSetCamera(0,0);
    Game_HostSetLem(0,12,20,1,LEM_BLOCKER);
    Game_HostSetLem(1,24,20,1,LEM_BLOCKER);
    Game_HostSetLem(2,36,20,1,LEM_BLOCKER);
    Game_HostSetLem(3,48,20,1,LEM_BLOCKER);
    Game_Draw();
    {
        u8 c0=FB_GetPixel(12,17),c1=FB_GetPixel(24,17),c2=FB_GetPixel(36,17),c3=FB_GetPixel(48,17);
        if(c0==c1 || c0==c2 || c0==c3 || c1==c2 || c1==c3 || c2==c3) fail("lemming body colors not distinct");
    }
    /* Pass 34 returns to the fully resident 608x200 world while retaining
       the 60-entry/240-byte compact render pool and its tenth X bit. */
    if(UL_MAX_LEMS!=60) fail("Pass 34 lemming capacity");
    { u16 wi; LevelMeta wm;
      if(!findLevel("Survival of the Craftiest",&wi) || !Levels_GetMeta(wi,&wm) || wm.width<=512u || wm.width>UL_WORLD_WIDTH)
          fail("Pass 34 resident wide-map metadata");
      Game_HostRequestLevel(wi); if(!loadWorld(wi)) fail("load resident wide map"); Game_AcknowledgeWorldLoad();
      Game_HostSetCamera(464,0);
      Game_HostSetLem(59,540,20,1,LEM_BLOCKER);
      Game_Draw();
      if(FB_GetPixel(76,17)!=7u) fail("compact render slot 59 / tenth X bit");
    }
    Game_HostRequestLevel(bashIdx); if(!loadWorld(bashIdx)) fail("restore Bashers after wide render test"); Game_AcknowledgeWorldLoad();
    Game_HostSetCamera(0,0);

    /* Native-width tool/worker icons stay visible; selection is a steady
       underline. Both full-height count columns remain present. */
    if(HUD_TILE_COUNT!=59u) fail("native-width HUD tile set mismatch");
    Game_HostSetVisualClock(0); Game_Draw(); HUD_Publish();
    if(HUD_HostCell((u8)(SKILL_BASHER*3u),0)!=(u8)(HUD_TILE_ICON_NORMAL_BASE+SKILL_BASHER) ||
       HUD_HostCell((u8)(SKILL_BASHER*3u),1)!=HUD_TILE_ICON_SELECTED_BODY)
        fail("tile HUD selected skill or steady underline missing");
    if(HUD_HostCell((u8)(SKILL_BASHER*3u+1u),0)==HUD_TILE_BLANK ||
       HUD_HostCell((u8)(SKILL_BASHER*3u+2u),0)==HUD_TILE_BLANK)
        fail("tile HUD selected count disappeared");
    Game_HostSetVisualClock(16); Game_Draw(); HUD_Publish();
    if(HUD_HostCell((u8)(SKILL_BASHER*3u),0)!=(u8)(HUD_TILE_ICON_NORMAL_BASE+SKILL_BASHER) ||
       HUD_HostCell((u8)(SKILL_BASHER*3u),1)!=HUD_TILE_ICON_SELECTED_BODY)
        fail("tile HUD selection changed across former blink phases");
    HUD_Gameplay(531u,0,0,m0.skills,SKILL_COUNT,SKILL_BASHER,0,0,255u,1,0,0,0,0,0); HUD_Publish();
    if(HUD_HostCell(24,1)!=HUD_TILE_SYM_L ||
       HUD_HostCell(25,1)!=(u8)(HUD_TILE_SMALLDIGIT_WHITE_BASE+5u) ||
       HUD_HostCell(26,1)!=(u8)(HUD_TILE_SMALLDIGIT_WHITE_BASE+3u) ||
       HUD_HostCell(27,1)!=(u8)(HUD_TILE_SMALLDIGIT_WHITE_BASE+2u))
        fail("three-digit gameplay level HUD");
    HUD_Gameplay(0u,0,0,m0.skills,SKILL_COUNT,SKILL_BASHER,0,0,255u,1,0,0,0,1,125u); HUD_Publish();
    if(HUD_HostCell(24,1)!=(u8)(HUD_TILE_SMALLDIGIT_GREEN_BASE+0u) ||
       HUD_HostCell(25,1)!=(u8)(HUD_TILE_SMALLDIGIT_SPLIT_BASE+2u) ||
       HUD_HostCell(26,1)!=(u8)(HUD_TILE_SMALLDIGIT_WHITE_BASE+0u) ||
       HUD_HostCell(27,1)!=(u8)(HUD_TILE_SMALLDIGIT_WHITE_BASE+5u))
        fail("timed gameplay HUD MMSS");
    Game_HostSetVisualClock(0);
    Game_HostRequestLevel(climbIdx); if(!loadWorld(climbIdx)) fail("load climber/floater level"); Game_AcknowledgeWorldLoad();
    if(Game_CurrentSkill()!=SKILL_CLIMBER) fail("expected climber as first available skill");
    Game_HostSetCamera(100,20);
    input.mouseFlags=1; input.mouseX=(s8)(UL_SCREEN_WIDTH/2); input.mouseY=20; input.mouseDX=7; input.mouseDY=-4;
    input.mousePressed=MOUSE_BUTTON_RIGHT; input.mouseHeld=MOUSE_BUTTON_RIGHT;
    Game_HandleInput();
    if(Game_CurrentSkill()!=SKILL_FLOATER) fail("RMB did not cycle skill");
    if(Game_CameraX()!=100 || Game_CameraY()!=20) fail("RMB still drags camera");
    Input_consumePressed(); input.mouseHeld=0; input.mouseFlags=0;

    /* Release-rate control: R makes the authored spawn interval faster, L
       restores it toward the level minimum. X hold is temporary 4x physics. */
    Game_HostRequestLevel(behindIdx); if(!loadWorld(behindIdx)) fail("reload BEHIND YOU for rate test"); Game_AcknowledgeWorldLoad();
    { u8 base=Game_ReleaseTicks();
      if(Game_ReleaseRate()!=1u || base<1u) fail("initial release rate state");
      input.pressed=INPUT_R; input.held=0; Game_HandleInput(); Input_consumePressed();
      if(Game_ReleaseRate()<=1u || Game_ReleaseTicks()>=base) fail("R did not increase release rate");
      input.pressed=INPUT_L; Game_HandleInput(); Input_consumePressed();
      if(Game_ReleaseRate()!=1u || Game_ReleaseTicks()!=base) fail("L did not restore release rate");
    }
    /* Optional level timers count 15 deterministic simulation ticks per
       second. Existing solo Lix levels are unlimited; this synthetic timer
       verifies the runtime path independently of source-format semantics. */
    Game_HostSetTimer(2u);
    { u8 ti;
      for(ti=0;ti<14u;ti++) Game_HostPhysicsTick();
      if(Game_TimeRemaining()!=2u) fail("timer decremented before 15 ticks");
      Game_HostPhysicsTick();
      if(Game_TimeRemaining()!=1u) fail("timer did not decrement at 15 ticks");
    }
    Game_HostSetTimer(0u);

    Game_HostSetLem(0,120,100,1,LEM_DROWNER);
    input.held=INPUT_X; Game_AfterPublish();
    if(Game_Lem(0)->state!=LEM_UNUSED) fail("X fast-forward did not execute immediate physics tick");
    input.held=0;

    /* A permanent blocker is terminal in this classic-skill subset. Once all
       lemmings have spawned, blockers count as accounted-for so a solved level
       cannot hang forever waiting for an impossible blocker release. */
    Game_HostRequestLevel(blockIdx); if(!loadWorld(blockIdx)) fail("load Blockers for accounted test"); Game_AcknowledgeWorldLoad();
    { LevelMeta bm;
      if(!Levels_GetMeta(blockIdx,&bm)) fail("Blockers metadata reread");
      if(!find_pixel(blockIdx,0,&x,&y) || y==0) fail("no blocker support terrain");
      Game_HostSetCounts(bm.initial,bm.required,(u8)(bm.initial-bm.required-1u));
      Game_HostSetLem(0,(s16)x,(s16)(y-1u),1,LEM_BLOCKER);
      Game_HostPhysicsTick();
      if(Game_Mode()!=GAME_WON) fail("terminal blocker did not count as accounted");
    }

    /* Completion is keyed by the stable all-source ordinal, not selector
       position. A win persists and an untouched level remains incomplete. */
    Progress_HostClear();
    if(Progress_IsComplete(m0.sourceIndex)) fail("fresh progress not clear");
    Game_HostRequestLevel(bashIdx); if(!loadWorld(bashIdx)) fail("load Bashers for completion"); Game_AcknowledgeWorldLoad();
    Game_HostSetCounts(m0.initial,m0.required,(u8)(m0.initial-m0.required));
    Audio_HostResetStats();
    Game_HostPhysicsTick();
    if(Game_Mode()!=GAME_WON || !Progress_IsComplete(m0.sourceIndex)) fail("level clear not persisted");
    if(Audio_HostScene()!=AUDIO_SCENE_RESULT || Audio_HostSfxCount(AUDIO_SFX_WIN)!=1u)
        fail("level-clear audio transition");
    if(Progress_IsComplete(m1.sourceIndex)) fail("completion leaked to another source ID");

    /* Pass 59: every embedded WATCH stream is a proof, not a movie. Load the
       compact UZRS event stream into the same 808-byte SPI-cache abstraction
       used by hardware, run the normal physics engine, and require a win. */
    {
        u16 li; u8 proofs=0;
        Progress_HostClear();
        for(li=0;li<Levels_SingleCount();li++) if(Levels_HasSolution(li)){
            u16 ticks=0; LevelMeta pm;
            if(!Levels_GetMeta(li,&pm)) fail("Pass 59 WATCH metadata");
            Game_HostRequestSolution(li);
            if(!loadWorld(li) || !Levels_LoadSolution(li)) fail("Pass 59 WATCH load");
            Game_AcknowledgeWorldLoad();
            while(Game_Mode()==GAME_PLAY && ticks<20000u){ Game_HostPhysicsTick(); ticks++; }
            if(Game_Mode()!=GAME_WON){
                fprintf(stderr,"FAIL: Pass 59 WATCH proof level=%u mode=%u tick=%u saved=%u\n",
                        (unsigned)(li+1u),(unsigned)Game_Mode(),(unsigned)ticks,(unsigned)Game_Saved());
                exit(1);
            }
            if(Progress_IsComplete(pm.sourceIndex)){
                fprintf(stderr,"WATCH index=%u source=%u requested=%u\n",li,pm.sourceIndex,Game_SolutionRequested());
                fail("WATCH incorrectly unlocked progress");
            }
            proofs++;
        }
        if(proofs!=33u) fail("Pass 109 embedded WATCH proof count");
    }

    /* Every level in the user-visible pack must decode completely. */
    {
        u16 li;
        for(li=0;li<Levels_Count();li++){
            LevelMeta m; u16 cx,cy;
            if(!Levels_GetMeta(li,&m) || !loadWorld(li)) fail("curated packed level decode");
            cx=m.hatches[0].x>(UL_SCREEN_WIDTH/2)?(u16)(m.hatches[0].x-(UL_SCREEN_WIDTH/2)):0;
            cy=Level_HatchY(&m,0)>32?(u16)(Level_HatchY(&m,0)-32u):0;
            if(m.width>UL_SCREEN_WIDTH && cx>m.width-UL_SCREEN_WIDTH) cx=(u16)(m.width-UL_SCREEN_WIDTH); else if(m.width<=UL_SCREEN_WIDTH) cx=0;
            if(m.height>64 && cy>m.height-64u) cy=(u16)(m.height-64u); else if(m.height<=64) cy=0;
            cx&=(u16)~1u;
            if(m.width>UL_WORLD_WIDTH || m.height>UL_WORLD_HEIGHT) fail("resident level exceeds 608x200");
            if(!World_EnsureViewport(li,cx,cy)) fail("resident viewport unavailable");
            World_ReadViewport(cx,cy,displayBuffer);
        }
    }

    printf("PASS: pass43 independent HUD/playfield colors + pass42 SPI selector + resident 608x200 + adaptive Pair14 + 591 solos + zero gameplay SD\n");
    printf("first: %s / last: %s\n",t0,tl);
    return 0;
}
