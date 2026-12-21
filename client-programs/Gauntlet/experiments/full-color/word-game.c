/* Shared game flow, native simulation and saves remain owned by Gauntlet.c.
 * Reuse the retired 32-byte native sprite-background buffer for persistent
 * renderer context. Modal/SD scratch therefore cannot corrupt that context.
 */
#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
#include "monsters.h"
#include "preview.h"
#include "link.h"
#include "bootfs.h"
#include "asset-catalog.h"
#include "word-game.h"
#include "word-compose.h"
#include "word-layout.h"
#include "word-scratch.h"
extern uint8_t hero_background[],s240_workspace[],s240_pair_lut[],s240_hud_map[];
extern uint8_t cached_x,cached_y,hud_valid,join_notice,gauntlet_spi_banks;
extern volatile uint8_t s240_busy,s240_error;
extern volatile uint16_t s240_x,s240_y,s240_frames;
extern uint8_t ReadExact(void *,uint16_t),StreamAsset(uint32_t,uint32_t,uint16_t *);
extern uint8_t FullColorWordLoad(uint8_t,uint16_t);
extern void FullColorWordLutLoad(void);
extern void FullColorWordLutRepairLive(FullColorWordContext *);
extern uint16_t FullColorWordHeroCacheProbe(uint16_t,uint16_t,uint16_t,FullColorWordContext *);
extern void FullColorWordHeroCacheStore(uint16_t,uint16_t,uint16_t,FullColorWordContext *,uint8_t);
extern void FullColorWordViewBuild(uint16_t,uint16_t);
extern void FullColorWordCamera(uint16_t,uint16_t);
extern void SpiRamReadInto(uint8_t,uint16_t,void *,uint16_t);
extern void SpiRamWriteFrom(uint8_t,uint16_t,const void *,uint16_t);
extern uint8_t SpiRamReadU8(uint8_t,uint16_t);
extern void SpiRamWriteU8(uint8_t,uint16_t,uint8_t);
extern void FullColorWordTileWrite(uint8_t,uint8_t,uint8_t);
extern uint16_t FullColorWordCompareKinds(void);
extern void FullColorWordCompareReadGroup(uint8_t,uint8_t);
extern uint8_t FullColorWordNormalizeGroup(uint8_t,uint8_t,uint8_t);
extern void PlayerRenderSwap(void),HudInventoryText(uint16_t,uint16_t),fc_hud_build(const uint8_t *);
extern const uint16_t fc_word_atlas_crc PROGMEM;
#define CONTEXT ((FullColorWordContext *)(void *)hero_background)
#define READY hero_background[31]
#define PATCHED hero_background[24]
#define PATCH_RECLAIM hero_background[23]
#define SNAP_ACTIVE hero_background[25]
#define SNAP_MASK (*(uint16_t *)(void *)(hero_background+26))
#define SNAP_VALID hero_background[28]
#define SCENE_CHANGED hero_background[29]
#define REUSED hero_background[30]
#define BLOCK (s240_workspace+41)
static const uint16_t hero_start[4] PROGMEM={396,433,470,507};
/* Byte16 is the assembly native-cache highwater;17..22 remain unused. */
_Static_assert(sizeof(FullColorWordContext)==16,"Native cache highwater overlaps word context");
_Static_assert(12+(ENEMY_SHOT_COUNT/2)*sizeof(Shot)<=FC_WORD_PLAYER_SHOT_OFFSET,"Enemy shot keys overlap player shots");
_Static_assert(FC_WORD_PLAYER_SHOT_OFFSET+sizeof(shots)<=FC_WORD_SNAPSHOT_BYTES,"Player shot keys exceed prefix");

#if FC_WORD_PICTURE_REUSE
/* Only offline single-player is eligible for this first exact reuse path.
 * Other modes keep the full renderer, including local input prediction.
 * Extend this key when adding other world overlays (hurt/timer/special art). */
