/* Disk-2 RIVER.PCK/ORSPRITE.IMA framebuffer composition. */
#include <avr/pgmspace.h>
#include <spiram.h>
#include <string.h>
#include "raft_render.h"
#include "data/generated/raft/raft_assets.inc"

static void copy_screen(uint16_t source,uint16_t destination){
    uint8_t row[40];
    for(uint8_t y=0;y<192u;y++){
        SpiRamReadInto(0,(uint16_t)(source+(uint16_t)y*40u),row,40u);
        SpiRamWriteFrom(0,(uint16_t)(destination+(uint16_t)y*40u),row,40u);
    }
}
void OregonRaftDrawScreen(uint8_t index){
    copy_screen((uint16_t)(RAFT_ASSET_BASE+(uint16_t)index*7680u),0);
    SpiRamWriteU8(0,7680u,0); SpiRamWriteU8(0,7681u,0);
}
static void sprite(uint16_t destination,uint8_t image,uint8_t mask,int16_t x,int16_t y){
    uint8_t width=pgm_read_byte(&raft_sprite_width[image]), height=pgm_read_byte(&raft_sprite_height[image]);
    uint16_t source=(uint16_t)(RAFT_ASSET_BASE+pgm_read_word(&raft_sprite_offset[image]));
    uint16_t mask_base=mask<6u?(uint16_t)(RAFT_ASSET_BASE+pgm_read_word(&raft_sprite_offset[mask])):0;
    for(uint8_t sy=0;sy<height;sy++){
        int16_t dy=y+sy; if(dy<0 || dy>=192) continue;
        uint8_t art[6], erase[6], row[40];
        SpiRamReadInto(0,(uint16_t)(source+(uint16_t)sy*width),art,width);
        if(mask<6u) SpiRamReadInto(0,(uint16_t)(mask_base+(uint16_t)sy*width),erase,width);
        else memset(erase,0,width);
        SpiRamReadInto(0,(uint16_t)(destination+(uint16_t)dy*40u),row,40u);
        int16_t dx=x, byte=x/7;
        int8_t bit=(int8_t)(x%7); if(bit<0){ bit+=7; byte--; }
        int16_t last_byte=byte+width;
        uint8_t preserve_phase=bit && last_byte>=0 && last_byte<40;
        uint8_t last_phase=preserve_phase?(row[last_byte]&128u):0;
        for(uint8_t column=0;column<width;column++){
            uint8_t source_bit=1u;
            for(uint8_t i=0;i<7u;i++){
                if(dx>=0 && dx<280){
                    uint8_t target=(uint8_t)(1u<<bit);
                    if(!(erase[column]&source_bit)) row[byte]&=(uint8_t)~target;
                    if(art[column]&source_bit) row[byte]|=target;
                    row[byte]=(uint8_t)((row[byte]&0x7fu)|(art[column]&0x80u));
                }
                source_bit<<=1; dx++; if(++bit==7){ bit=0; byte++; }
            }
        }
        /* DALLESUTIL3756-3760 merges the shifted final spill through the
         * low-bit edge mask, preserving that destination byte's phase. */
        if(preserve_phase)row[last_byte]=(row[last_byte]&127u)|last_phase;
        SpiRamWriteFrom(0,(uint16_t)(destination+(uint16_t)dy*40u),row,40u);
    }
}
/* DPB0's200-byte buffer holds seven bytes by28 rows. DPB1/2 use
 * six by14. Saved rectangles intentionally retain IMAGE history. */
