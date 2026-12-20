/* Native projection, adjacent-exchange depth sorting, and reusable flash
 * poses. Retired VRAM holds temporary records; canonical state stays intact. */
#include "sim.h"
#include "respawn.h"
#include "world.h"
#include "actor_projection.h"
#include "actor_enemy.h"
#if DIRECT_COURSE == 3
#include "spring_cells.h"
extern uint8_t direct_pose_limits[];
extern void MmDirectSortSpringPoses(uint8_t);
#define POSE_LIMIT(i) direct_pose_limits[i]
#endif
#include "config.h"
#include <avr/pgmspace.h>
#include <spiram.h>
#if DIRECT_COURSE == 4
#include "presentation.h"
#endif

extern uint8_t vram[],direct_cells[];
extern uint8_t mm_world_enemy_draw;
extern volatile uint16_t direct_view_top;
extern volatile uint8_t direct_fine_y,direct_view_limited;
extern volatile uint8_t direct_cell_count,direct_paused;
extern volatile uint16_t direct_frame;
extern const uint8_t direct_pose_cells[] PROGMEM,direct_actor_poses[] PROGMEM,direct_actor_frames[] PROGMEM;
extern const uint16_t direct_pose_offsets[] PROGMEM;
#ifdef MM_ENEMY_EATERS
extern const uint8_t direct_eater_poses[] PROGMEM;
#endif
#ifdef MM_ENEMY_HAMMERS
extern const uint8_t direct_flat_cells[] PROGMEM,direct_flat_positions[] PROGMEM;
#endif
extern const uint8_t direct_captured_poses[] PROGMEM;
volatile uint8_t direct_scene_error,direct_pad_override;
typedef struct __attribute__((packed)){uint8_t x,y,pose,owner;} ScenePose;
ScenePose direct_poses[8];
volatile uint8_t direct_pose_count;
#define poses ((ScenePose *)(void *)vram)
typedef struct __attribute__((packed)){uint16_t ground;uint8_t index;} SortPose;
#define sorts ((SortPose *)(void *)(vram+80))
extern void MmDirectSortPoses(uint8_t);
#if DIRECT_COURSE == 3
extern uint8_t MmDirectActorPose(uint8_t,uint8_t);
#endif
extern void MmDirectEmitPose(const uint8_t *,uint8_t *,const ScenePose *,uint8_t);
#ifdef MM_ENEMY_HAMMERS
/* Native flatten descriptors share their unchanged prefix. Only the last
   cell position varies with phase; the extractor checks every reconstruction. */
void MmDirectEmitFlatPose(uint8_t *out,const ScenePose *p){
    uint8_t n=(p->pose&7)+1,variant=p->owner&3;
    const uint8_t *cells=direct_flat_cells+variant*18;
    for(uint8_t i=0;i<n;++i){
        *out++=p->x+pgm_read_byte(cells++);*out++=p->y+pgm_read_byte(cells++);*out++=pgm_read_byte(cells++);
    }
    uint16_t position=(uint16_t)(p->pose&7)*32+(p->owner>>1);
#ifdef DIRECT_PACKED_FLAT_POSITIONS
    uint8_t value=pgm_read_byte(direct_flat_positions+position),dx=value&31,dy=value>>5;
    if(dx&16)dx|=224;
    if(!dy && (n==1 || n>=4))dy=8;
    out[-3]=p->x+dx;out[-2]=p->y+dy;
#else
    const uint8_t *last=direct_flat_positions+position*2;
    out[-3]=p->x+pgm_read_byte(last);out[-2]=p->y+pgm_read_byte(last+1);
#endif
}
#endif
#define actor ((MmSpawnActor *)(void *)(vram+48))