static uint8_t same_picture(void){
    uint8_t *now=(uint8_t *)0x500,*old=(uint8_t *)0x540;
    uint8_t group,n,changed=0,visible,coarse_x=s240_x>>3,coarse_y=s240_y>>3;
    uint16_t candidates=0,bit,current_mask=0;
    SNAP_ACTIVE=0;
    if(player_count!=1||view_player||link_state==3||!player_enabled||
       !player_health||player_exit||player_transition||room_frames||dragon_scene){
        SNAP_VALID=0;return 0;
    }
    SNAP_ACTIVE=1;
    memset(now,0,FC_WORD_SNAPSHOT_BYTES);
    *(uint16_t *)(void *)(now+0)=s240_x;*(uint16_t *)(void *)(now+2)=s240_y;
    *(uint16_t *)(void *)(now+4)=player_px;*(uint16_t *)(void *)(now+6)=player_py;
    now[8]=player_pose;now[9]=player_class;
    uint8_t slot=monster_tick%ENEMY_SHOT_COUNT,index=0;
    for(n=0;n<ENEMY_SHOT_COUNT;++n,slot=(slot+1)%ENEMY_SHOT_COUNT){
        Shot shot;
        if((slot+monster_tick)&1)continue;
        FireballGet(slot,&shot);
        if(shot.life){memcpy(now+12+index*6,&shot,6);now[10]=monster_tick%ENEMY_SHOT_COUNT;}
        ++index;
    }
    for(n=0;n<2;++n)if(shots[n].life){
        uint8_t *key=now+FC_WORD_PLAYER_SHOT_OFFSET+n*sizeof(Shot);
        memcpy(key,shots+n,sizeof(Shot));key[5]=1; /* Lifetime is not artwork. */
    }
    if(!SNAP_VALID||SCENE_CHANGED||cached_x==255)goto prefix_changed;
    SpiRamReadInto(3,(uint16_t)FC_WORD_SNAPSHOT_PREFIX,old,FC_WORD_SNAPSHOT_BYTES);
    if(memcmp(now,old,FC_WORD_SNAPSHOT_BYTES)){
        /* A one-cell camera step replaces only its newly exposed edges.
         * Larger jumps and changed enemy-shot priority keep the full path. */
        if(memcmp(now+10,old+10,FC_WORD_PLAYER_SHOT_OFFSET-10))goto prefix_changed;
        if(((*(uint16_t *)(void *)now^*(uint16_t *)(void *)old)&~7U)||
           ((*(uint16_t *)(void *)(now+2)^*(uint16_t *)(void *)(old+2))&~7U)){
            if(!FullColorWordPatchCamera(s240_x,s240_y,CONTEXT))goto prefix_changed;
            changed=1;
        }
        if(memcmp(now+4,old+4,6)){
            if(!changed)FullColorWordPatchClear();changed=1;
            FullColorWordPatchSprite(*(uint16_t *)(void *)(old+4),*(uint16_t *)(void *)(old+6),CONTEXT);
            FullColorWordPatchSprite(player_px,player_py,CONTEXT);
        }
        for(n=0;n<2;++n){
            uint8_t *a=old+FC_WORD_PLAYER_SHOT_OFFSET+n*sizeof(Shot),*b=now+FC_WORD_PLAYER_SHOT_OFFSET+n*sizeof(Shot);
            if(!memcmp(a,b,sizeof(Shot)))continue;
            if(!changed){FullColorWordPatchClear();changed=1;}
            if(a[5])FullColorWordPatchSprite(*(uint16_t *)(void *)a-6,*(uint16_t *)(void *)(a+2)-6,CONTEXT);
            if(b[5])FullColorWordPatchSprite(*(uint16_t *)(void *)b-6,*(uint16_t *)(void *)(b+2)-6,CONTEXT);
        }
        SpiRamWriteFrom(3,(uint16_t)FC_WORD_SNAPSHOT_PREFIX,now,FC_WORD_SNAPSHOT_BYTES);
    }
    /* Compact the mirror to candidate groups before the record buffer
     * reuses those bytes. Empty groups require no record/snapshot reads. */
    SpiRamReadInto(0,15808,now,128);
    candidates=FullColorWordCompareKinds();
    for(group=0,bit=1;group<16;++group,bit<<=1){
        visible=0;
        if(!(candidates&bit)){
            if(!(SNAP_MASK&bit))continue;
            memset(now,0,32);
        }else{
            FullColorWordCompareReadGroup(group,((uint8_t *)FC_WORD_COMPARE_KINDS)[group]);
            visible=FullColorWordNormalizeGroup(coarse_x,coarse_y,((uint8_t *)FC_WORD_COMPARE_KINDS)[group]);
        }
        if(visible)current_mask|=bit;
        if(!visible&&!(SNAP_MASK&bit))continue;
        if(SNAP_MASK&bit)SpiRamReadInto(3,(uint16_t)FC_WORD_SNAPSHOT_BASE+(uint16_t)group*32,old,32);
        else memset(old,0,32);
        if(!memcmp(now,old,32))continue;
        for(n=0;n<8;++n){
            if(!memcmp(now+n*4,old+n*4,4))continue;
            if(!changed){FullColorWordPatchClear();changed=1;}
            if(old[n*4+1]&128)FullColorWordPatchMark(old[n*4],old[n*4+1]&127,CONTEXT);
            if(now[n*4+1]&128)FullColorWordPatchMark(now[n*4],now[n*4+1]&127,CONTEXT);
        }
        if(visible)SpiRamWriteFrom(3,(uint16_t)FC_WORD_SNAPSHOT_BASE+(uint16_t)group*32,now,32);
    }
    SNAP_MASK=current_mask;
    if(changed)FullColorWordPatchCommit();
    return changed?2:1;
prefix_changed:
    SpiRamWriteFrom(3,(uint16_t)FC_WORD_SNAPSHOT_PREFIX,now,FC_WORD_SNAPSHOT_BYTES);
    return 0;
}