typedef struct { int16_t x,y;uint8_t visible,width,height; } Actor;
static Actor actors[3];
static uint16_t rendered_tick;
#define ACTOR_BACKGROUNDS 0xa000u
#define SAVED_SCENE 0xb000u
#if RAFT_ASSET_BASE + RAFT_ASSET_BYTES > ACTOR_BACKGROUNDS
#error Raft assets overlap sprite background storage
#endif
static int16_t left_byte(int16_t x){int16_t n=x/7;return x<0 && x%7?n-1:n;}
static void actor_background(uint8_t index,uint8_t save){
    Actor *a=&actors[index];int16_t left=left_byte(a->x);
    for(uint8_t y=0;y<a->height;y++){
        int16_t row=a->y+y;if(row<0 || row>=192)continue;
        for(uint8_t x=0;x<a->width;x++){
            int16_t column=left+x;if(column<0 || column>=40)continue;
            uint8_t byte;uint16_t screen=(uint16_t)row*40u+(uint16_t)column;
            uint16_t cached=ACTOR_BACKGROUNDS+(uint16_t)index*200u+(uint16_t)y*a->width+x;
            SpiRamReadInto(0,save?screen:cached,&byte,1);
            SpiRamWriteU8(0,save?cached:screen,byte);
        }
    }
}
static uint8_t intersect(const Actor *a,const Actor *b){
    int16_t ax=left_byte(a->x),bx=left_byte(b->x);
    return a->visible && b->visible && ax<bx+b->width && bx<ax+a->width && a->y<b->y+b->height && b->y<a->y+a->height;
}
static void move_actor(uint8_t slot,int16_t x,int16_t y,uint8_t visible){
    Actor next=actors[slot];next.x=x;next.y=y;next.visible=visible;
    uint8_t affected=(uint8_t)(1u<<slot),previous;
    do{
        previous=affected;
        for(uint8_t i=0;i<3;i++)if(!(affected&(1u<<i)) && actors[i].visible){
            if(intersect(&actors[i],&next))affected|=(uint8_t)(1u<<i);
            for(uint8_t j=0;j<3;j++)if((affected&(1u<<j)) && intersect(&actors[i],&actors[j]))affected|=(uint8_t)(1u<<i);
        }
    }while(affected!=previous);
    for(uint8_t i=0;i<3;i++)if((affected&(1u<<i)) && actors[i].visible)actor_background(i,0);
    actors[slot]=next;
    for(uint8_t i=3;i;i--)if((affected&(1u<<(i-1u))) && actors[i-1u].visible){
        actor_background(i-1u,1);
        Actor *a=&actors[i-1u];sprite(0,i==1u?1u:3u,i==1u?0u:2u,a->x,a->y);
    }
}
void OregonRaftRenderBegin(void){
    memset(actors,0,sizeof(actors));rendered_tick=0;
    for(uint8_t i=0;i<3;i++){actors[i].width=i?6u:7u;actors[i].height=i?14u:28u;}
    OregonRaftDrawScreen(0);
}
void OregonRaftSaveScene(void){copy_screen(0,SAVED_SCENE);}
void OregonRaftRestoreScene(void){copy_screen(SAVED_SCENE,0);}
void OregonRaftDrawGlide(int8_t position){
    move_actor(0,(int16_t)(84+8*position),(int16_t)(5*position-6),1);
}
void OregonRaftDrawFrame(const OregonRaftState *raft){
    uint8_t fresh=raft->tick!=rendered_tick;
    if(raft->visible && (!actors[0].visible || actors[0].x!=84+8*raft->position))
        move_actor(0,(int16_t)(84+8*raft->position),(int16_t)(5*raft->position-6),1);
    if(fresh){
        if(raft->sign_active)sprite(0,4,255,raft->sign_x-6,raft->sign_y+3);
        if(raft->trail_active)sprite(0,5,255,raft->trail_x-6,raft->trail_y+3);
        for(uint8_t i=0;i<2;i++)if(raft->rock_active[i] || actors[i+1u].visible)
            move_actor(i+1u,raft->rock_x[i],raft->rock_y[i],1);
    }
    for(uint8_t i=2;i;i--)if(!raft->rock_active[i-1u] && actors[i].visible)move_actor(i,275,0,0);
    rendered_tick=raft->tick;
}
