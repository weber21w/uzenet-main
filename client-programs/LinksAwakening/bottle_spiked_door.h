/* The north key door and its reverse side share one earned-key spend.
 * Backing is staged for the explicit destination before scroll changes room. */
static u8 BottleSpikedDoorRoom(u8 room){return room==BOTTLE_SPIKED_ROOM || room==BOTTLE_SPIKED_NORTH;}
static u8 BottleSpikedDoorCell(u8 room){return room==BOTTLE_SPIKED_ROOM?7:77;}
static u8 BottleSpikedDoorOpen(u8 room){return BottleStatus(room)&(room==BOTTLE_SPIKED_ROOM?1:2);}
static void BottleSpikedDoorBacking(u8 room){
    if(!BottleSpikedDoorRoom(room) || !BottleSpikedDoorOpen(room))return;
    u8 cell=BottleSpikedDoorCell(room);
    for(u8 i=0;i<2;++i){BottleObjectBacking(cell+i,16264U+i*132U);SpiRamWriteU8(0,ASSET_PHYSICS+cell+i,0x7c+i);}
}
static void BottleSpikedDoorFrame(void){
    if(interior!=241 || exploration || dialogue || jump_time || !BottleSpikedDoorRoom(world_room) || BottleSpikedDoorOpen(world_room))return;
    Actor *a=actors;
    if(a->x<111 || a->x>130 || (world_room==BOTTLE_SPIKED_ROOM?(a->y>13 || !(previous_buttons&BTN_UP)):(a->y<99 || !(previous_buttons&BTN_DOWN))))return;
    u16 at=BOTTLE_KEYS+selection;u8 count=SpiRamReadU8(1,at);if(!count)return;
    SpiRamWriteU8(1,at,count-1);BottleStatusSet(BOTTLE_SPIKED_ROOM,0x41);BottleStatusSet(BOTTLE_SPIKED_NORTH,0x42);
    u8 cell=BottleSpikedDoorCell(world_room);physics[cell]=0x7c;physics[cell+1]=0x7d;
    bottle_lock_pending=3;Sfx(SFX_TREASURE);
}
static u8 BottleSpikedDoorPaint(void){
    if(interior!=241 || !BottleSpikedDoorRoom(world_room) || !bottle_lock_pending)return 0;
    u8 i=(bottle_lock_pending&1)?0:1;bottle_lock_pending&=~(1<<i);
    PatchObject(BottleSpikedDoorCell(world_room)+i,16264U+i*132U);return 1;
}