/* Called after a fully rendered eight-slot group. Source scratch has no
 * remaining users; the bitmap/info and caller's saved registers survive. */
void FullColorWordStoreActorGroup(uint8_t end_slot){
    uint8_t *commands=(uint8_t *)FC_WORD_ACTOR_COMMANDS;
    for(uint8_t n=0;n<8;++n)if(commands[n*4+1]&128){
        uint8_t group=(end_slot-1)>>3;
        SpiRamWriteFrom(3,(uint16_t)FC_WORD_SNAPSHOT_BASE+(uint16_t)group*32,commands,32);
        SNAP_MASK|=(uint16_t)1<<group;return;
    }
}
#endif

uint8_t FullColorWordGameLoad(uint8_t level,uint16_t game_crc){
    uint16_t crc=65535,expected;
    READY=0;SNAP_VALID=0;SCENE_CHANGED=1;REUSED=0;PATCHED=0;PATCH_RECLAIM=0;s240_busy=1;
    if(gauntlet_spi_banks<4)return 2;
    if(pf_mount((FATFS *)s240_workspace)||BootFsOpen(ASSET_FCART))return 26;
    if(!ReadExact(BLOCK,10)||memcmp_P(BLOCK,PSTR("FCA1"),4)||
       *(uint32_t *)(void *)(BLOCK+4)!=78848UL)return 26;
    expected=*(uint16_t *)(void *)(BLOCK+8);
    if(expected!=pgm_read_word(&fc_word_atlas_crc)||StreamAsset(131072UL,78848UL,&crc)||crc!=expected)return 26;
    if(FullColorWordLoad(level,game_crc))return 26;
    memset(CONTEXT,0,sizeof(*CONTEXT));
    CONTEXT->last_valid=32; /* One foreground copy per current camera cell. */
    return 0;
}

void FullColorWordRebuildGrid(void){
    uint8_t y,x,id,*refs=(uint8_t *)0x500,*attrs=(uint8_t *)0x540,*ids=(uint8_t *)0x580;
    for(y=0;y<60;++y){
        SpiRamReadInto(1,(uint16_t)80704+(uint16_t)y*64,refs,64);
        SpiRamReadInto(1,(uint16_t)84544+(uint16_t)y*64,attrs,64);
        for(x=0;x<64;++x){
            id=SpiRamReadU8(3,(uint16_t)FC_WORD_SCENE_BASE+FC_WORD_LOOKUP_OFFSET+((uint16_t)(attrs[x]&7)<<8)+refs[x]);
            if(id==255){s240_error=26;return;}
            ids[x]=id;
        }
        SpiRamWriteFrom(3,(uint16_t)FC_WORD_SCENE_BASE+(uint16_t)y*64,ids,64);
    }
}

