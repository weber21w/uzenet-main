/* Native projection, adjacent-exchange depth sorting, and reusable flash
 * poses. Retired VRAM holds temporary records; canonical state stays intact. */
#include "sim.h"
#include "respawn.h"
#include "world.h"
#include "actor_projection.h"
#include "config.h"
#include <avr/pgmspace.h>
#include <spiram.h>

extern uint8_t vram[],direct_cells[];
extern volatile uint16_t direct_view_top;
extern volatile uint8_t direct_fine_y,direct_view_limited;
extern volatile uint8_t direct_cell_count,direct_paused;
extern volatile uint16_t direct_frame;
extern const uint8_t direct_pose_cells[] PROGMEM,direct_silly_poses[] PROGMEM;
extern const uint16_t direct_pose_offsets[] PROGMEM;
volatile uint8_t direct_scene_error,direct_pad_override;
typedef struct __attribute__((packed)){uint8_t x,y,pose,owner;} ScenePose;
ScenePose direct_poses[8];
volatile uint8_t direct_pose_count;
#define poses ((ScenePose *)(void *)vram)
typedef struct __attribute__((packed)){uint16_t ground;uint8_t index;} SortPose;
#define sorts ((SortPose *)(void *)(vram+80))
extern void MmDirectSortPoses(uint8_t);
extern void MmDirectEmitPose(const uint8_t *,uint8_t *,const ScenePose *,uint8_t);
#define actor ((MmSpawnActor *)(void *)(vram+48))

void MmDirectBuildScene(void){
    uint8_t count=0;direct_cell_count=0;direct_pose_count=0;direct_scene_error=0;
    direct_frame=game.frame;direct_paused=game.paused;
    if(game.course!=4){direct_scene_error=1;return;}
    if(mm_world_live>=MM_WORLD_VERSION_BANKS){direct_scene_error=2;return;}
    uint16_t top=game.camera;direct_view_limited=0;
    if(top<DIRECT_WORLD_FIRST){top=DIRECT_WORLD_FIRST;direct_view_limited=1;}
    if(top>DIRECT_VIEW_MAX){top=DIRECT_VIEW_MAX;direct_view_limited=1;}
    direct_view_top=top;direct_fine_y=top&7;
    uint16_t camera=top+248u;
    uint16_t base=MmWorldImageAddress(mm_world_live,0);
    for(uint8_t index=0;index<8;++index){
        uint8_t pose;
        if(index<2){
            if(index>=game.count || !SimVisible(&game.view,index))continue;
            const Marble *p=game.player+index;uint8_t fractions=game.motion[index].fractions;
            actor->u=p->u>>4;actor->v=p->v>>4;
            actor->depth=(uint16_t)p->depth+32760u;
            actor->fraction[0]=(p->u&15)*16+(fractions&15);
            actor->fraction[1]=(p->v&15)*16+(fractions>>4);
            pose=index*8+(p->roll&7);
        }else{
            uint16_t at=base+(uint8_t)((index-2)*32);
            SpiRamReadInto(0,at+18,&actor->behavior,5);
            uint8_t frame=actor->frame,flags=actor->flags;
            if(actor->behavior>=31 && actor->behavior<=33 && (flags==1 || flags==65) &&
                    frame>=69 && frame<=84 && frame!=77 && (frame>=73 || flags==1)){
                pose=pgm_read_byte(direct_silly_poses+(frame-69)*2+!!(flags&64));
            }else if((actor->behavior==22 || actor->behavior==23) && flags==1 &&
                    (frame==66 || frame==67))pose=42+frame-66;
            else if(actor->behavior==3 && flags>=2 && flags<=3 && frame>=4 && frame<=7)
                pose=44+(frame-4)*2+flags-2;
            else continue;
            SpiRamReadInto(0,at,(uint8_t *)actor,9);
        }
        MmActorProjection pos=MmActorProject(actor->u,actor->v,actor->fraction[0],
                actor->fraction[1],actor->depth,camera);
        if(pos.y_high!=128)continue;
        sorts[count]=(SortPose){pos.ground,count};
        poses[count++]=(ScenePose){pos.x,pos.y,pose,index};
    }
    /* Equality exchanges too; a stable sort changes native tie priority. */
    MmDirectSortPoses(count);
    while(count){
        const ScenePose *p=poses+sorts[--count].index;
        const uint8_t *data=direct_pose_cells+pgm_read_word(direct_pose_offsets+p->pose);
        uint8_t n=pgm_read_byte(data++),limit=pgm_read_byte(data++);
        if(limit && p->y>=limit)continue;
        if(n>8){direct_scene_error=4;return;}
        direct_cell_count+=n;direct_poses[direct_pose_count++]=*p;
    }
}
