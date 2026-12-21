/* Source six-room FIFO enemy-clear cache. Store original room IDs20..3F;
 * the original zero-filled unused slots are outside this dungeon's range.
 * Staged helper; native room loads and deaths do not use it yet. */
typedef struct {u8 next,room[6],dead[6];} BottleHistory;
static void BottleHistoryVisit(BottleHistory *h,u8 room){
    for(u8 i=0;i<6;++i)if(h->room[i]==room)return;
    if(++h->next==6)h->next=0;
    h->room[h->next]=room;h->dead[h->next]=0;
}
static void BottleHistoryMark(BottleHistory *h,u8 room,u8 order){
    if(order>=8)return;
    for(u8 i=0;i<6;++i)if(h->room[i]==room){h->dead[i]|=1<<order;return;}
}
static u8 BottleHistoryMask(BottleHistory *h,u8 room){
    for(u8 i=0;i<6;++i)if(h->room[i]==room)return h->dead[i];
    return 0;
}