void FullColorWordWorldRestore(void){
    s240_busy=1;
    SNAP_VALID=0;SNAP_ACTIVE=0;SCENE_CHANGED=1;SNAP_MASK=0;
    if(READY){
        FullColorWordComposeReset(CONTEXT);
        FullColorWordRebuildGrid();
        if(s240_error)return;
    }
    CONTEXT->first_page=SpiRamReadU8(3,(uint16_t)FC_WORD_SCENE_BASE+FC_WORD_INFO_OFFSET);
    CONTEXT->page=CONTEXT->first_page;
    CONTEXT->camera_x=s240_x;CONTEXT->camera_y=s240_y;
    FullColorWordLutLoad();FullColorWordFrameInit();
    cached_x=cached_y=255;READY=1;
}

void FullColorWordSceneRestore(void){
    /* Defer until the post-simulation visual comparison. Collision/native
     * state live outside the viewport, so an unchanged picture can survive. */
}

static void hud_pad(uint8_t length){
    while(length<31)s240_hud_map[length++]=12;
    fc_hud_build(s240_hud_map);
}
void FullColorWordText(uint8_t length){
    if(length>30)length=30;
    memcpy(s240_hud_map,s240_pair_lut,length);hud_pad(length);
}

void FullColorWordSceneRefresh(void){
    uint8_t who,status=0,pose,hero,dictionary_kept=0,retry_reset=0;
    HeroPreview view;
    if(!READY||s240_error)return;
#if FC_WORD_PICTURE_REUSE
    status=same_picture();
    if(status){
        if(status==1&&(CONTEXT->camera_x!=s240_x||CONTEXT->camera_y!=s240_y)){
            CONTEXT->camera_x=s240_x;CONTEXT->camera_y=s240_y;
            FullColorWordCamera(s240_x,s240_y);
        }
        FullColorWordLutRepairLive(CONTEXT);
        if(status==1){++REUSED;goto hud;}
        SNAP_VALID=0;FullColorWordPatchRestore(CONTEXT);
        FullColorWordViewMove(s240_x,s240_y,CONTEXT);
        cached_x=s240_x>>3;cached_y=s240_y>>3;
        CONTEXT->last_valid|=128;goto draw_scene;
    }
#endif
full_picture:
    SNAP_VALID=0;
    if(cached_x!=255)FullColorWordFrameRestore(CONTEXT);
    /* Restored foreground no longer references any dynamic code. Retaining
     * the exact dictionary avoids sweeping/reallocating the same art at each
     * coarse camera step. Capacity failure retries once with a fresh epoch. */
#if FC_WORD_PICTURE_REUSE
    dictionary_kept=cached_x!=255&&!retry_reset&&!(CONTEXT->last_valid&16);
#else
    dictionary_kept=0;
#endif
    if(!dictionary_kept)FullColorWordComposeReset(CONTEXT);
    if(cached_x==255)FullColorWordViewBuild(s240_x,s240_y);
    else FullColorWordViewMove(s240_x,s240_y,CONTEXT);
    CONTEXT->camera_x=s240_x;CONTEXT->camera_y=s240_y;
    cached_x=s240_x>>3;cached_y=s240_y>>3;
    /* Old dynamic references are gone. Repair static pages now; fresh
     * allocations populate their own DAC bytes before publication. */
    FullColorWordLutRepairLive(CONTEXT);
draw_scene:
    if(CONTEXT->last_valid&128)status=FullColorWordPatchMonsters(CONTEXT,SNAP_MASK);
    else{SNAP_MASK=0;status=FullColorWordMonsters(CONTEXT);}
    if(status)goto failed;
    for(who=0;who<player_count;++who){
        if(who)PlayerRenderSwap();
        view.x=player_px;view.y=player_py;view.pose=player_pose;
#if GAUNTLET_LOCAL_PREVIEW
        if(!who)PreviewLocal(&view);
#endif
        pose=view.pose;hero=who?PlayerOtherClass():player_class;
        if(player_health&&pose<24&&(!player_exit||player_transition!=1)){
            uint16_t frame=pgm_read_word(hero_start+hero)+((pose&24)|((4-pose)&7));
            uint16_t cache=2;
#if FC_WORD_PICTURE_REUSE
            if(player_count==1&&link_state!=3)cache=FullColorWordHeroCacheProbe(view.x,view.y,frame,CONTEXT);
#endif
            if(cache){
                status=FullColorWordOverlay(view.x,view.y,frame,CONTEXT);
                if(!status&&(uint8_t)cache==1)FullColorWordHeroCacheStore(view.x,view.y,frame,CONTEXT,cache>>8);
            }
        }
        if(who)PlayerRenderSwap();
        if(status)goto failed;
    }
    /* Native global slots: one projectile per player, including when the
     * camera's primary player context has been swapped for independent view. */
    for(uint8_t n=0;n<2;++n)if(shots[n].life){
        hero=player_count==1||!(n^view_player)?player_class:PlayerOtherClass();
        status=FullColorWordOverlay(shots[n].x-6,shots[n].y-6,
            pgm_read_word(hero_start+hero)+24+((4-shots[n].direction)&7),CONTEXT);
        if(status)goto failed;
    }
    uint8_t n=monster_tick%ENEMY_SHOT_COUNT;
    for(uint8_t scanned=0;scanned<ENEMY_SHOT_COUNT;++scanned,n=(n+1)%ENEMY_SHOT_COUNT){
        Shot shot;
        if((n+monster_tick)&1)continue;
        FireballGet(n,&shot);
        if(shot.life){
            status=FullColorWordOverlay(shot.x-6,shot.y-6,168+((4-shot.direction)&7),CONTEXT);
            if(status)goto failed;
        }
    }
    if(CONTEXT->last_valid&128){++PATCHED;CONTEXT->last_valid&=127;}
    SNAP_VALID=SNAP_ACTIVE;SCENE_CHANGED=0;
hud:
    if(join_notice){--join_notice;fc_hud_build(s240_hud_map);}
    else{HudInventoryText(player_health,player_treasure);hud_pad(18);}
    hud_valid=1;
    return;
failed:
    if(status<3&&!retry_reset&&((CONTEXT->last_valid&128)||dictionary_kept)){
        CONTEXT->last_valid&=63;++PATCH_RECLAIM;retry_reset=1;
        goto full_picture;
    }
    SNAP_VALID=0;s240_error=26;
}

