/* Called after WorldLoad(target) but BEFORE world_room changes during scroll.
 * Always use the explicit target for flags and patches. */
static void BottleObjectBacking(u8 cell,u16 src){
    for(u8 q=0;q<4;++q){
        u16 c=(u16)(cell/10)*40+(cell%10)*2+(q>>1)*20+(q&1);SpiRamReadInto(0,src+q*33,sprite,33);
        SpiRamWriteU8(0,ASSET_ATTRIBUTES+c,sprite[0]);SpiRamWriteFrom(0,c*32,sprite+1,32);
    }
}
static void BottleChestBacking(u8 room){
    u8 status=BottleStatus(room),cell;u16 src;
    if(room==BOTTLE_SOUTH_ROOM && (status&16)){cell=43;src=21527U;}
    else if(room==BOTTLE_BUTTON_ROOM && (status&8)){
        cell=status&32?38:28;src=16000U+((cell==38?2:0)+!!(status&16))*132U;
        SpiRamWriteU8(0,ASSET_PHYSICS+cell,0x60);
    }else return;
    BottleObjectBacking(cell,src);
}
