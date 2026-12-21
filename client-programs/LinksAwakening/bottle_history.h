/* C6 has no linked role: reuse its unreachable chat-editor buffer for the
 * per-file six-room enemy-clear cache. Other images keep their chat buffers. */
#include "bottle_history_ai.h"
#define BOTTLE_HISTORY CHAT_EDIT
_Static_assert(sizeof(BottleHistory)*3<=128,"Bottle history exceeds private chat editor");
static u8 bottle_clear_mask;
static void BottleHistoryReset(u8 slot){
    BottleHistory h;memset(&h,0,sizeof(h));SpiRamWriteFrom(1,BOTTLE_HISTORY+(u16)slot*sizeof(h),&h,sizeof(h));
}
static void BottleHistoryLoad(void){
    BottleHistory h;u16 at=BOTTLE_HISTORY+(u16)selection*sizeof(h);
    SpiRamReadInto(1,at,&h,sizeof(h));BottleHistoryVisit(&h,world_room+0x20);
    bottle_clear_mask=BottleHistoryMask(&h,world_room+0x20);SpiRamWriteFrom(1,at,&h,sizeof(h));
}
static void BottleHistoryDefeat(u8 order){
    BottleHistory h;u16 at=BOTTLE_HISTORY+(u16)selection*sizeof(h);
    SpiRamReadInto(1,at,&h,sizeof(h));BottleHistoryMark(&h,world_room+0x20,order);
    bottle_clear_mask=BottleHistoryMask(&h,world_room+0x20);SpiRamWriteFrom(1,at,&h,sizeof(h));
}
