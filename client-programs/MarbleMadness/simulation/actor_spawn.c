#include "actor_spawn.h"
#include <string.h>
#include <stddef.h>

void MmActorSpawnInit(MmActorSpawn *s){memset(s,0,sizeof *s);}
static uint8_t RecordBytes(uint8_t kind){
    return kind==24 || kind==10 || kind==16?8:
        (kind>=31 && kind<=34) || kind==41?7:6;
}
uint8_t MmActorSpawnPlan(const MmActorSpawn *s,uint8_t course,uint16_t camera,
                         MmSpawnActorReader read,void *context,MmActorSpawnUpdate *update){
    uint8_t raw[8];
    if(course>=6 || !read || !MmSpawnRead(course,s->offset,raw,1))return 0;
    update->scan=*s;update->bytes=0;
    if(!raw[0]){update->scan.offset=update->scan.index=0;return 1;}
    uint8_t bytes=RecordBytes(raw[0]);
    if(raw[0]>45 || s->index>=MM_SPAWN_RECORDS || s->offset>255-bytes ||
       !MmSpawnRead(course,s->offset+1,raw+1,bytes-1))return 0;
    uint8_t record=s->records[s->index],slot=record&7;
    uint8_t row=camera>>3,bottom=row+28;
    if(record&128)goto advance;
    if(record&64){
        if(slot<2 || slot>7)return 0;
        if(raw[1]<bottom){
            if(raw[2]>=row){
                if(course==4){
                    uint8_t behavior;
                    if(!read(context,slot-2,offsetof(MmSpawnActor,behavior),&behavior,1))return 0;
                    if(!behavior)update->scan.records[s->index]=slot;
                }
                goto advance;
            }
            /* Silly retains live behaviors 31..33 below the window. */
            if(course==4){
                uint8_t behavior;
                if(!read(context,slot-2,offsetof(MmSpawnActor,behavior),&behavior,1))return 0;
                if(behavior>=31 && behavior<34)goto advance;
            }
        }
        update->scan.records[s->index]=slot;
        update->slot=slot-2;update->offset=offsetof(MmSpawnActor,behavior);update->bytes=1;
        update->actor.behavior=0;
    }else if(raw[1]<bottom && raw[2]>=row){
        for(slot=0;slot<MM_ACTOR_SLOTS;++slot){
            uint8_t behavior;
            if(!read(context,slot,offsetof(MmSpawnActor,behavior),&behavior,1))return 0;
            if(!behavior)break;
        }
        if(slot<MM_ACTOR_SLOTS){
            MmSpawnActor *a=&update->actor;
            if(!read(context,slot,0,(uint8_t *)a,sizeof *a))return 0;
            update->slot=slot;update->offset=0;update->bytes=sizeof *a;
            a->behavior=raw[0];a->screen_y_high=128;
            memset(a->fraction,0,sizeof a->fraction);
            memset(a->speed,0,sizeof a->speed);
            a->counter=a->negative_u=a->negative_v=0;
            a->u=(uint16_t)raw[3]*8;a->v=(uint16_t)raw[4]*8;
            a->depth=0x8000u+(uint16_t)raw[5]*4;
            if(raw[0]==10 || raw[0]==16){
                update->scan.projectile_depth=a->depth;
                a->u|=4;a->v|=4;a->anchor_u=a->u;a->anchor_v=a->v;
                a->parameter=a->parameter_copy=raw[6];a->subtype=raw[7];a->frame=0;
            }else if(raw[0]==24){a->parameter=raw[6];a->subtype=raw[7];}
            else if(bytes==7)a->parameter=raw[6];
            a->source_record=s->index;
            update->scan.records[s->index]=64|(slot+2);
        }
    }
advance:
    update->scan.offset+=bytes;++update->scan.index;return 1;
}
static uint8_t PoolRead(void *context,uint8_t slot,uint8_t offset,uint8_t *out,uint8_t bytes){
    memcpy(out,(const uint8_t *)((MmSpawnActor *)context+slot)+offset,bytes);return 1;
}
uint8_t MmActorSpawnStep(MmActorSpawn *s,MmSpawnActor actors[MM_ACTOR_SLOTS],
                         uint8_t course,uint16_t camera){
    MmActorSpawnUpdate update;
    if(!MmActorSpawnPlan(s,course,camera,PoolRead,actors,&update))return 0;
    if(update.bytes)memcpy((uint8_t *)(actors+update.slot)+update.offset,
                           (const uint8_t *)&update.actor+update.offset,update.bytes);
    *s=update.scan;return 1;
}