void MmDirectBuildScene(void){
    uint8_t count=0;direct_cell_count=0;direct_pose_count=0;direct_scene_error=0;
    direct_frame=game.frame;direct_paused=game.paused;
#if DIRECT_COURSE == 4
    /* SimStep has advanced the byte clock; draw the field just simulated. */
    MmParticlesBegin(game.frame,(uint8_t)(game.world_clock-1),game.paused);
#endif
    if(game.course!=DIRECT_COURSE){direct_scene_error=1;return;}
    if(mm_world_live>=MM_WORLD_VERSION_BANKS){direct_scene_error=2;return;}
    uint16_t top=game.camera;top+=top<(192-DIRECT_VIEW_HEIGHT)/2?top:(192-DIRECT_VIEW_HEIGHT)/2;direct_view_limited=0;
    if(top<DIRECT_WORLD_FIRST){top=DIRECT_WORLD_FIRST;direct_view_limited=1;}
    if(top>DIRECT_VIEW_MAX){top=DIRECT_VIEW_MAX;direct_view_limited=1;}
    direct_view_top=top;direct_fine_y=top&7;
    uint16_t camera=top+248u;
    uint16_t base=MmWorldImageAddress(mm_world_live,0);
    for(uint8_t index=0;index<8;++index){
        uint8_t pose,owner=index;
        if(index<2){
            if(index>=game.count || !SimVisible(&game.view,index))continue;
            const Marble *p=game.player+index;uint8_t fractions=game.motion[index].fractions;
            actor->u=p->u>>4;actor->v=p->v>>4;
            actor->depth=(uint16_t)p->depth+32760u;
            actor->fraction[0]=(p->u&15)*16+(fractions&15);
            actor->fraction[1]=(p->v&15)*16+(fractions>>4);
#if DIRECT_COURSE == 4
            if(game.respawn[index].state==38){
                MmActorProjection pos=MmActorProject(actor->u,actor->v,actor->fraction[0],actor->fraction[1],actor->depth,camera);
                MmParticlesPlayer(index,pos.x,pos.y,pos.y_high,game.respawn[index].timer,
                    game.respawn[index].best_y,game.respawn[index].attempt,direct_particles.clock);
                continue;
            }
#endif
            pose=index*8+(p->roll&7);
            if(game.respawn[index].state==7 && game.respawn[index].best_y!=255){
                owner=pose|((game.respawn[index].timer>=4)<<4);pose=251;
            }
#ifdef MM_ENEMY_HAMMERS
            if(game.respawn[index].state==42 && (game.respawn[index].attempt!=5 || game.respawn[index].timer)){
                uint8_t phase=game.respawn[index].timer,counter=game.respawn[index].attempt;
                if(!phase)++counter;
                phase=(phase-1)&15;
                pose=counter<=5?128+counter:255;
                owner=(phase<<2)|(game.respawn[index].best_y==66?2:0)|index;
            }
#endif
#ifdef MM_ENEMY_SLIMES
            if(game.respawn[index].state==12 && game.motion[index].impact && game.motion[index].impact<24)
                pose=pgm_read_byte(direct_captured_poses+index*8+(p->roll&7));
#endif
        }else{
            uint16_t at=base+(uint8_t)((index-2)*32);
            SpiRamReadInto(0,at+18,&actor->behavior,5);
            uint8_t frame=actor->frame,flags=actor->flags;
            if(!actor->behavior)continue;
#if DIRECT_COURSE == 4
            if((actor->behavior==3 || (actor->behavior>=31 && actor->behavior<=37)) && !(mm_world_enemy_draw&(1u<<(index-2))))continue;
#endif
#ifdef MM_ENEMY_COURSE
#if DIRECT_COURSE == 1 || DIRECT_COURSE == 5
            if(actor->behavior==43 || actor->behavior==44){
                if(actor->behavior==43 && frame==68)goto ordinary_actor;
                uint8_t counter=SpiRamReadU8(0,at+17);
                if(actor->behavior==44){
                    if(counter>10)counter=10;
                    owner=(counter-5)*28+(actor->parameter>>2);
                }else owner=168+counter;
                pose=252;goto actor_coordinates;
            }
ordinary_actor:
#endif
            if(frame>=105)continue;
            if(MmEnemyKind(actor->behavior) && !(mm_world_enemy_draw&(1u<<(index-2))))continue;
#else
            if(frame>=95 || (flags&~67))continue;
#endif
            if(actor->behavior==40){
                uint8_t counter=SpiRamReadU8(0,at+17);
                if(!counter || counter>=56)continue;
            }
#if DIRECT_COURSE == 3
            if(actor->behavior==45)continue; /* The native initializer has no draw this field. */
            if(actor->behavior==39){
                if(!(mm_world_enemy_draw&(1u<<(index-2))))continue;
                if(actor->parameter>=3){direct_scene_error=5;return;}
                pose=frame==95?254:253;owner=actor->parameter;
                if(!MmSpringPose(&game.springs,owner,vram+172+owner*4)){direct_scene_error=5;return;}
            }else
#endif
            #if DIRECT_COURSE == 3
            pose=MmDirectActorPose(frame,flags);
#else
            pose=pgm_read_byte(direct_actor_poses+pgm_read_byte(direct_actor_frames+frame)+(flags&3)+((flags>>4)&4));
#endif
#ifdef MM_ENEMY_EATERS
            if(actor->behavior>=16 && actor->behavior<=19 || actor->behavior==26){
                uint8_t counter=frame==38?SpiRamReadU8(0,at+17):0;
                uint8_t slot=frame==38?57+counter:frame;
                pose=slot<64 && actor->subtype<3?pgm_read_byte(direct_eater_poses+slot*3+actor->subtype):255;
            }
#endif
            if(pose==255)continue;
#if DIRECT_COURSE == 1 || DIRECT_COURSE == 5
actor_coordinates:
#endif
            SpiRamReadInto(0,at,(uint8_t *)actor,9);
        }
#ifdef MM_ENEMY_COURSE
        if(pose==255)continue;
#endif
        MmActorProjection pos=MmActorProject(actor->u,actor->v,actor->fraction[0],
                actor->fraction[1],actor->depth,camera);
        if(pos.y_high!=128)continue;
#if DIRECT_COURSE == 3
        if(pose==254 && pos.y>=248)pose=253;
#endif
#if DIRECT_COURSE == 3
        uint16_t *coordinates=(uint16_t *)(void *)(vram+104+count*4);
        coordinates[0]=actor->u;coordinates[1]=actor->v;
#endif
        sorts[count]=(SortPose){pos.ground,count};
        poses[count++]=(ScenePose){pos.x,pos.y,pose,owner};
    }
    /* Equality exchanges too; a stable sort changes native tie priority. */
#if DIRECT_COURSE == 3
    MmDirectSortSpringPoses(count);
#else
    MmDirectSortPoses(count);
#endif
#if DIRECT_COURSE == 3
    uint8_t remaining=63;
#endif
    while(count){
#if DIRECT_COURSE == 3
        if(!remaining)break;
#endif
        const ScenePose *p=poses+sorts[--count].index;
        uint8_t n,limit;
        if(p->pose==251){
            extern uint8_t MmDirectShatterCells(uint8_t *,const ScenePose *);
            n=MmDirectShatterCells(direct_cells,p);limit=0;
        }else
#ifdef MM_ENEMY_HAMMERS
        if(p->pose==253)continue;
        if(p->pose==254){
            uint8_t *tiles=vram+136;
            if(!MmDirectSpringTiles(p->owner,tiles)){direct_scene_error=5;return;}
            uint8_t before=remaining,prefix=0;
            while(prefix<36){
                if(tiles[prefix]!=255){if(!remaining)break;--remaining;}
                ++prefix;
            }
            n=before-remaining;
            if(n){
                direct_cell_count+=n;
                direct_poses[direct_pose_count++]=(ScenePose){prefix,p->y,254,p->owner};
            }
            continue;
        }else if(p->pose>=128){n=(p->pose&7)+1;limit=248;}else
#endif
        {
#if DIRECT_COURSE == 1 || DIRECT_COURSE == 5
            if(p->pose==252){
                extern uint8_t MmDirectBlackCells(uint8_t *,const ScenePose *);
                n=MmDirectBlackCells(direct_cells,p);limit=0;
            }else
#endif
            {
            const uint8_t *data=direct_pose_cells+pgm_read_word(direct_pose_offsets+p->pose);
            n=pgm_read_byte(data++);limit=pgm_read_byte(data++);
            }
        }
        if(limit && p->y>=limit)continue;
        if(n>10){direct_scene_error=4;return;}
#if DIRECT_COURSE == 3
        if(n>remaining)n=remaining;
        POSE_LIMIT(direct_pose_count)=n;remaining-=n;
#endif
        direct_cell_count+=n;direct_poses[direct_pose_count++]=*p;

    }
#if DIRECT_COURSE == 4
    MmParticlesEnd();
    /* F911 appends red, then blue, behind ordinary actor OAM. Reverse paint
       order therefore draws blue particles first, followed by red. */
    for(uint8_t seat=2;seat--;){
        if(!(direct_particles.visible&(1u<<seat)))continue;
        uint8_t n=MmParticlesEmit(direct_cells,seat,direct_particles.clock);
        if(n){direct_cell_count+=n;direct_poses[direct_pose_count++]=(ScenePose){0,0,254,seat};}
    }
#endif
}