static void native_stamp(uint8_t x,uint8_t y,const uint8_t *refs,const uint8_t *attrs,uint8_t mask,uint8_t colored){
    uint8_t q,wx,wy,id;
    for(q=0;q<4;++q){
        if(!(mask&(1<<q)))continue;
        wx=(x+(q&1))&63;
        if((uint16_t)y+(q>>1)>=60)continue;
        wy=y+(q>>1);
        SpiRamWriteU8(0,4128+(uint16_t)wy*64+wx,refs[q]);
        SpiRamWriteU8(0,7968+(uint16_t)wy*64+wx,attrs[q]);
        if(!colored)continue;
        id=SpiRamReadU8(3,(uint16_t)FC_WORD_SCENE_BASE+FC_WORD_LOOKUP_OFFSET+((uint16_t)(attrs[q]&7)<<8)+refs[q]);
        if(id==255){s240_error=26;continue;}
        /* Native actor restoration often stamps the clean tile already here.
         * Preserve the retained foreground in that case; only real terrain
         * changes invalidate the picture and update the streamed viewport. */
        if(SpiRamReadU8(3,(uint16_t)FC_WORD_SCENE_BASE+(uint16_t)wy*64+wx)==id)continue;
        SCENE_CHANGED=1;
        SpiRamWriteU8(3,(uint16_t)FC_WORD_SCENE_BASE+(uint16_t)wy*64+wx,id);
        if(READY&&cached_x!=255&&((wx-cached_x)&63)<32&&wy>=cached_y&&wy-cached_y<25)
            FullColorWordTileWrite(wx&31,wy%25,id);
    }
}
void FullColorWordStamp(uint8_t x,uint8_t y,const uint8_t *r,const uint8_t *a,uint8_t m){native_stamp(x,y,r,a,m,1);}
void FullColorWordNativeStamp(uint8_t x,uint8_t y,const uint8_t *r,const uint8_t *a,uint8_t m){native_stamp(x,y,r,a,m,0);}
