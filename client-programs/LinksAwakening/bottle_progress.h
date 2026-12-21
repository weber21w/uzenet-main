/* Per-file room events remain in the SPI region preserved by every embedded
 * program. This is session persistence; the game-save integration is separate. */
#include "bottle_key_ai.h"
#define BOTTLE_KEY_DROP 0x0fc8U
static u16 BottleStatusAddress(u8 room){return BOTTLE_FLAGS+(u16)selection*32+room;}
static u8 BottleStatus(u8 room){return SpiRamReadU8(1,BottleStatusAddress(room));}
static void BottleStatusSet(u8 room,u8 flags){
    SpiRamWriteU8(1,BottleStatusAddress(room),BottleStatus(room)|flags);
}
static void BottleKeyLoad(void){SpiRamWriteU8(1,BOTTLE_KEY_DROP,0);}
static void BottleKeyFrame(void){
    if(interior!=241 || (world_room!=BOTTLE_STALFOS_ROOM && world_room!=BOTTLE_MIMIC_ROOM) || exploration)return;
    u8 *k=sprite+32;
    SpiRamReadInto(1,BOTTLE_KEY_DROP,k,4);
    if(!k[0]){
        if((BottleStatus(world_room)&16) || actors[1].hp || actors[2].hp)return;
        k[0]=1;k[1]=112;k[2]=k[3]=0;Sfx(SFX_TREASURE);
    }else if(!k[1] && !jump_time && Near(actors[0].x,actors[0].y,32,44,10)){
        k[0]=0;BottleStatusSet(world_room,16);
        u16 at=BOTTLE_KEYS+selection;SpiRamWriteU8(1,at,SpiRamReadU8(1,at)+1);Sfx(SFX_TREASURE);
    }else BottleKeyFall(k+1,k+2,(s8*)(k+3));
    SpiRamWriteFrom(1,BOTTLE_KEY_DROP,k,4);
}
static void BottleKeyDraw(void){
    if(interior!=241 || (world_room!=BOTTLE_STALFOS_ROOM && world_room!=BOTTLE_MIMIC_ROOM))return;
    u8 *k=sprite+32;SpiRamReadInto(1,BOTTLE_KEY_DROP,k,2);
    if(k[0] && k[1]<60)Draw(32,44-k[1],230);
}
